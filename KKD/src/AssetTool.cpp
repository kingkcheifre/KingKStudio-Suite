#define JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED 1
#include <juce_audio_formats/juce_audio_formats.h>
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <cstdio>
#include <vector>
#pragma comment(lib,"bcrypt.lib")
using namespace juce;
static String sha256(const File& file) {
 BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
 DWORD size=0,ret=0;std::vector<unsigned char> obj;unsigned char digest[32];bool ok=false;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
    BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&size,sizeof(size),&ret,0)>=0) {
  obj.resize(size);
  if(BCryptCreateHash(alg,&hash,obj.data(),size,nullptr,0,0)>=0) {
   FileInputStream in(file);std::array<unsigned char,131072> b;int n;
   if(in.openedOk()){
    ok=true;
    while((n=in.read(b.data(),(int)b.size()))>0)
     if(BCryptHashData(hash,b.data(),n,0)<0){ok=false;break;}
    if(ok&&BCryptFinishHash(hash,digest,32,0)<0)ok=false;
   }
  }
 }
 if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);
 if(!ok)return {};
 return String::toHexString(digest,32,0).toLowerCase();
}
static bool restore(const File& source,const File& target,const String& expected) {
 if(target.existsAsFile())return sha256(target)==expected;
 FileInputStream input(source);int32_t header[8];
 if(!input.openedOk()||input.read(header,32)!=32||header[0]!=0x50444b4b||header[1]!=1||
    header[2]!=44100||header[3]<2||header[3]>44100*4||header[6]!=6)return false;
 auto* sub=new SubregionStream(source.createInputStream().release(),32,-1,true);
 FlacAudioFormat flac;
 std::unique_ptr<AudioFormatReader> reader(flac.createReaderFor(sub,true));
 if(!reader||reader->numChannels!=6||reader->bitsPerSample!=24||
    reader->sampleRate!=44100||reader->lengthInSamples!=header[3])return false;
 if(target.getParentDirectory().createDirectory().failed())return false;
 File tmp=target.getNonexistentSibling().withFileExtension(".restore-tmp");
 if(tmp.exists())return false;
 bool ok=true;
 {
  FileOutputStream out(tmp);if(!out.openedOk()||!out.write(header,32))return false;
  constexpr int block=8192;
  std::array<std::vector<int>,6> samples;
  std::array<int*,6> ptrs;
  for(int c=0;c<6;++c){samples[c].resize(block);ptrs[c]=samples[c].data();}
  std::vector<unsigned char> interleaved(block*18);
  for(int pos=0;pos<header[3]&&ok;pos+=block){
   int n=jmin(block,header[3]-pos);
   if(!reader->read(ptrs.data(),6,pos,n,false)){ok=false;break;}
   for(int i=0;i<n;++i)for(int c=0;c<6;++c){
    uint32_t v=uint32_t(samples[c][i])>>8;int at=(i*6+c)*3;
    interleaved[at]=(unsigned char)v;interleaved[at+1]=(unsigned char)(v>>8);interleaved[at+2]=(unsigned char)(v>>16);
   }
   ok=out.write(interleaved.data(),n*18);
  }
  out.flush();if(out.getStatus().failed())ok=false;
 }
 if(ok)ok=sha256(tmp)==expected;
 if(ok)ok=tmp.moveFileTo(target);
 if(!ok)tmp.deleteFile();
 return ok;
}
int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 2;
 File src=File::getCurrentWorkingDirectory().getChildFile(String(argv[1]));
 File dst=File::getCurrentWorkingDirectory().getChildFile(String(argv[2]));
 StringArray lines;lines.addLines(src.getChildFile("manifest.tsv").loadFileAsString());
 if(lines.isEmpty())return 3;
 int count=0;
 for(auto& line:lines){
  if(line.isEmpty())continue;
  int tab=line.indexOfChar('\t');if(tab<1)return 4;
  String rel=line.substring(0,tab),hash=line.substring(tab+1).trim();
  if(rel.contains("..")||rel.containsChar(':')||rel.containsChar('\\')||
     rel.startsWithChar('/')||!rel.endsWith(".kkdp")||hash.length()!=64)return 5;
  File from=src.getChildFile(rel).withFileExtension(".kkdf"),to=dst.getChildFile(rel);
  if(!from.isAChildOf(src)||!to.isAChildOf(dst)||!restore(from,to,hash)){
   std::fprintf(stderr,"Restore failed: %s\n",rel.toRawUTF8());return 6;
  }
  if(++count%100==0)std::printf("Verified %d / %d\n",count,lines.size());
 }
 return 0;
}
