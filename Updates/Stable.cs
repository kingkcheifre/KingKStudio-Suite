using System;
using System.Net;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Web.Script.Serialization;
using System.Collections.Generic;

internal static class Stable {
 const string repo="kingkcheifre/KingKStudio-Suite";
 public static string Query(){
  ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
  using(var c=new Client()){
   c.Headers["User-Agent"]="KingKStudio/"+SuiteRelease.Version;
   return c.DownloadString("https://api.github.com/repos/"+repo+"/releases/latest");
  }
 }
 public static string Upgrade(string json,string installed){
  var d=new JavaScriptSerializer().Deserialize<Dictionary<string,object>>(json);
  if(!false.Equals(d["draft"])||!false.Equals(d["prerelease"]))return null;
  string tag=(string)d["tag_name"];
  Version v;
  if(!tag.StartsWith("v")||!Version.TryParse(tag.Substring(1),out v)||v.Build<0||v.Revision!=-1||"v"+v!=tag)throw new InvalidDataException();
  if(v<=Version.Parse(installed))return null;
  string file="KingKStudio-Suite-V"+v+".exe";
  string url="https://github.com/"+repo+"/releases/download/"+tag+"/"+file;
  foreach(Dictionary<string,object> a in (System.Collections.IEnumerable)d["assets"])
   if(file.Equals(a["name"])&&url.Equals(a["browser_download_url"])&&"uploaded".Equals(a["state"]))return url;
  throw new InvalidDataException("Stable installer not available yet.");
 }
 sealed class Client:WebClient {
  protected override WebRequest GetWebRequest(Uri uri){
   var req=base.GetWebRequest(uri);
   if(req is HttpWebRequest)req.Timeout=15000;
   return req;
  }
 }
 static string Digest(string json,string url,out long size){
  var d=new JavaScriptSerializer().Deserialize<Dictionary<string,object>>(json);
  foreach(Dictionary<string,object> a in (System.Collections.IEnumerable)d["assets"]){
   if(!url.Equals(a["browser_download_url"])||!"uploaded".Equals(a["state"])||!Path.GetFileName(url).Equals(a["name"]))continue;
   size=Convert.ToInt64(a["size"]);
   var digest=a["digest"] as string;
   if(size>0&&size<=2147483648L&&digest!=null&&System.Text.RegularExpressions.Regex.IsMatch(digest,@"\Asha256:[a-fA-F0-9]{64}\z"))
    return digest.Substring(7).ToLowerInvariant();
  }
  throw new InvalidDataException("Missing installer digest or size.");
 }
 static void Verify(FileStream file,long size,string digest,System.Threading.CancellationToken token){
  if(file.Length!=size)throw new InvalidDataException("Incomplete download.");
  file.Position=0;
  using(var sha=System.Security.Cryptography.SHA256.Create()){
   byte[] b=new byte[131072];int count;
   while((count=file.Read(b,0,b.Length))>0){
    token.ThrowIfCancellationRequested();
    sha.TransformBlock(b,0,count,b,0);
   }
   sha.TransformFinalBlock(b,0,0);
   if(BitConverter.ToString(sha.Hash).Replace("-","").ToLowerInvariant()!=digest)
    throw new InvalidDataException("SHA-256 mismatch.");
  }
 }
 static void Transfer(string url,string path,long size,string digest,System.Threading.CancellationToken token,IProgress<int> progress){
  var request=WebRequest.Create(url);
  if(request is HttpWebRequest){
   var http=(HttpWebRequest)request;
   http.UserAgent="KingKStudio/"+SuiteRelease.Version;
   http.Timeout=20000;http.ReadWriteTimeout=30000;
  }
  using(token.Register(request.Abort))
  using(var response=request.GetResponse())
  using(var stream=response.GetResponseStream())
  using(var file=new FileStream(path,FileMode.CreateNew,FileAccess.ReadWrite,FileShare.None)){
   var b=new byte[131072];int count,last=-1;
   while((count=stream.Read(b,0,b.Length))>0){
    token.ThrowIfCancellationRequested();
    if(file.Position+count>size)throw new InvalidDataException("Unexpected installer size.");
    file.Write(b,0,count);
    int pc=(int)(file.Position*100/size);
    if(pc!=last){progress.Report(pc);last=pc;}
   }
   Verify(file,size,digest,token);
  }
 }
 static bool DawOpen(){
  foreach(var process in System.Diagnostics.Process.GetProcessesByName("KingKStudio DAW"))
   using(process){if(!process.HasExited)return true;}
  return false;
 }
 public static void Bind(Form window,Label status,Button installer,Button offline,Func<string> installed,string startupJson){
  string url=null,json=null,path=null,digest=null,current=null;
  long size=0;
  System.Threading.CancellationTokenSource job=null;
  bool launched=false,closing=false;
  var bar=new ProgressBar{Bounds=new System.Drawing.Rectangle(20,142,460,8),Visible=false};
  var browser=new LinkLabel{Text="Open in browser",Left=20,Top=164,AutoSize=true,LinkColor=System.Drawing.Color.Wheat,Visible=false};
  var later=new Button{Text="Remind Me Later",FlatStyle=FlatStyle.Flat,Bounds=new System.Drawing.Rectangle(260,92,220,40),Visible=false};
  window.Controls.AddRange(new Control[]{bar,browser,later});
  later.Click+=delegate{window.Close();};
  browser.LinkClicked+=delegate{try{System.Diagnostics.Process.Start(url);}catch{status.Text="Browser unavailable. Retry later.";}};
  window.FormClosing+=delegate(object s,FormClosingEventArgs e){if(job!=null){closing=true;e.Cancel=true;job.Cancel();}};
  window.FormClosed+=delegate{if(!launched&&path!=null)try{File.Delete(path);}catch(IOException){}};
  installer.Click+=async delegate{
   if(job!=null){job.Cancel();return;}
   job=new System.Threading.CancellationTokenSource();
   var token=job.Token;
   later.Enabled=browser.Enabled=false;
   installer.Text="Cancel";
   try{
    if(path==null){
     digest=Digest(json,url,out size);
     path=Path.Combine(Path.GetTempPath(),"KingKStudio-"+Guid.NewGuid().ToString("N")+".exe");
     bar.Value=0;bar.Visible=true;
     status.Text="Downloading installer...";
     var progress=new Progress<int>(p=>{if(!window.IsDisposed&&job!=null&&!token.IsCancellationRequested){bar.Value=p;status.Text=p==100?"Verifying SHA-256...":"Downloading installer   "+p+"%";}});
     await System.Threading.Tasks.Task.Run(()=>Transfer(url,path,size,digest,token,progress));
    }
    token.ThrowIfCancellationRequested();
    if(DawOpen()){status.Text="Verified. Save your work, close the DAW, then click Install.";return;}
    if(installed()!=current)throw new InvalidDataException("Installed version changed.");
    if(MessageBox.Show(window,"Run the verified KingKStudio installer now?\nSave your work and close all audio hosts first.","KingKStudio",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes){
     status.Text="Verified. Ready when you are.";return;
    }
    using(var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read)){
     status.Text="Verifying before installation...";
     await System.Threading.Tasks.Task.Run(()=>Verify(file,size,digest,token));
     token.ThrowIfCancellationRequested();
     if(DawOpen()){status.Text="Please save and close the DAW before installing.";return;}
     if(installed()!=current)throw new InvalidDataException();
     using(var process=System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(path){UseShellExecute=false,WorkingDirectory=Path.GetDirectoryName(path)})){
      launched=true;
     }
    }
   }catch(Exception ex){
    status.Text=token.IsCancellationRequested?"Download cancelled.":ex is InvalidDataException?ex.Message:"Update failed. Retry or use the browser.";
    if(path!=null)try{File.Delete(path);}catch(IOException){}
    path=null;
   }finally{
    job.Dispose();job=null;
    bar.Visible=false;later.Enabled=browser.Enabled=true;
    installer.Text=path==null?"Update Now":"Install";
    if(launched||closing)window.Close();
   }
  };
  window.Shown+=async delegate{
   try{
    current=installed();
    json=startupJson??await System.Threading.Tasks.Task.Run(()=>Query());
    url=Upgrade(json,current);
    if(window.IsDisposed)return;
    status.Text=url==null?"Crown "+current+" is current.":"Available / "+Path.GetFileNameWithoutExtension(url).Replace("KingKStudio-Suite-V","");
    if(url!=null){offline.Visible=false;later.Visible=installer.Enabled=browser.Visible=true;}
   }catch{if(!window.IsDisposed)status.Text="Could not check GitHub. Retry later.";}
  };
 }

 public static int Discover(string[] args){
  try{
   using(var guard=new System.Threading.Mutex(false,@"Local\KingKStudioContent201")){
    if(!guard.WaitOne(0))return 0;
    string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"KingKStudio");
    string docs=Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
    string downloads=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),"Downloads");
    using(var key=Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders"))
     if(key!=null)downloads=Convert.ToString(key.GetValue("{374DE290-123F-4565-9164-39C4925E467B}",downloads));
    var roots=new List<string>{downloads,Path.Combine(docs,"KingKStudio","Downloads"),Path.Combine(dir,"KingKGuitar","personal")};
    foreach(string name in new[]{"NeuralAmpModeler","Neural Amp Modeler","SoundFonts","Impulse Responses","Drum Kits","IRs"})
     foreach(string parent in new[]{docs,Environment.GetFolderPath(Environment.SpecialFolder.CommonDocuments),Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData)}){
      string path=Path.Combine(parent,name);if(Path.IsPathRooted(parent))roots.Add(path);
     }
#if TEST
    if(args.Length==3){dir=args[1];roots=new List<string>{args[2]};}
#endif
    System.Diagnostics.Process.GetCurrentProcess().PriorityClass=System.Diagnostics.ProcessPriorityClass.BelowNormal;
    new Discovery(dir).Scan(roots.Where(p=>Path.IsPathRooted(p)&&!p.StartsWith(@"\\")).ToArray());
    return 0;
   }
  }catch(Exception e){Console.Error.WriteLine(e.Message);return 1;}
 }
}

