#pragma once
#include "Engine.h"
namespace kks {
struct Export : Thread {
  Song song;
  File dir;
  int one=-1;bool cache=false;File printFile;
  int sr, bits;
  bool stems;
  double tail;
  std::atomic<float> progress{0};
  String result,filename="00 Stereo mix";
  bool ogg=false, mono=false, normalize=false;
  double begin=0,finish=0;
  float peak=0;
  int quality=5;
  StringPairArray metadata;
  void tag(int i,String value){
    using V=OggVorbisAudioFormat;
    const char* wav[]={"INAM","IART","IPRD","TRCK","GENR","YEAR","CMNT","ICOP"};
    const char* vorbis[]={V::id3title,V::id3artist,V::id3album,V::id3trackNumber,V::id3genre,V::id3date,V::id3comment};
    if(value.isNotEmpty()&&(!ogg||i<7))metadata.set(ogg?vorbis[i]:wav[i],value);
  }
  Library lib;
  MixGraph graph;
  Export(const Song &s, File f, bool all, int rate, int depth, double seconds)
      : Thread("WAV mixdown"), song(s), dir(f), sr(rate), bits(depth), stems(all), tail(seconds) {
    graph.build(song, lib);
    graph.prepare(sr);
  }
  ~Export() override {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
    graph.releaseAutomation();
  }
  void run() override {
    if (graph.missing || song.end() <= 0) {
      result = "No playable project or media missing. Relink before export.";
      return;
    }
    if (dir.exists() || dir.createDirectory().failed()) {
      result = "Choose a new writable destination.";
      return;
    }
    for (auto &c : graph.channels)
      for (auto &fx : c->lane.rack->slots)
        if (!fx->plugin && !fx->bypass) {
          result = "Missing plug-in. Restore it or bypass it before rendering.";
          return;
        }
    int count = stems ? 1 + int(song.lanes.size()) : 1;
    Buffer sum(2, 512);
    int channels=mono?1:2;
    int64 first=int64(std::round(begin*sr));
    int64 cutoff=int64(std::round((finish>0?finish:song.end())*sr));
    int64 target=cutoff+int64(std::round(tail*sr));
    if(first<0||first>=target){result="Invalid range";return;}
    if (target * 2 * (bits / 8) > 4100000000LL) {
      result = "Mix exceeds standard WAV capacity.";
      return;
    }
    for (int stem = one; stem < (one>=0?one+1:count-1); stem++) {
      graph.reset = true;
      for (auto &c : graph.channels)
        for (auto &f : c->lane.rack->slots)
          if (f->plugin)
            f->plugin->reset();
      auto baseName = stem < 0 ? filename
                               : String(stem + 1).paddedLeft('0', 2) + " " +
                                     File::createLegalFileName(song.lanes[stem].name);
      File dest = dir.getChildFile(baseName + (ogg?".ogg":".wav"));
      if(one>=0)printFile=dest;
      if(dest.exists()){result="Output name conflict";return;}
      TemporaryFile tmp(dest);
      TemporaryFile stage(".wav");
      float maximum=0;
      for(int pass=normalize?0:1;pass<=1;++pass){
      auto stream = (pass?tmp:stage).getFile().createOutputStream();
      if (!stream || stream->failedToOpen()) {
        result = "Cannot write " + baseName;
        return;
      }
      std::unique_ptr<AudioFormatWriter> w(
          pass&&ogg?OggVorbisAudioFormat().createWriterFor(stream.get(),sr,channels,16,metadata,quality):WavAudioFormat().createWriterFor(stream.get(),sr,channels,pass?bits:32,metadata,0));
      if (!w) {
        result = "WAV writer failed.";
        return;
      }
      stream.release();
      std::unique_ptr<AudioFormatReader> input;
      if(normalize&&pass){
        input.reset(WavAudioFormat().createReaderFor(stage.getFile().createInputStream().release(),true));
        if(!input||input->lengthInSamples!=target-first){result="Temporary WAV failed";return;}
      }
      OutputGuard guardFX;
      if(stem<0&&(!normalize||pass))guardFX.setup(song.guard,sr);
      int totalDelay=(input?0:graph.pdc)+guardFX.delay;
      int n=0;
      for (int64 i = input?first:0; i < target + totalDelay; i += n) {
        if (threadShouldExit()) {
          result = "Cancelled. Completed files kept.";
          return;
        }
        n = int(jmin<int64>(512, target + totalDelay - i));
        if(!input&&i<cutoff)n=int(jmin<int64>(n,cutoff-i));
        if(input){
          sum.clear();int available=int(jlimit<int64>(0,n,target-i));if(available&&!input->read(&sum,0,available,i-first,true,true)){result="Read failed";return;}
          if(maximum>0)sum.applyGain(.98855f/maximum);
        }else{
        graph.releaseAtEnd=i==cutoff;
        graph.render(sum, double(i) / sr, sr, song.bpm, n, i<cutoff, -1, nullptr, nullptr, false, stem);
        sum.applyGain(Decibels::decibelsToGain(song.master, -60.f));
        if(mono){sum.addFrom(0,0,sum,1,0,n);sum.applyGain(.5f);}
        }
        if(guardFX.delay)for(int sample=0;sample<n;++sample)guardFX.tick(sum.getWritePointer(0)[sample],sum.getWritePointer(1)[sample]);
        int skip = int(jlimit<int64>(0,n,totalDelay+first-i));
        for(int c=0;c<channels&&skip<n;++c){
          auto p=sum.getMagnitude(c,skip,n-skip);
          if(pass)peak=jmax(peak,p);else maximum=jmax(maximum,p);
        }
        if (n > skip && !w->writeFromAudioSampleBuffer(sum, skip, n - skip)) {
          result = "WAV write failed. Check disk space.";
          return;
        }
        progress = float(((one>=0?0:stem + 1) + (normalize?(pass+double(i)/target)*.5:double(i)/target)) / count);
      }
      w.reset();
      }
      if (!tmp.overwriteTargetFileWithTemporary()) {
        result = "Cannot complete WAV.";
        return;
      }
    }
    progress = 1;
    result = "Exported "+String(count)+(ogg?" OGG":" WAV")+" / peak "+Decibels::toString(Decibels::gainToDecibels(peak))+(peak>1?" / OVER":"")+"\n"+dir.getFullPathName();
  }
};
inline PluginDescription isolate(File path, std::vector<PluginDescription> *found = nullptr) {
  auto dir = sub("Scanner").getChildFile(Uuid().toString());
  dir.createDirectory();
  auto q =
      sub("Quarantine").getChildFile(String::toHexString(path.getFullPathName().hashCode64()) + ".txt");
  auto request = dir.getChildFile("target.txt");
  request.replaceWithText(path.getFullPathName());
  q.replaceWithText(path.getFullPathName());
  if (path.existsAsFile()) {
    FileInputStream stream(path);
    if (!stream.openedOk() || stream.readShort() != 0x5a4d) {
      request.deleteFile();
      dir.deleteFile();
      return {};
    }
  }
  ChildProcess proc;
  if (!proc.start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),
                              "--probe", dir.getFullPathName()},
                  0))
    return {};
  if (!proc.waitForProcessToFinish(20000)) {
    proc.kill();
    return {};
  }
  auto result = dir.getChildFile("result.xml");
  auto xml = parseXML(result);
  PluginDescription desc;
  if (xml)
    for (auto *x : xml->getChildIterator()) {
      PluginDescription d;
      if (d.loadFromXml(*x)) {
        if (found)
          found->push_back(d);
        if (desc.name.isEmpty())
          desc = d;
      }
    }
  if (desc.name.isNotEmpty())
    q.deleteFile();
  result.deleteFile();
  request.deleteFile();
  dir.deleteFile();
  return desc;
}
struct Scan : Thread {
  Array<File> list;
  std::vector<PluginDescription> found;
  std::atomic<int> current{0};
  Array<File> roots;
  StringArray known, failed, checked;
  std::atomic<int> total{0};
  void gather(File dir, int depth, std::set<String> &seen) {
    if (depth > 48 || threadShouldExit() || dir.isSymbolicLink() ||
        !seen.insert(dir.getFullPathName().toLowerCase()).second)
      return;
    for (auto f : dir.findChildFiles(File::findFilesAndDirectories, false)) {
      if (threadShouldExit())
        return;
      if (f.isSymbolicLink())
        continue;
      if (f.hasFileExtension("vst3;dll")) {
        if (!known.contains(f.getFullPathName(), true))
          list.addIfNotAlreadyThere(f);
      } else if (f.isDirectory())
        gather(f, depth + 1, seen);
    }
  }
  Scan() : Thread("Plugin scans") {}
  ~Scan() override {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
  }
  void run() override {
    std::set<String> seen;
    for (auto dir : roots)
      gather(dir, 0, seen);
    total = list.size();
    for (auto &f : list) {
      if (threadShouldExit())
        break;
      auto path = f.getFullPathName();
      if (checked.contains(path, true))
        continue;
      checked.add(path);
      if (isolate(f, &found).name.isEmpty())
        failed.add(path);
      current++;
    }
  }
};
} // namespace kks
