#pragma once
#include "Host.h"
#include "OutputGuard.h"
#include "ImperialMaster.h"
#include "Factory.h"
#include "Session.h"
#include <map>
namespace kks {
using namespace juce;
using Buffer = AudioBuffer<float>;
using Audio = std::shared_ptr<Buffer>;
struct ChannelEQ {
  struct Band {
    double hz, db = 0, q = 1;
    bool bypass = false;
  };
  Band bands[3] = {{110}, {1000}, {8500}};
  bool bypass = false;
  void save(XmlElement &e) const {
    auto *x = e.createNewChildElement("ChannelEQ");
    x->setAttribute("off", bypass);
    for (auto b : bands) {
      auto *p = x->createNewChildElement("Band");
      p->setAttribute("hz", b.hz);
      p->setAttribute("gain", b.db);
      p->setAttribute("q", b.q);
      p->setAttribute("off", b.bypass);
    }
  }
  void read(XmlElement &e) {
    if (auto *x = e.getChildByName("ChannelEQ")) {
      bypass = x->getBoolAttribute("off");
      int i = 0;
      for (auto p : x->getChildWithTagNameIterator("Band")) {
        if (i >= 3)
          break;
        auto &b = bands[i++];
        auto value = [&](String name, double lo, double hi, double def) {
          double v = p->getDoubleAttribute(name, def);
          return std::isfinite(v) ? jlimit(lo, hi, v) : def;
        };
        b.hz = value("hz", 20, 20000, b.hz);
        b.db = value("gain", -18, 18, 0);
        b.q = value("q", .15, 12, 1);
        b.bypass = p->getBoolAttribute("off");
      }
    }
  }
};
struct ClipParams {
  double speed = 1, stretch = 1, pitch = 0, width = 1, balance = 0, trem = 0, autoPan = 0, hz = 4;
  bool invert = false, normal = false, sync = false, bypass = false, rateStretch = false;
};
#include "MixReading.h"
#include "Comp.h"
#include "CrownBands.h"
// Optional sampler modulation. Missing properties retain legacy behavior.
struct SamplerMod {
  bool envelope=false,tempo=false,lfoTempo=false,global=false;
  double delay=0,attack=0,hold=0,decay=0,sustain=1,release=0;
  double attackCurve=0,decayCurve=0,releaseCurve=0;
  double lfoDelay=0,lfoAttack=0,amount=0,rate=4;
  int shape=0;
  bool active()const{return envelope||amount!=0;}
  double value(double t,double gate,double absolute,double bpm)const{
    double scale=tempo?60./jmax(20.,bpm):1.;
    double v=1.,d=delay*scale,a=attack*scale,h=hold*scale,dec=decay*scale,rel=release*scale;
    if(envelope){
      auto bend=[](double x,double curve){return std::pow(jlimit(0.,1.,x),std::exp2(jlimit(-2.,2.,curve)));};
      auto held=[&](double x){
        if(x<d)return 0.;
        x-=d;if(x<a&&a>0)return bend(x/a,attackCurve);
        x-=a;if(x<h)return 1.;
        x-=h;if(x<dec&&dec>0)return 1.-(1.-sustain)*bend(x/dec,decayCurve);
        return sustain;
      };
      v=t<gate?held(t):rel>0?held(gate)*(1.-bend((t-gate)/rel,releaseCurve)):0.;
    }
    if(amount!=0){
      double unit=lfoTempo?60./jmax(20.,bpm):1.;
      double x=jmax(0.,t-lfoDelay*unit),fade=lfoAttack>0?jmin(1.,x/(lfoAttack*unit)):1.;
      double phase=(global?absolute:t)*rate/unit;
      phase-=std::floor(phase);
      double wave=shape==1?1.-4.*std::abs(phase-.5):shape==2?(phase<.5?1.:-1.):
                  shape==3?2.*phase-1.:std::sin(MathConstants<double>::twoPi*phase);
      if(t>=lfoDelay*unit)v+=amount*fade*wave;
    }
    return v;
  }
};
struct SamplerAdvanced {
  std::array<SamplerMod,5> mods;
  double levelModX=0,levelModY=0,slide=0,gate=1,shift=0,swing=0;
  double trackPan=0,trackX=0,trackY=0,mid=60;
  double arpTime=.25,arpGate=.8,echoFeed=0,echoPan=0,echoX=0,echoY=0,echoPitch=0,echoTime=.25;
  int voices=0,cut=0,cutBy=0,arp=0,arpRange=1,arpRepeat=1,chord=0,echoes=0;
  bool mono=false,porta=false,fullPorta=false,cutSelf=false,arpSlide=false,ping=false,fat=false;
};
inline void readSamplerAdvanced(ValueTree c,SamplerAdvanced& s){
  for(int i=0;i<5;i++){
    auto& m=s.mods[i];String prefix="samplerMod"+String(i);
    auto num=[&](const char* k,double v){return double(c.getProperty(Identifier(prefix+k),v));};
    auto flag=[&](const char* k){return bool(c.getProperty(Identifier(prefix+k),false));};
    m.envelope=flag("Env");m.tempo=flag("Tempo");m.lfoTempo=flag("LfoTempo");m.global=flag("Global");
    m.delay=num("Delay",0);m.attack=num("Attack",0);m.hold=num("Hold",0);
    m.decay=num("Decay",0);m.sustain=num("Sustain",1);m.release=num("Release",0);
    m.attackCurve=num("AttackCurve",0);m.decayCurve=num("DecayCurve",0);m.releaseCurve=num("ReleaseCurve",0);
    m.lfoDelay=num("LfoDelay",0);m.lfoAttack=num("LfoAttack",0);
    m.amount=num("Amount",0);m.rate=num("Rate",4);m.shape=int(num("Shape",0));
  }
  auto n=[&](const char* k,double v){return double(c.getProperty(Identifier(String("sampler")+k),v));};
  auto f=[&](const char* k){return bool(c.getProperty(Identifier(String("sampler")+k),false));};
  s.levelModX=n("LevelX",0);s.levelModY=n("LevelY",0);s.slide=n("Slide",0);s.gate=n("Gate",1);
  s.shift=n("Shift",0);s.swing=n("Swing",0);s.trackPan=n("TrackPan",0);s.trackX=n("TrackX",0);
  s.trackY=n("TrackY",0);s.mid=n("Mid",60);s.arpTime=n("ArpTime",.25);s.arpGate=n("ArpGate",.8);
  s.echoFeed=n("EchoFeed",0);s.echoPan=n("EchoPan",0);s.echoX=n("EchoX",0);s.echoY=n("EchoY",0);
  s.echoPitch=n("EchoPitch",0);s.echoTime=n("EchoTime",.25);
  s.voices=int(n("Voices",0));s.cut=int(n("Cut",0));s.cutBy=int(n("CutBy",0));s.arp=int(n("Arp",0));
  s.arpRange=int(n("ArpRange",1));s.arpRepeat=int(n("ArpRepeat",1));s.chord=int(n("Chord",0));s.echoes=int(n("Echoes",0));
  s.mono=f("Mono");s.porta=f("Porta");s.fullPorta=f("FullPorta");s.cutSelf=f("CutSelf");
  s.arpSlide=f("ArpSlide");s.ping=f("Ping");s.fat=f("Fat");
}
struct Lane {
  bool hiddenInstrument=false;
  bool kitMainMuted=false; // Legacy split: mute applied only to VST output pair zero.
  int alignSamples=0;
  String keySource;
  File printPath; Audio printed; double printRate=0;
  CrownBands crown;
  Comp comp;
  float compression=0;
  ChannelEQ eq;
  Sound sound;
  ClipParams edit;
  float sourcePeak = 0;
  double ratio() const { return edit.bypass ? 1. : edit.speed / edit.stretch; }
  double duration() const { return data ? data->getNumSamples() / rate : 0.; }
  int playlistRow = -1;
  String autoLabel;
  String name, kind = "audio", pattern, bus, send, parent, sampleOwner;
  int pair = 0;
  double offset = 0, trim = 0, fadeIn = 0, fadeOut = 0;
  // Preserve the source clock and any ramps crossing a non-destructive cut.
  double cutHead = 0, cutTail = 0, fadeLead = 0, fadeTrail = 0;
  double envelope(double t) const {
    if (edit.bypass) return 1;
    double a = fadeIn > 0 ? jlimit(0., 1., (t + fadeLead) / fadeIn) : 1.;
    double b = fadeOut > 0 ? jlimit(0., 1., (length() - t + fadeTrail) / fadeOut) : 1.;
    if(sampleAdsr){
      double t0=t,env=attack>0?jmin(1.,t0/attack):1.;
      if(t0>attack&&decay>0)env=1.-(1.-sustain)*jmin(1.,(t0-attack)/decay);
      else if(t0>attack&&decay==0)env=sustain;
      if(release>0)env*=jlimit(0.,1.,(length()-t0)/release);
      return a*b*env;
    }
    return a*b;
  }
  float ramp = 0, wet = 0, clipGain = 0;
  bool reverse = false;
  int sampleDeclickMode=-1;
  bool sampleLoop=false,samplePingPong=false;
  double sampleCrossfade=0;
  bool sampleAdsr=false;
  double attack=0,decay=0,sustain=1,release=0,sampleFilterHz=0,sampleResonance=.707;
  int sampleFilterType=-1;
  SamplerAdvanced sampler;
  ValueTree clipSampler; // Optional per-clip sampler settings, copied on edit.
  std::array<Audio,2> modFilters;
  std::shared_ptr<Rack> rack = std::make_shared<Rack>();
  File file;
  Audio data;
  double rate = 48000, start = 0;
  float gain = 0, pan = 0;
  bool mute = false, solo = false;
  int height = 0, colour = 0, mixerColour = -1;
  uint32_t mixerTint = 0;
  std::vector<float> peaks;
  double length() const { return trim > 0 ? trim : data ? jmax(0., duration() - offset) / ratio() : 0.; }
  void analyse() {
    peaks.clear();
    sourcePeak = 0;
    if (!data)
      return;
    int n = data->getNumSamples(), step = jmax(1, (n + 8191) / 8192);
    for (int i = 0; i < n; i += step) {
      float peak = data->getMagnitude(i, jmin(n - i, step));
      sourcePeak = jmax(sourcePeak, peak);
      peaks.push_back(peak);
    }
  }
};
// A source can have many independently edited clips. Explicit sample copies
// retain their own identity even when they reference the same file.
inline bool sameProjectAudio(const Lane& a,const Lane& b) {
  if(!a.data||!b.data)return false;
  if(a.sampleOwner.isNotEmpty()||b.sampleOwner.isNotEmpty())
    return a.sampleOwner.isNotEmpty()&&a.sampleOwner==b.sampleOwner;
  if(a.file!=File()||b.file!=File())return a.file!=File()&&a.file==b.file;
  return a.data==b.data;
}
inline std::vector<int> projectAudioAssets(const std::vector<Lane>& lanes) {
  std::vector<int> result;
  for(int i=0;i<int(lanes.size());++i)if(lanes[i].data&&lanes[i].playlistRow>=0){
    if(std::none_of(result.begin(),result.end(),[&](int j){return sameProjectAudio(lanes[i],lanes[j]);}))result.push_back(i);
  }
  return result;
}
// Beat Map sample edits are stored on the channel, never in the source file.
inline void prepareSampleFilter(Lane& l){
  if(!l.data||l.sampleFilterHz<=0)return;
  auto filtered=std::make_shared<Buffer>(*l.data);
  float alpha=float(1.-std::exp(-MathConstants<double>::twoPi*l.sampleFilterHz/l.rate));
  for(int ch=0;ch<filtered->getNumChannels();++ch){
    auto* data=filtered->getWritePointer(ch);
    if(l.sampleFilterType<0){float state=0;
      for(int i=0;i<filtered->getNumSamples();++i){state+=alpha*(data[i]-state);data[i]=state;}
    }else{
      double w=MathConstants<double>::twoPi*jmin(l.sampleFilterHz,l.rate*.47)/l.rate,c=std::cos(w),a=std::sin(w)/(2*jlimit(.5,10.,l.sampleResonance));
      double b0,b1,b2;
      if(l.sampleFilterType==1){b0=(1+c)/2;b1=-(1+c);b2=b0;}
      else if(l.sampleFilterType==2){b0=a;b1=0;b2=-a;}
      else{b0=(1-c)/2;b1=1-c;b2=b0;}
      double a1=-2*c/(1+a),a2=(1-a)/(1+a);b0/=1+a;b1/=1+a;b2/=1+a;
      double z1=0,z2=0;for(int i=0;i<filtered->getNumSamples();++i){double x=data[i],y=b0*x+z1;
        z1=b1*x-a1*y+z2;z2=b2*x-a2*y;data[i]=float(y);}
    }
  }
  l.data=filtered;l.analyse();
}
inline void applyBeatSample(ValueTree c, Lane& l) {
  readSamplerAdvanced(c,l.sampler);
  if(!c.getProperty("sampleEdited",false)||!l.data)return;
  l.offset=jlimit(0.,l.duration(),double(c.getProperty("sampleStart",0.)));
  double end=double(c.getProperty("sampleEnd",0.));
  double threshold=jlimit(0.,100.,double(c.getProperty("sampleTrim",0.)))*.01;
  if(threshold>0&&l.sourcePeak>0){
    float gate=float(l.sourcePeak*threshold);int first=0,last=l.data->getNumSamples();
    while(first<last&&l.data->getMagnitude(first,1)<gate)++first;
    while(last>first&&l.data->getMagnitude(last-1,1)<gate)--last;
    l.offset=jmax(l.offset,double(first)/l.rate);
    if(end<=0)end=double(last)/l.rate;
  }
  l.reverse=bool(c.getProperty("sampleReverse",false));
  l.edit.normal=bool(c.getProperty("sampleNormal",false));
  l.sampleLoop=bool(c.getProperty("sampleLoop",false));
  l.samplePingPong=bool(c.getProperty("samplePingPong",false));
  l.sampleCrossfade=jmax(0.,double(c.getProperty("sampleCrossfade",0.)));
  l.sampleDeclickMode=int(c.getProperty("sampleDeclickMode",-1));
  bool dc=bool(c.getProperty("sampleDC",false)),invert=bool(c.getProperty("sampleInvert",false)),
       swap=bool(c.getProperty("sampleSwap",false)),fade=bool(c.getProperty("sampleStereoFade",false));
  if(dc||invert||swap||fade){
    auto processed=std::make_shared<Buffer>(*l.data);int n=processed->getNumSamples(),ch=processed->getNumChannels();
    if(dc)for(int k=0;k<ch;k++){
      auto* p=processed->getWritePointer(k);double mean=0;for(int i=0;i<n;i++)mean+=p[i];
      mean/=jmax(1,n);for(int i=0;i<n;i++)p[i]-=float(mean);
    }
    if(invert)processed->applyGain(-1.f);
    if(ch>=2&&(swap||fade)){
      auto* lft=processed->getWritePointer(0);auto* rgt=processed->getWritePointer(1);
      for(int i=0;i<n;i++){if(swap)std::swap(lft[i],rgt[i]);
        if(fade){float u=float(i)/jmax(1,n-1);lft[i]*=1-u;rgt[i]*=u;}}
    }
    l.data=processed;l.analyse();
  }
  l.edit.pitch=bool(c.getProperty("samplerMainPitch",true))?
    jlimit(-24.,24.,double(c.getProperty("samplePitch",0.)))+double(c.getProperty("samplerFine",0.))*.01:0.;
  l.fadeIn=jmax(0.,double(c.getProperty("sampleFadeIn",0.)));
  l.fadeOut=jmax(0.,double(c.getProperty("sampleFadeOut",0.)));
  if(l.sampleLoop&&l.sampleCrossfade>0){
    l.fadeIn=jmax(l.fadeIn,l.sampleCrossfade);l.fadeOut=jmax(l.fadeOut,l.sampleCrossfade);
  }
  // Short declick fades are independent of the user-drawn fades.
  int declick=jlimit(0,3,int(c.getProperty("sampleDeclick",0)));
  const double declickTimes[]={0.,.002,.005,.010};
  if(l.sampleDeclickMode>=0){
    const double in[]={0.,.001,.001,.004,.010,.020},out[]={.002,.002,.002,.004,.010,.020};
    int mode=jlimit(0,5,l.sampleDeclickMode);
    l.fadeIn=jmax(l.fadeIn,in[mode]);l.fadeOut=jmax(l.fadeOut,out[mode]);
  }else{
    l.fadeIn=jmax(l.fadeIn,declickTimes[declick]);l.fadeOut=jmax(l.fadeOut,declickTimes[declick]);
  }
  l.sampleAdsr=bool(c.getProperty("sampleEnv",false));
  l.attack=jmax(0.,double(c.getProperty("sampleAttack",0.)));
  l.decay=jmax(0.,double(c.getProperty("sampleDecay",0.)));
  l.sustain=jlimit(0.,1.,double(c.getProperty("sampleSustain",1.)));
  l.release=jmax(0.,double(c.getProperty("sampleRelease",0.)));
  l.edit.trem=jlimit(0.,1.,double(c.getProperty("sampleLfo",0.)));
  if(int(c.getProperty("sampleLfoDestination",0))==1){
    l.edit.autoPan=l.edit.trem;l.edit.trem=0;
  }
  l.edit.hz=jlimit(.1,20.,double(c.getProperty("sampleRate",4.)));
  l.edit.stretch=jlimit(.25,4.,double(c.getProperty("sampleStretch",1.))*double(c.getProperty("sampleMultiplier",1.)));
  l.edit.rateStretch=bool(c.getProperty("sampleRateStretch",false));
  if(end>0)l.trim=jmax(1./l.rate,(jmin(end,l.duration())-l.offset)/l.ratio());
  if(bool(c.getProperty("sampleFilter",false))){
    l.sampleFilterHz=jlimit(20.,20000.,double(c.getProperty("sampleCutoff",12000.)));
    l.sampleFilterType=int(c.getProperty("sampleFilterType",-1));
    l.sampleResonance=double(c.getProperty("sampleResonance",.707));
    bool mod=l.sampler.mods[2].active()||l.sampler.mods[3].active()||
             l.sampler.levelModX!=0||l.sampler.levelModY!=0||l.sampler.trackX!=0||l.sampler.trackY!=0||
             l.sampler.echoX!=0||l.sampler.echoY!=0;
    if(mod){
      for(int i=0;i<2;i++){
        Lane f=l;f.sampleFilterHz=jlimit(20.,20000.,l.sampleFilterHz*(i?2.:.5));
        f.sampleResonance=jlimit(.5,10.,l.sampleResonance*(i?2.:.5));
        prepareSampleFilter(f);l.modFilters[i]=f.data;
      }
    }
    prepareSampleFilter(l);
  }
  if(l.edit.normal)l.analyse();
}
inline void prepareClipSampler(Lane& lane, const Lane& raw) {
  if(!lane.clipSampler.isValid()||!raw.data)return;
  Lane processed=raw;
  processed.sampleFilterHz=0;processed.sampleFilterType=-1;processed.sampleResonance=.707;
  auto settings=lane.clipSampler.createCopy();
  settings.setProperty("sampleEdited",true,nullptr);
  processed.modFilters={};
  applyBeatSample(settings,processed);
  lane.data=processed.data;lane.modFilters=processed.modFilters;lane.sampler=processed.sampler;
  lane.sampleFilterHz=processed.sampleFilterHz;lane.sampleFilterType=processed.sampleFilterType;
  lane.sampleResonance=processed.sampleResonance;
}
struct Instance {
  String pattern;
  int track = 0;
  double start = 0, duration = 0;
  bool muted = false;
  double phaseBeats = 0;
  String cutGroup,output;
};
struct PlaylistRow {
  String name;
  int colour = -1, height = 0;
  bool mute=false,solo=false;
};
struct Envelope {
  String plugin,parameter;int native=-1;
  String rack,name;
  int row=0,kind=0,curve=0;
  bool mute=false;
  double start=0,duration=4;
  std::vector<Point<double>> points{{0,.5},{1,.5}};
  double value(double t) const{
    auto x=jlimit(0.,1.,(t-start)/duration);
    auto b=std::upper_bound(points.begin(),points.end(),x,[](double x,auto a){return x<a.x;});
    if(b==points.begin())return b->y;
    auto a=b-1;
    if(b==points.end()||curve==2)return a->y;
    double u=(x-a->x)/jmax(1.e-9,b->x-a->x);
    if(curve==1)u=u*u*(3-2*u);
    return a->y+(b->y-a->y)*u;
  }
};
#include "TempoMap.h"
#include "MixRecall.h"
struct BrowserProjectState {
  bool saved=false, visible=true, plugins=true, thumbnails=true;
  int width=206, scroll=0;
  StringArray expanded, folded;
  String query;
};
struct Song {
  BrowserProjectState browser;
  MixRecall suite;
  bool switchNative(bool on){
    if(suite.nativeMoves.empty())return true;
    std::map<String,std::shared_ptr<Rack>> copies;
    std::map<String,Insert> slots;
    auto moves=suite.nativeMoves;
    for(auto& move:moves){
      auto lane=std::find_if(lanes.begin(),lanes.end(),[&](auto& l){return l.rack->id==move.rack;});
      if(lane==lanes.end())continue;
      auto& rack=copies[move.rack];
      if(!rack){rack=std::make_shared<Rack>();rack->id=lane->rack->id;rack->rate=lane->rack->rate;
        rack->split=lane->rack->split;rack->slots=lane->rack->slots;}
      auto it=std::find_if(rack->slots.begin(),rack->slots.end(),[&](auto& f){return f->token==move.slot;});
      if(it==rack->slots.end())continue;
      auto key=move.rack+"/"+move.slot;
      auto& copy=slots[key];
      if(!copy){
        copy=NativeControl::copy(*it,rack->rate>0?rack->rate:44100,rack->split,lane->keySource.isNotEmpty());
        if(!copy)return false;
        *it=copy;
      }
      auto* p=NativeControl::findParameter(*copy,move.parameter);if(!p)continue;
      float current=p->getValue();
      if(std::abs(current-move.value[!on])<1.e-5f)p->setValueNotifyingHost(move.value[on]);
      else move.value[0]=move.value[1]=current; // Preserve subsequent manual edits.
    }
    for(auto& l:lanes)if(auto it=copies.find(l.rack->id);it!=copies.end())l.rack=it->second;
    suite.nativeMoves=std::move(moves);return true;
  }
  void engage(bool on){
    if(suite.engineerOn==on)return;
    if(!switchNative(on))return;
    for(auto& l:lanes)if(auto it=suite.moves.find(l.rack->id);it!=suite.moves.end())
      it->second[!on].switchTo(l,it->second[on]);
    MixPoint::exchange(master,suite.level[!on],suite.level[on]);suite.engineerOn=on;
  }
  void captureMix(Song before){
    before.engage(false);suite.moves.clear();suite.engineerOn=true;
    suite.level[0]=before.master;suite.level[1]=master;
    auto point=[](const Lane& l){return MixPoint{l.gain,l.pan,l.compression,l.eq,l.comp,l.crown};};
    for(size_t j=0;j<lanes.size()&&j<before.lanes.size();++j)
      suite.moves[lanes[j].rack->id]={point(before.lanes[j]),point(lanes[j])};
  }
  int studioBefore()const{
    if(suite.centralMaster)return int(masterSpace->slots.size());
    int count=0;for(int i=0;i<int(masterSpace->slots.size());i++)if(suite.studioRow<0||masterRow(i)<suite.studioRow)count++;
    return count;
  }
  std::shared_ptr<Rack> masterSpace=std::make_shared<Rack>();
  // Keep empty rack positions without putting dummy audio processors into the graph.
  int limiterRow=-1;
  std::map<String,int> masterRows;
  int masterRow(int i)const{
    auto it=masterRows.find(masterSpace->slots[i]->token);
    return it==masterRows.end()?i:it->second;
  }
  int rowIndex(int row)const{
    for(int i=0;i<int(masterSpace->slots.size());++i)if(masterRow(i)==row)return i;
    return -1;
  }
  // The retired automatic Master limiter is not an insert or a processing stage.
  int guardRow()const{return -1;}
  int guardBefore()const{return -1;}
  GuardSettings finalGuard()const{return {};}
  CrownBands crown;
  Comp comp;
  float width=1,glue=0;
  std::vector<Envelope> envelopes;
  ChannelEQ eq;
  std::map<int, PlaylistRow> playlist;
  int nextRow() const {
    int row = 0;
    for (auto &l : lanes)
      if (l.playlistRow >= 0 && (l.file != File() || l.length() > 0))
        row = jmax(row, l.playlistRow + 1);
    return jmin(511, row);
  }
  void assignMedia() {
    for (auto &l : lanes)
      if (l.playlistRow < 0 && (l.file != File() || l.length() > 0))
        l.playlistRow = nextRow();
  }
  std::vector<Instance> clips;
  String active;
  double period(String id) const {
    auto p = patterns.getChildWithProperty("id", id);
    return jlimit(1, 1048576, int(p["steps"])) * 15. / bpm;
  }
  double length(const Instance &c) const { return c.duration > 0 ? c.duration : period(c.pattern); }
  StringArray mixerOrder;
  std::vector<Lane> lanes;
  ValueTree patterns{"Patterns"};
  double bpm = 110;
  int numerator = 4, denominator = 4;
  bool preRoll = false;
  GuardSettings guard;
  float master = -3;
  uint32_t masterMixerTint = 0;
  double inPoint = 0, outPoint = 0;
  std::vector<double> markers;
  bool rangeOnly=false;
  bool click = false, loop = false;
  String title = "Untitled";
  double end() const {
    double t = 0;
    for(auto& e:envelopes)t=jmax(t,e.start+e.duration);
    for (auto &c : clips)
      t = jmax(t, c.start + length(c));
    for (auto &x : lanes)
      t = jmax(t, x.start + x.length());
    return t;
  }
};
struct Library {
  // Pattern sample paths travel with a collected project when they live beside it.
  static void patternPaths(ValueTree tree,File project,bool saving){
    if(!tree.isValid())return;
    for(auto key:{"path","layer"}){
      auto path=tree.getProperty(key).toString();
      if(path.isEmpty())continue;
      if(saving&&File::isAbsolutePath(path)){
        File f(path);
        if(f.isAChildOf(project.getParentDirectory()))
          tree.setProperty(key,f.getRelativePathFrom(project.getParentDirectory()),nullptr);
      }else if(!saving&&!File::isAbsolutePath(path))
        tree.setProperty(key,project.getParentDirectory().getChildFile(path).getFullPathName(),nullptr);
    }
    for(auto child:tree)patternPaths(child,project,saving);
  }
  AudioFormatManager formats;
  std::map<String, std::weak_ptr<Buffer>> cache;
  std::map<String, double> rates;
  Library() { formats.registerBasicFormats(); }
  static File resolveMedia(File project,String media,String absolute) {
    File relative=File::isAbsolutePath(media)?File(media):project.getParentDirectory().getChildFile(media);
    if(relative.existsAsFile())return relative;
    if(File::isAbsolutePath(absolute)){
      File original(absolute);if(original.existsAsFile())return original;
      return original; // Retain the recorded location for explicit relinking.
    }
    return relative;
  }
  bool read(Lane &l) {
    auto key =
        l.file.getFullPathName() + "@" + String(l.file.getLastModificationTime().toMilliseconds());
    if (auto hit = cache[key].lock()) {
      l.data = hit;
      l.rate = rates[key];
      l.analyse();
      return true;
    }
    std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(l.file));
    if (!r || r->lengthInSamples <= 0 || r->lengthInSamples > 130000000 || r->sampleRate < 8000 ||
        r->sampleRate > 768000 || !r->numChannels)
      return false;
    auto b = std::make_shared<Buffer>(jmin(2, int(r->numChannels)), int(r->lengthInSamples));
    if (!r->read(b.get(), 0, b->getNumSamples(), 0, true, true))
      return false;
    l.rate = r->sampleRate;
    l.data = b;
    cache[key] = b;
    rates[key] = l.rate;
    l.analyse();
    return true;
  }
  // Write beside the destination, keep a separate copy of every displaced version.
  std::unique_ptr<XmlElement> snapshot(const Song &song, File path) {
    auto snapshotDoc=std::make_unique<XmlElement>("KINGK_SESSION");
    auto& doc=*snapshotDoc;
    doc.setAttribute("schema", 4);
    if(song.browser.saved){
      auto& b=song.browser;auto* x=doc.createNewChildElement("VisualBrowser");
      x->setAttribute("visible",b.visible);x->setAttribute("plugins",b.plugins);
      x->setAttribute("thumbnails",b.thumbnails);x->setAttribute("width",b.width);
      x->setAttribute("scroll",b.scroll);x->setAttribute("query",b.query);
      for(auto& v:b.expanded)x->createNewChildElement("Expanded")->setAttribute("key",v);
      for(auto& v:b.folded)x->createNewChildElement("Folded")->setAttribute("key",v);
    }
    for (auto &[index, r] : song.playlist) {
      auto e = doc.createNewChildElement("PlaylistRow");
      e->setAttribute("index", index);
      e->setAttribute("name", r.name);
      e->setAttribute("colour", r.colour);
      e->setAttribute("height", r.height);
      e->setAttribute("mute",r.mute);e->setAttribute("solo",r.solo);
    }
    for(auto& a:song.envelopes){
      auto* e=doc.createNewChildElement("Envelope");
      e->setAttribute("insert",a.plugin);e->setAttribute("parameter",a.parameter);e->setAttribute("native",a.native);
      e->setAttribute("rack",a.rack);e->setAttribute("label",a.name);
      e->setAttribute("row",a.row);e->setAttribute("kind",a.kind);
      e->setAttribute("mute",a.mute);e->setAttribute("curve",a.curve);
      e->setAttribute("start",a.start);e->setAttribute("duration",a.duration);
      for(auto p:a.points){auto* v=e->createNewChildElement("P");v->setAttribute("x",p.x);v->setAttribute("y",p.y);}
    }
    doc.setAttribute("active", song.active);
    for (auto &c : song.clips) {
      auto e = doc.createNewChildElement("Instance");
      e->setAttribute("pattern", c.pattern);
      if(c.output.isNotEmpty())e->setAttribute("output",c.output);
      e->setAttribute("track", c.track);
      e->setAttribute("start", c.start);
      e->setAttribute("duration", c.duration);
      e->setAttribute("mute", int(c.muted));
      if (c.cutGroup.isNotEmpty()||c.phaseBeats!=0.) {
        e->setAttribute("phaseBeats", c.phaseBeats);
        e->setAttribute("cutGroup", c.cutGroup);
      }
    }
    auto patterns=song.patterns.createCopy();patternPaths(patterns,path,true);
    doc.addChildElement(patterns.createXml().release());
    doc.setAttribute("numerator", song.numerator);
    doc.setAttribute("denominator", song.denominator);
    doc.setAttribute("preRoll", int(song.preRoll));
    song.suite.save(doc);doc.setAttribute("limiterRow",song.guardRow());
    if(!song.masterSpace->slots.empty()){
      auto& rack=*doc.createNewChildElement("MasterSpace");song.masterSpace->serialize(rack);
      int i=0;for(auto* e:rack.getChildWithTagNameIterator("Insert"))e->setAttribute("row",song.masterRow(i++));
    }
    song.comp.save(doc);song.crown.save(doc);song.eq.save(doc);doc.setAttribute("stereoWidth",song.width);doc.setAttribute("glue",song.glue);
    doc.setAttribute("title", song.title);
    doc.setAttribute("bpm", song.bpm);
    doc.setAttribute("loopIn", song.inPoint);
    doc.setAttribute("loopOut", song.outPoint);
    for (auto t : song.markers)
      doc.createNewChildElement("Marker")->setAttribute("time", t);
    doc.setAttribute("mixerOrder",song.mixerOrder.joinIntoString(","));
    doc.setAttribute("master", song.master);
    if(song.masterMixerTint)doc.setAttribute("masterMixerTint",String(int64(song.masterMixerTint)));
    doc.setAttribute("limiter",song.guard.enabled);
    doc.setAttribute("limInput",song.guard.input);
    doc.setAttribute("limThreshold",song.guard.threshold);
    doc.setAttribute("limCeiling",song.guard.ceiling);
    doc.setAttribute("limAttack",song.guard.attack);
    doc.setAttribute("limRelease",song.guard.release);
    doc.setAttribute("imperialMaster",song.guard.imperialState);
    doc.setAttribute("click", int(song.click));
    doc.setAttribute("loop", int(song.loop));
    for (auto &l : song.lanes) {
      auto *t = doc.createNewChildElement("Track");
      t->setAttribute("autoLabel",l.autoLabel);
      t->setAttribute("name", l.name);
      l.sound.save(*t);
      if(l.clipSampler.isValid())if(auto xml=l.clipSampler.createXml())t->addChildElement(xml.release());
      if(l.printPath!=File()){
        t->setAttribute("freeze",l.printPath.getFullPathName());
        if(l.printPath.isAChildOf(path.getParentDirectory()))
          t->setAttribute("freezeMedia",l.printPath.getRelativePathFrom(path.getParentDirectory()));
      }
      t->setAttribute("align",l.alignSamples);t->setAttribute("keySource",l.keySource);l.comp.save(*t);l.crown.save(*t);l.eq.save(*t);t->setAttribute("compression",l.compression);
      t->setAttribute("kind", l.kind);
      if(l.hiddenInstrument)t->setAttribute("hiddenInstrument",1);
      t->setAttribute("pattern", l.pattern);
      t->setAttribute("bus", l.bus);
      t->setAttribute("send", l.send);
      t->setAttribute("ramp", l.ramp);
      t->setAttribute("wet", l.wet);
      t->setAttribute("parent", l.parent);
      t->setAttribute("pair", l.pair);
      if(l.sampleAdsr||l.sampleFilterHz>0){
        t->setAttribute("sampleEnv",int(l.sampleAdsr));t->setAttribute("sampleFilterHz",l.sampleFilterHz);
        t->setAttribute("sampleFilterType",l.sampleFilterType);t->setAttribute("sampleResonance",l.sampleResonance);
        t->setAttribute("sampleAttack",l.attack);t->setAttribute("sampleDecay",l.decay);
        t->setAttribute("sampleSustain",l.sustain);t->setAttribute("sampleRelease",l.release);
      }
      t->setAttribute("clip_speed", l.edit.speed);
      t->setAttribute("clip_stretch", l.edit.stretch);
      t->setAttribute("clip_rateStretch", l.edit.rateStretch);
      t->setAttribute("clip_pitch", l.edit.pitch);
      t->setAttribute("clip_width", l.edit.width);
      t->setAttribute("clip_balance", l.edit.balance);
      t->setAttribute("clip_trem", l.edit.trem);
      t->setAttribute("clip_autoPan", l.edit.autoPan);
      t->setAttribute("clip_hz", l.edit.hz);
      t->setAttribute("clip_invert", l.edit.invert);
      t->setAttribute("clip_normal", l.edit.normal);
      t->setAttribute("clip_sync", l.edit.sync);
      t->setAttribute("clip_bypass", l.edit.bypass);
      t->setAttribute("skip", l.offset);
      t->setAttribute("trim", l.trim);
      t->setAttribute("clipGain", l.clipGain);
      t->setAttribute("attack", l.fadeIn);
      if (l.cutHead || l.cutTail) {
        t->setAttribute("cutHead",l.cutHead); t->setAttribute("cutTail",l.cutTail);
        t->setAttribute("fadeLead",l.fadeLead); t->setAttribute("fadeTrail",l.fadeTrail);
      }
      t->setAttribute("release", l.fadeOut);
      t->setAttribute("reverse", int(l.reverse));
      l.rack->serialize(*t);
      if (l.file != File())
        t->setAttribute("media", l.file.getRelativePathFrom(path.getParentDirectory()));
      t->setAttribute("source", l.file.getFullPathName());
      t->setAttribute("offset", l.start);
      t->setAttribute("gain", l.gain);
      t->setAttribute("pan", l.pan);
      t->setAttribute("playlistRow", l.playlistRow);
      if(l.sampleOwner.isNotEmpty())t->setAttribute("sampleOwner",l.sampleOwner);
      t->setAttribute("mute", int(l.mute));
      if(l.rack->split)t->setAttribute("kitMainMuted",l.kitMainMuted);
      t->setAttribute("solo", int(l.solo));
      t->setAttribute("height", l.height);
      t->setAttribute("colour", l.colour);
      t->setAttribute("mixColour",l.mixerColour);
      if(l.mixerTint)t->setAttribute("mixTint",String(int64(l.mixerTint)));
    }
    return snapshotDoc;
  }
  bool save(const Song &song, File path) {
    auto state=snapshot(song,path);
    auto& doc=*state;
    TemporaryFile tmp(path);
    if (!doc.writeTo(tmp.getFile()))
      return false;
    auto verified=parseXML(tmp.getFile());
    if (!verified || !verified->hasTagName("KINGK_SESSION") ||
        verified->getIntAttribute("schema")!=doc.getIntAttribute("schema") ||
        verified->getStringAttribute("title")!=doc.getStringAttribute("title") ||
        verified->getNumChildElements()!=doc.getNumChildElements())
      return false;
    if (path.existsAsFile()) {
      auto dir = path.getParentDirectory().getChildFile("Backups");
      if (dir.createDirectory().failed() || !path.copyFileTo(dir.getNonexistentChildFile(
                                                path.getFileNameWithoutExtension() + " - " +
                                                    Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"),
                                                ".kks")))
        return false;
    }
    return tmp.overwriteTargetFileWithTemporary();
  }
  bool load(File f, Song &result,std::function<void(int,int)> progress={}) {
    auto doc = parseXML(f);
    if (!doc)
      return false;
    if (doc->hasTagName("KKSProject")) {
      Session legacy;
      if (!legacy.load(f))
        return false;
      Song s;
      s.title = f.getFileNameWithoutExtension();
      s.patterns = legacy.root.getChildWithName("Patterns").createCopy();
      s.bpm = jlimit(20., 400., double(legacy.root["bpm"]));
      if (!std::isfinite(s.bpm))
        return false;
      for (auto t : legacy.root.getChildWithName("Tracks"))
        for (auto c : t.getChildWithName("Clips")) {
          Lane l;
          l.name = t["name"].toString();
          l.gain = Decibels::gainToDecibels(float(t["gain"]), -60.f);
          l.pan = jlimit(-1.f, 1.f, float(t["pan"]));
          l.mute = bool(t["mute"]);
          l.solo = bool(t["solo"]);
          l.start = double(c["beat"]) * 60 / s.bpm;
          l.trim = double(c["length"]) * 60 / s.bpm;
          l.offset = double(c["offset"]) * 60 / s.bpm;
          if (!std::isfinite(l.start + l.trim + l.offset + l.gain) || l.start < 0 || l.trim <= 0 ||
              l.offset < 0 || l.trim > 864000)
            return false;
          if (c.hasProperty("patternId")) {
            l.pattern = c["patternId"].toString();
            l.kind = "pattern";
          } else {
            l.file = f.getParentDirectory().getChildFile(c["path"].toString());
            read(l);
          }
          s.lanes.push_back(l);
        }
      result = std::move(s);
      return true;
    }
    if (!doc->hasTagName("KINGK_SESSION") || !isPositiveAndBelow(doc->getIntAttribute("schema") - 1, 4))
      return false;
    Song song;
    song.title = doc->getStringAttribute("title", f.getFileNameWithoutExtension());
    if(auto* x=doc->getChildByName("VisualBrowser")){
      auto& b=song.browser;b.saved=true;b.visible=x->getBoolAttribute("visible",true);
      b.plugins=x->getBoolAttribute("plugins",true);b.thumbnails=x->getBoolAttribute("thumbnails",true);
      b.width=jlimit(116,540,x->getIntAttribute("width",206));b.scroll=jmax(0,x->getIntAttribute("scroll"));
      b.query=x->getStringAttribute("query");
      for(auto* v:x->getChildWithTagNameIterator("Expanded"))b.expanded.add(v->getStringAttribute("key"));
      for(auto* v:x->getChildWithTagNameIterator("Folded"))b.folded.add(v->getStringAttribute("key"));
    }
    auto num = [](XmlElement &e, String key, double a, double b, double fallback) {
      auto v = e.getDoubleAttribute(key, fallback);
      return std::isfinite(v) ? jlimit(a, b, v) : fallback;
    };
    for(auto e:doc->getChildWithTagNameIterator("Envelope")){
      Envelope a;a.rack=e->getStringAttribute("rack");a.name=e->getStringAttribute("label");
      a.row=jlimit(0,511,e->getIntAttribute("row"));a.kind=jlimit(0,6,e->getIntAttribute("kind"));a.plugin=e->getStringAttribute("insert");a.parameter=e->getStringAttribute("parameter");a.native=e->getIntAttribute("native",-1);
      a.mute=e->getBoolAttribute("mute");a.curve=jlimit(0,2,e->getIntAttribute("curve"));
      a.start=num(*e,"start",0,864000,0);a.duration=num(*e,"duration",.001,864000,4);
      a.points.clear();
      for(auto p:e->getChildWithTagNameIterator("P")){
        auto x=num(*p,"x",0,1,0);
        if(a.points.empty()||x>a.points.back().x)a.points.emplace_back(x,num(*p,"y",0,1,.5));
      }
      if(a.points.size()>=2)song.envelopes.push_back(a);
    }
    song.masterSpace=std::make_shared<Rack>();song.masterRows.clear();
    song.suite.read(*doc);song.limiterRow=-1;
    if(auto* rack=doc->getChildByName("MasterSpace")){
      song.masterSpace->restore(*rack);
      auto& slots=song.masterSpace->slots;
      std::erase_if(slots,[](auto& s){return s->desc.isInstrument;});
      if(slots.size()>9)slots.resize(9);
      if(!doc->hasAttribute("limiterRow")&&slots.size()==9&&song.limiterRow==8)song.limiterRow=9;
      std::map<String,int> saved;
      for(auto* e:rack->getChildWithTagNameIterator("Insert"))
        saved[e->getStringAttribute("token")]=e->getIntAttribute("row",-1);
      int row=0;
      for(auto& fx:slots){
        int pos=saved[fx->token];
        if(pos>=row&&pos<=9&&pos!=song.limiterRow)row=pos;
        if(row==song.limiterRow)++row;
        song.masterRows[fx->token]=row++;
        // External modules must pass Desk's existing trust and quarantine checks first.
        if(SpaceFX::matches(fx->desc)||RoyalFX::matches(fx->desc))fx->load(44100);
      }
    }
    song.comp.read(*doc);song.crown.read(*doc);song.eq.read(*doc);song.width=float(num(*doc,"stereoWidth",0,2,1));song.glue=float(num(*doc,"glue",0,1,0));
    song.guard={doc->getBoolAttribute("limiter",false),float(num(*doc,"limInput",-18,18,0)),float(num(*doc,"limThreshold",-24,0,-1)),float(num(*doc,"limCeiling",-12,0,-1)),float(num(*doc,"limAttack",.1,4,.6)),float(num(*doc,"limRelease",10,1000,110))};
    // Legacy automatic limiter state is intentionally retired. Explicit Master inserts remain in MasterSpace.
    song.guard={};song.limiterRow=-1;
    song.inPoint = num(*doc, "loopIn", 0, 864000, 0);
    song.outPoint = num(*doc, "loopOut", 0, 864000, 0);
    for (auto m : doc->getChildWithTagNameIterator("Marker"))
      song.markers.push_back(num(*m, "time", 0, 864000, 0));
    song.bpm = num(*doc, "bpm", 30, 300, 110);
    song.mixerOrder=StringArray::fromTokens(doc->getStringAttribute("mixerOrder"),",","");
    song.master = float(num(*doc, "master", -60, 6, -3));
    auto readTint=[](const String& s)->uint32_t {
      auto n=s.getLargeIntValue();
      return n>=0xff000000LL&&n<=0xffffffffLL?uint32_t(n):0;
    };
    song.masterMixerTint=readTint(doc->getStringAttribute("masterMixerTint"));
    song.numerator = jlimit(1, 16, doc->getIntAttribute("numerator", 4));
    song.denominator = doc->getIntAttribute("denominator", 4);
    if (!isPowerOfTwo(song.denominator) || song.denominator < 2 || song.denominator > 16)
      song.denominator = 4;
    song.preRoll = doc->getBoolAttribute("preRoll");
    song.loop = doc->getBoolAttribute("loop");
    song.click = doc->getBoolAttribute("click");
    if (auto *bank = doc->getChildByName("Patterns")){
      song.patterns = ValueTree::fromXml(*bank);patternPaths(song.patterns,f,false);
    }
    int totalTracks=0;
    if(progress)for(auto* t:doc->getChildWithTagNameIterator("Track")){(void)t;++totalTracks;}
    for (auto *t : doc->getChildWithTagNameIterator("Track")) {
      if(progress)progress(int(song.lanes.size()),totalTracks);
      Lane l;
      l.autoLabel=t->getStringAttribute("autoLabel");
      l.name = t->getStringAttribute("name", "Audio");
      l.start = num(*t, "offset", 0, 864000, 0);
      l.gain = float(num(*t, "gain", -60, 12, 0));
      l.pan = float(num(*t, "pan", -1, 1, 0));
      l.playlistRow =
          jlimit(-1, 511,
                 t->getIntAttribute("playlistRow",
                                    doc->getIntAttribute("schema") < 4 ? int(song.lanes.size()) : -1));
      l.mute = t->getBoolAttribute("mute");
      l.solo = t->getBoolAttribute("solo");
      l.height = t->getIntAttribute("height") ? jlimit(36, 220, t->getIntAttribute("height")) : 0;
      l.mixerColour=jlimit(-1,5,t->getIntAttribute("mixColour",-1));
      l.mixerTint=readTint(t->getStringAttribute("mixTint"));
      l.colour = jlimit(0, 5, t->getIntAttribute("colour"));
      l.sound.read(*t);
      if(auto* x=t->getChildByName("ClipSampler"))l.clipSampler=ValueTree::fromXml(*x);
      l.alignSamples=jlimit(0,8192,t->getIntAttribute("align"));l.keySource=t->getStringAttribute("keySource");l.comp.read(*t);l.crown.read(*t);l.eq.read(*t);l.compression=float(num(*t,"compression",0,1,0));
      l.kind = t->getStringAttribute("kind", "audio");
      l.hiddenInstrument=t->getBoolAttribute("hiddenInstrument");
      l.pattern = t->getStringAttribute("pattern");
      l.bus = t->getStringAttribute("bus");
      l.sampleOwner=t->getStringAttribute("sampleOwner");
      l.send = t->getStringAttribute("send");
      l.ramp = float(num(*t, "ramp", -48, 12, 0));
      l.wet = float(num(*t, "wet", 0, 1, 0));
      l.parent = t->getStringAttribute("parent");
      l.pair = t->getIntAttribute("pair");
      l.sampleAdsr=t->getBoolAttribute("sampleEnv");
      l.sampleFilterHz=num(*t,"sampleFilterHz",0,20000,0);
      l.sampleFilterType=t->getIntAttribute("sampleFilterType",-1);l.sampleResonance=num(*t,"sampleResonance",.5,10,.707);
      l.attack=num(*t,"sampleAttack",0,5,0);l.decay=num(*t,"sampleDecay",0,5,0);
      l.sustain=num(*t,"sampleSustain",0,1,1);l.release=num(*t,"sampleRelease",0,5,0);
      l.edit.speed = num(*t, "clip_speed", 0.25, 4, 1);
      l.edit.stretch = num(*t, "clip_stretch", 0.25, 4, 1);
      l.edit.rateStretch = t->getBoolAttribute("clip_rateStretch");
      l.edit.pitch = num(*t, "clip_pitch", -24, 24, 0);
      l.edit.width = num(*t, "clip_width", 0, 2, 1);
      l.edit.balance = num(*t, "clip_balance", -1, 1, 0);
      l.edit.trem = num(*t, "clip_trem", 0, 1, 0);
      l.edit.autoPan = num(*t, "clip_autoPan", 0, 1, 0);
      l.edit.hz = num(*t, "clip_hz", 0.125, 16, 4);
      l.edit.invert = t->getBoolAttribute("clip_invert");
      l.edit.normal = t->getBoolAttribute("clip_normal");
      l.edit.sync = t->getBoolAttribute("clip_sync");
      l.edit.bypass = t->getBoolAttribute("clip_bypass");
      l.offset = num(*t, "skip", 0, 864000, 0);
      l.trim = num(*t, "trim", 0, 864000, 0);
      l.clipGain = float(num(*t, "clipGain", -60, 24, 0));
      l.cutHead=num(*t,"cutHead",0,864000,0); l.cutTail=num(*t,"cutTail",0,864000,0);
      l.fadeLead=num(*t,"fadeLead",0,864000,0); l.fadeTrail=num(*t,"fadeTrail",0,864000,0);
      l.fadeIn = num(*t, "attack", 0, 864000, 0);
      l.fadeOut = num(*t, "release", 0, 864000, 0);
      l.reverse = t->getBoolAttribute("reverse");
      l.rack->restore(*t);
      if(l.rack->split&&!l.rack->slots.empty()&&l.rack->slots.front()->desc.name=="KingKDrums"){
        l.kitMainMuted=t->getBoolAttribute("kitMainMuted");
        if(!t->hasAttribute("kitMainMuted")&&l.mute){
          for(auto* child:doc->getChildWithTagNameIterator("Track"))
            if(child->getStringAttribute("parent")==l.rack->id&&child->getStringAttribute("bus").isEmpty()){
              l.kitMainMuted=true;l.mute=false;break;
            }
        }
      }
      auto freeze=t->getStringAttribute("freeze");
      auto relative=t->getStringAttribute("freezeMedia");
      if(relative.isNotEmpty()||File::isAbsolutePath(freeze)){
        Lane cached;cached.file=relative.isNotEmpty()?resolveMedia(f,relative,freeze):File(freeze);
        l.printPath=cached.file;
        if(read(cached)){l.printed=cached.data;l.printRate=cached.rate;}
      }
      auto path = t->getStringAttribute("media");
      auto source=t->getStringAttribute("source");
      if (path.isEmpty()&&!File::isAbsolutePath(source)) {
        song.lanes.push_back(l);
        continue;
      }
      l.file = path.isEmpty()?File(source):resolveMedia(f,path,source);
      read(l);
      if(l.clipSampler.isValid()){Lane raw=l;prepareClipSampler(l,raw);}
      else prepareSampleFilter(l);
      song.lanes.push_back(std::move(l));
    }
    for(auto& l:song.lanes)if(l.kind=="return"&&l.bus.isEmpty()&&l.parent.isNotEmpty())
      for(auto& host:song.lanes)if(host.rack->id==l.parent&&host.rack->split&&!host.rack->slots.empty()&&
         host.rack->slots.front()->desc.name=="KingKDrums"){l.bus=l.parent;break;}
    for (auto e : doc->getChildWithTagNameIterator("PlaylistRow")) {
      auto &r = song.playlist[jlimit(0, 511, e->getIntAttribute("index"))];
      r.name = e->getStringAttribute("name");
      r.colour = jlimit(-1, 5, e->getIntAttribute("colour", -1));
      r.mute=e->getBoolAttribute("mute");r.solo=e->getBoolAttribute("solo");
      int h = e->getIntAttribute("height");
      r.height = h ? jlimit(36, 220, h) : 0;
    }
    if (doc->getIntAttribute("schema") < 4)
      for (auto &l : song.lanes)
        if (l.height && l.playlistRow >= 0)
          song.playlist[l.playlistRow].height = l.height;
    song.active = doc->getStringAttribute("active");
    for (auto e : doc->getChildWithTagNameIterator("Instance")) {
      String id = e->getStringAttribute("pattern");
      if (song.clips.size() >= 10000 || !song.patterns.getChildWithProperty("id", id).isValid())
        return false;
      song.clips.push_back({id, jlimit(0, 511, e->getIntAttribute("track")),
                            num(*e, "start", 0, 864000, 0), num(*e, "duration", 0, 864000, 0),
                            e->getBoolAttribute("mute"), num(*e,"phaseBeats",0,4320000,0), e->getStringAttribute("cutGroup"),e->getStringAttribute("output")});
    }
    result = std::move(song);
    return true;
  }
};
inline File root() {
  auto env = SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", "");
  if (File::isAbsolutePath(env))
    return File(env);
  auto app = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();


  if (app.getChildFile("portable.flag").existsAsFile())
    return app;
  return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KingKStudio/Crown 2/DAW");
}
// Portable review builds keep device/layout preferences private. User content
// uses the same location as the registered DAW, regardless of executable.
inline File sharedContentRoot() {
  auto env=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
  if(File::isAbsolutePath(env))return File(env);
  return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KingKStudio/Crown 2/DAW");
}
inline std::vector<File> contentRoots() {
  std::vector<File> roots;
  auto add=[&](File f){if(f.isDirectory()&&std::find(roots.begin(),roots.end(),f)==roots.end())roots.push_back(f);};
  add(sharedContentRoot());add(root());
  if(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","").isEmpty()){
    auto docs=File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KingKStudio");
    for(auto name:{"DAW","Crown Review","Crown Review 3","Crown Review 4"})add(docs.getChildFile(name));
    auto app=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    auto qa=app.getParentDirectory().getParentDirectory();
    // Only recognize the established isolated review folder structure.
    if(qa.getFileName()=="QA")
      for(auto r:qa.findChildFiles(File::findDirectories,false,"R*")){
        if(r.getFileName().length()<2||!r.getFileName().substring(1).containsOnly("0123456789"))continue;
        add(r.getChildFile("KingKStudio DAW"));add(r.getChildFile("Suite2/KingKStudio DAW"));
      }
  }
  return roots;
}
inline File sub(String name) {
  static const StringArray shared{"Projects","Recordings","Recovery","Mixer Rack Presets",
                                  "Crown presets","Exports","Freeze","Renders","Demo"};
  auto first=name.upToFirstOccurrenceOf("/",false,false);
  auto f = (shared.contains(first)?sharedContentRoot():root()).getChildFile(name);
  f.createDirectory();
  return f;
}
inline File packRoot() {
  auto r=sharedContentRoot();
  return r.getFileName() == "DAW" ? r.getSiblingFile("USER PACKS") : r.getChildFile("USER PACKS");
}
inline std::vector<File> packRoots() {
  std::vector<File> result;
  auto add=[&](File f){if(f.isDirectory()&&std::find(result.begin(),result.end(),f)==result.end())result.push_back(f);};
  add(packRoot());
  if(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","").isEmpty())
    add(File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KingKStudio/USER PACKS"));
  for(auto r:contentRoots())add(r.getChildFile("USER PACKS"));
  return result;
}
inline void packs() {
  for (auto name :
       {"Drums", "Kicks", "Snares", "Claps", "Hi-Hats", "Cymbals", "Percussion", "808s", "Bass", "Loops",
        "Sound FX", "Vocals", "Instruments", "MIDI", "Presets", "Custom Packs"})
    packRoot().getChildFile(name).createDirectory();
}
} // namespace kks
