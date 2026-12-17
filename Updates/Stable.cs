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
  using(var c=new WebClient()){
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
 public static void Bind(Form window,Label status,Button installer,Button offline,Func<string> installed){
  string url=null;
  installer.Click+=delegate{if(url!=null)System.Diagnostics.Process.Start(url);};
  window.Shown+=async delegate{
   try{
    string current=installed();
    url=await System.Threading.Tasks.Task.Run(()=>Upgrade(Query(),current));
    if(window.IsDisposed)return;
    status.Text=url==null?"Crown "+current+" is current.":"Available / "+Path.GetFileNameWithoutExtension(url).Replace("KingKStudio-Suite-V","");
    installer.Enabled=url!=null;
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
