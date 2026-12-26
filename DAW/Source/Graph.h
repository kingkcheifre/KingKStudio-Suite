#pragma once
#include "Project.h"
#include "../deps/signalsmith/signalsmith-stretch.h"
namespace kks {
#include "Engineer.h"
#include "StretchRender.h"
struct StripFilter {
  struct Peak {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2]{}, z2[2]{};
    void tune(ChannelEQ::Band b, double sr) {
      double w = MathConstants<double>::twoPi * jmin(b.hz, .475 * sr) / sr, A = std::pow(10., b.db / 40),
             alpha = std::sin(w) / (2 * b.q), inv = 1 / (1 + alpha / A);
      b0 = (1 + alpha * A) * inv;
      b1 = a1 = -2 * std::cos(w) * inv;
      b2 = (1 - alpha * A) * inv;
      a2 = (1 - alpha / A) * inv;
    }
    double gain(double w) const {
      auto power = [&](double a, double b, double c) {
        auto r = (a + c) * std::cos(w) + b, i = (a - c) * std::sin(w);
        return r * r + i * i;
      };
      return 10 * std::log10(power(b0, b1, b2) / power(1, a1, a2));
    }
  } peaks[3];
  std::array<float, 2048> history{};
  unsigned head = 0;
  void apply(Buffer &audio, const ChannelEQ &eq, double sr, int n, bool reset) {
    if (reset) {
      for (auto &p : peaks)
        p = Peak{};
      head = 0;
      history.fill(0);
    }
    for (int i = 0; i < 3; i++) {
      auto &p = peaks[i];
      auto b = eq.bands[i];
      if (eq.bypass || b.bypass || b.db == 0) {
        p = Peak{};
        continue;
      }
      p.tune(b, sr);
      for (int c = 0; c < 2; c++) {
        auto *x = audio.getWritePointer(c);
        for (int j = 0; j < n; j++) {
          double v = x[j], y = p.b0 * v + p.z1[c];
          p.z1[c] = p.b1 * v - p.a1 * y + p.z2[c];
          p.z2[c] = p.b2 * v - p.a2 * y;
          x[j] = float(y);
        }
      }
    }
    for (int j = 0; j < n; j++)
      history[head++ % 2048] = (audio.getSample(0, j) + audio.getSample(1, j)) * .5f;
  }
};
#include "CrownInsert.h"
// Pattern-local membership survives XML round trips and pattern copies.
// Only playable, non-layer channels can be children.
inline bool isLayer(ValueTree c){return c["layerID"].toString().isNotEmpty();}
inline bool playableChild(ValueTree c){
  return !isLayer(c)&&(c["instrument"].toString().isNotEmpty()||c["path"].toString().isNotEmpty());
}
inline std::vector<ValueTree> layerChildren(ValueTree source,bool audible=true){
  std::vector<ValueTree> result;
  if(!isLayer(source))return result;
  auto id=source["layerID"].toString();
  for(auto c:source.getParent())
    if(playableChild(c)&&c["layerOwner"].toString()==id)result.push_back(c);
  std::stable_sort(result.begin(),result.end(),[](ValueTree a,ValueTree b){return int(a["layerOrder"])<int(b["layerOrder"]);});
  if(audible){
    bool solo=false;
    for(auto c:result)solo|=bool(c["layerSolo"]);
    StringArray instruments;
    std::erase_if(result,[&](ValueTree c){
      if(bool(c["mute"])||bool(c["layerMute"])||(solo&&!bool(c["layerSolo"])))return true;
      auto key=c["instrument"].toString();
      if(key.isEmpty())return false;
      if(instruments.contains(key))return true;
      instruments.add(key);return false;
    });
  }
  return result;
}
struct LayerPart {
  int target=-1,tune=0;
  float velocity=1,gain=1,pan=0;
  Audio sample;
  double rate=0;
  struct Voice {double pos=0,speed=0;float level=0;};
  std::array<Voice,128> voices{};
  static int transpose(ValueTree c){return jlimit(-48,48,int(c["layerTune"]));}
  static float strength(ValueTree parent,ValueTree child){
    return jlimit(0.f,4.f,float(parent.getProperty("volume",1.))*float(child.getProperty("layerVelocity",100))*.01f);
  }
  void process(MidiBuffer& keys,MidiBuffer* midi,Buffer& b,double sr,int n){
    for(auto ev:keys){
      auto msg=ev.getMessage();
      if(msg.isNoteOnOrOff()){
        int key=msg.getNoteNumber(),pitch=key+tune;
        if(!isPositiveAndBelow(pitch,128))continue;
        int vel=msg.isNoteOn()?jlimit(0,127,roundToInt(msg.getVelocity()*velocity)):0;
        if(midi){
          if(vel>0&&gain>0)midi->addEvent(MidiMessage::noteOn(1,pitch,uint8(jlimit(1,127,int(vel*gain)))),0);
          else midi->addEvent(MidiMessage::noteOff(1,pitch),0);
        }else if(sample){
          voices[key]={0,rate/sr*std::exp2((pitch-60)/12.),gain*vel/127.f};
        }
      }else{
        if(midi)midi->addEvent(msg,0);
        if(msg.isAllSoundOff()||msg.isAllNotesOff())voices={};
      }
    }
    if(!sample)return;
    for(auto& v:voices)if(v.level>0){
      for(int j=0;j<n;++j){
        if(v.pos>=sample->getNumSamples()){v.level=0;break;}
        for(int c=0;c<2;++c)b.addSample(c,j,sample->getSample(jmin(c,sample->getNumChannels()-1),int(v.pos))*v.level*jmin(1.f,1+(c?pan:-pan)));
        v.pos+=v.speed;
      }
    }
  }
};
#include "Objectives.h"
#include "AnalysisAudio.h"
#include "StemWorkers.h"
// Enabled only by the explicit real-time diagnostic. Worker times are additive.
struct RtStages {
  enum {stem,plugin,mixer,master,stageCount};
  std::array<std::atomic<int64>,stageCount> elapsed{};
  struct SlotTime { const void* slot=nullptr; std::atomic<int64> ticks{0},calls{0},peak{0}; };
  std::array<SlotTime,512> slots{};
  int slotCount=0;
};
inline std::atomic<RtStages*> rtStages{nullptr};
struct RtScope {
  RtStages* target; int stage; int64 start;
  int slotIndex=-1;
  explicit RtScope(int s,const void* slot=nullptr):target(rtStages.load(std::memory_order_relaxed)),stage(s),start(target?Time::getHighResolutionTicks():0){
    if(target&&slot)for(int i=0;i<target->slotCount;++i)if(target->slots[i].slot==slot){slotIndex=i;break;}
  }
  ~RtScope(){
    if(!target)return;
    auto dt=Time::getHighResolutionTicks()-start;
    target->elapsed[stage].fetch_add(dt,std::memory_order_relaxed);
    if(slotIndex>=0){
      auto& s=target->slots[slotIndex];s.ticks.fetch_add(dt,std::memory_order_relaxed);s.calls.fetch_add(1,std::memory_order_relaxed);
      auto old=s.peak.load(std::memory_order_relaxed);
      while(old<dt&&!s.peak.compare_exchange_weak(old,dt,std::memory_order_relaxed)){}
    }
  }
};
struct MixGraph {
  bool captureDry=false;
  AnalysisAudio* offline=nullptr;
  bool measure=false;
  Comp comp;
  CompDSP compressor;
  bool studioOn=true,guardFirst=false,tap=false,independentMasterEQ=false;
  bool globalFxBypass=false,masterFxBypass=false;
  bool activeSlot(const Insert& fx,const Lane& l)const{
    return fx->plugin&&!fx->bypass&&(fx->desc.isInstrument||(!globalFxBypass&&!l.fxBypass));
  }
  float tapInput[2][512]{};
  int studioIndex=0;
  void orderSuite(const Song& s){
    studioOn=s.suite.studioOn;studioIndex=s.studioBefore();
    independentMasterEQ=s.suite.studioRow<0&&!s.suite.centralMaster;
    guardFirst=!s.suite.centralMaster&&(s.suite.studioRow<0||s.guardRow()<s.suite.studioRow);
  }
  CrownSplit finalBands;
  CrownBands crown;
  ChannelEQ masterEQ;
  Dynamics masterDynamics;
  float width=1,glue=0;
  std::vector<Envelope> masterCurves;
  TempoMap tempo;
  Envelope clockCurve(const Envelope& e)const {
    if(tempo.segments.empty())return e;
    Envelope out=e;out.start=tempo.realAt(e.start);
    out.duration=tempo.realAt(e.start+e.duration)-out.start;
    out.points.clear();out.curve=e.curve==2?2:0;
    for(size_t i=1;i<e.points.size();++i){
      auto a=e.points[i-1],b=e.points[i];
      int count=e.curve==2?1:64;
      for(int k=0;k<count;k++){
        double t=e.start+e.duration*(a.x+(b.x-a.x)*k/count);
        out.points.emplace_back((tempo.realAt(t)-out.start)/out.duration,e.curve==2?a.y:e.value(t));
      }
    }
    out.points.emplace_back(1,e.points.back().y);return out;
  }
  static void applyCurves(Buffer& b,const std::vector<Envelope>& curves,double pos,double rate,int n){
    if(curves.empty())return;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    for(int i=0;i<n;++i){
      double t=pos+i/rate;float vol=1,pan=0;
      for(auto& e:curves)if(e.kind<2&&!e.mute&&t>=e.start&&t<e.start+e.duration){
        float f=float(e.value(t)*2);
        if(e.kind)pan=f-1;else vol=f;
      }
      l[i]*=vol*jmin(1.f,1-pan);r[i]*=vol*jmin(1.f,1+pan);
    }
  }
  StripFilter outputEQ;
  struct Hit {
    Audio audio;
    double rate, start, length;
    float gain, pan;
    int pitch, velocity;
    String dest;
    int technique=0,stroke=0;
    double skip=0;
    int delta=0,shape=0,range=2;
    double span=0;
    double gate=-1;
    double glide=0,glideTime=0;
    std::shared_ptr<Lane> sampleSettings;
    double pitchAt(double seconds)const{
      double t=jlimit(0.,1.,(seconds+skip)/jmax(.00001,span));
      return delta*(shape==1?t*t*(3.-2.*t):shape==2?t*t:shape==3?t*(2.-t):t);
    }
    void express(MidiBuffer& midi,bool native,int64 on,int64 off,int n,double sr)const{
      if(!delta||on>=n||off<=0)return;
      if(!native&&on>=0){
        for(auto pair:{std::pair<int,int>{101,0},{100,0},{6,range},{38,0},{101,127},{100,127}})
          midi.addEvent(MidiMessage::controllerEvent(1,pair.first,pair.second),int(on));
      }
      auto bend=[&](int at,double semis){
        if(native)midi.addEvent(MidiMessage::controllerEvent(16,116,pitch),at);
        midi.addEvent(MidiMessage::pitchWheel(native?16:1,jlimit(0,16383,8192+roundToInt(8192.*semis/(native?24:range)))),at);
      };
      for(int i=int(jmax<int64>(0,on));i<n&&i<off;i+=16){
        double elapsed=(i-on)/sr;bend(i,pitchAt(elapsed));
        if(elapsed+skip>=span)break;
      }
      if(off<=n)bend(int(off)-1,0.);
    }
  };
  #include "Paths.h"
  struct ParamLink { Slot* slot=nullptr; AudioProcessorParameter* parameter=nullptr; int envelope=-1; float original=0; bool applied=false; };
  // A routed bus has no source clip or MIDI instrument to transpose. Its
  // pitch stage uses two crossfaded delay taps and reports its centre delay
  // to the same path compensation used by insert plugins.
  struct RoutedPitch {
    Buffer ring;int delay=0,head=0;double phase=.5,wet=0;
    void prepare(double sr){
      int d=jmax(1,roundToInt(sr*.02));
      if(d==delay)return;
      delay=d;ring.setSize(2,4*d+4);ring.clear();head=0;phase=.5;wet=0;
    }
    void process(Buffer& b,int n,double pos,double sr,const std::vector<Envelope>& curves,bool reset){
      if(!delay)return;
      if(reset){ring.clear();head=0;phase=.5;wet=0;}
      int size=ring.getNumSamples();double window=2.*delay;
      for(int i=0;i<n;i++){
        double t=pos+i/sr,shift=0;
        for(auto& e:curves)if(e.kind==6&&!e.mute&&t>=e.start&&t<e.start+e.duration)shift=(e.value(t)-.5)*48;
        double target=std::abs(shift)>1.e-7?1.:0.;
        wet+=jlimit(-1./jmax(1.,sr*.005),1./jmax(1.,sr*.005),target-wet);
        if(wet<=0)phase=.5;
        double p2=phase+.5;if(p2>=1)p2-=1;
        double w=.5-.5*std::cos(MathConstants<double>::twoPi*phase);
        auto tap=[&](int c,double back){
          double x=head-back;while(x<0)x+=size;
          int k=int(x);double f=x-k;
          auto* a=ring.getReadPointer(c);return double(a[k]+(a[(k+1)%size]-a[k])*f);
        };
        for(int c=0;c<2;c++){
          ring.setSample(c,head,b.getSample(c,i));
          double dry=tap(c,delay),v=w*tap(c,phase*window)+(1-w)*tap(c,p2*window);
          b.setSample(c,i,float(dry+(v-dry)*wet));
        }
        phase+=(1-std::exp2(shift/12))/window;phase-=std::floor(phase);
        if(++head==size)head=0;
      }
    }
  };
  struct Channel {
    std::unique_ptr<RoutedPitch> routedPitch;
    std::unique_ptr<Lane> automatedPrint;
    std::shared_ptr<Lane> stretched;
    size_t stretchKey=0;
    std::vector<ParamLink> links;
    MidiBuffer events,outputEvents;
    Timing time;
    Lane lane;
    std::vector<Envelope> curves;
    StripFilter filter;
    CompDSP compressor;
    int key=-1;
    CrownSplit split;
    EngineerRoom room;
    MixReading meter;
    Dynamics dynamics;
    std::unique_ptr<Player> player;
    bool drumBus=false;
    int kitSource=-1;
    bool keepPlayer=false,independent=false,hasTail=false,pitchActive=false;
    int auditNotes=0;
    float auditGenerated=0, auditIncoming=0;
    bool idleCandidate=false,everFed=false;

