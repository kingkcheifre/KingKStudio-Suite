using System;
using System.IO;
using System.Net;
using System.Security.Cryptography;
using System.Threading;

internal static class VerifiedTransfer {
 internal static void Plain(string path) {
  for(string p=Path.GetFullPath(path);p!=null;p=Path.GetDirectoryName(p))
   if(File.Exists(p)||Directory.Exists(p))
    if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)throw new IOException("Linked paths are not supported.");
 }
 internal static string Hash(string path,CancellationToken token) {
  using(var f=File.OpenRead(path))using(var sha=SHA256.Create()){
   byte[] b=new byte[131072];int n;
   while((n=f.Read(b,0,b.Length))>0){token.ThrowIfCancellationRequested();sha.TransformBlock(b,0,n,b,0);}
   sha.TransformFinalBlock(b,0,0);return BitConverter.ToString(sha.Hash).Replace("-","").ToLowerInvariant();
  }
 }
 internal static bool Valid(string p,long size,string hash,CancellationToken t) {
  Plain(p);return File.Exists(p)&&new FileInfo(p).Length==size&&Hash(p,t)==hash;
 }
 internal static void Get(string url,string part,long size,string hash,CancellationToken token,Action<long> progress) {
  Plain(part);ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
  if(Valid(part,size,hash,token)){progress(size);return;}
  for(int attempt=0;;attempt++){
   token.ThrowIfCancellationRequested();
   long offset=File.Exists(part)?new FileInfo(part).Length:0;
   if(offset>=size){File.Delete(part);offset=0;}
   try{
    var req=(HttpWebRequest)WebRequest.Create(url);
    req.UserAgent="KingKStudio-Verified-Download";req.Timeout=30000;req.ReadWriteTimeout=45000;
    req.AllowAutoRedirect=true;req.AutomaticDecompression=DecompressionMethods.None;
    if(offset>0)req.AddRange(offset);
    using(token.Register(delegate{req.Abort();}))
    using(var response=(HttpWebResponse)req.GetResponse()){
     bool resume=offset>0&&response.StatusCode==HttpStatusCode.PartialContent;
     if(resume){
      string range=response.Headers["Content-Range"]??"";
      if(!range.StartsWith("bytes "+offset+"-")||!range.EndsWith("/"+size))throw new InvalidDataException("Invalid range response.");
     }else{
      if(response.StatusCode!=HttpStatusCode.OK)throw new IOException("Unexpected download response.");
      offset=0;
     }
     using(var input=response.GetResponseStream())
     using(var output=new FileStream(part,resume?FileMode.Append:FileMode.Create,FileAccess.Write,FileShare.None,131072)){
      byte[] b=new byte[131072];int n;long total=offset;progress(total);
      while((n=input.Read(b,0,b.Length))>0){
       token.ThrowIfCancellationRequested();total+=n;
       if(total>size)throw new InvalidDataException("Download exceeds expected length.");
       output.Write(b,0,n);progress(total);
      }
     }
    }
    if(!Valid(part,size,hash,token))throw new InvalidDataException("Download SHA-256 or length mismatch.");
    return;
   }catch(Exception e){
    token.ThrowIfCancellationRequested();
    if(e is InvalidDataException||!(e is IOException||e is WebException)||attempt>=4)throw;
    if(token.WaitHandle.WaitOne(Math.Min(8000,1000<<attempt)))token.ThrowIfCancellationRequested();
   }
  }
 }
}

