using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

internal static class OnlineUpdate {
 const string Repo="kingkcheifre/KingKStudio-Suite";
 static string Hash(Stream stream) {
  using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").ToLowerInvariant();
 }
 static void Plain(string path) {
  for(string p=Path.GetFullPath(path);p!=null;p=Path.GetDirectoryName(p))
   if(File.Exists(p)||Directory.Exists(p))if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked update paths are not supported.");
 }
 static Dictionary<string,object> Query() {
  ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
  using(var c=new WebClient()) {
   c.Headers[HttpRequestHeader.UserAgent]="KingKStudio-Online-Updater";
   c.Headers[HttpRequestHeader.Accept]="application/vnd.github+json";
   return new JavaScriptSerializer{MaxJsonLength=4000000}.Deserialize<Dictionary<string,object>>(c.DownloadString("https://api.github.com/repos/"+Repo+"/releases/latest"));
  }
 }
 static string[] Find(Dictionary<string,object> d,Version current) {
  if(!false.Equals(d["draft"])||!false.Equals(d["prerelease"]))throw new InvalidDataException("Stable release required.");
  string tag=Convert.ToString(d["tag_name"]);Version v;
  if(!tag.StartsWith("v")||!Version.TryParse(tag.Substring(1),out v)||v.Build<0||v.Revision!=-1||"v"+v!=tag)throw new InvalidDataException("Invalid release version.");
  if(v<=current)return null;
  string name="KingKStudio-v"+v+"-Online-Setup.exe";
  string url="https://github.com/"+Repo+"/releases/download/"+tag+"/"+name;
  foreach(Dictionary<string,object> a in (IEnumerable)d["assets"]) {
   if(!name.Equals(a["name"])||!url.Equals(a["browser_download_url"])||!"uploaded".Equals(a["state"]))continue;
   string digest=Convert.ToString(a["digest"]);long size=Convert.ToInt64(a["size"]);
   if(size>0&&size<=33554432&&Regex.IsMatch(digest,@"\Asha256:[0-9a-fA-F]{64}\z"))return new[]{v.ToString(),name,url,digest.Substring(7).ToLowerInvariant(),size.ToString()};
  }
  throw new InvalidDataException("The online installer or its SHA-256 digest is unavailable.");
 }
 static string Download(string[] item) {
  string dir=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"KingKStudio\InstallerCache\OnlineUpdater");
  Plain(dir);Directory.CreateDirectory(dir);Plain(dir);
  string path=Path.Combine(dir,item[1]);Plain(path);
  long size=Int64.Parse(item[4]);
  if(File.Exists(path))using(var f=File.OpenRead(path)){if(f.Length==size&&Hash(f)==item[3])return path;}
  string tmp=path+"."+Guid.NewGuid().ToString("N")+".part";
  try {
   var req=(HttpWebRequest)WebRequest.Create(item[2]);req.UserAgent="KingKStudio-Online-Updater";req.Timeout=30000;req.ReadWriteTimeout=30000;
   using(var response=req.GetResponse())using(var input=response.GetResponseStream())using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
    byte[] b=new byte[65536];int n;long total=0;
    while((n=input.Read(b,0,b.Length))>0){total+=n;if(total>size)throw new InvalidDataException("Installer exceeds declared size.");output.Write(b,0,n);}
   }
   using(var f=File.OpenRead(tmp))if(f.Length!=size||Hash(f)!=item[3])throw new InvalidDataException("Online installer SHA-256 mismatch.");
   if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);
   return path;
  }finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 internal static async void Check(Form owner,Label status,Button button) {
  button.Enabled=false;owner.Enabled=false;
  try {
   status.Text="Checking GitHub for a stable release…";
   var assembly=System.Reflection.Assembly.GetExecutingAssembly().GetName().Version;
   var current=new Version(assembly.Major,assembly.Minor,assembly.Build);
   var release=await Task.Run(()=>Find(Query(),current));
   if(release==null){status.Text="KingKStudio is current.";return;}
   if(MessageBox.Show(owner,"KingKStudio "+release[0]+" is available. Download the online setup?","KingKStudio",MessageBoxButtons.YesNo,MessageBoxIcon.Question)!=DialogResult.Yes){status.Text="Update postponed.";return;}
   status.Text="Downloading and verifying online setup…";
   string path=await Task.Run(()=>Download(release));
   using(var f=File.OpenRead(path)) {
    if(Hash(f)!=release[3])throw new InvalidDataException("Online installer SHA-256 mismatch.");
    Process.Start(new ProcessStartInfo(path){UseShellExecute=false,WorkingDirectory=Path.GetDirectoryName(path)});
   }
   owner.Close();
  }catch(Exception e){status.Text="Online update stopped.";MessageBox.Show(owner,e.Message,"KingKStudio Update",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
  finally{if(!owner.IsDisposed)owner.Enabled=true;if(!button.IsDisposed)button.Enabled=true;}
 }
}