    Buffer work,dry; int dryLatency=0;
    MidiBuffer midi;
    std::vector<Hit> hits;
    struct Range {double start=1.e30,end=-1.e30;};
    std::vector<Range> hitRanges;
    void indexHits(){
      hitRanges.clear();
      for(size_t i=0;i<hits.size();++i){
        if(i%32==0)hitRanges.emplace_back();
        auto& range=hitRanges.back();
        range.start=jmin(range.start,hits[i].start);
        range.end=jmax(range.end,hits[i].start+hits[i].length);
      }
    }
    int bus = -1, send = -1, parent = -1;

    bool audible = true, releaseLayer=false;
  };
  #include "ParameterPlayback.h"
  std::vector<std::unique_ptr<Channel>> channels;
  std::vector<int> order,drumSources;
  double end = 0;
  int beats = 4, unit = 4;
  int pdc = 0, missing = 0;
  bool reset = true,releaseAtEnd=false;
  int index(String id) {
    if (id.isNotEmpty())
      for (int i = 0; i < int(channels.size()); i++)
        if (channels[i]->lane.rack->id == id)
          return i;
    return -1;
  }
  bool canSleep=false;
  bool auditSignals=false;
  StemWorkers* workers=nullptr;
  std::vector<int> stems,scheduled;
  std::vector<std::vector<int>> stemInputs;
  bool runInstruments=false,spaceTail=false,chase=false;
  std::unique_ptr<Channel> masterSpace;
  int guardIndex=-1,masterDelay=0;
  GuardSettings movedSettings;
  ImperialMaster movedGuard;
  int rackDelay()const{
    int delay=movedGuard.delay;
    if(masterSpace&&!globalFxBypass&&!masterFxBypass)for(auto& fx:masterSpace->lane.rack->slots)
      if(fx->plugin&&!fx->bypass)delay+=fx->latency();
    return delay;
  }
  void setupGuard(const Song& s,double sr){
    orderSuite(s);guardIndex=(s.globalFxBypass||s.masterFxBypass)?-1:s.guardBefore();movedSettings=guardIndex<0?GuardSettings{}:s.guard;
    movedGuard.setup(movedSettings,sr);movedGuard.clear();
    pdc-=masterDelay;masterDelay=rackDelay();pdc+=masterDelay;
  }
  static void linkParameters(Channel& ch){
      auto& l=ch.lane;
      for(int k=0;k<int(ch.curves.size());k++){
        auto& e=ch.curves[k];if(e.kind!=3||e.mute)continue;
        for(auto& fx:l.rack->slots)if(fx->token==e.plugin&&fx->plugin){
          for(int j=0;j<fx->plugin->getParameters().size();j++){
            auto* param=fx->plugin->getHostedParameter(j);
            if(param&&param->isAutomatable()&&param->getParameterID()==e.parameter){ch.links.push_back({fx.get(),param,k});break;}
          }
        }
      }
      if(!ch.links.empty()){ch.events.ensureSize(65536);ch.outputEvents.ensureSize(65536);}
  }

