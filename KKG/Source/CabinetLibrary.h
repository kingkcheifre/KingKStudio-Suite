#pragma once
#include <map>
#include <regex>
namespace Cabinets {
using namespace juce;
inline File home(){
 auto test=SystemStats::getEnvironmentVariable("KKS_CAB_TEST","");
 return File::isAbsolutePath(test)?File(test):File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("KingKStudio/KingKGuitar/Cabinet Library");
}
inline String key(String s){
 auto name=s.replaceCharacters("_-","  ").trim();
 static const std::regex suffix(R"((?:^| +)(?:44(?:[. ]?1|100)?|48(?:000)?|88200|96000|96|192000)(?: *k(?:hz)?| *hz)?$)",std::regex::icase);
 return String(std::regex_replace(name.toStdString(),suffix,"")).trim().toLowerCase();
}
inline File hidden(File f){return f.getSiblingFile(f.getFileName()+".hidden");}
inline int rate(File f){
 WavAudioFormat wav;std::unique_ptr<AudioFormatReader> r(wav.createReaderFor(f.createInputStream().release(),true));
 if(!r||r->numChannels<1||r->numChannels>2||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<2||r->lengthInSamples>r->sampleRate*10)return 0;
 return roundToInt(r->sampleRate);
}
inline String label(File f){return f.getFileNameWithoutExtension().upToLastOccurrenceOf(" @",false,false);}
inline Array<File> list(double sr){
 std::map<String,File> best;
 for(auto f:home().findChildFiles(File::findFiles,false,"*.wav")){
  if(hidden(f).exists())continue;
  auto name=key(label(f));auto& old=best[name];
  auto gap=[&](File t){return std::abs(t.getFileNameWithoutExtension().fromLastOccurrenceOf(" @",false,false).getIntValue()-sr);};
  if(old==File()||gap(f)<gap(old))old=f;
 }
 Array<File> result;for(auto& kv:best)result.add(kv.second);return result;
}
inline File preferred(File f,double sr){
 if(f.getParentDirectory()==home())for(auto v:list(sr))if(key(label(f))==key(label(v)))return v;
 return f;
}
// The cabinet measurement sheet sits beside the original recordings.
// Each point is discrete. No synthetic angles, guessed locations or interpolation.
struct MicPoint {
 String cabinet,mic,position;
 double distance=0,angle=0;
 File wav;
 String title()const{
   return cabinet+" / "+mic+" / "+position+" / "+String(distance,1)+" cm / "+String(angle,1)+" deg";
 }
 static Array<MicPoint> read(File sheet,double sr){
   Array<MicPoint> result;
   if(!sheet.existsAsFile()||sheet.getSize()>256*1024)return result;
   auto dir=sheet.getParentDirectory();
   std::map<String,int> selected;
   std::map<String,double> gaps;
   for(auto line:StringArray::fromLines(sheet.loadFileAsString())){
     if(line.trim().isEmpty()||line.trimStart().startsWith("#"))continue;
     auto parts=StringArray::fromTokens(line,"|","");parts.trim();
     if(parts.size()!=6||parts.contains("")||File::isAbsolutePath(parts[5]))continue;
     static const std::regex cm("[0-9]+([.][0-9]+)?"),degrees("-?[0-9]+([.][0-9]+)?");
     if(!std::regex_match(parts[3].toStdString(),cm)||!std::regex_match(parts[4].toStdString(),degrees))continue;
     MicPoint p{parts[0],parts[1],parts[2],parts[3].getDoubleValue(),parts[4].getDoubleValue(),dir.getChildFile(parts[5])};
     if(!p.wav.isAChildOf(dir)||!p.wav.hasFileExtension("wav")||!p.wav.existsAsFile()||p.distance>1000||std::abs(p.angle)>180)continue;
     auto hz=rate(p.wav);if(!hz)continue;
     auto k=p.title();auto gap=std::abs(sr-hz);
     if(!selected.count(k)){selected[k]=result.size();result.add(p);gaps[k]=gap;}
     else if(gap<gaps[k]){result.set(selected[k],p);gaps[k]=gap;}
   }
   return result;
 }
};
struct Import {
 int count=0,skipped=0;int64 remaining=256*1024*1024;
 File first;
 void read(String name,std::unique_ptr<InputStream> in,int64 size){
  if(!in||size<=0||size>16000000||size>remaining||count>=1024){++skipped;return;}
  remaining-=size;
  MemoryBlock data;if(in->readIntoMemoryBlock(data,size)!=size){++skipped;return;}
  TemporaryFile tmp(".wav");if(!tmp.getFile().replaceWithData(data.getData(),data.getSize())){++skipped;return;}
  int hz=rate(tmp.getFile());if(!hz){++skipped;return;}
  auto base=key(File::createLegalFileName(name).substring(0,110));
  if(base.isEmpty())base="cabinet";
  auto dir=home();dir.createDirectory();
  auto f=dir.getChildFile(base+" @"+String(hz)+".wav");
  if(f.existsAsFile()&&!f.hasIdenticalContentTo(tmp.getFile())){
   auto bytes=static_cast<const uint8*>(data.getData());uint64 h=1469598103934665603ULL;
   for(size_t i=0;i<data.getSize();++i)h=(h^bytes[i])*1099511628211ULL;
   f=dir.getChildFile(base+" "+String::toHexString(int64(h))+" @"+String(hz)+".wav");
  }
  if(!f.existsAsFile()&&!tmp.getFile().copyFileTo(f)){++skipped;return;}
  if(!f.hasIdenticalContentTo(tmp.getFile())){++skipped;return;}
  hidden(f).deleteFile();if(first==File())first=f;++count;
 }
 void add(File f){
  if(f.isDirectory()){
   for(auto& it:RangedDirectoryIterator(f,true,"*.wav",File::findFiles,File::FollowSymlinks::no))add(it.getFile());
  }else if(f.hasFileExtension("zip")){
   ZipFile zip(f);
   for(int i=0;i<jmin(8192,zip.getNumEntries());++i){
    auto e=zip.getEntry(i);auto name=e->filename.replaceCharacter('\\','/').fromLastOccurrenceOf("/",false,false);
    if(name.endsWithIgnoreCase(".wav")&&!name.startsWith("._"))read(name.dropLastCharacters(4),std::unique_ptr<InputStream>(zip.createStreamForEntry(i)),e->uncompressedSize);
   }
  }else if(f.hasFileExtension("wav"))read(f.getFileNameWithoutExtension(),f.createInputStream(),f.getSize());
  else ++skipped;
 }
};
}
