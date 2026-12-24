#pragma once
#include "Engine.h"
namespace kks {
#include "ProductionPlan.h"
#include "Loudness.h"
#include "Dependencies.h"
struct Export : Thread {
  Song song;
  File dir;
  int one=-1;bool cache=false,consolidated=false;File printFile;
  int sr, bits;
  bool stems;
  double tail;
  std::atomic<float> progress{0};
  String result,filename="00 Stereo mix";
  bool ogg=false, mono=false, normalize=false;
  double begin=0,finish=0;
  float peak=0;
  int quality=5;
  bool mp3=false;
  int kbps=320;
  String tags[8];
  static File encoder(){return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("LAME-3.100-x64").getChildFile("lame.exe");}
  static String safeName(String name){
    name=name.trim().replaceCharacters("\\/:*?\"<>|","_________");
    String clean;
    for(auto ch:name)if(ch>=32&&ch!=127)clean+=ch;
    clean=clean.substring(0,120).trimCharactersAtEnd(" .");
    for(auto ext:{".mp3",".ogg",".wav"})if(clean.endsWithIgnoreCase(ext))clean=clean.dropLastCharacters(4).trimCharactersAtEnd(" .");
    auto base=clean.upToFirstOccurrenceOf(".",false,false).trim().toUpperCase();
    if(StringArray{"CON","PRN","AUX","NUL","CONIN$","CONOUT$"}.contains(base)||
       ((base.startsWith("COM")||base.startsWith("LPT"))&&base.length()==4&&base.substring(3).containsOnly("0123456789")))
      clean="_"+clean;
    return clean;
  }
  static String tagError(int i,String v,bool vorbis){
    if(v.isEmpty())return {};
    if(v.length()>255||v.containsAnyOf("\r\n\t"))return "Metadata must be single-line, maximum 255 characters.";
    if(i==3&&(!v.containsOnly("0123456789")||v.length()>4||v.getIntValue()<1))return "Track must be 1-9999 or empty.";
    if(i==5&&(v.length()!=4||!v.containsOnly("0123456789")||!v.getIntValue()))return "Enter a four-digit year or leave blank.";
    if(i==7&&vorbis)return "OGG writer does not support Copyright. Clear it or choose WAV / MP3.";
    return {};
  }
  bool encode(const File& wav,const File& target){
    TemporaryFile encoded(".mp3");
    ChildProcess child;
    if(!child.start(StringArray{encoder().getFullPathName(),"--silent","--cbr","-b",String(kbps),wav.getFullPathName(),encoded.getFile().getFullPathName()},0)){
      result="Cannot start LAME. Check the bundled encoder.";return false;
    }
    while(!child.waitForProcessToFinish(80)){
      if(threadShouldExit()){child.kill();child.waitForProcessToFinish(2000);result="MP3 cancelled.";return false;}
    }
    if(child.getExitCode()!=0||encoded.getFile().getSize()<4){result="LAME failed. Check disk space and sample rate.";return false;}
    // ID3v2.4 UTF-8. Never pass user metadata to a command interpreter.
    MemoryOutputStream frames;
    auto size=[](OutputStream& o,int n){for(int shift:{21,14,7,0})o.writeByte(char((n>>shift)&127));};
    const char* keys[]={"TIT2","TPE1","TALB","TRCK","TCON","TDRC","COMM","TCOP"};
    for(int i=0;i<8;++i)if(tags[i].isNotEmpty()){
      auto bytes=tags[i].getNumBytesAsUTF8();
      frames.write(keys[i],4);size(frames,int(bytes)+(i==6?5:1));frames.writeShort(0);
      frames.writeByte(3);if(i==6)frames.write("eng",4);
      frames.write(tags[i].toRawUTF8(),bytes);
    }
    FileOutputStream out(target);FileInputStream in(encoded.getFile());
    result="Cannot finalize MP3. Check disk space and permissions.";
    if(!out.openedOk()||!in.openedOk())return false;
    if(frames.getDataSize()){
      out.write("ID3\x04\x00\x00",6);size(out,int(frames.getDataSize()));out.write(frames.getData(),frames.getDataSize());
    }
    auto bytes=out.writeFromInputStream(in,-1);out.flush();
    return bytes==in.getTotalLength()&&out.getStatus().wasOk();
  }
  StringPairArray metadata;
  void tag(int i,String value){
    tags[i]=value;
    using V=OggVorbisAudioFormat;
    const char* wav[]={"INAM","IART","IPRD","TRCK","GENR","YEAR","CMNT","ICOP"};
    const char* vorbis[]={V::id3title,V::id3artist,V::id3album,V::id3trackNumber,V::id3genre,V::id3date,V::id3comment};
    if(value.isNotEmpty()&&(!ogg||i<7))metadata.set(ogg?vorbis[i]:wav[i],value);
  }
  ProductionPlan plan;
  String preparationError;
  #include "ProductionWorkerClient.h"
  Library lib;
  MixGraph graph;
  Export(const Song &s, File f, bool all, int rate, int depth, double seconds, bool deferGraph=false, const ProductionPlan* options=nullptr, bool inWorker=false)
      : Thread("WAV mixdown"), song(s), dir(f), sr(rate), bits(depth), stems(all), tail(seconds) {
    if(options)plan=*options;
    workerInstance=inWorker;
    if(deferGraph)return;
    if(plan.enabled&&!workerInstance){useWorker=true;prepareWorker();return;}
    if(!workerInstance){
    // Rendering owns its processors. Never reset or automate the live instances.
    std::map<String,std::shared_ptr<Rack>> copies;
    auto cloneRack=[&](const std::shared_ptr<Rack>& original,bool keyed)->std::shared_ptr<Rack>{
      if(auto it=copies.find(original->id);it!=copies.end())return it->second;
      auto rack=std::make_shared<Rack>();rack->id=original->id;
      rack->split=original->split;rack->mixerRows=original->mixerRows;
      for(auto& source:original->slots){
        auto f=std::make_shared<Slot>();
        f->desc=source->desc;f->token=source->token;f->bypass=source->bypass;
        f->trimDb=source->trimDb.load();f->previousTrim=Decibels::decibelsToGain(f->trimDb.load());
        f->rigTriggers=source->rigTriggers;f->midiBindings=source->midiBindings;
        f->windowState=source->windowState;f->latencyOffset=source->latencyOffset.load();
        source->save();f->state=source->state;f->controller=source->controller;
        if(source->plugin){
          bool loaded=false;
          if(CrownInsert::matches(f->desc)){
            auto p=std::make_unique<CrownInsert>(f->desc.name=="Crown Master");
            if(f->state.getSize())p->setStateInformation(f->state.getData(),int(f->state.getSize()));
            p->prepareToPlay(sr,512);f->plugin=std::move(p);loaded=true;
          }else loaded=f->load(sr,original->split,keyed);
          if(!loaded&&!source->bypass)preparationError="Cannot initialize render instance: "+source->desc.name+" / "+f->error;
        }
        rack->slots.push_back(f);
      }
      copies[original->id]=rack;return rack;
    };
    song.masterSpace=cloneRack(song.masterSpace,false);
    for(auto& lane:song.lanes)lane.rack=cloneRack(lane.rack,lane.keySource.isNotEmpty());
    }
    if(plan.enabled)for(auto& lane:song.lanes){
      bool bus=lane.kind=="bus"||lane.kind=="return"||lane.kind=="group";
      if(!plan.sends){lane.send={};lane.wet=0;}
      if(!plan.faders){lane.gain=0;lane.pan=0;lane.ramp=0;}
      if(!plan.inserts||(!plan.buses&&bus)){
        for(auto& slot:lane.rack->slots)if(!slot->desc.isInstrument)slot->bypass=true;
        lane.eq.bypass=true;lane.compression=0;
        lane.crown={};lane.crown.off[0]=lane.crown.off[1]=true;
      }
    }
    graph.build(song, lib);
    graph.prepare(sr);
  }
  ~Export() override {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
    graph.releaseAutomation();
    if(workerFolder!=File()&&workerFolder.getParentDirectory()==File::getSpecialLocation(File::tempDirectory)&&
       workerFolder.getFileName().startsWith("KingKRender-"))workerFolder.deleteRecursively();
  }
  #include "ProductionRender.h"
  void run() override {
    if(preparationError.isNotEmpty()&&(!plan.incomplete||useWorker)){result=preparationError;return;}
    if(useWorker){runWorker();return;}
    if(plan.enabled){runProduction();return;}
    for(int i=0;i<8;i++){result=tagError(i,tags[i],ogg);if(result.isNotEmpty())return;}
    if(mp3&&(!encoder().existsAsFile()||sr>48000)){result="MP3 needs the bundled LAME encoder and 44.1 or 48 kHz.";return;}
    filename=safeName(filename);
    if(filename.isEmpty()){result="Provide a valid output name.";return;}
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
    int64 first=int64(std::round(graph.tempo.realAt(begin)*sr));
    int64 cutoff=int64(std::round(graph.tempo.realAt(finish>0?finish:song.end())*sr));
    int64 target=cutoff+int64(std::round(tail*sr));
    if(first<0||first>=cutoff||cutoff>int64(std::round(graph.tempo.realAt(song.end())*sr))+1){result="Invalid range";return;}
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
                                     safeName(song.lanes[stem].name);
      File dest = dir.getChildFile(baseName + (mp3?".mp3":ogg?".ogg":".wav"));
      if(one>=0)printFile=dest;
      if(dest.exists()){result="Output name conflict";return;}
      TemporaryFile tmp(dest);
      TemporaryFile stage(".wav"),pcm(".wav");
      float maximum=0;
      for(int pass=normalize?0:1;pass<=1;++pass){
      auto stream = (pass?(mp3?pcm:tmp):stage).getFile().createOutputStream();
      if (!stream || stream->failedToOpen()) {
        result = "Cannot write " + baseName;
        return;
      }
      std::unique_ptr<AudioFormatWriter> w(
          pass&&ogg?OggVorbisAudioFormat().createWriterFor(stream.get(),sr,channels,16,metadata,quality):WavAudioFormat().createWriterFor(stream.get(),sr,channels,pass?(mp3?24:bits):32,metadata,0));
      if (!w) {
        result = "Cannot create encoder. Check format and sample rate.";
        return;
      }
      stream.release();
      std::unique_ptr<AudioFormatReader> input;
      if(normalize&&pass){
        input.reset(WavAudioFormat().createReaderFor(stage.getFile().createInputStream().release(),true));
        if(!input||input->lengthInSamples!=target-first){result="Temporary WAV failed";return;}
      }
      ImperialMaster guardFX;
      if(stem<0&&(!normalize||pass))guardFX.setup(song.finalGuard(),sr);
      int totalDelay=(input?0:graph.pdc-(stem>=0?graph.masterDelay:0))+guardFX.delay;
      int n=0;
      for (int64 i = input?first:0; i < target + totalDelay; i += n) {
        if (threadShouldExit()) {
          result = "Cancelled. Completed files kept.";
          return;
        }
        n = int(jmin<int64>(512, target + totalDelay - i));
        if(!input&&i<cutoff)n=int(jmin<int64>(n,cutoff-i));
        if(!input)n=graph.tempo.quantum(double(i)/sr,sr,n);
        if(input){
          sum.clear();int available=int(jlimit<int64>(0,n,target-i));if(available&&!input->read(&sum,0,available,i-first,true,true)){result="Read failed";return;}
          if(maximum>0)sum.applyGain(.98855f/maximum);
        }else{
        graph.releaseAtEnd=i==cutoff;
        graph.render(sum, double(i) / sr, sr, graph.tempo.bpmAt(double(i)/sr), n, i<cutoff, -1, nullptr, nullptr, false, stem);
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
          result = "Audio write failed. Check disk space.";
          return;
        }
        double fraction=jlimit(0.,1.,double(i-(input?first:0))/(target-(input?first:0)));
        progress=float(((one>=0?0:stem+1)+(mp3?.9:1.)*(normalize?(pass+fraction)*.5:fraction))/count);
      }
      w.reset();
      }
      if(mp3&&!encode(pcm.getFile(),tmp.getFile()))return;
      if(threadShouldExit()){result="Cancelled.";return;}
      if (!tmp.overwriteTargetFileWithTemporary()) {
        result = "Cannot finalize "+dest.getFullPathName();
        return;
      }
    }
    progress = 1;
    result = "Exported "+String(count)+(mp3?" MP3":ogg?" OGG":" WAV")+" / peak "+Decibels::toString(Decibels::gainToDecibels(peak))+(peak>1?" / OVER":"")+"\n"+dir.getFullPathName();
  }
};
#include "ProductionWorkerServer.h"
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
