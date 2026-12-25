using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Linq;
using System.Drawing;
using System.Threading;
using System.Threading.Tasks;
using System.Diagnostics;
using System.Web.Script.Serialization;
using System.Windows.Forms;

internal static class ExpansionCatalog {
 public sealed class Item {public string source{get;set;} public string target{get;set;} public long bytes{get;set;} public string sha256{get;set;}}
 public sealed class Pack {
  public string name{get;set;} public string id{get;set;} public string url{get;set;} public string sha256{get;set;}
  public long size{get;set;} public long installedBytes{get;set;} public string kind{get;set;} public string notice{get;set;} public Item[] files{get;set;}
 }
 static readonly string Root=AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
 static readonly string Meta=Path.Combine(Root,@"KingKDrums\ExpansionMetadata\catalog.json");
 static readonly string User=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"KingKStudio");
 static readonly string Cache=Path.Combine(Root,@"InstallerCache\Expansions");
 static readonly JavaScriptSerializer Json=new JavaScriptSerializer{MaxJsonLength=16000000,RecursionLimit=32};
 internal static Pack[] Read(){return Json.Deserialize<Pack[]>(File.ReadAllText(Meta));}
 static string Child(string root,string rel){
  if(String.IsNullOrEmpty(rel)||rel.Contains(":")||rel.Contains("\\")||rel.Split('/').Any(x=>x==""||x=="."||x==".."))
   throw new InvalidDataException("Unsafe expansion path.");
  string p=Path.GetFullPath(Path.Combine(root,rel.Replace('/',Path.DirectorySeparatorChar)));
  if(!p.StartsWith(Path.GetFullPath(root).TrimEnd('\\')+@"\",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Invalid expansion destination.");
  VerifiedTransfer.Plain(p);return p;
 }
 static string Destination(string target){
  if(target.StartsWith("cabinet/"))return Child(Path.Combine(User,@"KingKGuitar\Cabinet Library"),target.Substring(8));
  if(target.StartsWith("drums/"))return Child(Path.Combine(User,@"Content\Incoming"),target.Substring(6));
  if(target.StartsWith("soundfonts/"))return Child(Path.Combine(User,@"Content\SoundFonts"),target.Substring(11));
  if(target.StartsWith("notices/"))return Child(Path.Combine(User,@"Content\ExpansionNotices"),target.Substring(8));
  throw new InvalidDataException("Unknown expansion destination.");
 }
 static string Receipt(Pack p){return Child(Path.Combine(User,@"Content\ExpansionReceipts"),p.id+".json");}
 static bool Existing(Pack p,CancellationToken token){
  if(p.kind=="midi"){
   string r=Receipt(p);if(!File.Exists(r))return false;
   var saved=Json.Deserialize<Item[]>(File.ReadAllText(r));if(saved==null||saved.Length==0)return false;
   foreach(var f in saved)if(!VerifiedTransfer.Valid(Destination(f.target),f.bytes,f.sha256,token))return false;
   return true;
  }
  foreach(var f in p.files){
   string dst=Destination(f.target);
   if(!File.Exists(dst))return false;
   if(!VerifiedTransfer.Valid(dst,f.bytes,f.sha256,token))throw new IOException("An existing file differs and was left untouched: "+dst);
  }
  return p.files.Length>0;
 }
 static void Put(Stream input,string dst,Item item,CancellationToken token){
  if(File.Exists(dst)){
   if(!VerifiedTransfer.Valid(dst,item.bytes,item.sha256,token))throw new IOException("Existing file differs: "+dst);
   return;
  }
  Directory.CreateDirectory(Path.GetDirectoryName(dst));VerifiedTransfer.Plain(dst);
  string tmp=dst+"."+Guid.NewGuid().ToString("N")+".tmp";
  try{
   using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
    byte[] b=new byte[131072];long n=0;int k;
    while((k=input.Read(b,0,b.Length))>0){token.ThrowIfCancellationRequested();n+=k;if(n>item.bytes)throw new InvalidDataException("File too large.");output.Write(b,0,k);}
    if(n!=item.bytes)throw new InvalidDataException("Truncated file.");
   }
   if(!VerifiedTransfer.Valid(tmp,item.bytes,item.sha256,token))throw new InvalidDataException("Expansion file checksum failed.");
   File.Move(tmp,dst);
  }finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 static void Notice(Pack p){
  string path=Destination("notices/"+p.id+"/Attribution.txt");
  Directory.CreateDirectory(Path.GetDirectoryName(path));
  if(!File.Exists(path))File.WriteAllText(path,p.notice+Environment.NewLine+p.url+Environment.NewLine);
 }
 static void Register(Pack p){
  if(p.id=="avl-drums"||p.kind=="midi"){
   string folder=Path.Combine(User,@"Content\Incoming",p.kind=="midi"?p.name:"AVL Drumkits");
   if(Directory.Exists(folder))new Discovery(User).Scan(new[]{folder},true);
  }
 }
 static void InstallPack(Pack p,CancellationToken token,Action<string,long,long> report){
  report("Checking "+p.name,0,1);
  if(Existing(p,token)){Notice(p);Register(p);report(p.name+" already installed",1,1);return;}
  Directory.CreateDirectory(Cache);string part=Child(Cache,p.id+".part");
  long have=File.Exists(part)?Math.Min(p.size,new FileInfo(part).Length):0;
  long needed=p.size-have+Math.Max(p.installedBytes,p.size)+100000000;
  if(new DriveInfo(Path.GetPathRoot(Cache)).AvailableFreeSpace<needed)throw new IOException("Insufficient space for "+p.name);
  VerifiedTransfer.Get(p.url,part,p.size,p.sha256,token,(n)=>report("Downloading "+p.name,n,p.size));
  if(p.kind=="zip"){
   using(var zip=ZipFile.OpenRead(part)){
    var entries=zip.Entries.ToDictionary(e=>e.FullName,StringComparer.Ordinal);
    int done=0;foreach(var f in p.files){
     token.ThrowIfCancellationRequested();ZipArchiveEntry e;
     if(!entries.TryGetValue(f.source,out e)||e.Length!=f.bytes)throw new InvalidDataException("Missing archive entry.");
     using(var stream=e.Open())Put(stream,Destination(f.target),f,token);
     report("Installing "+p.name,++done,p.files.Length);
    }
   }
  }else if(p.kind=="7z"){
   string tar=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),"tar.exe");
   if(!File.Exists(tar))throw new IOException("Windows tar is required to extract this official package.");
   int done=0;foreach(var f in p.files){
    token.ThrowIfCancellationRequested();
     string dst=Destination(f.target);
     if(File.Exists(dst)){
      if(!VerifiedTransfer.Valid(dst,f.bytes,f.sha256,token))throw new IOException("Existing file differs: "+dst);
      report("Installing "+p.name,++done,p.files.Length);continue;
     }
    // Stream only the pinned entry. No archive path is extracted to the filesystem.
    var info=new ProcessStartInfo(tar,"-xOf \""+part+"\" \""+f.source+"\""){UseShellExecute=false,RedirectStandardOutput=true,CreateNoWindow=true};
    using(var proc=Process.Start(info)){
     using(token.Register(delegate{try{proc.Kill();}catch{}}))Put(proc.StandardOutput.BaseStream,dst,f,token);
     proc.WaitForExit();if(proc.ExitCode!=0)throw new IOException("Archive extraction failed.");
    }
    report("Installing "+p.name,++done,p.files.Length);
   }
  }else if(p.kind=="midi"){
   var saved=new List<Item>();
   using(var zip=ZipFile.OpenRead(part))foreach(var e in zip.Entries){
    token.ThrowIfCancellationRequested();
    string ext=Path.GetExtension(e.FullName).ToLowerInvariant();
    if(ext!=".mid"&&ext!=".midi"&&ext!=".txt"&&ext!=".md")continue;
    if(e.Length>20000000)throw new InvalidDataException("Oversized MIDI pack entry.");
    string target="drums/"+p.name+"/"+e.FullName;
    string dst=Destination(target),tmp=Path.Combine(Cache,Guid.NewGuid().ToString("N")+".tmp");
    try{
     using(var input=e.Open())using(var output=File.Create(tmp))input.CopyTo(output);
     var f=new Item{target=target,bytes=new FileInfo(tmp).Length,sha256=VerifiedTransfer.Hash(tmp,token)};
     using(var input=File.OpenRead(tmp))Put(input,dst,f,token);saved.Add(f);
    }finally{if(File.Exists(tmp))File.Delete(tmp);}
    report("Installing "+p.name,saved.Count,Math.Max(1,zip.Entries.Count));
   }
   if(saved.Count==0)throw new InvalidDataException("No MIDI files found.");
   string receipt=Receipt(p);Directory.CreateDirectory(Path.GetDirectoryName(receipt));
   File.WriteAllText(receipt,Json.Serialize(saved));
  }else throw new InvalidDataException("Unknown package format.");
  Notice(p);Register(p);File.Delete(part);report("Installed "+p.name,1,1);
 }
 internal static void Install(string ids,CancellationToken token,Action<string,long,long> report){
  var packs=Read().ToDictionary(p=>p.id,StringComparer.Ordinal);
  var errors=new List<string>();
  foreach(string id in ids.Split(new[]{','},StringSplitOptions.RemoveEmptyEntries).Distinct()){
   token.ThrowIfCancellationRequested();
   try{
    if(id=="crocell")CrocellExpansion.Install(token,report);
    else {Pack p;if(!packs.TryGetValue(id,out p))throw new InvalidDataException("Unknown expansion.");InstallPack(p,token,report);}
   }catch(OperationCanceledException){throw;}
   catch(Exception e){errors.Add(id+": "+e.Message);}
  }
  if(errors.Count>0)throw new IOException(String.Join(Environment.NewLine,errors));
 }
 internal static int Show(string initial=null,bool auto=false){
  Application.EnableVisualStyles();
  using(var f=new Form{Text="KingKStudio / Expand Your Studio",ClientSize=new Size(560,370),StartPosition=FormStartPosition.CenterScreen,
   BackColor=Color.FromArgb(27,29,34),ForeColor=Color.Gainsboro,FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false}){
   var title=new Label{Text="KINGKSTUDIO  /  Expand Your Studio",Font=new Font("Segoe UI",14,FontStyle.Bold),ForeColor=Color.Wheat,AutoSize=true,Location=new Point(18,14)};
   var list=new CheckedListBox{Bounds=new Rectangle(18,53,524,200),CheckOnClick=true};
   list.Items.Add("CrocellKit 1.1  •  5.65 GB");
   foreach(var p in Read())list.Items.Add(p.name+"  •  "+(p.size/1000000.0).ToString("F2")+" MB");
   var initialIds=new HashSet<string>((initial??"").Split(new[]{','},StringSplitOptions.RemoveEmptyEntries));
   if(initialIds.Contains("crocell"))list.SetItemChecked(0,true);
   var entries=Read();for(int i=0;i<entries.Length;i++)if(initialIds.Contains(entries[i].id))list.SetItemChecked(i+1,true);
   var status=new Label{Text="Select free libraries to install.",Bounds=new Rectangle(18,264,524,25)};
   var bar=new ProgressBar{Bounds=new Rectangle(18,291,524,13)};
   var install=new Button{Text="Install selected",Bounds=new Rectangle(18,320,160,34)};
   var cancel=new Button{Text="Close",Bounds=new Rectangle(420,320,122,34)};
   f.Controls.AddRange(new Control[]{title,list,status,bar,install,cancel});
   CancellationTokenSource job=null;bool closing=false;
   cancel.Click+=delegate{if(job==null)f.Close();else job.Cancel();};
   f.FormClosing+=delegate(object s,FormClosingEventArgs e){if(job!=null){e.Cancel=true;closing=true;job.Cancel();}};
   install.Click+=async delegate{
    var packs=Read();var ids=list.CheckedIndices.Cast<int>().Select(i=>i==0?"crocell":packs[i-1].id).ToArray();
    if(ids.Length==0)return;
    job=new CancellationTokenSource();var token=job.Token;install.Enabled=list.Enabled=false;cancel.Text="Cancel";
    var sw=Stopwatch.StartNew();double last=0;long lastN=0;
    try{
     await Task.Run(()=>Install(String.Join(",",ids),token,(message,n,total)=>{
      double t=sw.Elapsed.TotalSeconds;if(t-last<.25&&n!=total)return;
      double rate=(n-lastN)/Math.Max(.001,t-last);last=t;lastN=n;
      int pc=total>0?(int)Math.Min(100,n*100.0/total):0;
      f.BeginInvoke(new Action(()=>{bar.Value=pc;status.Text=message+"  "+pc+"%"+(message.StartsWith("Downloading")?"  "+(rate/1048576).ToString("F1")+" MiB/s":"");}));
     }));
     status.Text="Installed. Reopen affected instruments to refresh libraries.";bar.Value=100;
    }catch(OperationCanceledException){status.Text="Cancelled. Partial downloads are retained for retry.";}
    catch(Exception e){status.Text="An expansion could not be installed.";MessageBox.Show(f,e.Message,"Expand Your Studio",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    finally{job.Dispose();job=null;install.Enabled=list.Enabled=true;cancel.Text="Close";if(closing)f.Close();}
   };
   if(auto)f.Shown+=delegate{install.PerformClick();};
   Application.Run(f);return 0;
  }
 }
}

