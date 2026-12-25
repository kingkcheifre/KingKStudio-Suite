using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Linq;
using System.Drawing;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

internal static class CrocellExpansion {
 public sealed class Entry { public string path {get;set;} public long bytes {get;set;} public string sha256 {get;set;} }
 public sealed class Manifest { public string url {get;set;} public string archiveSha256 {get;set;} public Entry[] files {get;set;} }
 const long ArchiveBytes=5646502341L;
 const string Url="https://drumgizmo.org/kits/CrocellKit/CrocellKit1_1.zip";
 static readonly string Root=AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
 static readonly string Meta=Path.Combine(Root,@"KingKDrums\ExpansionMetadata");
 static readonly string Bank=Path.Combine(Root,@"PrivateRC1Bank\CrocellKit");
 static readonly string Cache=Path.Combine(Root,@"InstallerCache\CrocellKit");
 static string Child(string root,string relative) {
  if(String.IsNullOrEmpty(relative)||relative.Contains(":")||relative.Contains("\\")||relative.Split('/').Any(x=>x.Length==0||x=="."||x==".."))
   throw new InvalidDataException("Unsafe expansion path.");
  string p=Path.GetFullPath(Path.Combine(root,relative.Replace('/',Path.DirectorySeparatorChar)));
  if(!p.StartsWith(Path.GetFullPath(root).TrimEnd('\\')+@"\",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Outside expansion folder.");
  VerifiedTransfer.Plain(p);return p;
 }
 static Manifest Read(){
  var m=new JavaScriptSerializer{MaxJsonLength=16000000}.Deserialize<Manifest>(File.ReadAllText(Path.Combine(Meta,"integrity.json")));
  if(m==null||m.url!=Url||m.files==null||m.files.Length!=829||m.archiveSha256.Length!=64)
   throw new InvalidDataException("Invalid CrocellKit metadata.");
  return m;
 }
 static bool Existing(Manifest m,CancellationToken token,Action<string,long,long> report){
  if(!Directory.Exists(Bank))return false;
  VerifiedTransfer.Plain(Bank);
  long n=0,total=m.files.Sum(x=>x.bytes);bool complete=true;
  foreach(var e in m.files){
   token.ThrowIfCancellationRequested();
   if(!e.path.StartsWith("CrocellKit/",StringComparison.Ordinal))throw new InvalidDataException("Invalid manifest path.");
   string p=Child(Bank,e.path.Substring(11));
   if(File.Exists(p)){
    if(!VerifiedTransfer.Valid(p,e.bytes,e.sha256,token))throw new IOException("Existing CrocellKit file differs: "+e.path+". It was left untouched.");
   }else complete=false;
   n+=e.bytes;report("Checking existing recordings",n,total);
  }
  return complete;
 }
 static void Register(string bank){
  foreach(string name in new[]{"index.json","integrity.json"}){
   string src=Path.Combine(Meta,name),dst=Path.Combine(bank,name);VerifiedTransfer.Plain(dst);
   if(!File.Exists(dst))File.Copy(src,dst);
   else if(VerifiedTransfer.Hash(src,CancellationToken.None)!=VerifiedTransfer.Hash(dst,CancellationToken.None))
    throw new IOException("Existing CrocellKit metadata differs; it was left untouched.");
  }
 }
 internal static void Install(CancellationToken token,Action<string,long,long> report){
  Manifest m=Read();VerifiedTransfer.Plain(Bank);VerifiedTransfer.Plain(Cache);
  if(Existing(m,token,report)){Register(Bank);report("Existing CrocellKit registered",1,1);return;}
  Directory.CreateDirectory(Cache);
  string part=Path.Combine(Cache,"CrocellKit1_1.zip.part");
  long have=File.Exists(part)?Math.Min(ArchiveBytes,new FileInfo(part).Length):0;
  long required=ArchiveBytes-have+m.files.Sum(x=>x.bytes)+100000000;
  if(new DriveInfo(Path.GetPathRoot(Root)).AvailableFreeSpace<required)throw new IOException("Insufficient disk space for download and extraction.");
  VerifiedTransfer.Get(Url,part,ArchiveBytes,m.archiveSha256,token,(n)=>report("Downloading CrocellKit",n,ArchiveBytes));
  string parent=Path.GetDirectoryName(Bank);Directory.CreateDirectory(parent);
  string stage=Path.Combine(parent,"CrocellStage-"+Guid.NewGuid().ToString("N"));VerifiedTransfer.Plain(stage);Directory.CreateDirectory(stage);
  try{
   var expected=m.files.ToDictionary(x=>x.path,StringComparer.Ordinal);
   var seen=new HashSet<string>(StringComparer.Ordinal);long done=0,total=m.files.Sum(x=>x.bytes);
   using(var zip=ZipFile.OpenRead(part))foreach(var item in zip.Entries){
    token.ThrowIfCancellationRequested();if(item.FullName.EndsWith("/"))continue;
    Entry e;if(!expected.TryGetValue(item.FullName,out e)||!seen.Add(item.FullName)||item.Length!=e.bytes)
     throw new InvalidDataException("Unexpected archive entry.");
    string dest=Child(stage,item.FullName);Directory.CreateDirectory(Path.GetDirectoryName(dest));
    using(var input=item.Open())using(var output=new FileStream(dest,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
     byte[] b=new byte[131072];int n;while((n=input.Read(b,0,b.Length))>0){
      token.ThrowIfCancellationRequested();output.Write(b,0,n);done+=n;report("Extracting and verifying recordings",done,total);
     }
    }
    if(!VerifiedTransfer.Valid(dest,e.bytes,e.sha256,token))throw new InvalidDataException("Recording checksum failed: "+e.path);
   }
   if(seen.Count!=expected.Count)throw new InvalidDataException("Incomplete archive.");
   string stagedBank=Path.Combine(stage,"CrocellKit");Register(stagedBank);
   token.ThrowIfCancellationRequested();
   if(!Directory.Exists(Bank))Directory.Move(stagedBank,Bank);
   else {
    // Existing files were verified above. Never replace existing recordings.
    foreach(var e in m.files){
     string rel=e.path.Substring(11),dst=Child(Bank,rel),src=Child(stagedBank,rel);
     if(!File.Exists(dst)){Directory.CreateDirectory(Path.GetDirectoryName(dst));File.Move(src,dst);}
    }
    Register(Bank);
   }
   File.Delete(part);report("CrocellKit installed and registered",1,1);
  }finally{if(Directory.Exists(stage))Directory.Delete(stage,true);}
 }
 internal static int Show(bool auto=false){
  Application.EnableVisualStyles();
  using(var form=new Form{Text="KingKStudio / Expand Your Studio",ClientSize=new Size(510,220),StartPosition=FormStartPosition.CenterScreen,
   FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,BackColor=Color.FromArgb(27,29,34),ForeColor=Color.Gainsboro}){
   var title=new Label{Text="KINGKSTUDIO  /  CrocellKit",Font=new Font("Segoe UI",15,FontStyle.Bold),ForeColor=Color.Wheat,AutoSize=true,Location=new Point(20,17)};
   var status=new Label{Text="Free multichannel drum library • 5.65 GB download",Bounds=new Rectangle(20,58,470,26)};
   var bar=new ProgressBar{Bounds=new Rectangle(20,91,470,18)};
   var install=new Button{Text="Install free library",Bounds=new Rectangle(20,151,175,38)};
   var cancel=new Button{Text="Close",Bounds=new Rectangle(378,151,112,38)};
   form.Controls.AddRange(new Control[]{title,status,bar,install,cancel});
   CancellationTokenSource job=null;bool closing=false;
   cancel.Click+=delegate{if(job!=null)job.Cancel();else form.Close();};
   form.FormClosing+=delegate(object sender,FormClosingEventArgs e){if(job!=null){e.Cancel=true;closing=true;job.Cancel();}};
   install.Click+=async delegate{
    if(job!=null)return;
    job=new CancellationTokenSource();var token=job.Token;install.Enabled=false;cancel.Text="Cancel";
    var watch=System.Diagnostics.Stopwatch.StartNew();long last=0;double lastTime=0;
    try{
     await Task.Run(()=>Install(token,(message,n,total)=>{
      double time=watch.Elapsed.TotalSeconds;if(time-lastTime<.25&&n!=total)return;
      double speed=(n-last)/Math.Max(.001,time-lastTime);last=n;lastTime=time;
      int pc=total>0?(int)Math.Min(100,100.0*n/total):0;
      string text=message+"  "+pc+"%"+(message=="Downloading CrocellKit"?"  "+(speed/1048576).ToString("F1")+" MiB/s":"");
      form.BeginInvoke(new Action(()=>{bar.Value=pc;status.Text=text;}));
     }));
     status.Text="Installed. Reopen KingKDrums to load the library.";bar.Value=100;
    }catch(OperationCanceledException){status.Text="Cancelled. Download can be resumed.";}
     catch(Exception e){status.Text="Installation stopped.";MessageBox.Show(form,e.Message,"CrocellKit",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
    finally{job.Dispose();job=null;install.Enabled=true;cancel.Text="Close";if(closing)form.Close();}
   };
   if(auto)form.Shown+=delegate{install.PerformClick();};
   Application.Run(form);return 0;
  }
 }
}

