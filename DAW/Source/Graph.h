#pragma once
#include "Project.h"
namespace kks {
#include "Engineer.h"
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
struct MixGraph {
  AnalysisAudio* offline=nullptr;
  bool measure=false;
  Comp comp;
  CompDSP compressor;
  bool studioOn=true,guardFirst=false,tap=false;
  float tapInput[2][512]{};
  int studioIndex=0;
  void orderSuite(const Song& s){
    studioOn=s.suite.studioOn;studioIndex=s.studioBefore();
    guardFirst=!s.suite.centralMaster&&(s.suite.studioRow<0||s.guardRow()<s.suite.studioRow);
  }
  CrownSplit finalBands;
  CrownBands crown;
  ChannelEQ masterEQ;
  Dynamics masterDynamics;
  float width=1,glue=0;
  std::vector<Envelope> masterCurves;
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
  struct Channel {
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
    bool keepPlayer=false,independent=false,hasTail=false;

    Buffer work;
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
  StemWorkers* workers=nullptr;
  std::vector<int> stems,scheduled;
  bool runInstruments=false,spaceTail=false,chase=false;
  std::unique_ptr<Channel> masterSpace;
  int guardIndex=-1,masterDelay=0;
  GuardSettings movedSettings;
  OutputGuard movedGuard;
  int rackDelay()const{
    int delay=movedGuard.delay;
    if(masterSpace)for(auto& fx:masterSpace->lane.rack->slots)
      if(fx->plugin&&!fx->bypass)delay+=fx->latency();
    return delay;
  }
  void setupGuard(const Song& s,double sr){
    orderSuite(s);guardIndex=s.guardBefore();movedSettings=guardIndex<0?GuardSettings{}:s.guard;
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
    comp=song.comp;crown=song.crown;masterEQ = song.eq;width=song.width;glue=song.glue;
    // Gate arrangement sources only. Shared mixer returns and live inputs remain independent.
    const bool isolated=std::any_of(song.playlist.begin(),song.playlist.end(),[](auto& row){return row.second.solo;});
    auto audibleRow=[&](int row){
      if(row<0)return true;
      auto it=song.playlist.find(row);
      return it==song.playlist.end()?!isolated:!it->second.mute&&(!isolated||it->second.solo);
    };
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
    for(auto& e:song.envelopes)if(audibleRow(e.row)&&e.rack=="MASTER")masterCurves.push_back(e);
    masterSpace.reset();orderSuite(song);guardIndex=song.guardBefore();movedSettings=guardIndex<0?GuardSettings{}:song.guard;
    if(!song.masterSpace->slots.empty()){
      masterSpace=std::make_unique<Channel>();
      masterSpace->lane.rack=song.masterSpace;
      masterSpace->curves=masterCurves;linkParameters(*masterSpace);
    }
    beats = song.numerator;
    unit = song.denominator;
    end = song.end();
    bool solo = false;
    for (auto &l : song.lanes)
      solo |= l.solo && !l.mute;
    for (auto &l : song.lanes) {
      auto &ch = *channels.emplace_back(std::make_unique<Channel>());
      for(auto& e:song.envelopes)if(audibleRow(e.row)&&e.rack==l.rack->id)ch.curves.push_back(e);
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
          if (!note.hasType("Note"))
            continue;
          int key = jlimit(0, 127, int(note["pitch"])), vel = jlimit(1, 127, int(note["velocity"]));
          if(layered){
            key+=LayerPart::transpose(sample);
            if(programmed.count({double(note["beat"]),key}))continue;
            vel=jlimit(0,127,roundToInt(vel*LayerPart::strength(source,sample)));
            if(!vel||!isPositiveAndBelow(key,128)||float(sample.getProperty("volume",1.))<=0)continue;
          }
          double at = double(note["beat"]) * spb, len = double(note["length"]) * spb;
          if (int(double(note["beat"]) * 4 + .001) % 2)
            at += double(pat["swing"]) * spb * .00125;
          if (!std::isfinite(at + len) || at < 0 || len <= 0 || at >= loop)
            continue;
          double rate = item.rate * std::exp2((key - base) / 12.);
          int repeats = jlimit(1, 1024, int(std::ceil((l.length()+phase) / loop)));
          for (int j = 0; j < repeats; j++) {
            double t = at + j * loop - phase;
            double skipped = jmax(0.,-t);
            t = jmax(0.,t);
            if (t >= l.length() - 1.e-8)
              break;
            double trans=std::exp2((key-base)/12.);
            double sourceLength=sampleSettings?sampleSettings->length()/trans:
                                midi?len:item.data->getNumSamples()/rate;
            double duration = jmin(l.length() - t,sourceLength-skipped);
            if (duration<=1.e-8) continue;
            ch.hits.push_back({item.data, rate, l.start + t, duration,
                               float(vel / 127.) * float(sample.getProperty("volume", 1.)),
                               jlimit(-1.f,1.f,float(sample.getProperty("pan",0.))+(layered?float(source["pan"]):0.f)), key,
                               jlimit(1, 127, int(vel * double(sample.getProperty("volume", 1.)))),
                               midi ? sample["instrument"].toString() :
                               sample["sourceStrip"].toString().isNotEmpty()?sample["sourceStrip"].toString():sample["dest"].toString(),jlimit(0,19,int(note["technique"])),jlimit(0,2,int(note["stroke"]))});
            auto& h=ch.hits.back();h.skip=skipped;
            h.sampleSettings=sampleSettings;
            if(sampleSettings)h.audio=sampleSettings->data;
            if(sampleSettings)h.skip+=sampleSettings->offset/trans;
            h.range=jlimit(1,24,int(note.getProperty("bendLimit",2)));
            h.delta=jlimit(-h.range,h.range,int(note["delta"]));h.shape=int(note["shape"]);
            h.span=spb*double(note["span"]);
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
    // Exclude every cross-channel dependency, automation target and generator.
    // Rendering may finish out of order but summing must not.
    stems.clear();
    for(int i:order){
      auto& c=*channels[i];auto& slots=c.lane.rack->slots;
      if(c.lane.kind=="audio"&&!c.lane.printed&&!c.player&&!c.keepPlayer&&c.curves.empty()&&
         c.hits.empty()&&c.parent<0&&c.bus<0&&c.send<0&&c.key<0&&!slots.empty()&&
         slots.front()->desc.name=="KingKGuitar"&&std::all_of(slots.begin(),slots.end(),known)&&
         std::none_of(slots.begin(),slots.end(),[](auto& f){return f->desc.isInstrument;})&&
         std::none_of(channels.begin(),channels.end(),[i](auto& src){
           return src->bus==i||src->send==i||src->key==i||src->parent==i;
         })){
        c.independent=true;stems.push_back(i);
      }
    }
    scheduled.resize(stems.size());
    for(auto& ch:channels)ch->indexHits();
    std::reverse(order.begin(), order.end());
    timing();
  }
  void prepare(double sr) {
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
                  const std::vector<Envelope>* curves = nullptr) {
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
      double stride = lane->ratio(), pitch = (a.rateStretch ? stride : a.speed) * std::exp2(a.pitch / 12.),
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
        double bal = jlimit(-1., 1., a.balance + a.autoPan * mod);
        double gain = level * (1 - a.trem * (1 - mod) * .5);
        gain *= lane->envelope(t)*clipVolume(pos+i/sr);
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
          return double(p[j] + (p[j + 1 < end ? j + 1 : j] - p[j]) * (x - j));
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
  void render(Buffer &sum, double pos, double sr, double bpm, int n, bool play, int armed,
              const float *inL, const float *inR, bool listen, int stem = -1, int live = -1,
              MidiBuffer *keys = nullptr, Buffer *played = nullptr, int output = -1,
              int panicStrip = -1,std::vector<LayerPart>* parts=nullptr, bool loopWrapped=false) {
    sum.clear();spaceTail=false;
    const bool cachedSum=offline&&offline->useStereo&&offline->stereo.read;
    if(!cachedSum)for (auto &c : channels){c->work.clear();c->time.arrivals.clear();}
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
        if(play)mix(b,l.printed,l.printRate,0,l.printed->getNumSamples()/l.printRate,0,16,0,pos,sr,n);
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
      if (play) {
        mix(b, l.data, l.rate, l.start, l.length(), l.offset, Decibels::decibelsToGain(l.clipGain), 0,
            pos, sr, n, &l, bpm, &ch.curves);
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
            mix(b, hit.audio, hit.rate, hit.start, hit.length, hit.skip, hit.gain, hit.pan, pos, sr, n,hit.sampleSettings.get());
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
      if (ch.player) {
        if(ch.player->strings)ch.player->strings->bpm=bpm;
        ch.player->process(b, midi, n, sr);
        midi.clear();
      }
      if (listen && id == armed && inL && inR) {
        b.addFrom(0, 0, inL, n);
        b.addFrom(1, 0, inR, n);
      }
      if(kitOnly){
        auto& fx=*rack.slots.front();
        if(fx.plugin&&!fx.bypass){
          fx.clock.update(pos,sr,bpm,play,beats,unit);
          Buffer block(b.getArrayOfWritePointers(),b.getNumChannels(),n);
          const bool metering=fx.measure.load();
          double t=metering?Time::getMillisecondCounterHiRes():0.;
          if(metering)fx.inPeak=block.getMagnitude(0,n);
          insertAutomation(ch,fx,block,midi,pos,sr,n);
          if(metering)fx.finishMeter(block,n,sr,Time::getMillisecondCounterHiRes()-t);
        }
        if(l.kitMainMuted){b.clear(0,0,n);b.clear(1,0,n);}
        return;
      }
      }
      timingState.local.process(b,n,reset);
      for(int c=0;c<2;c++)b.addFrom(c,0,timingState.arrivals,c,0,n);
      if(detector)timingState.side.feed(channels[ch.key]->work,*detector,n,reset,1,false);
      int stage=0,elapsedLatency=ch.time.arrival;
      for (auto &fx : rack.slots)
        if (auto *p = fx->plugin.get(); p && !fx->bypass&&(!ch.drumBus||fx!=rack.slots.front())) {
          if(reset&&CrownInsert::matches(fx->desc))p->reset();
          fx->clock.update(pos, sr, bpm, play, beats, unit);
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
          insertAutomation(ch,*fx,block,midi,pos-double(elapsedLatency)/sr,sr,n);
          if(fx->space&&fx->space->awake)ch.hasTail=true;
            elapsedLatency+=fx->latency();
          if(fx->desc.pluginFormatName=="VST"&&p->getTotalNumOutputChannels()==1)b.copyFrom(1,0,b,0,0,n);
          if(measuring)fx->finishMeter(block,n,sr,Time::getMillisecondCounterHiRes()-start);
          if(fx->sleepEligible)
            fx->silentOutput=gate&&block.getMagnitude(0,n)<1.e-8f?jmin(int(sr),fx->silentOutput+n):0;
          fx->applyTrim(block,n);
          if(detector)timingState.sideStages[stage++].process(*detector,n,reset);
        }
      if(offline)offline->source[id].write(b,offline->offset,n);
      }
      ch.time.phase.process(b,n,reset);
      ch.filter.apply(b, l.eq, sr, n, reset);
      dynamicsAutomation(ch.compressor,b,detector,n,sr,l.comp,reset,ch.curves,pos-double(ch.time.total)/sr);
      ch.split.apply(b,l.crown,sr,n,reset);
      ch.dynamics.process(b,n,sr,l.compression,reset);
      ch.room.apply(b,n,reset);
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
          for(size_t i;(i=next.fetch_add(1,std::memory_order_relaxed))<stems.size();)
            processLane(scheduled[i]);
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
    if (stem < 0)
      {
        Buffer stereo(sum.getArrayOfWritePointers(),2,n);
        int elapsed=pdc-masterDelay;
        auto processMaster=[&]{
          if(offline&&offline->useStereo)offline->stereo.write(sum,offline->offset,n);
          if(tap)for(int c=0;c<2;c++)std::copy_n(sum.getReadPointer(c),jmin(512,n),tapInput[c]);
          if(!studioOn)return;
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
          auto& fx=masterSpace->lane.rack->slots[index];
            if(!fx->plugin||fx->bypass)continue;
            fx->clock.update(pos,sr,bpm,play,beats,unit);
            masterSpace->midi.clear();
            insertAutomation(*masterSpace,*fx,stereo,masterSpace->midi,pos-double(elapsed)/sr,sr,n);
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
