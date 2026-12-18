using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Security.Cryptography;
using System.Collections.Generic;

[assembly: System.Reflection.AssemblyFileVersion(SuiteRelease.Version + ".0")]
[assembly: System.Reflection.AssemblyInformationalVersion(SuiteRelease.Version)]
class Patcher {
 const string Version=SuiteRelease.Version;
 // Only public RSA material may be provisioned here. An empty pin intentionally fails closed.
 static string Publisher="";
 static System.Version Parse(string value){
   System.Version v;
   Require(System.Version.TryParse(value,out v)&&v.Build>=0&&v.Revision==-1&&v.ToString()==value,"Stable numeric version required.");
   return v;
 }
 static string Current(){
   var records=Directory.GetDirectories(vault).Where(x=>File.Exists(Path.Combine(x,"active"))).Select(x=>Parse(File.ReadAllText(Path.Combine(x,"active"))));
   return records.Concat(new[]{Parse(Version)}).Max().ToString();
 }
 static void Verify(string text,byte[] sig){
   Require(!String.IsNullOrWhiteSpace(Publisher),"No trusted Crown signing key provisioned. Installation blocked.");
   using(var rsa=new RSACryptoServiceProvider(new CspParameters(24))){
     rsa.PersistKeyInCsp=false;rsa.FromXmlString(Publisher);
     Require(rsa.KeySize>=2048&&rsa.VerifyData(System.Text.Encoding.UTF8.GetBytes(text),"SHA256",sig),"Publisher verification failed.");
   }
 }
 static string root=AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\');
 static string vault=Path.Combine(root,"Patch history");
 static string journal=Path.Combine(vault,"pending");
 static string[] targets={@"VST3\CrownGuitar.vst3\Contents\x86_64-win\CrownGuitar.vst3",@"VST3\CrownBass.vst3\Contents\x86_64-win\CrownBass.vst3","KingKStudio DAW\\KingKStudio DAW.exe","KingKDrums\\KingKDrums.exe","KingKGuitar\\KingKGuitar.exe","KingKVox\\KingKVox.exe",
  "VST3\\KingKDrums.vst3\\Contents\\x86_64-win\\KingKDrums.vst3","VST3\\KingKGuitar.vst3\\Contents\\x86_64-win\\KingKGuitar.vst3","VST3\\KingKVox.vst3\\Contents\\x86_64-win\\KingKVox.vst3"};
 static string Hash(string path){using(var sha=SHA256.Create())using(var f=File.OpenRead(path))return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","").ToLowerInvariant();}
 static void Require(bool ok,string why){if(!ok)throw new InvalidDataException(why);}
 static void Safe(string path){
  for(string p=path;p!=null;p=Path.GetDirectoryName(p)){
    if(Directory.Exists(p)||File.Exists(p))Require((File.GetAttributes(p)&FileAttributes.ReparsePoint)==0,"Linked path refused: "+p);
    if(p==root)return;
  }
  throw new IOException("Outside installation");
 }
 static void Validate(){
  string marker=Path.Combine(root,"Crown.channel");
  Safe(marker);Safe(vault);Safe(journal);
  Directory.CreateDirectory(vault);
  if(!File.Exists(journal))Require(File.ReadAllText(marker).Trim()=="KingKStudio.Crown|"+Current(),"Not a compatible isolated Crown installation.");
  foreach(var s in targets){
   string p=Path.Combine(root,s);Safe(p);
   if(File.Exists(p))using(var f=File.Open(p,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){}
  }
 }
 static void SetInstalled(string version){
  Parse(version);
#if !TEST
  var info=System.Diagnostics.FileVersionInfo.GetVersionInfo(Path.Combine(root,targets[2]));
  Require(info.FileVersion==version&&info.ProductVersion==version,"DAW version mismatch.");
  string installed=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"KingKStudio\Suite2");
  if(String.Equals(installed,root,StringComparison.OrdinalIgnoreCase)){
   using(var hive=Microsoft.Win32.RegistryKey.OpenBaseKey(Microsoft.Win32.RegistryHive.CurrentUser,Microsoft.Win32.RegistryView.Registry64))
   using(var key=hive.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\KingKStudio.Suite.Crown.2_is1",true)){
    Require(key!=null&&String.Equals(Convert.ToString(key.GetValue("InstallLocation")).TrimEnd('\\'),root,StringComparison.OrdinalIgnoreCase),"Incorrect installation.");
    key.SetValue("DisplayName","KingKStudio Suite v"+version+" \u2014 The Crown Update");
    key.SetValue("DisplayVersion",version);
   }
  }
#endif
  string marker=Path.Combine(root,"Crown.channel"),tmp=marker+"."+Guid.NewGuid().ToString("N");
  try{File.WriteAllText(tmp,"KingKStudio.Crown|"+version+"\n");File.Replace(tmp,marker,null);}
  finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 static string Local(string id){Guid g;Require(Guid.TryParseExact(id,"N",out g),"Invalid backup reference");string p=Path.Combine(vault,id);Safe(p);return p;}
 static string[][] Read(string text){
  string[] lines=text.Replace("\r","").TrimEnd().Split('\n');
  Require(lines.Length>1&&lines.Length<=targets.Length+1,"Wrong patch version");
  var header=lines[0].Split('|');
  Require(header.Length==4&&header[0]=="KingKStudio.Crown"&&Parse(header[2])>Parse(header[1])&&Parse(header[1])>=Parse(Version),"Invalid channel or downgrade.");
  var rows=lines.Skip(1).Select(x=>x.Split('|')).ToArray();
  foreach(var r in rows)Require(r.Length==3&&targets.Contains(r[0])&&r[1].Length==64&&r[2].Length==64&&r[1]!=r[2],"Unsupported component or invalid digest");
  Require(rows.Any(x=>x[0]==targets[2]),"A release must include its versioned DAW.");
  Require(rows.Select(x=>x[0]).Distinct().Count()==rows.Length,"Duplicate component");return rows;
 }
 static void Replace(string src,string dest,string hash){
   string tmp=dest+"."+Guid.NewGuid().ToString("N");
   try{File.Copy(src,tmp);Require(Hash(tmp)==hash,"Copy verification failed");File.Replace(tmp,dest,null);Require(Hash(dest)==hash,"Replacement failed");}
   finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 static void Restore(string id,bool recovery){
  string dir=Local(id);var text=File.ReadAllText(Path.Combine(dir,"manifest.txt"));
  Verify(text,File.ReadAllBytes(Path.Combine(dir,"manifest.sig")));
  string[][] rows=Read(text);
  foreach(var r in rows){
   string p=Path.Combine(root,r[0]),src=Path.Combine(dir,Path.GetFileName(p));Safe(src);
   string h=Hash(p);Require((h==r[2]||(recovery&&h==r[1]))&&Hash(src)==r[1],"Changed component or invalid backup: "+r[0]);
  }
  if(!recovery)File.WriteAllText(journal,id);
  foreach(var r in rows){string p=Path.Combine(root,r[0]);if(Hash(p)!=r[1])Replace(Path.Combine(dir,Path.GetFileName(p)),p,r[1]);}
  SetInstalled(text.Split('|')[1]);
  File.Delete(Path.Combine(dir,"active"));File.Delete(journal);
 }
 static volatile bool cancel;
 static Action<int,string> report=delegate{};
 static Form owner;
 static void Stage(int percent,string text){
   report(percent,text);
   if(cancel)throw new OperationCanceledException("Cancelled before installation.");
 }
 static bool Apply(string path){
  string id=Guid.NewGuid().ToString("N"),dir=Local(id);
  using(var z=ZipFile.OpenRead(path)){
    var manifest=z.GetEntry("manifest.txt");Require(manifest!=null&&manifest.Length<4096,"Invalid manifest");
    string text;using(var rd=new StreamReader(manifest.Open()))text=rd.ReadToEnd();
    var signature=z.GetEntry("manifest.sig");Require(signature!=null&&signature.Length<=1024,"Missing signed manifest");
    byte[] sig;using(var s=signature.Open())using(var br=new BinaryReader(s))sig=br.ReadBytes(1025);
    Verify(text,sig);
    var rows=Read(text);Require(z.Entries.Count==rows.Length+2,"Unexpected package contents");
    var header=text.Split('\n')[0].TrimEnd().Split('|');
    Require(Current()==header[1],"Incompatible base version or downgrade.");
#if !TEST
    if(!(bool)owner.Invoke(new Func<bool>(delegate{return MessageBox.Show(owner,"Crown "+header[1]+" → "+header[2]+"\n\n"+header[3]+"\n\nApply verified local update?","KingKStudio",MessageBoxButtons.YesNo)==DialogResult.Yes;})))return false;
#endif
    Stage(0,"Checking installed components");
    Directory.CreateDirectory(dir);
    int index=0;
    try{
    foreach(var r in rows){
      Stage(index*90/rows.Length,"Verifying "+Path.GetFileName(r[0]));
      string dest=Path.Combine(root,r[0]),leaf=Path.GetFileName(dest);
      Require(Hash(dest)==r[1],"Wrong baseline for "+leaf);
      var e=z.GetEntry("payload/"+leaf);Require(e!=null&&e.Length>512&&e.Length<268435456,"Missing or oversized file");
      string staged=Path.Combine(dir,leaf+".new");using(var input=e.Open())using(var output=File.Open(staged,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
        byte[] buf=new byte[65536];long total=0;int n,last=-1;
        while((n=input.Read(buf,0,buf.Length))>0){
          total+=n;Require(total<=e.Length,"Payload exceeds declared length.");
          int progress=(int)((index+total/(double)e.Length)*90/rows.Length);
          if(progress!=last||cancel){Stage(progress,"Staging "+leaf);last=progress;}
          output.Write(buf,0,n);
        }
        Require(total==e.Length,"Truncated payload.");
      }
      ++index;
      Require(Hash(staged)==r[2],"Payload digest mismatch");
      File.Copy(dest,Path.Combine(dir,leaf));Require(Hash(Path.Combine(dir,leaf))==r[1],"Backup failed");
    }
    report(91,"Installing verified components");
    if(cancel)throw new OperationCanceledException("Cancelled before installation.");
    }catch{
      // Only our freshly-created, allowlisted staging files. Never remove rollback history.
      foreach(var r in rows){
        string staged=Path.Combine(dir,Path.GetFileName(r[0]));
        Safe(staged);File.Delete(staged+".new");File.Delete(staged);
      }
      Directory.Delete(dir,false);throw;
    }
    File.WriteAllBytes(Path.Combine(dir,"manifest.sig"),sig);
    File.WriteAllText(Path.Combine(dir,"manifest.txt"),text);File.WriteAllText(journal,id);
    try{
      foreach(var r in rows){
       string dst=Path.Combine(root,r[0]);Require(Hash(dst)==r[1],"Component changed during patch");
       Replace(Path.Combine(dir,Path.GetFileName(dst)+".new"),dst,r[2]);
      }
      SetInstalled(header[2]);
      File.WriteAllText(Path.Combine(dir,"active"),header[2]);File.Delete(journal);
    }catch{Restore(id,true);throw;}
    foreach(var r in rows)File.Delete(Path.Combine(dir,Path.GetFileName(r[0])+".new"));
  }
  return true;
 }
 static string Run(string file){
  Validate();
  if(File.Exists(journal)){Restore(File.ReadAllText(journal),true);return "Interrupted operation recovered. Review before retrying.";}
  if(file=="rollback"){
    var last=Directory.GetDirectories(vault).Where(x=>File.Exists(Path.Combine(x,"active"))).OrderByDescending(x=>Parse(File.ReadAllText(Path.Combine(x,"active")))).FirstOrDefault();
    Require(last!=null,"No active patch to restore.");Restore(Path.GetFileName(last),false);return "Previous binaries restored.";
  }
  return Apply(file)?"Patch installed and verified.":"Cancelled.";
 }
 [STAThread] static int Main(string[] args){
  if(args.Length>0&&args[0]=="--discover")return Stable.Discover(args);
#if TEST
  if(args.Length==2&&args[0]=="--fixture"){Console.WriteLine(Stable.Upgrade(File.ReadAllText(args[1]),Version)??"Current "+Version);return 0;}
  if(args.Length==1&&args[0]=="--online"){Console.WriteLine(Stable.Upgrade(Stable.Query(),Version)??"Current "+Version);return 0;}
#endif
  string startupJson=null;
  if(args.Length==1 && args[0]=="--startup"){
   try{
    startupJson=Stable.Query();
    if(Stable.Upgrade(startupJson,Version)==null)return 0;
   }catch{return 0;}
   args=new string[0];
  }
  using(var m=new System.Threading.Mutex(false,"Local\\KingKStudioCrownUpdate")){
   if(!m.WaitOne(0))return 2;
   Application.EnableVisualStyles();
   try{
#if TEST
    if(args.Length==2&&Path.GetFileName(args[0])=="cancel.kkpatch")report=delegate(int pc,string message){if(pc>0&&pc<=90)cancel=true;};
    if(args.Length==2){Publisher=File.ReadAllText(args[1]);Console.WriteLine(Run(args[0]));return 0;}
#endif
    if(args.Length==0){
      var check=new Form{Text="KingKStudio / Updates",ClientSize=new Size(510,204),FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,StartPosition=FormStartPosition.CenterScreen,BackColor=Color.FromArgb(27,29,34),ForeColor=Color.Gainsboro,Font=new Font("Segoe UI",10)};
      var information=new Label{Text="Checking stable releases on GitHub...",Bounds=new Rectangle(20,52,475,30)};
      var install=new Button{Text="Update Now",Enabled=false,FlatStyle=FlatStyle.Flat,Bounds=new Rectangle(20,92,220,40)};
      var local=new Button{Text="Offline packages...",FlatStyle=FlatStyle.Flat,Bounds=new Rectangle(260,92,220,40)};
      bool offline=false;
      local.Click+=delegate{offline=true;check.Close();};
      check.Controls.AddRange(new Control[]{new Label{Text="KINGK STUDIO    /    CROWN v"+Version,ForeColor=Color.FromArgb(232,190,120),AutoSize=true,Location=new Point(20,15),Font=new Font("Segoe UI",13,FontStyle.Bold)},information,install,local});
      Stable.Bind(check,information,install,local,delegate{
        var installed=File.ReadAllText(Path.Combine(root,"Crown.channel")).Trim();
        Require(installed.StartsWith("KingKStudio.Crown|"),"Unknown channel");
        var v=Parse(installed.Split('|')[1]).ToString();
        Require(System.Diagnostics.FileVersionInfo.GetVersionInfo(Path.Combine(root,targets[2])).FileVersion==v,"Version mismatch");
        return v;
      },startupJson);
      Application.Run(check);
      if(!offline)return 0;
    }
    var window=new Form{Text="KingKStudio   /   Offline updates",ClientSize=new Size(510,231),FormBorderStyle=FormBorderStyle.FixedDialog,MaximizeBox=false,StartPosition=FormStartPosition.CenterScreen,Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath),BackColor=Color.FromArgb(27,29,34),ForeColor=Color.Gainsboro,Font=new Font("Segoe UI",10)};
    window.Controls.Add(new Label{Text="KINGKSTUDIO    /    CROWN   /   OFFLINE",ForeColor=Color.FromArgb(232,190,120),AutoSize=true,Location=new Point(22,16),Font=new Font("Segoe UI",13,FontStyle.Bold)});
    window.Controls.Add(new Label{Text="Close the DAW and hosts before applying changes.\\nSigned local packages only.".Replace("\\n","\n"),AutoSize=true,Location=new Point(22,54)});
    owner=window;
    bool running=false;
    var status=new Label{Text="Local packages only",Bounds=new Rectangle(22,161,345,24)};
    var bar=new ProgressBar{Bounds=new Rectangle(22,189,345,15)};
    var stop=new Button{Text="Cancel",Enabled=false,FlatStyle=FlatStyle.Flat,Bounds=new Rectangle(382,165,103,38)};
    stop.Click+=delegate{cancel=true;stop.Enabled=false;};
    window.Controls.AddRange(new Control[]{status,bar,stop});
    window.FormClosing+=delegate(object sender,FormClosingEventArgs evt){if(running)evt.Cancel=true;};
    report=delegate(int pc,string text){window.Invoke(new Action(delegate{bar.Value=pc;status.Text=text;stop.Enabled=pc<91&&!cancel;}));};
    foreach(bool rollback in new[]{false,true}){
     var b=new Button{Text=rollback?"Roll back latest":"Open local patch…",BackColor=Color.FromArgb(49,51,56),FlatStyle=FlatStyle.Flat,Bounds=new Rectangle(rollback?261:22,110,224,41)};
     b.Click+=delegate{
       try{string f="rollback";if(!rollback&&!File.Exists(journal)){using(var pick=new OpenFileDialog{Filter="KingKStudio local patch|*.kkpatch"}){if(pick.ShowDialog()!=DialogResult.OK)return;f=pick.FileName;}}
       if(rollback&&MessageBox.Show("Restore previous verified binaries?","KingKStudio",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
       if(running)return;
       var worker=new System.ComponentModel.BackgroundWorker();
       worker.DoWork+=delegate(object obj,System.ComponentModel.DoWorkEventArgs evt){
         try{evt.Result=Run(f);}catch(OperationCanceledException){evt.Cancel=true;}
       };
       worker.RunWorkerCompleted+=delegate(object obj,System.ComponentModel.RunWorkerCompletedEventArgs evt){
         running=false;
         foreach(var button in window.Controls.OfType<Button>())button.Enabled=button!=stop;
         string result=evt.Cancelled?"Cancelled before installation.":evt.Error!=null?evt.Error.Message:(string)evt.Result;
         bar.Value=result=="Patch installed and verified."?100:0;status.Text="Local packages only";
         MessageBox.Show(window,result,evt.Error==null?"KingKStudio":"Patch stopped");
       };
       running=true;cancel=false;bar.Value=0;status.Text="Validating installation";
       foreach(var button in window.Controls.OfType<Button>())button.Enabled=false;
       worker.RunWorkerAsync();}catch(Exception e){MessageBox.Show(e.Message,"Patch stopped");}
     };window.Controls.Add(b);
    }
    Application.Run(window);return 0;
   }catch(Exception e){Console.Error.WriteLine(e.Message);return 1;}
  }
 }
}

