using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Collections.Generic;
using System.Text.RegularExpressions;
using System.Security.Cryptography;
using System.Web.Script.Serialization;

// Only data files are imported. Never install or launch downloaded programs.
internal sealed class Discovery {
 readonly string root, content;
 readonly Dictionary<string,string> seen=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
 readonly Dictionary<string,string> cache=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
 readonly List<string> report=new List<string>();
 static readonly Regex drum=new Regex(@"drum|kick|snare|cymbal|hi.?hat|tom[s0-9 _.-]|crash|ride[ _.-]|percussion|clap|groove",RegexOptions.IgnoreCase);
 static readonly Regex cab=new Regex(@"cabinet|impuls|(?:^|[\\ _.-])(?:ir[s]?|cab[s]?|[124]x12)(?:[\\ _.-]|$)",RegexOptions.IgnoreCase);
 static readonly string[] types={".nam",".sf2",".sfz",".wav",".mid",".midi"};
 public Discovery(string dir){root=dir;content=Path.Combine(root,"Content");}
 static string Hash(string p){using(var f=File.OpenRead(p))using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","");}
 static bool Plain(string p){return (File.GetAttributes(p)&FileAttributes.ReparsePoint)==0;}
 static void Check(bool ok){if(!ok)throw new InvalidDataException();}
 static string Name(string s){return Regex.Replace(s,@"[^\w .@()+-]","_").Trim(' ','.');}
 static void Save(string p,string[] lines){
  string tmp=p+"."+Guid.NewGuid().ToString("N");
  File.WriteAllLines(tmp,lines);
  if(File.Exists(p))File.Replace(tmp,p,null);else File.Move(tmp,p);
 }
 static string Four(BinaryReader b){return new string(b.ReadChars(4));}
 static int Wave(string p,bool impulse){
  using(var b=new BinaryReader(File.OpenRead(p),System.Text.Encoding.ASCII)){
   Check(Four(b)=="RIFF");b.ReadUInt32();Check(Four(b)=="WAVE");
   int rate=0,align=0;
   while(b.BaseStream.Position+8<=b.BaseStream.Length){
    string id=Four(b);long n=b.ReadUInt32(),pos=b.BaseStream.Position;
    Check(pos+n<=b.BaseStream.Length);
    if(id=="fmt "){
     Check(n>=16);int fmt=b.ReadUInt16(),ch=b.ReadUInt16();rate=b.ReadInt32();b.ReadInt32();align=b.ReadUInt16();int bits=b.ReadUInt16();
     Check((fmt==1||fmt==3||fmt==65534)&&ch>=1&&ch<=2&&rate>=8000&&rate<=384000&&align>0&&bits>=8&&bits<=32);
    }
    if(id=="data"){Check(rate>0&&n>=align*2&&(!impulse||n<=10L*align*rate));return rate;}
    b.BaseStream.Position=pos+n+(n%2);
   }
   throw new InvalidDataException();
  }
 }
 static void Validate(string p,string ext){
  if(ext==".nam"){
   Check(new FileInfo(p).Length<16000000);
   var d=new JavaScriptSerializer{MaxJsonLength=16000000,RecursionLimit=32}.Deserialize<Dictionary<string,object>>(File.ReadAllText(p));
   Check(d.ContainsKey("architecture")&&d.ContainsKey("config")&&d.ContainsKey("version")&&d.ContainsKey("weights")&&d["weights"] is System.Collections.IList&&((System.Collections.IList)d["weights"]).Count>0);
   Check(Regex.IsMatch(Convert.ToString(d["architecture"]),"^(WaveNet|LSTM|Linear|ConvNet)$"));
  }else if(ext==".sfz"){
   Check(new FileInfo(p).Length<2000000);
   string text=File.ReadAllText(p);
   Check(text.Contains("<region>")&&text.Contains("sample=")&&!Regex.IsMatch(text,@"(?i)#include|:|\.\.[/\\]"));
  }else using(var b=new BinaryReader(File.OpenRead(p),System.Text.Encoding.ASCII)){
   if(ext==".sf2"){Check(Four(b)=="RIFF"&&b.ReadUInt32()==b.BaseStream.Length-8&&Four(b)=="sfbk"&&Four(b)=="LIST"&&b.BaseStream.Length>1024);}
   else Check(Four(b)=="MThd"&&b.BaseStream.Length>20);
  }
 }
 void Import(string p,string relative,string kit,string key,bool shared){
  string ext=Path.GetExtension(p).ToLowerInvariant();
  if(!types.Contains(ext))return;
  bool ir=ext==".wav"&&cab.IsMatch(kit+"\\"+relative);
  if(!shared&&!ir&&ext==".wav"&&!drum.IsMatch(kit+"\\"+relative))return;
  var f=new FileInfo(p);
  if(!Plain(p))return;
  string stamp=f.Length+"|"+f.LastWriteTimeUtc.Ticks;
  string old;
  if(cache.TryGetValue(key,out old)&&old.StartsWith(stamp+"|")){
   var fields=old.Split('|');
   if(fields.Length==4&&File.Exists(fields[3])){seen[fields[2]]=fields[3];return;}
  }
  Check(f.Length>0&&f.Length<=200000000);
  string hash=Hash(p),dest,group;
  if(ext==".wav"){
   int rate=Wave(p,ir);
   if(ir){
    group=Path.Combine(root,"KingKGuitar","Cabinet Library");
    string label=Regex.Replace(Path.GetFileNameWithoutExtension(p),@"(?i)[ _-]+(44([. ]?1|100)?|48000|48|96|96000|192000)(k(hz)?|hz)?$","").Trim();
    dest=Path.Combine(group,Name(label)+" @"+rate+".wav");
   }else dest=Path.Combine(content,"Drums",kit,relative);
  }else{
   Validate(p,ext);
   dest=ext==".sf2"||ext==".nam"?Path.Combine(content,ext==".sf2"?"SoundFonts":"Captures",f.Name):Path.Combine(content,"Drums",kit,relative);
  }
  string existing;
  if(seen.TryGetValue(hash,out existing)&&File.Exists(existing)&&(ir||ext==".nam"||ext==".sf2"||ext==".mid"||ext==".midi"))dest=existing;
  if(File.Exists(dest)&&Hash(dest)!=hash)dest=Path.Combine(Path.GetDirectoryName(dest),hash.Substring(0,10)+"-"+f.Name);
  if(!File.Exists(dest)){
   Directory.CreateDirectory(Path.GetDirectoryName(dest));
   for(var d=new DirectoryInfo(Path.GetDirectoryName(dest));d!=null;d=d.Parent)Check(Plain(d.FullName));
   string tmp=dest+"."+Guid.NewGuid().ToString("N");
   try{File.Copy(p,tmp);Check(Hash(tmp)==hash);File.Move(tmp,dest);}finally{if(File.Exists(tmp))File.Delete(tmp);}
  }
  Check(Hash(dest)==hash);
  seen[hash]=dest;cache[key]=stamp+"|"+hash+"|"+dest;
 }
 void Archive(string path,bool shared){
  var file=new FileInfo(path);
  string stamp=file.Length+"|"+file.LastWriteTimeUtc.Ticks+"|ZIP|";
  string old;
  if(cache.TryGetValue(path,out old)&&old==stamp&&cache.Where(e=>e.Key.StartsWith(path+"|")).All(e=>File.Exists(e.Value.Split('|').Last())))return;
  string kit=Name(Path.GetFileNameWithoutExtension(path));
  Check(kit.Length>0);
  using(var zip=ZipFile.OpenRead(path)){
   Check(zip.Entries.Count<=4096);
   var items=zip.Entries.Where(e=>types.Contains(Path.GetExtension(e.Name).ToLowerInvariant())).ToArray();
   if(items.Length==0){cache[path]=stamp;return;}
   Check(items.Sum(e=>e.Length)<=536870912);
   bool good=true;
   foreach(var e in items){
    string rel=e.FullName.Replace('/','\\');
    Check(!Path.IsPathRooted(rel)&&!rel.Contains(":")&&rel.Split('\\').All(x=>x.Length>0&&x.TrimEnd(' ','.')==x&&!Regex.IsMatch(x,@"(?i)^(con|prn|aux|nul|com\d|lpt\d)(\.|$)")));
    Check(e.Length>0&&e.Length<=200000000&&e.Length<500*Math.Max(1,e.CompressedLength));
    string tmp=Path.Combine(Path.GetTempPath(),"KKS-"+Guid.NewGuid().ToString("N"));
    Directory.CreateDirectory(tmp);
    string p=Path.Combine(tmp,e.Name);
    try{
     using(var src=e.Open())using(var dst=new FileStream(p,FileMode.CreateNew)){
      byte[] buf=new byte[65536];int n;
      while((n=src.Read(buf,0,buf.Length))>0){Check(dst.Position+n<=e.Length);dst.Write(buf,0,n);}
      Check(dst.Length==e.Length);
     }
     Import(p,rel,kit,path+"|"+rel,shared||items.Any(x=>x.Name.EndsWith(".sfz",StringComparison.OrdinalIgnoreCase)));
    }catch{good=false;report.Add("Incompatible / "+rel);}
    finally{if(File.Exists(p))File.Delete(p);Directory.Delete(tmp);}
   }
   if(good)cache[path]=stamp;
  }
 }
 void Walk(string folder,string prefix,bool shared,int depth,bool force=false){
  if(depth>9||!Directory.Exists(folder))return;
  try{
   if(!Plain(folder))return;
   foreach(string p in Directory.EnumerateFileSystemEntries(folder)){
    try{
     if(!Plain(p))continue;
     string rel=Path.Combine(prefix,Path.GetFileName(p));
     if(Directory.Exists(p)){Walk(p,rel,shared,depth+1,force);continue;}
     if(!force&&DateTime.UtcNow-File.GetLastWriteTimeUtc(p)<TimeSpan.FromSeconds(3))continue;
     if(p.EndsWith(".zip",StringComparison.OrdinalIgnoreCase))Archive(p,shared);
     else{
      int i=rel.IndexOf('\\');
      Import(p,i<0?rel:rel.Substring(i+1),i<0?"Loose":rel.Substring(0,i),p,shared);
     }
    }catch{report.Add("Incompatible or unreadable / "+Path.GetFileName(p));}
   }
  }catch{report.Add("Missing or inaccessible / "+folder);}
 }
 public void Scan(string[] roots,bool expansionOnly=false){
  Directory.CreateDirectory(content);
  string db=Path.Combine(content,"Index.txt");
  if(File.Exists(db))foreach(var line in File.ReadAllLines(db)){
   int i=line.IndexOf('\t');if(i<1)continue;
   string entry=line.Substring(i+1);var a=entry.Split('|');
   if(a.Length==4&&a[2].Length==64&&File.Exists(a[3]))seen[a[2]]=a[3];
   cache[line.Substring(0,i)]=entry;
  }
  string inbox=Path.Combine(content,"Incoming");Directory.CreateDirectory(inbox);
  if(!expansionOnly)Walk(inbox,"",true,0);
  foreach(string dir in roots.Distinct(StringComparer.OrdinalIgnoreCase))Walk(dir,expansionOnly?Path.GetFileName(dir):"",expansionOnly,0,expansionOnly);
  foreach(var p in cache.Values.Select(v=>v.Split('|').Last()).Where(x=>x.Length>0).Distinct())
   report.Add((File.Exists(p)?"Installed / ":"Missing / ")+p);
  report.Insert(0,"Available / Expand Your Studio catalog in Plugin Manager\r\nLocal import folder / "+inbox+"\r\n");
  Save(db,cache.Select(e=>e.Key+"\t"+e.Value).ToArray());
  Save(Path.Combine(content,"Library.txt"),report.ToArray());
 }
}