  void build(const Song &song, Library &lib,const MixGraph* current=nullptr) {
    double spb = 60 / song.bpm;
    globalFxBypass=song.globalFxBypass;masterFxBypass=song.masterFxBypass;
    comp=song.comp;crown=song.crown;masterEQ = song.eq;width=song.width;glue=song.glue;
    // Gate arrangement sources only. Shared mixer returns and live inputs remain independent.
    const bool isolated=std::any_of(song.playlist.begin(),song.playlist.end(),[](auto& row){return row.second.solo;});
    auto audibleRow=[&](int row){
      if(row<0)return true;
      auto it=song.playlist.find(row);
      return it==song.playlist.end()?!isolated:!it->second.mute&&(!isolated||it->second.solo);
    };
    tempo.build(song.bpm,song.envelopes,[&](int row){
      auto it=song.playlist.find(row);return it==song.playlist.end()||!it->second.mute;
    });
    runInstruments=false;
    // Foreign plug-ins may generate sound at rest or report arbitrary tails.
    auto known=[](const Insert& fx){
      return !fx->plugin||fx->space||RoyalFX::matches(fx->desc)||fx->sleepEligible||fx->crownStrings()||
        (!fx->desc.isInstrument&&(fx->desc.name=="TDR Nova"||fx->desc.name=="Crown Reverb"||fx->desc.name=="Crown Delay"))||
        fx->desc.name=="KingKDrums"||fx->desc.name=="Crown Compressor"||
        fx->desc.name=="Crown Master"||fx->desc.name=="Crown Engineer";
    };
    canSleep=std::all_of(song.masterSpace->slots.begin(),song.masterSpace->slots.end(),known);
    for(auto& lane:song.lanes)canSleep&=std::all_of(lane.rack->slots.begin(),lane.rack->slots.end(),known);
    masterCurves.clear();
    for(auto& e:song.envelopes)if(audibleRow(e.row)&&e.rack=="MASTER")masterCurves.push_back(clockCurve(e));
    masterSpace.reset();orderSuite(song);guardIndex=(globalFxBypass||masterFxBypass)?-1:song.guardBefore();movedSettings=guardIndex<0?GuardSettings{}:song.guard;
    if(!song.masterSpace->slots.empty()){
      masterSpace=std::make_unique<Channel>();
      masterSpace->lane.rack=song.masterSpace;
      masterSpace->curves=masterCurves;linkParameters(*masterSpace);
    }
    beats = song.numerator;
    unit = song.denominator;
    end = tempo.realAt(song.end());
    bool solo = false;
    for (auto &l : song.lanes)
      solo |= l.solo && !l.mute;
    for (auto &l : song.lanes) {
      auto &ch = *channels.emplace_back(std::make_unique<Channel>());
      for(auto& e:song.envelopes)if(audibleRow(e.row)&&e.rack==l.rack->id)ch.curves.push_back(clockCurve(e));
      for(auto& fx:l.rack->slots)
        if(fx->desc.isInstrument&&fx->plugin&&!fx->bypass&&!l.printed)runInstruments=true;
      ch.lane = l;
      if(!audibleRow(l.playlistRow)){
        ch.lane.data.reset();ch.lane.pattern.clear();
        if(l.data||l.pattern.isNotEmpty())ch.lane.printed.reset();
      }
      // Reuse a live player only on the publishing thread, at the locked swap.
      const auto ix=channels.size()-1;
      if(current&&ix<current->channels.size()){
        auto& old=*current->channels[ix];auto& a=old.lane.sound;
        ch.keepPlayer=old.player&&old.lane.rack->id==l.rack->id&&a.id==l.sound.id&&
          a.custom==l.sound.custom&&a.external==l.sound.external&&a.sfPreset==l.sound.sfPreset;
      }
      if (l.sound.valid()&&!l.printed&&!ch.keepPlayer) {
        ch.player = std::make_unique<Player>(l.sound);
        if (ch.player->strings ? ch.player->strings->bank.regions.empty() : !ch.player->synth.fontSamples)
          missing++;
      }
      ch.lane.peaks.clear();
      ch.audible = !l.mute && (!solo || l.solo || l.kind == "bus");
      for (auto &target : song.lanes)
        if (target.solo && (target.rack->id == l.bus || target.rack->id == l.send))
          ch.audible = !l.mute;
      int count = 2;
      for (auto &fx : l.rack->slots)
        if (auto *p = fx->plugin.get())
          count = jmax(count, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
      linkParameters(ch);
      ch.work.setSize(count, 512);
      ch.midi.ensureSize(65536);
      if (l.file != File() && !l.data&&!l.printed)
        missing++;
    }
    auto schedule = [&](Channel &ch, const Lane &l, double phase=0.) {
      auto pat = song.patterns.getChildWithProperty("id", l.pattern);
      if (!pat.isValid() || l.length() <= 0)
        return;
      int steps = jlimit(1, 1048576, int(pat["steps"]));
      double loop = steps * .25 * spb;
      bool isolated = false;
      for (auto c : pat.getChildWithName("Channels"))
        isolated |= bool(c["solo"]);
      for (auto source : pat.getChildWithName("Channels")) {
        if(bool(source["mute"])||(isolated&&!bool(source["solo"])))continue;
        bool layered=isLayer(source);
        auto parts=layered?layerChildren(source):std::vector<ValueTree>{source};
        for(auto sample:parts){
        // Keep independently programmed child notes. A matching note-on wins
        // over the Layer trigger, regardless of the order of the two rows.
        std::set<std::pair<double,int>> programmed;
        if(layered&&(!isolated||bool(sample["solo"])))
          for(auto n:sample)if(n.hasType("Note")&&double(n["length"])>0)
            programmed.emplace(double(n["beat"]),int(n["pitch"]));
        Lane item;
        auto path = sample["path"].toString();
        bool midi = path.isEmpty();
        if (!midi) {
          if (!File::isAbsolutePath(path)) {
            missing++;
            continue;
          }
          item.file = File(path);
          if (!lib.read(item)) {
            missing++;
            continue;
          }
        }
        std::shared_ptr<Lane> sampleSettings;
        if(!midi&&bool(sample.getProperty("sampleEdited",false))){
          sampleSettings=std::make_shared<Lane>(item);
          applyBeatSample(sample,*sampleSettings);
          if(!sampleSettings->edit.rateStretch&&(sampleSettings->edit.pitch!=0||sampleSettings->ratio()!=1)){
            TempoMap straight;
            if(auto rendered=StretchRender::make(*sampleSettings,straight,{},false,int(sample.getProperty("sampleStretchMode",2))==2))
              sampleSettings=rendered;
          }
        }
        Lane layer;
        auto path2 = sample["layer"].toString();
        if (File::isAbsolutePath(path2)) {
          layer.file = File(path2);
          if (!lib.read(layer))
            missing++;
        }
        int base = jlimit(0, 127, int(sample.getProperty("root", 60)));
        for (auto note : source) {
          if (!note.hasType("Note")) continue;
          struct Trigger {double beat,len;int key,vel;float pan;bool echo=false;};
          std::vector<Trigger> triggers;
          const SamplerAdvanced empty;
          const auto& settings=sampleSettings?sampleSettings->sampler:empty;
          double beat=double(note["beat"])+settings.shift;
          if(int(double(note["beat"])*4+.001)%2)beat+=settings.swing*.125;
          int original=int(note["pitch"]),velocity=int(note["velocity"]);
          const int chords[][4]={{0,-1,-1,-1},{0,4,7,-1},{0,3,7,-1},{0,12,-1,-1},{0,7,-1,-1}};
          int chord=jlimit(0,4,settings.chord),range=jlimit(1,4,settings.arpRange);
          int repeats=settings.arp?jlimit(1,8,settings.arpRepeat):1;
          int count=settings.arp?(settings.arp==3&&range>1?2*range-2:range)*repeats:1;
          for(int step=0;step<count;step++){
            int pos=step/repeats;
            if(settings.arp==2)pos=range-1-pos;
            else if(settings.arp==3&&range>1&&pos>=range)pos=2*(range-1)-pos;
            else if(settings.arp==4)pos=(step*7+original)%range;
            for(int offset:chords[chord]){
              if(offset<0)break;
              int k=original+offset+(settings.arp?pos*12:0);
              if(!isPositiveAndBelow(k,128))continue;
              double at=beat+(settings.arp?step*settings.arpTime:0);
              double dur=settings.arp?settings.arpTime*settings.arpGate:double(note["length"])*settings.gate;
              triggers.push_back({at,jmax(.001,dur),k,velocity,0});
            }
          }
          auto dry=triggers;
          for(auto t:dry){
            double strength=1;
            for(int echo=1;echo<=jlimit(0,8,settings.echoes);echo++){
              strength*=jlimit(0.,1.,settings.echoFeed);if(strength<.001)break;
              auto e=t;e.beat+=echo*settings.echoTime;e.vel=jlimit(1,127,roundToInt(t.vel*strength));
              e.key=jlimit(0,127,t.key+roundToInt(settings.echoPitch*echo));
              e.pan=float(settings.echoPan*(settings.ping&&echo%2?-1:1));e.echo=true;
              triggers.push_back(e);
            }
            if(settings.fat){auto e=t;e.beat+=.01;e.pan=.65f;e.vel=jmax(1,t.vel/2);triggers.push_back(e);}
          }
          for(auto trigger:triggers){
          int key = jlimit(0, 127, trigger.key), vel = jlimit(1, 127, trigger.vel);
          if(layered){
            key+=LayerPart::transpose(sample);
            if(programmed.count({double(note["beat"]),key}))continue;
            vel=jlimit(0,127,roundToInt(vel*LayerPart::strength(source,sample)));
            if(!vel||!isPositiveAndBelow(key,128)||float(sample.getProperty("volume",1.))<=0)continue;
          }
          double at = trigger.beat * spb, len = trigger.len * spb;
          if (int(double(note["beat"]) * 4 + .001) % 2)
            at += double(pat["swing"]) * spb * .00125;
          if (!std::isfinite(at + len) || at < 0 || len <= 0 || at >= loop)
            continue;
          bool mainPitch=bool(sample.getProperty("samplerMainPitch",true));
          double keyShift=mainPitch?key-base:0;
          if(bool(sample.getProperty("samplerAddKey",false)))keyShift+=key-60;
          double rate = item.rate * std::exp2(keyShift / 12.);
          int repeats = jlimit(1, 1024, int(std::ceil((l.length()+phase) / loop)));
          for (int j = 0; j < repeats; j++) {
            double t = at + j * loop - phase;
            double skipped = jmax(0.,-t);
            t = jmax(0.,t);
            if (t >= l.length() - 1.e-8)
              break;
            double trans=std::exp2(keyShift/12.);
            double sourceLength=sampleSettings?sampleSettings->length()/trans:
                                midi?len:item.data->getNumSamples()/rate;
            double duration = sampleSettings&&(sampleSettings->sampleLoop||settings.arp||settings.gate!=1)?
              jmin(l.length()-t,jmax(0.,len-skipped)):jmin(l.length() - t,sourceLength-skipped);
            if (duration<=1.e-8) continue;
            ch.hits.push_back({item.data, rate, l.start + t, duration,
                               float(vel / 127.) * float(sample.getProperty("volume", 1.)),
                               jlimit(-1.f,1.f,float(sample.getProperty("pan",0.))+(layered?float(source["pan"]):0.f)), key,
                               jlimit(1, 127, int(vel * double(sample.getProperty("volume", 1.)))),
                               midi ? sample["instrument"].toString() :
                               sample["sourceStrip"].toString().isNotEmpty()?sample["sourceStrip"].toString():sample["dest"].toString(),jlimit(0,19,int(note["technique"])),jlimit(0,2,int(note["stroke"]))});
          auto& h=ch.hits.back();h.skip=skipped;h.gate=len;
          h.pan=jlimit(-1.f,1.f,h.pan+trigger.pan);
          h.sampleSettings=sampleSettings;
          if(trigger.echo&&sampleSettings&&(settings.echoX!=0||settings.echoY!=0)){
            h.sampleSettings=std::make_shared<Lane>(*sampleSettings);
            h.sampleSettings->sampler.levelModX+=settings.echoX;
            h.sampleSettings->sampler.levelModY+=settings.echoY;
          }
            if(sampleSettings)h.audio=sampleSettings->data;
            if(sampleSettings)h.skip+=sampleSettings->offset/trans;
            h.range=jlimit(1,24,int(note.getProperty("bendLimit",2)));
            h.delta=jlimit(-h.range,h.range,int(note["delta"]));h.shape=int(note["shape"]);
            h.span=spb*double(note["span"]);
            if(sampleSettings&&sampleSettings->sampleLoop&&sourceLength>1.e-6&&duration>sourceLength-skipped){
              auto prototype=h;double done=sourceLength-skipped;
              ch.hits.back().length=done;
              for(int loopIndex=1;done<duration-1.e-8&&loopIndex<1024;++loopIndex){
                auto part=prototype;part.start+=done;part.skip=sampleSettings->offset/trans;
                part.length=jmin(sourceLength,duration-done);
                if(sampleSettings->samplePingPong&&loopIndex%2){
                  auto rev=std::make_shared<Lane>(*sampleSettings);rev->reverse=!rev->reverse;part.sampleSettings=rev;
                }
                ch.hits.push_back(part);done+=part.length;
              }
            }
            if (layer.data) {
              auto hit = ch.hits.back();
              hit.audio = layer.data;
              hit.sampleSettings.reset();
              hit.rate = layer.rate * std::exp2((key - base) / 12.);
              hit.length = jmin(l.length() - t, layer.data->getNumSamples() / hit.rate - skipped);
              hit.gain *= .7f;
              ch.hits.push_back(hit);
            }
          }
          }
        }
      }
      }
    };
    for (auto &c : channels)
      if (c->lane.trim > 0 && c->lane.pattern.isNotEmpty())
        schedule(*c, c->lane);
    if (!song.clips.empty()) {
      auto &dry = *channels.emplace_back(std::make_unique<Channel>());
      dry.work.setSize(2, 512);
      dry.midi.ensureSize(65536);
      dry.audible = !solo;
      // Schedule adjacent slices as one run. A held note or drum tail must not restart.
      std::vector<Instance> runs;
      std::map<String,size_t> last;
      for (auto c : song.clips) {
        if (c.muted||!audibleRow(c.track)) continue;
        c.duration=song.length(c);
        if (c.cutGroup.isNotEmpty()) {
          if (auto it=last.find(c.cutGroup);it!=last.end()) {
            auto& prev=runs[it->second];
            if (prev.pattern==c.pattern && prev.output==c.output && std::abs(prev.start+prev.duration-c.start)<1.e-8
                && std::abs((c.phaseBeats-prev.phaseBeats)*spb-prev.duration)<1.e-8) {
              prev.duration+=c.duration; continue;
            }
          }
          last[c.cutGroup]=runs.size();
        }
        runs.push_back(c);
      }
      for (auto& c:runs) {
        Lane l;
        l.pattern=c.pattern; l.start=c.start; l.trim=c.duration;
        auto first=dry.hits.size();
        schedule(dry,l,c.phaseBeats*spb);
        if(c.output.isNotEmpty())for(auto k=first;k<dry.hits.size();++k)
          if(dry.hits[k].audio)dry.hits[k].dest=c.output=="MASTER"?String():c.output;
      }
    }
    for (auto &ch : channels)
      std::erase_if(ch->hits, [&](Hit &h) {
        if (h.dest.isEmpty())
          return false;
        int ix = index(h.dest);
        if (ix < 0 || channels[ix].get() == ch.get())
          return false;
        h.dest.clear();
        channels[ix]->hits.push_back(h);
        return true;
      });
    for(int j=0;j<int(channels.size());j++){
      int src=index(channels[j]->lane.keySource);
      if(src>=0&&src!=j)channels[j]->key=src;
    }
    // Split KKD has two distinct stages. Its MIDI generator precedes every
    // return, while its stereo inserts and fader follow their compensated sum.
    drumSources.clear();
    for(auto& ptr:channels){
      auto& c=*ptr;auto& l=c.lane;
      if(l.kind!="return"||l.parent.isEmpty())continue;
      int host=index(l.parent);if(host<0||channels[host].get()==ptr.get())continue;
      auto& bus=*channels[host];auto& rack=*bus.lane.rack;
      if(!rack.split||bus.lane.printed||rack.slots.empty()||rack.slots.front()->desc.name!="KingKDrums")continue;
      if(!bus.drumBus)drumSources.push_back(host);
      bus.drumBus=true;c.kitSource=host;
      if(l.bus.isEmpty())l.bus=l.parent;
      if(l.bus==l.parent){
        c.audible=!l.mute&&!bus.lane.mute&&(!solo||l.solo||bus.lane.solo);
        if(l.solo&&!l.mute)bus.audible=!bus.lane.mute;
      }
    }
    // Build a stable topological order off the audio thread. Drop invalid cycles in imported projects.
    std::vector<int> state(channels.size());
    std::function<void(int)> visit = [&](int i) {
      if (state[i])
        return;
      state[i] = 1;
      auto &c = *channels[i];
      auto &l = c.lane;
      auto destination = [&](String id) {
        int ix = index(id);
        if (ix < 0 || state[ix] == 1)
          return -1;
        auto kind = channels[ix]->lane.kind;
        if (ix!=c.kitSource && kind != "strip" && kind != "bus" && kind != "audio")
          return -1;
        visit(ix);
        return ix;
      };
      for(int j=0;j<int(channels.size());++j)if(channels[j]->key==i){
        if(state[j]==1)channels[j]->key=-1;else visit(j);
      }
      c.bus = destination(l.bus);
      c.send = c.kitSource>=0&&l.send==l.bus?-1:destination(l.send);

      for (int j = 0; j < int(channels.size()); ++j)
        if (!state[j] && channels[j]->kitSource<0 && channels[j]->lane.kind == "return" && channels[j]->lane.parent == l.rack->id) {
          channels[j]->parent = i;
          visit(j);
        }
      state[i] = 2;
      order.push_back(i);
    };
    for (int i = int(channels.size()); --i >= 0;)
      if (channels[i]->lane.kind != "return")
        visit(i);
    for (int i = int(channels.size()); --i >= 0;)
      visit(i);
    // A soloed KKD return still passes through the hidden kit bus and its
    // stereo destination. Keep those downstream stages audible without
    // unmuting sibling returns or bypassing explicit mutes.
    if(solo){
      std::vector<bool> visited(channels.size(),false);
      std::function<void(int)> feedSolo=[&](int i){
        if(!isPositiveAndBelow(i,int(channels.size()))||visited[i])return;
        visited[i]=true;
        auto& c=*channels[i];
        if(c.lane.mute)return;
        c.audible=true;
        feedSolo(c.bus);
        if(c.lane.wet!=0)feedSolo(c.send);
      };
      for(int i=0;i<int(channels.size());++i)
        if(channels[i]->lane.solo&&!channels[i]->lane.mute)feedSolo(i);
    }
      // Schedule independent routing groups on the same worker pool. A group
      // owns its inputs and destination exclusively. Shared buses, sidechains,
      // drum sources and unrecognized processors stay on the serial path.
    stems.clear();
    stemInputs.clear();
    stemInputs.resize(channels.size());
    for(int i:order){
      auto& c=*channels[i];auto& slots=c.lane.rack->slots;
        if(c.parent>=0||c.bus>=0||c.send>=0||c.key>=0||c.kitSource>=0||c.drumBus||
           std::find(drumSources.begin(),drumSources.end(),i)!=drumSources.end()||
           !std::all_of(slots.begin(),slots.end(),known))continue;
      auto& inputs=stemInputs[i];
      bool safe=true;
      for(int j:order){
        auto& src=*channels[j];
        if(src.bus!=i&&src.send!=i&&src.key!=i&&src.parent!=i&&src.kitSource!=i)continue;
        if(src.bus!=i||src.send>=0||src.key>=0||src.parent>=0||src.kitSource>=0||src.drumBus||
             src.drumBus||std::find(drumSources.begin(),drumSources.end(),j)!=drumSources.end()||
             !std::all_of(src.lane.rack->slots.begin(),src.lane.rack->slots.end(),known)){
          safe=false;break;
        }
        for(auto& other:channels)
          if(other->bus==j||other->send==j||other->key==j||other->parent==j||other->kitSource==j){safe=false;break;}
        if(!safe)break;
        inputs.push_back(j);
      }
        if(!safe||(!c.lane.data&&!c.lane.printed&&!c.player&&c.hits.empty()&&slots.empty()&&inputs.empty())){
          inputs.clear();continue;
        }
      c.independent=true;
      for(int j:inputs)channels[j]->independent=true;
      stems.push_back(i);
    }
    scheduled.resize(stems.size());
    for(int i=0;i<int(channels.size());i++){
      auto& ch=*channels[i];
      bool pitch=std::any_of(ch.curves.begin(),ch.curves.end(),[](auto& e){return e.kind==6&&!e.mute;});
      bool input=std::any_of(channels.begin(),channels.end(),[&](auto& c){return c->bus==i||c->send==i;});
      if(pitch&&input&&!ch.lane.printed)ch.routedPitch=std::make_unique<RoutedPitch>();
      if(ch.lane.printed&&(pitch||!tempo.segments.empty())){
        auto& frozen=*(ch.automatedPrint=std::make_unique<Lane>());
        frozen.data=ch.lane.printed;frozen.rate=ch.lane.printRate;
        frozen.trim=frozen.data->getNumSamples()/frozen.rate;
        frozen.clipGain=Decibels::gainToDecibels(16.f);
      }
      const Lane& source=ch.automatedPrint?*ch.automatedPrint:ch.lane;
      if(source.data&&(!tempo.segments.empty()||(pitch&&!ch.routedPitch))){
        size_t key=std::hash<const void*>{}(source.data.get());
        auto hash=[&](auto value){size_t v=std::hash<decltype(value)>{}(value);key^=v+size_t(0x9e3779b9)+(key<<6)+(key>>2);};
        for(double v:{source.start,source.rate,source.offset,source.length(),source.cutHead,source.cutTail,
                      source.edit.speed,source.edit.stretch,source.edit.pitch,source.edit.balance,source.edit.width,
                      source.edit.trem,source.edit.autoPan,source.edit.hz,source.fadeIn,source.fadeOut,
                      source.fadeLead,source.fadeTrail,source.attack,source.decay,source.sustain,source.release,
                      double(source.clipGain)})hash(v);
        hash(source.reverse);hash(source.edit.bypass);hash(source.edit.rateStretch);hash(source.edit.invert);
        hash(source.edit.normal);hash(source.edit.sync);hash(source.sampleAdsr);
        for(auto& seg:tempo.segments)for(double v:{seg.a,seg.b,seg.r,seg.s,seg.v,seg.w})hash(v);
        if(!ch.routedPitch)for(auto& e:ch.curves)if(e.kind==6){
          hash(e.start);hash(e.duration);hash(e.curve);hash(e.mute);
          for(auto pt:e.points){hash(pt.x);hash(pt.y);}
        }
        ch.stretchKey=key;
        if(current&&i<int(current->channels.size())){
          auto& old=*current->channels[i];
          if(old.stretchKey==key)ch.stretched=old.stretched;
        }
        if(!ch.stretched)ch.stretched=StretchRender::make(source,tempo,ch.curves,!ch.routedPitch);
      }
    }
    for(auto& ch:channels){
      if(!tempo.segments.empty())for(auto& h:ch->hits){
        double endAt=h.start+h.length;
        h.start=tempo.realAt(h.start);
        if(!h.audio)h.length=tempo.realAt(endAt)-h.start;
      }
      // No-bleeding modes release the previous hit at the next trigger
      // of the same sampler. Other modes leave overlapping voices intact.
      std::map<const Lane*,std::vector<size_t>> voices;
      for(size_t j=0;j<ch->hits.size();++j){
        auto& h=ch->hits[j];
        if(h.sampleSettings&&h.sampleSettings->sampleDeclickMode>=0&&h.sampleSettings->sampleDeclickMode<=1)
          voices[h.sampleSettings.get()].push_back(j);
      }
      for(auto& entry:voices){
        auto& ids=entry.second;
        std::stable_sort(ids.begin(),ids.end(),[&](size_t a,size_t b){return ch->hits[a].start<ch->hits[b].start;});
        for(size_t j=1;j<ids.size();++j){auto& prev=ch->hits[ids[j-1]];
          prev.length=jmin(prev.length,jmax(0.,ch->hits[ids[j]].start-prev.start));}
      }
      // Apply optional sampler voice limits, cut groups and legato glide.
      std::vector<size_t> advancedHits;
      for(size_t i=0;i<ch->hits.size();++i)if(ch->hits[i].sampleSettings){
        const auto& s=ch->hits[i].sampleSettings->sampler;
        if(s.mono||s.cutSelf||s.cut||s.cutBy||s.voices||s.porta||s.arpSlide)advancedHits.push_back(i);
      }
      std::stable_sort(advancedHits.begin(),advancedHits.end(),[&](size_t a,size_t b){return ch->hits[a].start<ch->hits[b].start;});
      for(size_t j=0;j<advancedHits.size();++j){
        auto& next=ch->hits[advancedHits[j]];auto& ns=next.sampleSettings->sampler;
        int active=0;Hit* previous=nullptr;
        for(size_t k=j;k-->0;){
          auto& prev=ch->hits[advancedHits[k]];auto& ps=prev.sampleSettings->sampler;
          bool same=prev.sampleSettings==next.sampleSettings;
          if(same&&!previous)previous=&prev;
          if(prev.start+prev.length<=next.start)continue;
          bool cut=(same&&(ns.mono||ns.cutSelf))||(ns.cut>0&&ps.cutBy==ns.cut);
          if(same&&ns.voices>0&&++active>=ns.voices)cut=true;
          if(cut)prev.length=jmax(0.,next.start-prev.start);
        }
        if(previous&&(ns.porta||ns.arpSlide)&&ns.slide>0&&
           (ns.fullPorta||previous->start+previous->length>=next.start)){
          next.glide=previous->pitch-next.pitch;next.glideTime=ns.slide;
        }
      }
      ch->indexHits();
    }
    std::reverse(order.begin(), order.end());
    timing();
    // Only never-fed, unconnected, empty strips may sleep. Runtime inputs wake
    // them permanently until the next graph publication, preserving DSP tails.
    for(int i=0;i<int(channels.size());++i){
      auto& c=*channels[i];auto& l=c.lane;
      bool connected=std::any_of(channels.begin(),channels.end(),[i](auto& p){
        return p->bus==i||p->send==i||p->parent==i||p->key==i||p->kitSource==i;
      });
      c.idleCandidate=!connected&&l.kind=="strip"&&!l.data&&!l.printed&&!l.sound.valid()
        &&l.pattern.isEmpty()&&l.rack->slots.empty()&&c.hits.empty()&&c.curves.empty()
        &&c.bus<0&&c.send<0&&c.parent<0&&c.key<0&&c.kitSource<0
        &&c.time.master.memory.getNumSamples()==0;
    }
  }
  void preparePitch(double sr){
    for(auto& c:channels)if(c->routedPitch)c->routedPitch->prepare(sr);
    if(latencyChanged())timing();
  }
  void prepare(double sr) {
    preparePitch(sr);
    movedGuard.setup(movedSettings,sr);movedGuard.clear();
    if(masterSpace)masterSpace->lane.rack->prepare(sr);
    for (auto &c : channels){
      c->lane.rack->prepare(sr);
      c->room.prepare(sr,c->lane.crown.room);
    }
    if(latencyChanged())timing();
  }
  static void mix(Buffer &b, Audio &data, double rate, double at, double len, double skip, float g,
                  float pan, double pos, double sr, int n, Lane *lane = nullptr, double tempo = 120,
                  const std::vector<Envelope>* curves = nullptr,bool sourcePitch=true,int noteKey=60,double gate=-1,
                  double glide=0,double glideTime=0) {
    if (!data || pos + n / sr <= at || pos >= at + len)
      return;
    int first = jlimit(0, n, int(std::ceil((at - pos) * sr - 1.e-6)));
    const auto* clip=lane;
    auto clipVolume=[&](double time){
      if(curves&&clip)for(auto& e:*curves)
        if(e.kind==4&&!e.mute&&time>=e.start&&time<e.start+e.duration)
          return Decibels::decibelsToGain(float(-60.+84.*e.value(time))-(clip->edit.bypass?0.f:clip->clipGain));
      return 1.f;
    };
    if (lane && !lane->edit.bypass) {
      const auto &a = lane->edit;
      double stride = lane->ratio(), basePitch = (a.rateStretch ? stride : a.speed) * std::exp2(a.pitch / 12.),
             omega = MathConstants<double>::twoPi * a.hz * (a.sync ? tempo / 60 : 1);
      double head=lane->cutHead, tail=lane->cutTail;
      double begin=jmax(0.,skip-(lane->reverse?tail:head)*stride);
      double end = jmin(double(data->getNumSamples()), (begin + (len+head+tail) * stride) * rate);
      float level = g * (a.invert ? -1 : 1) *
                    (a.normal && lane->sourcePeak > 1.e-8f ? .98f / lane->sourcePeak : 1.f);
      for (int i = first; i < n; i++) {
        double t = jmax(0., pos - at + i / sr);
        if (t >= len - 1.e-6 / sr)
          break;
        double mod = (a.trem || a.autoPan) ? std::sin(omega * (t+head)) : 0;
        const auto& s=lane->sampler;
        auto target=[&](int k){
          const auto& m=s.mods[k];
          if(!m.active())return 0.;
          double v=m.value(t,gate>=0?gate:len,pos+i/sr,tempo);
          return m.envelope?2.*v-1.:v-1.;
        };
        double tracking=(noteKey-s.mid)/60.;
        double bal = jlimit(-1., 1., a.balance + a.autoPan * mod+target(0)+s.trackPan*tracking);
        double gain = level * (1 - a.trem * (1 - mod) * .5);
        gain *= lane->envelope(t)*clipVolume(pos+i/sr);
        if(s.mods[1].active())gain*=jmax(0.,s.mods[1].value(t,gate>=0?gate:len,pos+i/sr,tempo));
        double pitch=basePitch;
        if(glide!=0&&glideTime>0&&t<glideTime)pitch*=std::exp2(glide*(1-t/glideTime)/12.);
        if(s.mods[4].active())pitch*=std::exp2(target(4));
        double fx=target(2)+s.levelModX+s.trackX*tracking;
        double fy=target(3)+s.levelModY+s.trackY*tracking;
        if(sourcePitch&&curves)for(auto& e:*curves)if(e.kind==6&&!e.mute&&pos+i/sr>=e.start&&pos+i/sr<e.start+e.duration)
          pitch=basePitch*std::exp2((e.value(pos+i/sr)-.5)*4);
        double local = std::fmod(t+head, .04),
               weight =
                   pitch == stride ? 1 : .5 + .5 * std::cos(MathConstants<double>::pi * local / .04);
        auto sample = [&](int c, double delta) {
          double u = (t+head) * stride + delta * (pitch - stride);
          double x = lane->reverse ? end - 1 - u * rate : (begin + u) * rate;
          if (x < begin * rate || x >= end)
            return 0.;
          int j = int(x);
          auto p = data->getReadPointer(jmin(c, data->getNumChannels() - 1));
          auto interp=[&](const float* q){return double(q[j]+(q[j+1<end?j+1:j]-q[j])*(x-j));};
          double value=interp(p);
          if((fx!=0||fy!=0)&&lane->modFilters[0]&&lane->modFilters[1]&&
             lane->modFilters[0]->getNumSamples()==data->getNumSamples()&&
             lane->modFilters[1]->getNumSamples()==data->getNumSamples()){
            int c0=jmin(c,lane->modFilters[0]->getNumChannels()-1),c1=jmin(c,lane->modFilters[1]->getNumChannels()-1);
            double low=interp(lane->modFilters[0]->getReadPointer(c0));
            double high=interp(lane->modFilters[1]->getReadPointer(c1));
            value+=jlimit(0.,1.,-fx)* (low-value)+jlimit(0.,1.,fx)*(high-value);
            value+=jlimit(-1.,1.,fy)*(high-low)*.5;
          }
          return value;
        };
        auto voice = [&](int c) {
          if (pitch == stride)
            return sample(c, 0);
          return weight * sample(c, local) + (1 - weight) * sample(c, local - .04);
        };
        double left = voice(0), right = voice(1), mid = (left + right) * .5,
               side = (left - right) * a.width * .5;
        b.addSample(0, i, float((mid + side) * gain * jmin(1., 1 - bal)));
        b.addSample(1, i, float((mid - side) * gain * jmin(1., 1 + bal)));
      }
      return;
    }
    if (lane) {
      g = 1;
      lane = nullptr;
    }
    for (int i = first; i < n; i++) {
      double t = jmax(0., pos - at + i / sr);
      if (t >= len)
        break;
      double x = (t + skip) * rate;
      if (lane && lane->reverse)
        x = (skip + len - t) * rate - 1;
      if (x < 0 || x >= data->getNumSamples())
        continue;
      int j = int(x);
      float f = float(x - j), gain = g;
      gain *= clipVolume(pos+i/sr);
      if (lane) {
        if (lane->fadeIn > t)
          gain *= float(t / lane->fadeIn);
        if (lane->fadeOut > len - t)
          gain *= float((len - t) / lane->fadeOut);
      }
      for (int c = 0; c < 2; c++) {
        auto p = data->getReadPointer(jmin(c, data->getNumChannels() - 1));
        b.addSample(c, i,
                    (p[j] + (p[jmin(j + 1, data->getNumSamples() - 1)] - p[j]) * f) * gain *
                        jmin(1.f, 1 + (c ? pan : -pan)));
      }
    }
  }
  static void mixHit(Buffer& out,const Hit& h,double pos,double sr,int n,const std::vector<Envelope>& curves,double bpm){
    bool active=false;
    for(auto& e:curves)if(e.kind==6&&!e.mute&&pos+n/sr>e.start&&pos<e.start+e.duration){active=true;break;}
    if(!active){
      auto data=h.audio;
      mix(out,data,h.rate,h.start,h.length,h.skip,h.gain,h.pan,pos,sr,n,h.sampleSettings.get(),bpm,nullptr,true,h.pitch,h.gate,h.glide,h.glideTime);return;
    }
    if(!h.audio)return;
    if(h.sampleSettings&&!h.sampleSettings->edit.bypass){
      auto data=h.audio;
      mix(out,data,h.rate,h.start,h.length,h.skip,h.gain,h.pan,pos,sr,n,h.sampleSettings.get(),bpm,&curves,true,h.pitch,h.gate,h.glide,h.glideTime);return;
    }
    auto& data=*h.audio;
    int first=jlimit(0,n,int(std::ceil((h.start-pos)*sr-1.e-6)));
    for(int i=first;i<n;i++){
      double r=pos+i/sr,t=r-h.start;if(t>=h.length)break;
      double shift=0;
      for(auto& e:curves)if(e.kind==6&&!e.mute&&r>=e.start&&r<e.start+e.duration)shift=(e.value(r)-.5)*48;
      double ratio=std::exp2(shift/12),phase=std::fmod(jmax(0.,r),.04);
      double p1=phase,p2=phase<.02?phase+.02:phase-.02;
      double weight=.5-.5*std::cos(MathConstants<double>::twoPi*phase/.04);
      auto sample=[&](int c,double delta){
        double x=(t+h.skip+delta*(ratio-1))*h.rate;
        if(x<0||x>=data.getNumSamples())return 0.;
        int k=int(x);auto* p=data.getReadPointer(jmin(c,data.getNumChannels()-1));
        return double(p[k]+(p[jmin(k+1,data.getNumSamples()-1)]-p[k])*(x-k));
      };
      for(int c=0;c<2;c++){
        double v=std::abs(shift)<1.e-10?sample(c,0):weight*sample(c,p1)+(1-weight)*sample(c,p2);
        out.addSample(c,i,float(v*h.gain*jmin(1.f,1+(c?h.pan:-h.pan))));
      }
    }
  }
  static void mixClip(Buffer& out,Lane& l,double pos,double sr,int n,double bpm,
                      const std::vector<Envelope>& curves,const TempoMap& clock,bool sourcePitch=true,bool clipGainAutomation=true){
    RtScope timing(RtStages::stem);
    const bool pitchAuto=sourcePitch&&std::any_of(curves.begin(),curves.end(),[](auto& e){return e.kind==6&&!e.mute;});
    // Common stem clips need only the original linear interpolation. Keep the
    // general path for every edit, modulation, envelope or tempo transformation.
    const auto& params=l.edit;const auto& sm=l.sampler;
    bool plain=l.data&&!params.bypass&&params.speed==1&&params.stretch==1&&params.pitch==0&&params.width==1&&params.balance==0
      &&params.trem==0&&params.autoPan==0&&!params.invert&&!params.normal&&!l.reverse&&!l.sampleAdsr
      &&l.fadeIn==0&&l.fadeOut==0&&l.cutHead==0&&l.cutTail==0&&sm.levelModX==0&&sm.levelModY==0
      &&sm.trackPan==0&&sm.trackX==0&&sm.trackY==0&&clock.segments.empty()&&!pitchAuto&&clipGainAutomation;
    if(plain){
      for(auto& m:sm.mods)if(m.active())plain=false;
      if(clipGainAutomation)for(auto& e:curves)if(e.kind==4&&!e.mute)plain=false;
    }
    if(plain){
      if(pos+n/sr<=l.start||pos>=l.start+l.length())return;
      const int first=jlimit(0,n,int(std::ceil((l.start-pos)*sr-1.e-6)));
      const double begin=jmax(0.,l.offset),len=l.length();
      const double end=jmin(double(l.data->getNumSamples()),(begin+len)*l.rate);
      const float gain=Decibels::decibelsToGain(l.clipGain);
      const float* src[2]={l.data->getReadPointer(0),l.data->getReadPointer(jmin(1,l.data->getNumChannels()-1))};
      auto* left=out.getWritePointer(0);auto* right=out.getWritePointer(1);
      for(int i=first;i<n;++i){
        double t=jmax(0.,pos-l.start+i/sr);if(t>=len-1.e-6/sr)break;
        double x=(begin+t)*l.rate;if(x<begin*l.rate||x>=end)continue;
        int j=int(x),next=j+1<end?j+1:j;double f=x-j;
        double l0=src[0][j]+(src[0][next]-src[0][j])*f;
        double r0=src[1][j]+(src[1][next]-src[1][j])*f;
        double mid=(l0+r0)*.5,side=(l0-r0)*.5;
        left[i]+=float((mid+side)*gain);right[i]+=float((mid-side)*gain);
      }
      return;
    }
    if(clipGainAutomation&&clock.segments.empty()&&(!pitchAuto||!l.edit.bypass)){
      mix(out,l.data,l.rate,l.start,l.length(),l.offset,Decibels::decibelsToGain(l.clipGain),0,pos,sr,n,&l,bpm,&curves,sourcePitch);
      return;
    }
    if(!l.data)return;
    const auto& data=*l.data;
    const auto a=l.edit.bypass?ClipParams{}:l.edit;
    double stride=l.ratio(),head=l.cutHead,tail=l.cutTail;
    double begin=jmax(0.,l.offset-(l.reverse?tail:head)*stride);
    double end=jmin(double(data.getNumSamples()),(begin+(l.length()+head+tail)*stride)*l.rate);
    double realStart=clock.realAt(l.start),realEnd=clock.realAt(l.start+l.length());
    if(pos+n/sr<=realStart||pos>=realEnd)return;
    float level=Decibels::decibelsToGain(l.clipGain)*(a.invert?-1:1)*
      (a.normal&&l.sourcePeak>1.e-8f?.98f/l.sourcePeak:1.f);
    // Tempo inverse at each grain origin is constant throughout that grain.
    double cycle=-1,anchor1=0,anchor2=0,anchor3=0;
    const double nominalBegin=clock.nominalAt(pos),nominalEnd=clock.nominalAt(pos+n/sr);
    for(int i=0;i<n;i++){
      double r=pos+i/sr;if(r<realStart||r>=realEnd)continue;
      double t=nominalBegin+(nominalEnd-nominalBegin)*i/n-l.start,shift=0;
      if(pitchAuto)for(auto& e:curves)if(e.kind==6&&!e.mute&&r>=e.start&&r<e.start+e.duration)shift=(e.value(r)-.5)*48;
      double pitch=(a.rateStretch?stride:a.speed)*std::exp2((a.pitch+shift)/12.);
      double mod=(a.trem||a.autoPan)?std::sin(MathConstants<double>::twoPi*a.hz*(a.sync?clock.bpmAt(r)/60:1)*(t+head)):0;
      double bal=jlimit(-1.,1.,a.balance+a.autoPan*mod);
      double gain=level*(1-a.trem*(1-mod)*.5)*l.envelope(t);
      if(clipGainAutomation)for(auto& e:curves)if(e.kind==4&&!e.mute&&r>=e.start&&r<e.start+e.duration){
        gain*=Decibels::decibelsToGain(-60.+84.*e.value(r)-(l.edit.bypass?0.f:l.clipGain));
        break;
      }
      // Two overlapping Hann grains keep the source pitch independent of clock speed.
      double phase=std::fmod(jmax(0.,r),.04);
      auto sample=[&](int c,double u){
        double x=l.reverse?end-1-u*l.rate:(begin+u)*l.rate;
        if(x<begin*l.rate||x>=end||x<0||x>=data.getNumSamples())return 0.;
        int k=int(x);auto* p=data.getReadPointer(jmin(c,data.getNumChannels()-1));
        return double(p[k]+(p[jmin(k+1,data.getNumSamples()-1)]-p[k])*(x-k));
      };
      auto voice=[&](int c){
        if(clock.segments.empty()&&std::abs(pitch-stride)<1.e-10)return sample(c,(t+head)*stride);
        double p1=phase,p2=phase<.02?phase+.02:phase-.02;
        double w=.5-.5*std::cos(MathConstants<double>::twoPi*phase/.04);
        double origin=r-phase;
        if(std::abs(origin-cycle)>1.e-9){
          cycle=origin;
          anchor1=clock.nominalAt(origin);
          anchor2=clock.nominalAt(origin-.02);
          anchor3=clock.nominalAt(origin+.02);
        }
        double u1=(anchor1-l.start+head)*stride+p1*pitch;
        double u2=((phase<.02?anchor2:anchor3)-l.start+head)*stride+p2*pitch;
        return w*sample(c,u1)+(1-w)*sample(c,u2);
      };
      double left=voice(0),right=voice(1),mid=(left+right)*.5,side=(left-right)*a.width*.5;
      out.addSample(0,i,float((mid+side)*gain*jmin(1.,1-bal)));
      out.addSample(1,i,float((mid-side)*gain*jmin(1.,1+bal)));
    }
  }
  void render(Buffer &sum, double pos, double sr, double bpm, int n, bool play, int armed,
              const float *inL, const float *inR, bool listen, int stem = -1, int live = -1,
              MidiBuffer *keys = nullptr, Buffer *played = nullptr, int output = -1,
              int panicStrip = -1,std::vector<LayerPart>* parts=nullptr, bool loopWrapped=false, bool premaster=false) {
    sum.clear();spaceTail=false;
    const bool cachedSum=offline&&offline->useStereo&&offline->stereo.read;
    if(!cachedSum)for (auto &c : channels){c->work.clear(0,n);c->time.arrivals.clear(0,n);}
    if(parts&&keys)for(auto& part:*parts)if(part.sample){
      auto& dst=isPositiveAndBelow(part.target,int(channels.size()))?channels[part.target]->work:sum;
      part.process(*keys,nullptr,dst,sr,n);
    }
    if (played) {
      auto &dst = isPositiveAndBelow(output, int(channels.size())) ? channels[output]->work : sum;
      for (int c = 0; c < 2; c++)
        dst.addFrom(c, 0, *played, c, 0, n);
    }
    const bool sumHit=offline&&offline->useStereo&&offline->stereo.fetch(sum,offline->offset,n);
    auto processLane=[&](int id,bool kitOnly=false){
      auto &ch = *channels[id];ch.hasTail=false;
      auto &l = ch.lane;
      auto &rack = *l.rack;
      if(ch.idleCandidate&&!ch.everFed&&ch.time.master.memory.getNumSamples()==0){
        bool fed=(listen&&id==armed)||id==live||id==panicStrip||(played&&id==output);
        if(parts)for(auto& p:*parts)fed|=p.target==id;
        if(fed)ch.everFed=true;
        else if(!offline&&!measure&&!captureDry&&stem<0){
          for(auto& v:rack.stereo)v.store(v.load(std::memory_order_relaxed)*.94f,std::memory_order_relaxed);
          rack.peak.store(rack.peak.load(std::memory_order_relaxed)*.95f,std::memory_order_relaxed);
          return;
        }
      }
      auto &b = ch.work;
      auto &midi = ch.midi;
      midi.clear();
      if(releaseAtEnd)for(auto& h:ch.hits)if(!h.audio&&h.start<pos&&h.start+h.length>=pos)
        midi.addEvent(MidiMessage::noteOff(h.technique<=15?1+h.technique:1,h.pitch),0);
      auto& timingState=ch.time;
      float peak=0;
      if(!offline||!offline->output[id].fetch(b,offline->offset,n)){
      if(l.printed){
        b.clear();
        if(play){
          const double length=l.printed->getNumSamples()/l.printRate;
          if(ch.stretched){TempoMap linear;mixClip(b,*ch.stretched,pos,sr,n,bpm,ch.curves,linear,false,false);}
          else if(ch.automatedPrint)mixClip(b,*ch.automatedPrint,pos,sr,n,bpm,ch.curves,tempo,true,false);
          else mix(b,l.printed,l.printRate,0,length,0,16,0,pos,sr,n);
        }
        timingState.local.process(b,n,reset);
      }else{
      auto* detector=ch.key<0?nullptr:&timingState.key;
      if(ch.drumBus||!offline||!offline->source[id].fetch(b,offline->offset,n)){
      if(!ch.drumBus||kitOnly){
      if (id == panicStrip||ch.releaseLayer) {
        ch.releaseLayer=false;
        midi.addEvent(MidiMessage::controllerEvent(1, 64, 0), 0);
        midi.addEvent(MidiMessage::allSoundOff(1), 0);
      }
      // KKD's one-shot samples do not need note release at a loop wrap.
      // Its All Notes Off handler clears all drum and cymbal voices.
      const bool drumTail = loopWrapped && !rack.slots.empty()
                         && rack.slots.front()->desc.isInstrument
                         && rack.slots.front()->desc.name=="KingKDrums";
      if (reset && !drumTail) {
        midi.addEvent(MidiMessage::allNotesOff(1), 0);
        if(!rack.slots.empty()&&rack.slots.front()->crownStrings())
          for(int channel=2;channel<=16;++channel)midi.addEvent(MidiMessage::allNotesOff(channel),0);
      }
      const int source=ch.kitSource>=0?ch.kitSource:ch.parent;
      if (source >= 0 && l.pair > 0 && l.pair < 512) {
        auto &parent = channels[source]->work;
        if (l.pair * 2 + 1 < parent.getNumChannels())
          for (int c = 0; c < 2; c++)
            b.copyFrom(c, 0, parent, 2 * l.pair + c, 0, n);
      }
      if(auditSignals&&ch.kitSource>=0)ch.auditIncoming=jmax(ch.auditIncoming,b.getMagnitude(0,n));
      if (play) {
        if(ch.stretched){TempoMap linear;mixClip(b,*ch.stretched,pos,sr,n,bpm,ch.curves,linear,false);}
        else mixClip(b,l,pos,sr,n,bpm,ch.curves,tempo,!ch.routedPitch);
        const bool nativeStrings=ch.player&&ch.player->strings;
        const bool usePerformance=nativeStrings||(!rack.slots.empty()&&rack.slots.front()->crownStrings());
        const double beginWindow=pos-1./sr,endWindow=pos+(n+1.)/sr;
        for(size_t hi=0;hi<ch.hits.size();++hi){
          if(hi%32==0&&hi/32<ch.hitRanges.size()){
            auto range=ch.hitRanges[hi/32];
            if(range.end<beginWindow||range.start>endWindow){hi+=31;continue;}
          }
          auto& hit=ch.hits[hi];
          if(hit.start>endWindow||hit.start+hit.length<beginWindow)continue;
          if (hit.audio)
            if(ch.routedPitch)mixHit(b,hit,pos,sr,n,{},tempo.bpmAt(pos));
            else mixHit(b,hit,pos,sr,n,ch.curves,tempo.bpmAt(pos));
          else {
            auto on = int64(std::llround((hit.start - pos) * sr)),
                 off = int64(std::llround((hit.start + hit.length - pos) * sr));
            // Resume held pitched notes at the new transport location, without
            // replaying drum attacks or re-triggering on ordinary graph edits.
            if(chase&&reset&&on<0&&off>0&&(ch.player||(!rack.slots.empty()&&
               rack.slots.front()->desc.isInstrument&&rack.slots.front()->desc.name!="KingKDrums"))){
              auto held=hit;held.skip+=double(-on)/sr;on=0;
              held.express(midi,ch.player!=nullptr,on,off,n,sr);
            }else hit.express(midi,ch.player!=nullptr,on,off,n,sr);
            if(on>=0&&on<n&&usePerformance&&hit.technique>15)
              midi.addEvent(MidiMessage::controllerEvent(1,117,hit.technique),int(on));
            if (on >= 0 && on < n && usePerformance&&hit.stroke)
              midi.addEvent(MidiMessage::controllerEvent(1,119,hit.stroke),int(on));
            if (on >= 0 && on < n)
              midi.addEvent(MidiMessage::noteOn(usePerformance&&hit.technique<=15?1+hit.technique:1, hit.pitch, uint8(hit.velocity)), int(on));
            if (off > 0 && off <= n)
              midi.addEvent(MidiMessage::noteOff(usePerformance&&hit.technique<=15?1+hit.technique:1, hit.pitch), int(off) - 1);
          }
        }
      }
      if(parts&&keys)for(auto& part:*parts)
        if(!part.sample&&part.target==id)part.process(*keys,&midi,b,sr,n);
      if (id == live && keys)
        midi.addEvents(*keys, 0, n, 0);
      bool pitchPresent=false;
      if(play)for(auto& e:ch.curves)if(e.kind==6&&!e.mute&&pos+n/sr>e.start&&pos<e.start+e.duration){pitchPresent=true;break;}
      const bool pitchedInstrument=ch.player||(!rack.slots.empty()&&rack.slots.front()->desc.isInstrument);
      if(pitchedInstrument&&((!ch.routedPitch&&pitchPresent)||ch.pitchActive)){
        if(ch.routedPitch)pitchPresent=false;
        if(!ch.pitchActive){
          midi.addEvent(MidiMessage::controllerEvent(1,101,0),0);
          midi.addEvent(MidiMessage::controllerEvent(1,100,0),0);
          midi.addEvent(MidiMessage::controllerEvent(1,6,24),0);
          midi.addEvent(MidiMessage::controllerEvent(1,38,0),0);
          midi.addEvent(MidiMessage::controllerEvent(1,101,127),0);
          midi.addEvent(MidiMessage::controllerEvent(1,100,127),0);
        }
        if(pitchPresent){
          for(int j=0;j<n;j+=32){
            double t=pos+j/sr,v=.5;
            for(auto& e:ch.curves)if(e.kind==6&&!e.mute&&t>=e.start&&t<e.start+e.duration)v=e.value(t);
            midi.addEvent(MidiMessage::pitchWheel(1,jlimit(0,16383,roundToInt(v*16384))),j);
          }
        }else{
          midi.addEvent(MidiMessage::pitchWheel(1,8192),0);
          midi.addEvent(MidiMessage::controllerEvent(1,101,0),0);
          midi.addEvent(MidiMessage::controllerEvent(1,100,0),0);
          midi.addEvent(MidiMessage::controllerEvent(1,6,2),0);
          midi.addEvent(MidiMessage::controllerEvent(1,101,127),0);
          midi.addEvent(MidiMessage::controllerEvent(1,100,127),0);
        }
        ch.pitchActive=pitchPresent;
      }
      if (ch.player) {
        if(auditSignals)for(auto event:midi)if(event.getMessage().isNoteOn())++ch.auditNotes;
        if(ch.player->strings)ch.player->strings->bpm=bpm;
        ch.player->process(b, midi, n, sr);
        if(auditSignals)ch.auditGenerated=jmax(ch.auditGenerated,b.getMagnitude(0,n));
        midi.clear();
      }
      if (listen && id == armed && inL && inR) {
        b.addFrom(0, 0, inL, n);
        b.addFrom(1, 0, inR, n);
      }
      if(kitOnly){
        auto& fx=*rack.slots.front();
        if(auditSignals)for(auto event:midi)if(event.getMessage().isNoteOn())++ch.auditNotes;
        if(fx.plugin&&!fx.bypass){
          fx.clock.update(pos,sr,bpm,play,beats,unit,tempo.nominalAt(pos),tempo.base);
          Buffer block(b.getArrayOfWritePointers(),b.getNumChannels(),n);
          const bool metering=fx.measure.load();
          double t=metering?Time::getMillisecondCounterHiRes():0.;
          if(metering)fx.inPeak=block.getMagnitude(0,n);
          {RtScope timing(RtStages::plugin,&fx);insertAutomation(ch,fx,block,midi,pos,sr,n);}
          if(auditSignals)ch.auditGenerated=jmax(ch.auditGenerated,block.getMagnitude(0,n));
          if(metering)fx.finishMeter(block,n,sr,Time::getMillisecondCounterHiRes()-t);
        }
        if(l.kitMainMuted){b.clear(0,0,n);b.clear(1,0,n);}
        return;
      }
      }
      timingState.local.process(b,n,reset);
      for(int c=0;c<2;c++)b.addFrom(c,0,timingState.arrivals,c,0,n);
      if(ch.routedPitch)ch.routedPitch->process(b,n,pos-double(ch.time.arrival)/sr,sr,ch.curves,reset);
      if(detector)timingState.side.feed(channels[ch.key]->work,*detector,n,reset,1,false);
      int stage=0,elapsedLatency=ch.time.arrival+(ch.routedPitch?ch.routedPitch->delay:0);
      bool dryCaptured=false;
      auto capture=[&]{
        if(!captureDry||dryCaptured)return;
        dryCaptured=true;ch.dryLatency=elapsedLatency;
        for(int c=0;c<2;++c)ch.dry.copyFrom(c,0,b,c,0,n);
        applyCurves(ch.dry,ch.curves,pos-double(ch.dryLatency)/sr,sr,n);
        for(int c=0;c<2;++c){
          float gain=ch.audible?Decibels::decibelsToGain(l.gain,-60.f)*jmin(1.f,1+(c?l.pan:-l.pan)):0;
          if(l.ramp!=0&&l.length()>0){
            auto level=[&](double t){return gain*Decibels::decibelsToGain(l.ramp*float(jlimit(0.,1.,(t-l.start)/l.length())));};
            ch.dry.applyGainRamp(c,0,n,level(pos),level(pos+n/sr));
          }else ch.dry.applyGain(c,0,n,gain);
        }
      };
      for (auto &fx : rack.slots) {
        if(!fx->desc.isInstrument)capture();
        if (auto *p = fx->plugin.get(); p && activeSlot(fx,l)&&(!ch.drumBus||fx!=rack.slots.front())) {
          if(reset&&CrownInsert::matches(fx->desc))p->reset();
          fx->clock.update(pos,sr,bpm,play,beats,unit,tempo.nominalAt(pos),tempo.base);
          int count = jmax(2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
          if (count > b.getNumChannels() || count > 30)
            continue;
          if(!fx->desc.isInstrument&&p->getBusCount(true)>1&&p->getChannelCountOfBus(true,1)>0){
            for(int sc=0;sc<p->getChannelCountOfBus(true,1);sc++){
              int off=p->getChannelIndexInProcessBlockBuffer(true,1,sc);
              if(isPositiveAndBelow(off,count)){
                if(detector)b.copyFrom(off,0,*detector,sc%2,0,n);else b.clear(off,0,n);
              }
            }
          }
          Buffer block(b.getArrayOfWritePointers(), count, n);
          const bool measuring=fx->measure.load();
          // Preserve live inputs, key feeds, automation, meters and MIDI. A tail must
          // exhaust its declared time AND decay below -160 dB for a further quiet window.
          // A transport reset sends All Notes Off to every channel. It is not
          // audio excitation for an already silent, known amp/vocal effect.
          bool gate=fx->sleepEligible&&!(listen&&id==armed)&&!detector&&ch.links.empty()&&
            (midi.isEmpty()||(reset&&midi.getNumEvents()==1&&(*midi.begin()).getMessage().isAllNotesOff()));
          if(gate&&block.getMagnitude(0,n)==0.f){
            // Nothing can be queued in the delay lines before the first excitation.
            int tailSamples=int(sr*(fx->hasSignal?(fx->desc.name=="KingKVox"?12.:3.):.25))+fx->latency();
            if(!fx->hasSignal||(fx->silentInput>=tailSamples&&fx->silentOutput>=int(sr*.25))){
              if(measuring){
                fx->inPeak=fx->inPeak.load()*float(std::exp(-n/(.35*sr)));
                fx->finishMeter(block,n,sr,0.);
              }
              if(fx->space&&fx->space->awake)ch.hasTail=true;
          if(auto* r=dynamic_cast<RoyalFX*>(p);r&&r->tailRemaining.load()>0)ch.hasTail=true;
            elapsedLatency+=fx->latency();
              continue;
            }
            fx->silentInput=jmin(tailSamples,fx->silentInput+n);
          }else if(fx->sleepEligible){fx->hasSignal=true;fx->silentInput=0;}
          double start=0;
          if(measuring){
            fx->inPeak=jmax(block.getMagnitude(0,n),fx->inPeak.load()*float(std::exp(-n/(.35*sr))));
            start=Time::getMillisecondCounterHiRes();
          }
          {RtScope timing(RtStages::plugin,fx.get());insertAutomation(ch,*fx,block,midi,pos-double(elapsedLatency)/sr,sr,n);}
          if(fx->space&&fx->space->awake)ch.hasTail=true;
            elapsedLatency+=fx->latency();
          if(fx->desc.pluginFormatName=="VST"&&p->getTotalNumOutputChannels()==1)b.copyFrom(1,0,b,0,0,n);
          if(measuring)fx->finishMeter(block,n,sr,Time::getMillisecondCounterHiRes()-start);
          if(fx->sleepEligible)
            fx->silentOutput=gate&&block.getMagnitude(0,n)<1.e-8f?jmin(int(sr),fx->silentOutput+n):0;
          fx->applyTrim(block,n);
          if(detector)timingState.sideStages[stage++].process(*detector,n,reset);
        }
      }
      capture();
      if(offline)offline->source[id].write(b,offline->offset,n);
      }
      RtScope mixerTiming(RtStages::mixer);
      ch.time.phase.process(b,n,reset);
      if(!globalFxBypass&&!l.fxBypass){
        ch.filter.apply(b, l.eq, sr, n, reset);
        dynamicsAutomation(ch.compressor,b,detector,n,sr,l.comp,reset,ch.curves,pos-double(ch.time.total)/sr);
        ch.split.apply(b,l.crown,sr,n,reset);
        ch.dynamics.process(b,n,sr,l.compression,reset);
        ch.room.apply(b,n,reset);
      }
      }
      applyCurves(b,ch.curves,pos-double(ch.time.total)/sr,sr,n);

      for (int c = 0; c < 2; c++) {
        float gain = ch.audible
                         ? Decibels::decibelsToGain(l.gain, -60.f) * jmin(1.f, 1 + (c ? l.pan : -l.pan))
                         : 0;
        if (l.ramp != 0 && l.length() > 0) {
          auto level = [&](double t) {
            return gain *
                   Decibels::decibelsToGain(l.ramp * float(jlimit(0., 1., (t - l.start) / l.length())));
          };
          b.applyGainRamp(c, 0, n, level(pos), level(pos + n / sr));
        } else
          b.applyGain(c, 0, n, gain);
        auto levelNow=b.getMagnitude(c,0,n);
        rack.stereo[c] = jmax(levelNow, rack.stereo[c].load() * .94f);
        peak = jmax(peak,levelNow);
      }
      if(offline)offline->output[id].write(b,offline->offset,n);
      }
      if(ch.bus>=0)ch.time.direct.feed(b,channels[ch.bus]->time.arrivals,n,reset);
      if(ch.send>=0)ch.time.send.feed(b,channels[ch.send]->time.arrivals,n,reset,l.wet);

      if(measure&&!(offline&&offline->output[id].reuseStats))ch.meter.push(b,n,sr);
      rack.peak.store(jmax(peak, rack.peak.load() * .95f));
    };
    if(!sumHit){
      bool parallel=workers&&workers->count&&stems.size()>=3&&!offline&&!measure&&!parts;
      if(parallel){
        // Start sounding amps before silent or tail-only lanes. Keep a
        // stable summing order and never resize the queue in the callback.
        size_t first=0,last=scheduled.size();
        for(int id:stems){
          auto& lane=channels[id]->lane;
          bool active=(listen&&id==armed)||(play&&lane.data&&pos+n/sr>lane.start&&pos<lane.start+lane.length());
          scheduled[active?first++:--last]=id;
        }
        std::atomic<size_t> next{0};
        auto renderStems=[&]{
          for(size_t i;(i=next.fetch_add(1,std::memory_order_relaxed))<stems.size();){
            int id=scheduled[i];
            for(int input:stemInputs[id])processLane(input);
            processLane(id);
          }
        };
        auto renderRoutes=[&]{
          // Do not serialize the entire kit ahead of independent stem work.
          for(int id:drumSources)processLane(id,true);
          for(int id:order)if(!channels[id]->independent)processLane(id);
        };
        workers->dispatch(renderStems,renderRoutes);
      }else for(int id:drumSources)processLane(id,true);
      for(int id:order){
        auto& ch=*channels[id];
        if(!parallel)processLane(id);
        spaceTail|=ch.hasTail;
        if((stem<0&&ch.bus<0)||id==stem)ch.time.master.feed(ch.work,sum,n,reset);
      }
    }
    if (stem < 0 && !premaster)
      {
        Buffer stereo(sum.getArrayOfWritePointers(),2,n);
        int elapsed=pdc-masterDelay;
        auto processMaster=[&]{
          RtScope timing(RtStages::master);
          if(offline&&offline->useStereo)offline->stereo.write(sum,offline->offset,n);
          if(tap)for(int c=0;c<2;c++)std::copy_n(sum.getReadPointer(c),jmin(512,n),tapInput[c]);
          if(globalFxBypass||masterFxBypass)return;
          if(!studioOn){
            if(independentMasterEQ)outputEQ.apply(sum,masterEQ,sr,n,reset);
            return;
          }
        outputEQ.apply(sum, masterEQ, sr, n, reset);
        if(!crown.off[0])dynamicsAutomation(compressor,sum,nullptr,n,sr,comp,reset,masterCurves,pos-double(pdc)/sr);
        finalBands.apply(sum,crown,sr,n,reset);
        if(!crown.off[0])masterDynamics.process(sum,n,sr,glue,reset);
        if(!crown.off[1]&&width!=1)for(int j=0;j<n;j++){
          auto& l=sum.getWritePointer(0)[j];auto& r=sum.getWritePointer(1)[j];
          float side=(l-r)*.5f*(width-1);l+=side;r-=side;
        }
        };
        for(int index=sumHit?studioIndex:0;;++index){
          if(index==studioIndex&&!guardFirst)processMaster();
          if(index==guardIndex){
            if(reset)movedGuard.clear();
            for(int j=0;j<n;j++)movedGuard.tick(stereo.getWritePointer(0)[j],stereo.getWritePointer(1)[j]);
            elapsed+=movedGuard.delay;
          }
          if(index==studioIndex&&guardFirst)processMaster();
          if(!masterSpace||index>=int(masterSpace->lane.rack->slots.size()))break;
          if(globalFxBypass||masterFxBypass)continue;
          auto& fx=masterSpace->lane.rack->slots[index];
            if(!fx->plugin||fx->bypass)continue;
            fx->clock.update(pos,sr,bpm,play,beats,unit,tempo.nominalAt(pos),tempo.base);
            masterSpace->midi.clear();
            {RtScope timing(RtStages::plugin,fx.get());insertAutomation(*masterSpace,*fx,stereo,masterSpace->midi,pos-double(elapsed)/sr,sr,n);}
            elapsed+=fx->latency();
            fx->applyTrim(stereo,n);
            if(fx->space)spaceTail|=fx->space->awake;
            if(auto* r=dynamic_cast<RoyalFX*>(fx->plugin.get()))spaceTail|=r->tailRemaining.load()>0;
        }
        applyCurves(sum,masterCurves,pos-double(pdc)/sr,sr,n);
      }
    reset = false;chase=false;
  }
};
} // namespace kks
