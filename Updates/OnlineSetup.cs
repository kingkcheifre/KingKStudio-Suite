using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
#if LOCAL_TEST
using System.Net.Sockets;
using System.Text;
#endif
using System.Reflection;
using System.Security.Cryptography;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;
using Microsoft.Win32;

internal sealed class PackageFile {
 public string name {get;set;}
 public string sha256 {get;set;}
 public long size {get;set;}
}
internal sealed class PackageManifest {
 public string version {get;set;}
 public string baseUrl {get;set;}
 public long freshBytes {get;set;}
 public long upgradeBytes {get;set;}
 public PackageFile[] files {get;set;}
}

internal static class OnlineEngine {
 internal static PackageManifest Manifest() {
  using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("KingKStudio.Online.Manifest.json")) {
   if(s==null)throw new InvalidDataException("Missing package manifest.");
   using(var r=new StreamReader(s))return new JavaScriptSerializer().Deserialize<PackageManifest>(r.ReadToEnd());
  }
 }
 internal static string DefaultInstall() {
  using(var key=Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Uninstall\KingKStudio.Suite.Crown.2_is1")) {
   string p=key==null?null:Convert.ToString(key.GetValue("InstallLocation"));
   if(!String.IsNullOrWhiteSpace(p))return p.TrimEnd('\\','/');
  }
  return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"KingKStudio\Suite2");
 }
 internal static string DefaultCache() {
  return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"KingKStudio\InstallerCache");
 }
 static void Require(bool ok,string why){if(!ok)throw new InvalidDataException(why);}
 static void Plain(string path) {
  for(string p=Path.GetFullPath(path);p!=null;p=Path.GetDirectoryName(p))
   if(File.Exists(p)||Directory.Exists(p))Require((File.GetAttributes(p)&FileAttributes.ReparsePoint)==0,"Linked paths are not supported: "+p);
 }
 static long Free(string path) {return new DriveInfo(Path.GetPathRoot(Path.GetFullPath(path))).AvailableFreeSpace;}
 static string Hash(string path,CancellationToken token) {
  using(var f=File.OpenRead(path))using(var sha=SHA256.Create()) {
   byte[] b=new byte[131072];int n;
   while((n=f.Read(b,0,b.Length))>0){token.ThrowIfCancellationRequested();sha.TransformBlock(b,0,n,b,0);}
   sha.TransformFinalBlock(b,0,0);return BitConverter.ToString(sha.Hash).Replace("-","").ToLowerInvariant();
  }
 }
 static bool Valid(string path,PackageFile f,CancellationToken token) {
  Plain(path);return File.Exists(path)&&new FileInfo(path).Length==f.size&&Hash(path,token)==f.sha256;
 }
 static string CacheDir(string parent,string version) {
  Require(Path.IsPathRooted(parent)&&!parent.StartsWith(@"\\"),"Choose a local download drive.");
  string dir=Path.Combine(Path.GetFullPath(parent),"KingKStudio-Online-"+version);Plain(dir);
  string marker=Path.Combine(dir,"package.marker");
  if(Directory.Exists(dir))Require(File.Exists(marker)&&File.ReadAllText(marker)=="KingKStudio.Online|"+version,"The download folder belongs to another application.");
  else {Directory.CreateDirectory(dir);using(var f=new FileStream(marker,FileMode.CreateNew,FileAccess.Write,FileShare.None))using(var w=new StreamWriter(f))w.Write("KingKStudio.Online|"+version);}
  Plain(marker);return dir;
 }
 static bool ExistingInstall(string dest,string version) {
  Require(Path.IsPathRooted(dest)&&!dest.StartsWith(@"\\")&&String.Equals(Path.GetFileName(dest.TrimEnd('\\','/')),"Suite2",StringComparison.OrdinalIgnoreCase),"The installation folder must be a local Suite2 folder.");
  Plain(dest);string marker=Path.Combine(dest,"Crown.channel");
  if(File.Exists(marker)) {
   string[] row=File.ReadAllText(marker).Trim().Split('|');Version v;
   Require(row.Length==2&&row[0]=="KingKStudio.Crown"&&Version.TryParse(row[1],out v),"Unrecognized existing installation.");
   Require(Version.Parse(row[1])<=Version.Parse(version),"A newer KingKStudio is already installed.");return true;
  }
  Require(!Directory.Exists(dest)||!Directory.EnumerateFileSystemEntries(dest).Any(),"The destination is not an identified KingKStudio installation.");
  return false;
 }
 static void Download(string url,string part,PackageFile f,CancellationToken token,Action<long> progress) {
  Plain(part);long offset=File.Exists(part)?new FileInfo(part).Length:0;
  if(offset>f.size){File.Delete(part);offset=0;}
  if(offset==f.size){if(Valid(part,f,token))return;File.Delete(part);offset=0;}
  var req=(HttpWebRequest)WebRequest.Create(url);req.UserAgent="KingKStudio-Online-Setup/"+ManifestVersion;
  req.Timeout=30000;req.ReadWriteTimeout=45000;req.AllowAutoRedirect=true;req.AutomaticDecompression=DecompressionMethods.None;
  if(offset>0)req.AddRange(offset);
  using(token.Register(delegate{req.Abort();}))
  using(var response=(HttpWebResponse)req.GetResponse()) {
   bool resumed=offset>0&&response.StatusCode==HttpStatusCode.PartialContent;
   if(resumed) {
    string range=response.Headers["Content-Range"]??"";
    Require(range.StartsWith("bytes "+offset+"-")&&range.EndsWith("/"+f.size),"Invalid server range response.");
   } else {Require(response.StatusCode==HttpStatusCode.OK,"Unexpected download response.");offset=0;}
   using(var input=response.GetResponseStream())using(var output=new FileStream(part,resumed?FileMode.Append:FileMode.Create,FileAccess.Write,FileShare.None,131072)) {
    byte[] b=new byte[131072];int n;long total=offset;progress(total);
    while((n=input.Read(b,0,b.Length))>0) {token.ThrowIfCancellationRequested();total+=n;Require(total<=f.size,"Download exceeds expected size.");output.Write(b,0,n);progress(total);}
   }
  }
  if(new FileInfo(part).Length!=f.size)throw new IOException("Download ended early; the partial file was retained.");
  Require(Valid(part,f,token),"Downloaded file failed SHA-256 verification.");
 }
 static string ManifestVersion {get {return Assembly.GetExecutingAssembly().GetName().Version.ToString(3);}}
 internal static int Run(PackageManifest m,string parent,string dest,string baseUrl,CancellationToken token,Action<string,long,long> report,bool test,bool local=false) {
  ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
  Require(m!=null&&m.files!=null&&m.files.Length>=2&&m.files.Length<=100,"Invalid release manifest.");
  bool upgrade=ExistingInstall(dest,m.version);
  string dir=local?Path.GetFullPath(parent):CacheDir(parent,m.version);Plain(dir);long total=m.files.Sum(x=>x.size),remaining=0;
  foreach(var f in m.files) {
   Require(Path.GetFileName(f.name)==f.name&&f.size>0&&f.sha256.Length==64,"Invalid package entry.");
   string p=Path.Combine(dir,f.name),part=p+".part";Plain(p);Plain(part);
   if(File.Exists(p)&&new FileInfo(p).Length==f.size)continue;
   long have=File.Exists(part)?Math.Min(f.size,new FileInfo(part).Length):0;remaining+=f.size-have;
  }
  long install=upgrade&&m.upgradeBytes>0?m.upgradeBytes:m.freshBytes;
  string cacheDrive=Path.GetPathRoot(Path.GetFullPath(dir)),destDrive=Path.GetPathRoot(Path.GetFullPath(dest));
  if(local)Require(Free(dest)>=install,"Insufficient installation disk space.");
  else if(String.Equals(cacheDrive,destDrive,StringComparison.OrdinalIgnoreCase))Require(Free(dir)>=remaining+install+100000000L,"Insufficient disk space for downloads and installation.");
  else {Require(Free(dir)>=remaining+100000000L,"Insufficient download disk space.");Require(Free(dest)>=install,"Insufficient installation disk space.");}
  long done=0;
  foreach(var f in m.files) {
   token.ThrowIfCancellationRequested();string p=Path.Combine(dir,f.name),part=p+".part";
   report("Verifying "+f.name,done,total);
   if(Valid(p,f,token)){done+=f.size;continue;}
   if(local)throw new InvalidDataException("Local installer file is missing or failed verification: "+f.name);
   if(File.Exists(p))File.Delete(p);
   Exception last=null;
   for(int attempt=0;attempt<5;attempt++) {
    try {
     Download(baseUrl.TrimEnd('/')+"/"+Uri.EscapeDataString(f.name),part,f,token,delegate(long n){report((n==f.size?"Verifying SHA-256  ":"Downloading ")+f.name,done+n,total);});
     File.Move(part,p);last=null;break;
    } catch(Exception e) {
     token.ThrowIfCancellationRequested();last=e;
     if(e is InvalidDataException&&File.Exists(part))File.Delete(part);
     if(attempt<4){report("Retrying "+f.name+" ("+(attempt+1)+"/5)",done,total);if(token.WaitHandle.WaitOne(2000*(1<<attempt)))token.ThrowIfCancellationRequested();}
    }
   }
   if(last!=null)throw new IOException("Download failed for "+f.name+": "+last.Message,last);
   done+=f.size;
  }
  var locks=new List<FileStream>();
  try {
   report("Verifying installer files before launch",total,total);
   foreach(var f in m.files) {
    string p=Path.Combine(dir,f.name);Plain(p);var stream=new FileStream(p,FileMode.Open,FileAccess.Read,FileShare.Read);locks.Add(stream);
    Require(stream.Length==f.size,"Package size changed.");
    using(var sha=SHA256.Create()) {byte[] b=new byte[131072];int n;while((n=stream.Read(b,0,b.Length))>0){token.ThrowIfCancellationRequested();sha.TransformBlock(b,0,n,b,0);}sha.TransformFinalBlock(b,0,0);Require(BitConverter.ToString(sha.Hash).Replace("-","").ToLowerInvariant()==f.sha256,"Package checksum changed.");}
   }
   token.ThrowIfCancellationRequested();ExistingInstall(dest,m.version);
   report("Starting Windows installer",total,total);
   string args="/DIR=\""+dest+"\" /NORESTART";
#if LOCAL_TEST
   if(test)args+=" /VERYSILENT /SUPPRESSMSGBOXES /NOICONS";
#endif
   using(var process=Process.Start(new ProcessStartInfo(Path.Combine(dir,m.files[0].name),args){UseShellExecute=false,WorkingDirectory=dir})) {
    process.WaitForExit();if(process.ExitCode!=0)throw new IOException("Windows setup did not complete (exit "+process.ExitCode+"). Downloads were retained.");
   }
   string updater=Path.Combine(dest,"CrownUpdates.exe");Plain(updater);
   string tmp=Path.Combine(dest,"CrownUpdates."+Guid.NewGuid().ToString("N")+".tmp");
   string backup=tmp+".bak";
   try {
    using(var input=Assembly.GetExecutingAssembly().GetManifestResourceStream("KingKStudio.Online.Updater.exe")) {
     Require(input!=null,"Missing updated helper.");using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None))input.CopyTo(output);
    }
    if(File.Exists(updater)) {
     try {File.Replace(tmp,updater,backup);}
     catch(PlatformNotSupportedException){File.Move(updater,backup);try{File.Move(tmp,updater);}catch{File.Move(backup,updater);throw;}}
     catch(IOException){if(!File.Exists(tmp)||!File.Exists(updater)||File.Exists(backup))throw;File.Move(updater,backup);try{File.Move(tmp,updater);}catch{File.Move(backup,updater);throw;}}
     File.Delete(backup);
    } else File.Move(tmp,updater);
   } finally {if(File.Exists(tmp))File.Delete(tmp);}
  } finally {foreach(var f in locks)f.Dispose();}
  if(local){report("Installation complete",total,total);return 0;}
  foreach(var f in m.files){string p=Path.Combine(dir,f.name);Plain(p);if(File.Exists(p))File.Delete(p);if(File.Exists(p+".part"))File.Delete(p+".part");}
  string markerPath=Path.Combine(dir,"package.marker");File.Delete(markerPath);
  if(!Directory.EnumerateFileSystemEntries(dir).Any())Directory.Delete(dir);
  report("Installation complete",total,total);return 0;
 }
}

internal sealed class SetupWindow : Form {
 readonly PackageManifest manifest=OnlineEngine.Manifest();
 readonly TextBox cache=new TextBox(),dest=new TextBox();
 readonly Button browseCache=new Button(),browseDest=new Button(),start=new Button(),cancel=new Button();
 readonly Label status=new Label(),metrics=new Label();readonly ProgressBar bar=new ProgressBar();
 readonly bool local;
 long lastUi;
 CancellationTokenSource job;bool installing,closing;DateTime sampleTime;long sampleBytes;double speed;
 static readonly Color Gold=Color.FromArgb(233,186,109),Bg=Color.FromArgb(25,28,34),PanelBg=Color.FromArgb(39,43,51);
 void LabelAt(string text,int x,int y,int w,int h,Font font,Color color) {Controls.Add(new Label{Text=text,Bounds=new Rectangle(x,y,w,h),Font=font,ForeColor=color,BackColor=Color.Transparent});}
 void StyleButton(Button b,string text,int x,int y,int w) {b.Text=text;b.Bounds=new Rectangle(x,y,w,35);b.FlatStyle=FlatStyle.Flat;b.FlatAppearance.BorderColor=Color.FromArgb(80,84,92);b.BackColor=PanelBg;b.ForeColor=Color.White;Controls.Add(b);}
 void Field(TextBox b,string text,int y) {b.Text=text;b.ReadOnly=true;b.BackColor=PanelBg;b.ForeColor=Color.Gainsboro;b.BorderStyle=BorderStyle.FixedSingle;b.Bounds=new Rectangle(25,y,495,29);Controls.Add(b);}
 internal SetupWindow() {
  Text="KingKStudio  /  Online Setup";ClientSize=new Size(635,382);FormBorderStyle=FormBorderStyle.FixedDialog;MaximizeBox=false;StartPosition=FormStartPosition.CenterScreen;BackColor=Bg;ForeColor=Color.Gainsboro;Font=new Font("Segoe UI",10);Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
  LabelAt("KINGKSTUDIO",25,16,330,35,new Font("Segoe UI",19,FontStyle.Bold),Gold);
  LabelAt("Online Setup  /  "+manifest.version,26,54,540,25,new Font("Segoe UI",11),Color.Gainsboro);
  LabelAt("Installation folder",25,90,400,22,Font,Color.Gainsboro);Field(dest,OnlineEngine.DefaultInstall(),113);StyleButton(browseDest,"Browse",532,110,78);
  LabelAt("Download location",25,152,400,22,Font,Color.Gainsboro);Field(cache,OnlineEngine.DefaultCache(),175);StyleButton(browseCache,"Browse",532,172,78);
  status.Bounds=new Rectangle(25,216,590,25);status.Text="Ready to download verified installation files.";Controls.Add(status);
  bar.Bounds=new Rectangle(25,245,585,14);bar.Minimum=0;bar.Maximum=100;Controls.Add(bar);
  metrics.Bounds=new Rectangle(25,265,585,25);metrics.ForeColor=Gold;Controls.Add(metrics);
  StyleButton(start,"Download and install",322,326,180);StyleButton(cancel,"Cancel",513,326,97);
  string beside=Path.GetDirectoryName(Application.ExecutablePath);
  local=manifest.files.All(f=>File.Exists(Path.Combine(beside,f.name)));
  if(local){cache.Text=beside;browseCache.Enabled=false;start.Text="Install local files";status.Text="Local installer volumes detected and will be verified.";}
  browseCache.Click+=delegate{Choose(cache,false);};browseDest.Click+=delegate{Choose(dest,true);};
  cancel.Click+=delegate{if(job==null){Close();return;}if(!installing){job.Cancel();cancel.Enabled=false;status.Text="Cancelling download…";}};
  start.Click+=async delegate{await BeginInstall();};
  FormClosing+=delegate(object s,FormClosingEventArgs e){if(job!=null){e.Cancel=true;closing=true;if(!installing)job.Cancel();}};
 }
 void Choose(TextBox field,bool isDest) {
  using(var d=new FolderBrowserDialog{Description=isDest?"Choose a Suite2 installation folder":"Choose a local download folder",SelectedPath=field.Text,ShowNewFolderButton=true}) {
   if(d.ShowDialog(this)==DialogResult.OK)field.Text=d.SelectedPath;
  }
 }
 void Progress(string text,long n,long total) {
  if(IsDisposed)return;
  long nowTicks=DateTime.UtcNow.Ticks;
  if(text!="Starting Windows installer"&&text!="Installation complete"&&nowTicks-Interlocked.Read(ref lastUi)<TimeSpan.TicksPerMillisecond*200)return;
  Interlocked.Exchange(ref lastUi,nowTicks);
  BeginInvoke(new Action(delegate{
   if(IsDisposed)return;status.Text=text;bar.Value=(int)Math.Min(100,n*100.0/total);
   var now=DateTime.UtcNow;double elapsed=(now-sampleTime).TotalSeconds;
   if(elapsed>=0.5){long delta=n-sampleBytes;speed=delta>0?delta/elapsed:0;sampleBytes=n;sampleTime=now;}
   string eta=speed>0?TimeSpan.FromSeconds(Math.Min(359999,(total-n)/speed)).ToString(@"hh\:mm\:ss"):"--:--:--";
   metrics.Text=String.Format("{0}%    •    {1:F1} MB/s    •    Remaining {2}",bar.Value,speed/1000000,eta);
   if(text=="Starting Windows installer"){installing=true;cancel.Enabled=false;metrics.Text="Waiting for Windows Setup…";}
  }));
 }
 async Task BeginInstall() {
  if(job!=null)return;
  if(MessageBox.Show(this,"Save your work and close KingKStudio and audio hosts before installing.","KingKStudio",MessageBoxButtons.OKCancel,MessageBoxIcon.Information)!=DialogResult.OK)return;
  job=new CancellationTokenSource();var token=job.Token;string parent=cache.Text,install=dest.Text;
  start.Enabled=browseCache.Enabled=browseDest.Enabled=false;sampleTime=DateTime.UtcNow;sampleBytes=0;speed=0;
  try {
   await Task.Run(()=>OnlineEngine.Run(manifest,parent,install,manifest.baseUrl,token,Progress,false,local));
   bar.Value=100;status.Text="Installation complete. Temporary files removed.";metrics.Text="KingKStudio is ready.";cancel.Text="Close";
  }catch(Exception e){status.Text=token.IsCancellationRequested?"Cancelled. Partial downloads are saved for resumption.":"Setup stopped.";metrics.Text="";if(!token.IsCancellationRequested)MessageBox.Show(this,e.Message,"KingKStudio Setup",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
  finally{job.Dispose();job=null;installing=false;cancel.Enabled=true;start.Enabled=browseDest.Enabled=true;browseCache.Enabled=!local;if(closing)Close();}
 }
}

internal static class Program {
 [STAThread] static int Main(string[] args) {
#if LOCAL_TEST
  if(args.Length==3&&args[0]=="--public-test") {
   try {
    var manifest=OnlineEngine.Manifest();int last=-1;
    return OnlineEngine.Run(manifest,args[1],args[2],manifest.baseUrl,CancellationToken.None,delegate(string s,long n,long t){int pc=(int)(n*100.0/t);if(pc!=last){Console.WriteLine(s+" "+pc+"%");last=pc;}},true);
   }catch(Exception e){Console.Error.WriteLine(e);return 1;}
  }
  if(args.Length==4&&args[0]=="--local-test") {
   try {
    VerificationHost.Start(args[1]);
    int last=-1;
    return OnlineEngine.Run(OnlineEngine.Manifest(),args[2],args[3],"http://127.0.0.1:18765",CancellationToken.None,delegate(string s,long n,long t){int pc=(int)(n*100.0/t);if(pc!=last){Console.WriteLine(s+" "+pc+"%");last=pc;}},true);
   }catch(Exception e){Console.Error.WriteLine(e);return 1;}
  }
#endif
  using(var mutex=new Mutex(false,@"Local\KingKStudioOnlineSetup")) {
   if(!mutex.WaitOne(0)){MessageBox.Show("KingKStudio Setup is already running.");return 2;}
   Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);Application.Run(new SetupWindow());return 0;
  }
 }
}

#if LOCAL_TEST
internal static class VerificationHost {
 static bool interrupted;
 internal static void Start(string root) {
  var listener=new TcpListener(IPAddress.Loopback,18765);listener.Start();
  var thread=new Thread(delegate(){while(true){try{Serve(listener.AcceptTcpClient(),root);}catch(Exception e){Console.WriteLine("Host: "+e.GetType().Name);}}});
  thread.IsBackground=true;thread.Start();
 }
 static void Serve(TcpClient client,string root) {
  using(client)using(var net=client.GetStream())using(var reader=new StreamReader(net,Encoding.ASCII,false,4096,true)) {
   string request=reader.ReadLine();if(request==null)return;
   string[] tokens=request.Split(' ');if(tokens.Length<2||tokens[0]!="GET")return;
   string name=Uri.UnescapeDataString(tokens[1].TrimStart('/'));
   if(Path.GetFileName(name)!=name||!name.StartsWith("KingKStudio-3.0.5-Windows-Setup",StringComparison.Ordinal))return;
   string line;long offset=0;
   while(!String.IsNullOrEmpty(line=reader.ReadLine()))
    if(line.StartsWith("Range: bytes=",StringComparison.OrdinalIgnoreCase))Int64.TryParse(line.Substring(13).Trim().TrimEnd('-'),out offset);
   string path=Path.Combine(root,name);if(!File.Exists(path))return;
   using(var f=File.OpenRead(path)) {
    if(offset<0||offset>=f.Length)return;
    string headers="HTTP/1.1 "+(offset>0?"206 Partial Content":"200 OK")+"\r\nContent-Length: "+(f.Length-offset)+"\r\nConnection: close\r\nAccept-Ranges: bytes\r\n";
    if(offset>0)headers+="Content-Range: bytes "+offset+"-"+(f.Length-1)+"/"+f.Length+"\r\n";
    byte[] h=Encoding.ASCII.GetBytes(headers+"\r\n");net.Write(h,0,h.Length);f.Position=offset;
    Console.WriteLine("GET "+name+" offset="+offset);
    byte[] b=new byte[131072];int n;long sent=0;
    while((n=f.Read(b,0,b.Length))>0) {
     net.Write(b,0,n);sent+=n;
     if(!interrupted&&name.EndsWith("-1.bin")&&offset==0&&sent>=33554432){interrupted=true;Console.WriteLine("Simulated interruption");return;}
    }
   }
  }
 }
}
#endif
