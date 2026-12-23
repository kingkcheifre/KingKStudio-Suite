#pragma once
#include "SpaceFX.h"
#include <complex>
namespace kks {
#include "CrownLinearEQ.h"
#include "CrownNoiseFFT.h"
// Native processors share the hosted parameter, state and editor contract of SpaceFX.
struct RoyalFX final : AudioPluginInstance, private AudioProcessorParameter::Listener, private AsyncUpdater {
  enum Kind {tiara,sceptre,gate,regalia,monarch,majesty,sovereign,dynasty,imperial,total};
  struct Spec {const char* label;float lo,hi,initial,step;const char* unit;};
  inline static constexpr const char* names[]={"Tiara EQ","Sceptre Saturator","Royal Gate","Regalia De-Esser","Monarch Pitch","Majesty Vox Leveler","Sovereign Denoiser","Dynasty Half-Time","Imperial Limiter"};
  inline static constexpr Spec specs[total][12]={
    {{"Frequency",20,20000,1000,1," Hz"},{"Gain",-18,18,0,.1f," dB"},{"Q",.2f,12,1,.01f,""},{"Shape",0,3,0,1,""},{"Dynamic",0,1,0,1,""},{"Threshold",-60,0,-24,.1f," dB"},{"Band 2 Hz",20,20000,3500,1," Hz"},{"Band 2 dB",-18,18,0,.1f," dB"},{"Band 2 Q",.2f,12,1,.01f,""},{"Band 2 type",0,3,0,1,""},{"Band 1 enabled",0,1,1,1,""},{"Band 2 enabled",0,1,1,1,""}},
    {{"Drive",0,36,6,.1f," dB"},{"Colour",0,2,0,1,""},{"Tone",200,20000,9000,1," Hz"},{"Input",-24,24,0,.1f," dB"},{"Output",-24,24,0,.1f," dB"}},
    {{"Threshold",-80,0,-38,.1f," dB"},{"Range",-80,0,-50,.1f," dB"},{"Attack",.1f,100,2,.1f," ms"},{"Hold",0,500,70,1," ms"},{"Release",5,2000,130,1," ms"},{"Detector HP",20,10000,80,1," Hz"},{"Expansion",1,8,4,.1f,":1"}},
    {{"Low",1000,14000,5000,1," Hz"},{"High",1500,20000,11000,1," Hz"},{"Threshold",-60,0,-25,.1f," dB"},{"Reduction",0,24,6,.1f," dB"},{"Attack",.1f,30,1,.1f," ms"},{"Release",5,500,65,1," ms"}},
    {{"Key",0,11,0,1,""},{"Scale",0,3,0,1,""},{"Speed",5,300,65,1," ms"},{"Amount",0,100,80,.1f," %"},{"Natural",0,100,35,.1f," %"},{"Transpose",-12,12,0,1," st"}},
    {{"Target",-36,-6,-18,.1f," dB"},{"Sensitivity",0,100,65,.1f," %"},{"Speed",20,2000,350,1," ms"},{"Max gain",0,24,9,.1f," dB"},{"Silence gate",-80,-20,-55,.1f," dB"}},
    {{"Sensitivity",0,100,55,.1f," %"},{"Reduction",0,30,9,.1f," dB"},{"Noise speed",.1f,10,2,.1f," s"},{"Low cut",20,1000,60,1," Hz"},{"Profile",0,2,0,1,""}},
    {{"Division",0,4,2,1,""},{"Tempo",40,240,120,.1f," BPM"},{"Transition",2,100,20,.1f," ms"},{"Sync",0,1,1,1,""},{"Tone",500,20000,12000,1," Hz"}},
    {{"Input",0,24,0,.1f," dB"},{"Ceiling",-12,0,-1,.1f," dB"},{"Release",10,1000,100,1," ms"},{"Lookahead",1,10,5,1," ms"}}
  };
#include "RoyalExtraSpecs.h"
  struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void set(double sr,double f,double q,double db,int type=0){
      double w=6.28318530718*jlimit(10.,sr*.47,f)/sr,c=std::cos(w),s=std::sin(w),a=s/(2*jmax(.1,q)),A=std::pow(10.,db/40),v=2*std::sqrt(A)*a;
      double x0=1,x1=-2*c,x2=1,y0=1+a,y1=-2*c,y2=1-a;
      if(type==0){x0=1+a*A;x1=-2*c;x2=1-a*A;y0=1+a/A;y2=1-a/A;}
      if(type==1){x0=A*((A+1)-(A-1)*c+v);x1=2*A*((A-1)-(A+1)*c);x2=A*((A+1)-(A-1)*c-v);y0=(A+1)+(A-1)*c+v;y1=-2*((A-1)+(A+1)*c);y2=(A+1)+(A-1)*c-v;}
      if(type==2){x0=A*((A+1)+(A-1)*c+v);x1=-2*A*((A-1)+(A+1)*c);x2=A*((A+1)+(A-1)*c-v);y0=(A+1)-(A-1)*c+v;y1=2*((A-1)-(A+1)*c);y2=(A+1)-(A-1)*c-v;}
      if(type==3){x0=1;x1=-2*c;x2=1;y0=1+a;y2=1-a;}
      b0=x0/y0;b1=x1/y0;b2=x2/y0;a1=y1/y0;a2=y2/y0;
    }
    std::complex<double> response(std::complex<double> z)const {
      return (b0+b1*z+b2*z*z)/(1.+a1*z+a2*z*z);
    }
    float tick(float x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return float(y);}
  };
  Kind kind;
  std::array<RangedAudioParameter*,12> p{};
  std::array<RangedAudioParameter*,32> extra{};
  AudioParameterFloat* mix=nullptr;
  AudioParameterBool* bypass=nullptr;
  int count=0,extraCount=0,head=0,clock=0,grain=0,delaySamples=0;
  double sr=44100,phase=0;
  Biquad filters[2][5],eqSlope[2][2][5];
  CrownNoiseFFT noiseFFT;bool spectralActive=false;
  std::atomic<bool> noiseResetRequested{false};
  CrownLinearEQ linearEq;
  std::array<std::atomic<float>,5> eqEffectiveGain{};
  std::array<std::atomic<float>,5> eqMatchPower{};
  std::atomic<float> eqAmount{1};
  // The display and the audio path use the same biquad design and band IDs.
  std::complex<double> eqResponse(double hz,bool configured=false)const {
    using C=std::complex<double>;
    C z=std::polar(1.,-6.28318530718*hz/sr),h(1,0);
    const int freqIds[]={0,6,100,105,110},qIds[]={2,8,102,107,112};
    const int shapeIds[]={3,9,103,108,113},onIds[]={10,11,104,109,114};
    auto raw=[this](int id){return id<100?val(id):xv(id-100);};
    int stages=1+int(xv(T::Slope));
    double amount=!configured&&(val(4)>.5f||int(xv(T::Mode))==1)?eqAmount.load(std::memory_order_relaxed):1.;
    for(int b=0;b<5;++b)if(raw(onIds[b])>.5f){
      const int gainIds[]={1,7,101,106,111};
      float gain=raw(gainIds[b]);
      if(int(xv(T::Mode))==3){
        float target=matchTarget[b].load(std::memory_order_relaxed);
        if(target>0)gain=jlimit(-18.f,18.f,Decibels::gainToDecibels(std::sqrt(target/(eqMatchPower[b].load(std::memory_order_relaxed)+1.e-8f)),0.f));
      }
      Biquad f;f.set(sr,raw(freqIds[b]),raw(qIds[b]),gain/stages,int(raw(shapeIds[b])));
      C band=std::pow(f.response(z),stages);
      h*=C(1,0)+amount*(band-C(1,0));
    }
    h*=double(Decibels::decibelsToGain(xv(T::Output)));
    double wet=mix->get()*.01;
    return bypass->get()?C(1,0):C(1-wet,0)+wet*h;
  }
  float bandEnv[5]{},analysisLow[5]{},analysisPower[5]{};
  std::array<std::atomic<float>,5> matchTarget{};
  float env=0,hold=0,smGain=1,noise[4]{},lp[2]{},prev[2]{},pitchHz=0,correction=1;
  float midLow[2]{};
  float detectorLow[2]{},detectorHigh[2]{},detectorLast[2]{},detectorPower=0;
  float extraLow[2]{},extraHigh[2]{};
  float chroma[12]{},noiseGain[4]{1,1,1,1};
  std::vector<float> ring,peakQueue;
  std::vector<int64_t> peakTime;
  int queueFirst=0,queueCount=0;int64_t sampleClock=0;
  struct PeakWindow {
    std::vector<float> values;std::vector<int64_t> times;
    int first=0,count=0;int64_t clock=0;
    void prepare(int n){values.assign(n+4,0);times.assign(n+4,0);reset();}
    void reset(){first=count=0;clock=0;}
    float push(float v,int length){
      int cap=int(values.size());
      while(count&&times[first]<clock-length){first=(first+1)%cap;--count;}
      while(count){int i=(first+count-1)%cap;if(values[i]>v)break;--count;}
      int i=(first+count)%cap;values[i]=v;times[i]=clock++;++count;return values[first];
    }
  } channelPeaks[2];
  float channelGain[2]{1,1};
  std::atomic<float> outputChannelDb[2]{},inputChannelDb[2]{};
  std::atomic<int> detectedKey{0};
  float previous2[2]{},correctionTarget=1;
  std::array<std::atomic<float>,512> trace{};
  std::array<std::atomic<float>,512> traceOut{};
  std::array<std::atomic<float>,512> traceGain{};
  std::atomic<int> traceHead{0};
  std::array<std::atomic<float>,1024> dynastyWave{};
  std::atomic<int> dynastyHead{0};int dynastyIndex=0,dynastyCount=0;float dynastyPeak=0;
  std::array<std::atomic<float>,256> gateLevel{},gateActivity{};
  std::atomic<int> gateHead{0};int gateIndex=0,gateSamples=0;float gatePeak=0,gateGain=1;
  std::atomic<float> reduction{0},level{0},detected{0};
  std::atomic<float> targetHz{0},inputDb{-100},truePeakDb{-100},lufs{-120},gainDb{0};
  // K-weighted, gated loudness measurement. Fixed storage keeps the callback allocation-free.
  struct MeterFilter {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    double tick(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}
  } shelf[2],cut[2];
  double energy=0,hopEnergy[4]{},histEnergy[1201]{};
  int64_t histCount[1201]{};
  int hopSamples=0,hopPos=0,hops=0,meterTicks=0;
  float outHistory[2][3]{};
  void prepareMeter(){
    double k=std::tan(MathConstants<double>::pi*1681.974450955533/sr),q=.7071752369554196;
    double a=1+k/q+k*k,h=std::pow(10.,3.999843853973347/20.),v=std::pow(h,.4996667741545416);
    shelf[0]=shelf[1]={(h+v*k/q+k*k)/a,2*(k*k-h)/a,(h-v*k/q+k*k)/a,2*(k*k-1)/a,(1-k/q+k*k)/a};
    k=std::tan(MathConstants<double>::pi*38.13547087602444/sr);q=.5003270373238773;a=1+k/q+k*k;
    cut[0]=cut[1]={1,-2,1,2*(k*k-1)/a,(1-k/q+k*k)/a};
  }
  void meter(float l,float r,int channels){
    for(int c=0;c<channels;++c){double x=cut[c].tick(shelf[c].tick(c?r:l));energy+=x*x;}
    if(++hopSamples<jmax(1,int(sr*.1)))return;
    hopEnergy[hopPos]=energy/hopSamples;hopPos=(hopPos+1)%4;energy=0;hopSamples=0;
    if(++hops<4)return;
    double e=(hopEnergy[0]+hopEnergy[1]+hopEnergy[2]+hopEnergy[3])*.25;
    double db=-.691+10*std::log10(jmax(1.e-12,e));
    if(db>=-70){int bin=jlimit(0,1200,int((db+70)*10));histEnergy[bin]+=e;++histCount[bin];}
    if(++meterTicks%10!=0)return;
    double sum=0;int64_t n=0;for(int i=0;i<=1200;++i){sum+=histEnergy[i];n+=histCount[i];}
    if(!n)return;
    double relative=-.691+10*std::log10(sum/n)-10;sum=0;n=0;
    for(int i=0;i<=1200;++i)if(-70+i*.1>=relative){sum+=histEnergy[i];n+=histCount[i];}
    if(n)lufs.store(float(-.691+10*std::log10(sum/n)));
  }
  std::array<std::atomic<float>,4> learnedNoise{};
  std::atomic<bool> restoreNoise{false};
  std::atomic<int> tailRemaining{0};
  explicit RoyalFX(Kind k):AudioPluginInstance(makeBuses(k)),kind(k){
    for(auto& s:specs[k]){
      if(!s.label)break;
      auto id=String("p")+String(count);
      auto* v=new AudioParameterFloat(ParameterID{id,1},s.label,NormalisableRange<float>(s.lo,s.hi,s.step),s.initial,AudioParameterFloatAttributes().withLabel(s.unit));
      p[count++]=v;addHostedParameter(std::unique_ptr<HostedParameter>(v));
    }
    mix=new AudioParameterFloat(ParameterID{"mix",1},"Mix",0,100,100);
    bypass=new AudioParameterBool(ParameterID{"bypass",1},"Bypass",false);
    addHostedParameter(std::unique_ptr<HostedParameter>(mix));addHostedParameter(std::unique_ptr<HostedParameter>(bypass));
    for(auto& s:extraSpecs[k]){
      if(!s.label)break;
      auto* v=new AudioParameterFloat(ParameterID{String("x")+String(extraCount),1},s.label,
        NormalisableRange<float>(s.lo,s.hi,s.step),s.initial,AudioParameterFloatAttributes().withLabel(s.unit));
      extra[extraCount++]=v;addHostedParameter(std::unique_ptr<HostedParameter>(v));
    }
    if(kind==tiara)for(int c=0;c<2;++c){inputChannelDb[c].store(-100.f);outputChannelDb[c].store(-100.f);}
    if(kind==tiara||kind==gate||kind==regalia||kind==sovereign)for(int i=0;i<extraCount;++i)extra[i]->addListener(this);
    if(kind==imperial){
      p[3]->addListener(this);
      for(auto& db:outputChannelDb)db.store(-100.f,std::memory_order_relaxed);
    }
  }
  ~RoyalFX()override{
    cancelPendingUpdate();if(kind==imperial)p[3]->removeListener(this);
    if(kind==tiara||kind==gate||kind==regalia||kind==sovereign)for(int i=0;i<extraCount;++i)extra[i]->removeListener(this);
  }
  void parameterValueChanged(int,float)override{triggerAsyncUpdate();}
  void parameterGestureChanged(int,bool)override{}
  int requestedLatency()const{
    if(kind==tiara)return int(xv(T::Mode))==2?CrownLinearEQ::latency:0;
    if(kind==sovereign)return int(xv(N::Mode))==2?CrownNoiseFFT::N:0;
    if(kind==gate)return int(sr*xv(G::Lookahead)*.001);
    if(kind==regalia)return int(sr*xv(R::Lookahead)*.001);
    return kind==imperial?int(sr*val(3)*.001):kind==monarch?int(sr*.025):0;
  }
  void handleAsyncUpdate()override{setLatencySamples(requestedLatency());}
  static BusesProperties makeBuses(Kind k){
    auto buses=BusesProperties().withInput("Input",AudioChannelSet::stereo(),true);
    if(k==gate)buses=buses.withInput("Sidechain",AudioChannelSet::stereo(),false);
    return buses.withOutput("Output",AudioChannelSet::stereo(),true);
  }
  float val(int i)const{return p[i]?p[i]->convertFrom0to1(p[i]->getValue()):0;}
  float xv(int i)const{return extra[i]?extra[i]->convertFrom0to1(extra[i]->getValue()):0;}
  const String getName()const override{return names[kind];}
  static int index(const String& name){for(int i=0;i<total;++i)if(name==names[i])return i;return -1;}
  void fillInPluginDescription(PluginDescription& d)const override{
    d.name=d.descriptiveName=getName();d.pluginFormatName=d.manufacturerName="KingKStudio";
    d.fileOrIdentifier="native:"+d.name;d.uniqueId=0x52790000+int(kind);
    d.numInputChannels=d.numOutputChannels=2;d.isInstrument=false;d.category="Effect";
  }
  static PluginDescription describe(int i){PluginDescription d;RoyalFX(Kind(i)).fillInPluginDescription(d);return d;}
  static bool matches(const PluginDescription& d){return d.pluginFormatName=="KingKStudio"&&index(d.name)>=0&&d.uniqueId==0x52790000+index(d.name);}
  bool isBusesLayoutSupported(const BusesLayout& l)const override{
    auto s=l.getMainOutputChannelSet();
    if(kind==gate&&l.inputBuses.size()>1){
      auto aux=l.getChannelSet(true,1);
      if(!aux.isDisabled()&&aux!=AudioChannelSet::mono()&&aux!=AudioChannelSet::stereo())return false;
    }
    return s==l.getMainInputChannelSet()&&(s==AudioChannelSet::mono()||s==AudioChannelSet::stereo());
  }
  void prepareToPlay(double rate,int)override{
    sr=rate;ring.assign(2*(int(sr*(kind==dynasty?96.1:kind==monarch?.1:kind==imperial?.02:
      kind==gate||kind==regalia?.012:kind==tiara?.005:.001))+32),0);
    delaySamples=int(sr*(kind==imperial?.010:.025));peakQueue.assign(delaySamples+4,0);peakTime.assign(delaySamples+4,0);reset();
    if(kind==imperial)for(auto& p:channelPeaks)p.prepare(delaySamples);
    if(kind==imperial)prepareMeter();
    setLatencySamples(requestedLatency());
  }
  void reset()override{
    dynastyIndex=dynastyCount=0;dynastyPeak=0;dynastyHead=0;
    for(auto& x:dynastyWave)x.store(0,std::memory_order_relaxed);
    gateIndex=gateSamples=0;gateHead=0;gatePeak=0;gateGain=1;
    for(auto& v:gateLevel)v.store(0);for(auto& v:gateActivity)v.store(1);
    std::fill(ring.begin(),ring.end(),0);for(auto& row:filters)for(auto& f:row)f={};
    for(auto& power:eqMatchPower)power.store(0,std::memory_order_relaxed);
    linearEq.reset();noiseFFT.reset();spectralActive=false;for(auto& a:eqSlope)for(auto& row:a)for(auto& f:row)f={};std::fill_n(bandEnv,5,0);std::fill_n(analysisLow,5,0);std::fill_n(analysisPower,5,0);
    head=clock=grain=queueFirst=queueCount=0;sampleClock=0;phase=0;env=hold=0;smGain=correction=correctionTarget=1;pitchHz=0;
    std::fill_n(previous2,2,0);
    std::fill_n(noise,4,0);std::fill_n(lp,2,0);std::fill_n(prev,2,0);std::fill_n(midLow,2,0);
    std::fill_n(detectorLow,2,0);std::fill_n(detectorHigh,2,0);std::fill_n(detectorLast,2,0);
    std::fill_n(extraLow,2,0);std::fill_n(extraHigh,2,0);detectorPower=0;
    std::fill_n(chroma,12,0);std::fill_n(noiseGain,4,1);
    for(auto& p:channelPeaks)p.reset();channelGain[0]=channelGain[1]=1;
    if(kind==tiara)for(int c=0;c<2;++c){inputChannelDb[c].store(-100.f);outputChannelDb[c].store(-100.f);}
    if(kind==imperial)for(auto& db:outputChannelDb)db.store(-100.f,std::memory_order_relaxed);
    reduction=level=detected=0;tailRemaining=0;
    targetHz=0;inputDb=-100;truePeakDb=-100;lufs=-120;gainDb=0;energy=0;hopSamples=hopPos=hops=meterTicks=0;
    std::fill_n(hopEnergy,4,0.);std::fill_n(histEnergy,1201,0.);std::fill_n(histCount,1201,int64_t(0));
    for(auto& row:outHistory)std::fill_n(row,3,0.f);
    for(int c=0;c<2;++c){shelf[c].z1=shelf[c].z2=cut[c].z1=cut[c].z2=0;}
  }
  double getTailLengthSeconds()const override{return kind==dynasty?96.:kind==monarch?.05:kind==imperial?.01:0.;}
  void releaseResources()override{ring.clear();}
  float read(int ch,double back)const{
    int size=int(ring.size()/2);double at=head-back;while(at<0)at+=size;
    int a=int(at)%size,b=(a+1)%size;float t=float(at-std::floor(at));
    return ring[ch*size+a]+t*(ring[ch*size+b]-ring[ch*size+a]);
  }
  // Shared by insert processing and the dedicated master instance.
  float appliedLimiterGain=1;
  void imperialFrame(const float* dry,float* out,int ch,int ahead,const float* pre,
                     float ceiling,float threshold,float attack,float release,float post,
                     bool linked,bool soft,int stereo){
    int size=int(ring.size()/2);
    for(int c=0;c<2;++c)ring[c*size+head]=dry[c];
    float peakNow=0;
    for(int c=0;c<2;++c){
      float a=previous2[c],z=prev[c],x=dry[c],next=x+(x-z);
      peakNow=jmax(peakNow,std::abs(x)*pre[c]);
      for(int k=1;k<4;++k){float t=k*.25f;
        float y=z+.5f*t*(x-a+t*(2*a-5*z+4*x-next+t*(3*(z-x)+next-a)));
        peakNow=jmax(peakNow,std::abs(y)*pre[c]);}
      previous2[c]=z;prev[c]=x;
    }
    int capacity=int(peakQueue.size());
    while(queueCount&&peakTime[queueFirst]<sampleClock-ahead){queueFirst=(queueFirst+1)%capacity;--queueCount;}
    while(queueCount){int back=(queueFirst+queueCount-1)%capacity;if(peakQueue[back]>peakNow)break;--queueCount;}
    int tail=(queueFirst+queueCount)%capacity;peakQueue[tail]=peakNow;peakTime[tail]=sampleClock++;++queueCount;
    float maxPeak=peakQueue[queueFirst],target=maxPeak>threshold?threshold/maxPeak:1;
    smGain+=(target<smGain?attack:release)*(target-smGain);
    appliedLimiterGain=1;
    for(int c=0;c<ch;++c){
      float peakC=channelPeaks[c].push(std::abs(dry[c])*pre[c],ahead);
      float targetC=peakC>threshold?threshold/peakC:1;
      channelGain[c]+=(targetC<channelGain[c]?attack:release)*(targetC-channelGain[c]);
      float gain=linked?jmin(smGain,target):jmin(channelGain[c],targetC);
      appliedLimiterGain=jmin(appliedLimiterGain,gain);
      float aligned=read(c,ahead);
      float y=aligned*pre[c]*gain;
      if(soft)y=ceiling*std::tanh(y/ceiling);
      y*=post;
      out[c]=(stereo==1&&c==1)||(stereo==2&&c==0)?aligned:y;
    }
  }
  void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{
    ScopedNoDenormals no;int n=b.getNumSamples(),ch=jmin(2,b.getNumChannels()),size=int(ring.size()/2);
    if(!n||!ch||size<4)return;
    if(kind==sovereign&&restoreNoise.exchange(false))
      for(int k=0;k<4;++k)noise[k]=learnedNoise[k].load(std::memory_order_relaxed);
    float v[12]{},e[32]{};for(int i=0;i<count;++i)v[i]=val(i);
    for(int i=0;i<extraCount;++i)e[i]=xv(i);
    float wet=mix->get()/100.f;bool off=bypass->get();
    auto coef=[this](double ms){return float(-std::expm1(-1000./(sr*jmax(.05,ms))));};
    auto hzcoef=[this](double hz){return float(-std::expm1(-6.2831853*jmin(hz,sr*.47)/sr));};
    float a=.01f,r=.001f,hz=0,hi=0,lo=0,midCoef=0,pre=1,post=1,ceiling=1;
    float bandEnabled[5]{},bandFrequency[5]={v[0],v[6],e[T::F3],e[T::F4],e[T::F5]};
    int eqMode=kind==tiara?int(e[T::Mode]):0;
    int stages=kind==tiara?1+int(e[T::Slope]):1;
    bool spectral=kind==sovereign&&int(e[N::Mode])==2;
    if(spectral!=spectralActive){noiseFFT.reset();spectralActive=spectral;}
    if(kind==sovereign&&(noiseResetRequested.exchange(false)||e[N::Reset]>.5f)){
      noiseFFT.clearProfile();std::fill_n(noise,4,0);std::fill_n(noiseGain,4,1);
    }
    float analysisCoef[5]{};
    float eqOutput=kind==tiara?Decibels::decibelsToGain(e[T::Output]):1;
    if(kind==tiara)for(int b=0;b<5;++b)
      analysisCoef[b]=float(1-std::exp(-6.2831853*jmin(double(bandFrequency[b]),sr*.47)/sr));
    if(kind==tiara)for(int c=0;c<ch;++c){
      bandEnabled[0]=v[10];bandEnabled[1]=v[11];
      for(int b=0;b<5;++b){
        int ix=(b-2)*5;float gain=b==0?v[1]:b==1?v[7]:e[ix+1];
        float q=b==0?v[2]:b==1?v[8]:e[ix+2];int shape=b==0?int(v[3]):b==1?int(v[9]):int(e[ix+3]);
        if(b>=2)bandEnabled[b]=e[ix+4];
        if(eqMode==3&&matchTarget[b].load()>0)
          gain=jlimit(-18.f,18.f,Decibels::gainToDecibels(std::sqrt(matchTarget[b].load()/(analysisPower[b]+1.e-8f)),0.f));
        eqEffectiveGain[b].store(gain,std::memory_order_relaxed);
        filters[c][b].set(sr,bandFrequency[b],q,gain/stages,shape);
        for(int j=0;j<2;++j)eqSlope[c][j][b].set(sr,bandFrequency[b],q,gain/stages,shape);
      }
    }
    if(kind==tiara&&eqMode==2)linearEq.update(filters[0],bandEnabled,sr,stages,int(e[T::Resolution]));
    if(kind==sceptre){pre=Decibels::decibelsToGain(v[3]);post=Decibels::decibelsToGain(v[4]);hz=hzcoef(v[2]);}
    if(kind==gate){a=coef(v[2]);r=coef(v[4]);hz=hzcoef(v[5]);}
    if(kind==regalia){a=coef(v[4]);r=coef(v[5]);lo=hzcoef(v[0]);hi=hzcoef(jmax(v[0]+10,v[1]));}
    if(kind==majesty){a=coef(v[2]);r=a*.08f;}
    if(kind==sovereign){a=coef(8);r=coef(v[2]*1000);lo=hzcoef(v[3]);midCoef=hzcoef(1200);hi=hzcoef(3000);}
    if(kind==dynasty)hz=hzcoef(v[4]);
    float limiterPre[2]{1,1};
    if(kind==imperial){
      for(int c=0;c<2;++c)limiterPre[c]=Decibels::decibelsToGain(v[0]+
        (e[I::Link]>.5f?e[I::Input]:e[c?I::InputRight:I::InputLeft]));
      ceiling=Decibels::decibelsToGain(v[1]);
      float speed=int(e[I::Mode])==0?1.4f:int(e[I::Mode])==2?.65f:1.f;
      r=coef(v[2]*speed);post=Decibels::decibelsToGain(e[I::Output]);
    }
    int lookahead=(kind==gate||kind==regalia)?requestedLatency():0;
    int limitAhead=kind==imperial?requestedLatency():0;
    int sideStart=getMainBusNumInputChannels();
    bool externalGate=kind==gate&&e[G::Sidechain]>.5f&&int(e[G::Source])==1&&b.getNumChannels()>sideStart;
    float gateLow=kind==gate?hzcoef(e[G::Low]>20?e[G::Low]:v[5]):0;
    float gateHigh=kind==gate?hzcoef(e[G::High]):0;
    float majHP=kind==majesty?hzcoef(e[V::HighPass]):0,majLP=kind==majesty?hzcoef(e[V::LowPass]):0;
    float denHP=kind==sovereign?hzcoef(e[N::HighPass]):0,denLP=kind==sovereign?hzcoef(e[N::HighCut]):0;
    float dynLP=kind==dynasty?hzcoef(e[D::Low]):0,dynHP=kind==dynasty?hzcoef(e[D::High]):0;
    float satLow=kind==sceptre?hzcoef(e[S::Low]):0,satHigh=kind==sceptre?hzcoef(e[S::High]):0;
    float regGain=kind==regalia?Decibels::decibelsToGain(e[R::Output]):1;
    float tonalGain=kind==regalia?Decibels::decibelsToGain(e[R::Tonal]):1;
    float sibGain=kind==regalia?Decibels::decibelsToGain(e[R::Sibilance]):1;
    double dynastyPeriod=1;
    if(kind==dynasty){
      double bpm=v[3]>.5f?120:v[1];
      if(v[3]>.5f)if(auto* h=getPlayHead())if(auto pos=h->getPosition())if(auto t=pos->getBpm())if(*t>0)bpm=*t;
      static constexpr double rhythms[]={.25,1./3,.5,2./3,1,2,4,8,16,32};
      double beats=e[D::Division]>0?rhythms[int(e[D::Division])-1]:std::pow(2.,int(v[0])-2);
      dynastyPeriod=sr*60/bpm*beats;
    }
    float peak=0,gr=0,inPeak=0,tp=0,channelPeak[2]{},inputPeak[2]{};int th=int(traceHead.load(std::memory_order_relaxed));
    for(int i=0;i<n;++i){
      float dry[2]={b.getSample(0,i),b.getSample(ch-1,i)},aligned[2]={dry[0],dry[1]},out[2]={dry[0],dry[1]},d=jmax(std::abs(dry[0]),std::abs(dry[1]));
      if(kind==tiara&&eqMode==2){
        for(int c=0;c<2;++c){ring[c*size+head]=dry[c];aligned[c]=read(c,CrownLinearEQ::latency);}
      }
      if(lookahead>0)for(int c=0;c<2;++c){
        ring[c*size+head]=dry[c];aligned[c]=read(c,lookahead);
      }
      if(kind==monarch||kind==imperial)for(int c=0;c<2;++c)aligned[c]=read(c,kind==imperial?limitAhead:delaySamples);
      if(kind==tiara){
        float dyn=1;
        if(v[4]>.5f||eqMode==1){env+=coef(20)*(d-env);dyn=jlimit(0.f,1.f,(Decibels::gainToDecibels(env,-100.f)-v[5]+6)/12);}
        if(i==n-1)eqAmount.store(dyn,std::memory_order_relaxed);
        float mono=.5f*(dry[0]+dry[1]);
        if(eqMode==3||e[T::Learn]>.5f)for(int band=0;band<5;++band){
          analysisLow[band]+=analysisCoef[band]*(mono-analysisLow[band]);
          float z=mono-analysisLow[band];
          analysisPower[band]+=.0005f*(z*z-analysisPower[band]);

          if(e[T::Learn]>.5f)matchTarget[band].store(analysisPower[band],std::memory_order_relaxed);
        }
        for(int c=0;c<ch;++c){
          float x=dry[c];
          if(eqMode==2)x=linearEq.tick(c,x);
          else for(int band=0;band<5;++band){
            float y=filters[c][band].tick(x);
            for(int j=0;j<stages-1;++j)y=eqSlope[c][j][band].tick(y);
            if(bandEnabled[band]>.5f)x+=dyn*(y-x);
          }
          out[c]=x*eqOutput;
        }
        if(eqMode==2){linearEq.advance();if(++head==size)head=0;}
      }else if(kind==sceptre){
        float drive=Decibels::decibelsToGain(v[0]);
          int mode=int(e[S::Mode]);
        auto shape=[&](float x){
          if(mode==1)return std::tanh(x);
          if(mode==2)return std::atan(x*1.5f)*.63662f;
          if(mode==3)return x/(1+std::abs(x));
          if(mode==4)return std::tanh(x*.8f);
          if(mode==5)return std::tanh(x*.9f)/(1+.08f*std::abs(x));
          int legacy=int(v[1]);return legacy==1?std::atan(x*2)*.63662f:legacy==2?jlimit(-1.f,1.f,x):std::tanh(x);
        };
        env+=coef(30)*(d-env);
        drive*=.5f+e[S::Character]*.01f;
        float dynamics=e[S::DynamicOn]>.5f?Decibels::decibelsToGain(
          e[S::Dynamics]*jlimit(-12.f,12.f,Decibels::gainToDecibels(env,-80.f)+18)*.5f):1;
        for(int c=0;c<ch;++c){float x=dry[c]*pre,mid=.5f*(prev[c]+x);
          // Two interpolated waveshaping phases followed by a one-pole reconstruction filter.
          float y=.5f*(shape(mid*drive*dynamics)+shape(x*drive*dynamics));prev[c]=x;lp[c]+=hz*(y-lp[c]);
          extraLow[c]+=satLow*(lp[c]-extraLow[c]);extraHigh[c]+=satHigh*(lp[c]-extraHigh[c]);
          out[c]=(lp[c]-(e[S::Low]>20?extraLow[c]:0)+(e[S::High]<20000?extraHigh[c]-lp[c]:0))*post;}
      }else if(kind==gate){
        float det=0,side[2]{};
        for(int c=0;c<ch;++c){
          float x=externalGate?b.getSample(jmin(b.getNumChannels()-1,sideStart+c),i):dry[c];
          detectorLow[c]+=gateLow*(x-detectorLow[c]);
          float high=x-detectorLow[c];detectorHigh[c]+=gateHigh*(high-detectorHigh[c]);
          side[c]=e[G::High]<20000?detectorHigh[c]:high;float value=std::abs(side[c]);
          if(int(e[G::Detection])==2)value=std::abs(side[c]-detectorLast[c])*4;
          detectorLast[c]=side[c];det=jmax(det,value);
        }
        detectorPower+=a*(det*det-detectorPower);
        if(int(e[G::Detection])==1)det=std::sqrt(jmax(0.f,detectorPower));
        env+=(det>env?a:r)*(det-env);
        float openThreshold=v[0]-(smGain>.5f?e[G::Hysteresis]:0);
        if(Decibels::gainToDecibels(env,-100.f)>openThreshold)hold=v[3]*float(sr*.001);else if(hold>0)--hold;
        float db=Decibels::gainToDecibels(env,-100.f),target=hold>0?1:Decibels::decibelsToGain(jmax(v[1],(db-v[0])*(v[6]-1)));
        float speed=int(e[G::Behavior])==1?jmin(1.f,a*1.8f):int(e[G::Behavior])==2?a*.5f:a;
        smGain+=(target>smGain?speed:r)*(target-smGain);
        for(int c=0;c<ch;++c)out[c]=int(e[G::Monitor])==1?side[c]:int(e[G::Monitor])==2?aligned[c]*smGain:
          int(e[G::Monitor])==0?(externalGate?b.getSample(jmin(b.getNumChannels()-1,sideStart+c),i):dry[c]):aligned[c]*smGain;
      }else if(kind==regalia){
        float band[2]{},det=0;for(int c=0;c<ch;++c){lp[c]+=lo*(dry[c]-lp[c]);prev[c]+=hi*(dry[c]-prev[c]);band[c]=prev[c]-lp[c];det=jmax(det,std::abs(band[c]));}
        if(int(e[R::Detection])==1)det*=1.25f;
        if(int(e[R::Detection])==2)det=d;
        float smoothing=(1+e[R::Smoothing]*.025f)*(int(e[R::Quality])==0?.8f:int(e[R::Quality])==2?1.2f:1);
        env+=(det>env?a/smoothing:r/smoothing)*(det-env);float db=Decibels::gainToDecibels(env,-100.f);
        float att=Decibels::decibelsToGain(-jmin(v[3],jmax(0.f,db-v[2])));smGain=att;
        for(int c=0;c<ch;++c){
          float sibilant=band[c];
          if(lookahead>0){extraLow[c]+=lo*(aligned[c]-extraLow[c]);extraHigh[c]+=hi*(aligned[c]-extraHigh[c]);
            sibilant=extraHigh[c]-extraLow[c];}
          int mode=int(e[R::Mode]);
          if(mode==2)sibilant=.5f*sibilant+.5f*aligned[c];
          if(mode==3)sibilant=std::tanh(sibilant);
          float tonal=aligned[c]-sibilant;
          float y=e[R::TonalSolo]>.5f?tonal:e[R::SibilanceSolo]>.5f?sibilant:
            tonal*tonalGain+sibilant*att*sibGain;
          out[c]=(e[R::Delta]>.5f?aligned[c]-y:y)*regGain;
        }
      }else if(kind==majesty){
        env+=a*(.5f*(dry[0]*dry[0]+dry[1]*dry[1])-env);
        float db=Decibels::gainToDecibels(std::sqrt(jmax(0.f,env)),-100.f);
        float g=db<v[4]?1:Decibels::decibelsToGain(jlimit(-v[3],v[3],(v[0]-db)*v[1]*.01f));
        smGain+=r*(g-smGain);
        for(int c=0;c<ch;++c){
          float x=dry[c]*smGain;
          if(e[V::HighPass]>20){extraLow[c]+=majHP*(x-extraLow[c]);x-=extraLow[c];}
          if(e[V::LowPass]<20000){extraHigh[c]+=majLP*(x-extraHigh[c]);x=extraHigh[c];}
          int tone=int(e[V::Tone]);
          if(tone!=1){midLow[c]+=hzcoef(2200)*(x-midLow[c]);x+=(tone==0?.25f:.25f)*(x-midLow[c]);
            if(tone==2)x+=.12f*midLow[c];}
          out[c]=dry[c]+e[V::Intensity]*.01f*(x-dry[c]);
        }
      }else if(kind==sovereign&&spectral){
        noiseFFT.tick(dry,out,aligned,ch,sr,v[0],v[1],v[2],e[N::Smoothing],int(e[N::Quality]),int(e[N::Resolution]),e[N::Learn]>.5f,e[N::Link]>.5f);
        float power=0,original=0;for(int c=0;c<ch;++c){power+=out[c]*out[c];original+=aligned[c]*aligned[c];}
        smGain=original>1.e-9f?jlimit(.0001f,1.f,std::sqrt(power/original)):1;
      }else if(kind==sovereign){
        if(e[N::Learn]>.5f){float unused[2]{},delayed[2]{};
          noiseFFT.tick(dry,unused,delayed,ch,sr,v[0],v[1],v[2],e[N::Smoothing],int(e[N::Quality]),int(e[N::Resolution]),true,e[N::Link]>.5f);}
        float det[4]{},bands[2][4]{};
        for(int c=0;c<ch;++c){float x=dry[c];lp[c]+=lo*(x-lp[c]);prev[c]+=hi*(x-prev[c]);
          midLow[c]+=midCoef*(x-midLow[c]);
          bands[c][0]=lp[c];bands[c][1]=midLow[c]-lp[c];bands[c][2]=prev[c]-midLow[c];bands[c][3]=x-prev[c];
          for(int k=0;k<4;++k)det[k]=jmax(det[k],std::abs(bands[c][k]));}
        float gains[4];for(int k=0;k<4;++k){
          float speed=coef(v[2]*1000);
          if((int(v[4])!=2||e[N::Learn]>.5f)&&(noise[k]==0||int(v[4])==1||e[N::Learn]>.5f||det[k]<noise[k]*1.7f))
            noise[k]+=speed*(det[k]-noise[k]);
          float detector=int(e[N::Mode])==1?.25f*(det[0]+det[1]+det[2]+det[3]):det[k];
          float target=Decibels::decibelsToGain(-v[1]*jlimit(0.f,1.f,(noise[k]*(.5f+v[0]*.025f)-detector)/(noise[k]+1.e-6f)));
          if(int(e[N::Mode])==0&&int(e[N::Quality])==1&&e[N::Smoothing]==30)noiseGain[k]=target;
          else {float smoothCoef=coef(1+e[N::Smoothing]*(1+int(e[N::Quality])));
            noiseGain[k]+=smoothCoef*(target-noiseGain[k]);}
          gains[k]=noiseGain[k];
        }
        for(int c=0;c<ch;++c){out[c]=0;for(int k=0;k<4;++k){
          float g=gains[k];
          if(e[N::Link]<.5f)g=Decibels::decibelsToGain(-v[1]*jlimit(0.f,1.f,
            (noise[k]*(.5f+v[0]*.025f)-std::abs(bands[c][k]))/(noise[k]+1.e-6f)));
          out[c]+=bands[c][k]*g;
        }
          extraLow[c]+=denHP*(out[c]-extraLow[c]);
          extraHigh[c]+=denLP*(out[c]-extraHigh[c]);
          if(e[N::HighPass]>20)out[c]-=extraLow[c];
          if(e[N::HighCut]<20000)out[c]=extraHigh[c];
        }
      }else if(kind==monarch||kind==dynasty||kind==imperial){
        for(int c=0;c<2;++c)ring[c*size+head]=dry[c];
        if(kind==imperial){
          float threshold=ceiling*Decibels::decibelsToGain(e[I::Threshold]);
          imperialFrame(dry,out,ch,limitAhead,limiterPre,ceiling,threshold,
            coef(v[3]*(int(e[I::Mode])==2?.08:.15)),r,
            post*Decibels::decibelsToGain(-e[I::Threshold]),
            e[I::Link]>.5f,e[I::SoftClip]>.5f,int(e[I::Stereo]));
        }else if(kind==dynasty){
          double period=dynastyPeriod;
          double speed=int(e[D::Mode])==1?2:int(e[D::Mode])==2?4:.5;
          phase+=1-speed;if(phase>=period)phase=std::fmod(phase,period);if(phase<0)phase+=period;
          double other=std::fmod(phase+period*.5,period);
          // Two staggered delay heads crossfade at their wrap points. The
          // complementary windows keep the output continuous at either wrap.
          double blend=.5-.5*std::cos(6.28318530718*phase/period);
          double shape=1+e[D::Smooth]*.01+jlimit(0.,4.,period/(sr*jmax(.002,v[2]*.001))*.08);
          blend=std::pow(blend,shape+e[D::FadeIn]*.01);
          double inverse=std::pow(1-(.5-.5*std::cos(6.28318530718*phase/period)),
                                  shape+e[D::FadeOut]*.01);
          blend=blend/jmax(1.e-12,blend+inverse);
          for(int c=0;c<ch;++c){
            float x=read(c,period+phase),y=read(c,period+other);
            float wet=float(blend)*x+float(1-blend)*y;lp[c]+=hz*(wet-lp[c]);wet=lp[c];
            if(e[D::Low]>20||e[D::High]<20000){
              extraLow[c]+=dynLP*(wet-extraLow[c]);
              extraHigh[c]+=dynHP*(wet-extraHigh[c]);
              detectorLow[c]+=dynLP*(dry[c]-detectorLow[c]);
              detectorHigh[c]+=dynHP*(dry[c]-detectorHigh[c]);
              wet=dry[c]-(detectorHigh[c]-detectorLow[c])+(extraHigh[c]-extraLow[c]);
            }
            out[c]=wet;
          }
        }else{
          // Estimate a monophonic fundamental from a downsampled autocorrelation window.
          if(++clock>=2048){clock=0;int best=0;float bestCorr=0;
            int minLag=jmax(12,int(sr/2000)),maxLag=jmin(int(sr/20),int(sr*.08));
            for(int lag=minLag;lag<maxLag;lag+=4){float sum=0,aa=1.e-8f,bb=1.e-8f;
              for(int j=0;j<1024;j+=8){float x=read(0,4+j),y=read(0,4+j+lag);sum+=x*y;aa+=x*x;bb+=y*y;}
              float corr=sum/std::sqrt(aa*bb);if(corr>bestCorr+.015f){bestCorr=corr;best=lag;}}
            float candidate=best?float(sr/best):0;
            static constexpr float rangeLo[]={20,130,75,55},rangeHi[]={2000,1200,650,400};
            int range=int(e[M::Range]);
            if(best&&bestCorr>.65f&&candidate>=rangeLo[range]&&candidate<=rangeHi[range]){
              pitchHz=candidate;float midi=69+12*std::log2(pitchHz/440.f),target=std::round(midi);
              static constexpr int scales[4]={0xfff,0xab5,0x5ad,0x555};int mask=scales[int(v[1])],key=int(v[0]) % 12;
              int note=(int(std::round(midi))+120)%12;chroma[note]+=0.1f;
              for(auto& x:chroma)x*=.995f;
              if(e[M::AutoKey]>.5f){
                if(int(v[1])==0)mask=0xab5;
                float bestScore=-1;
                for(int root=0;root<12;++root){float score=0;for(int k=0;k<12;++k)if(mask&(1<<k))score+=chroma[(k+root)%12];
                  if(score>bestScore){bestScore=score;key=root;}}
              }
              detectedKey.store(key,std::memory_order_relaxed);
              float dist=100;int allowed=int(e[M::Notes]);
              for(int t=int(std::floor(midi))-6;t<=int(std::ceil(midi))+6;++t)
                if((mask&(1<<((t-key+120)%12)))&&(allowed&(1<<((t+120)%12))))
                  if(std::abs(t-midi)<dist){dist=std::abs(t-midi);target=float(t);}
              float amount=v[3]*.01f;
              if(int(e[M::Mode])==1)amount=1;
              if(int(e[M::Mode])==3)amount=jmin(1.f,amount*1.3f);
              float flex=1-e[M::Flex]*.006f*jlimit(0.f,1.f,std::abs(target-midi)*2);
              correctionTarget=std::pow(2.f,((target-midi)*amount*flex+v[5]+e[M::Detune]*.01f)/12);
              detected=pitchHz;targetHz=pitchHz*correctionTarget;
            }else{correctionTarget=1;detected=targetHz=0;}
          }
          correction+=coef(v[2]*(.15+v[4]*.018+e[M::Humanize]*.02)*(int(e[M::Engine])?1.6:1))*(correctionTarget-correction);
          double span=sr*.04;phase+=(1-correction)/span;phase-=std::floor(phase);
          double q=std::fmod(phase+.5,1.),w=.5-.5*std::cos(6.2831853*phase);
          for(int c=0;c<ch;++c)out[c]=float(w*read(c,sr*.005+phase*span)+(1-w)*read(c,sr*.005+q*span));
        }
        if(++head==size)head=0;
      }
      inPeak=jmax(inPeak,d);for(int c=0;c<ch;++c)inputPeak[c]=jmax(inputPeak[c],std::abs(dry[c]));
      float output[2]{};
      for(int c=0;c<ch;++c){float x=off?aligned[c]:aligned[c]+wet*(out[c]-aligned[c]);output[c]=std::isfinite(x)?x:0;b.setSample(c,i,output[c]);peak=jmax(peak,std::abs(output[c]));
        channelPeak[c]=jmax(channelPeak[c],std::abs(output[c]));
        if(kind==imperial){auto& h=outHistory[c];float a=h[0],z=h[1],next=output[c];tp=jmax(tp,std::abs(next));
          for(int k=1;k<4;++k){float t=k*.25f;float y=z+.5f*t*(next-a+t*(2*a-5*z+4*next-h[2]+t*(3*(z-next)+h[2]-a)));tp=jmax(tp,std::abs(y));}
          h[0]=z;h[1]=next;h[2]=next+(next-z);
        }}
      if(kind==imperial)meter(output[0],ch>1?output[1]:0,ch);
      if(kind==dynasty){
        dynastyPeak=jmax(dynastyPeak,std::abs(output[0]));
        if(++dynastyCount>=jmax(1,int(dynastyPeriod/1024))){
          dynastyWave[dynastyIndex].store(dynastyPeak,std::memory_order_relaxed);
          dynastyIndex=(dynastyIndex+1)%1024;dynastyHead.store(dynastyIndex,std::memory_order_relaxed);
          dynastyCount=0;dynastyPeak=0;
        }
      }
      if(lookahead>0&&++head==size)head=0;
      if(kind==gate){
        gatePeak=jmax(gatePeak,d);gateGain=smGain;
        if(++gateSamples>=jmax(1,int(sr/125))){
          gateLevel[gateIndex].store(gatePeak,std::memory_order_relaxed);
          gateActivity[gateIndex].store(gateGain,std::memory_order_relaxed);
          gateIndex=(gateIndex+1)%256;gateHead.store(gateIndex,std::memory_order_relaxed);
          gateSamples=0;gatePeak=0;
        }
      }
      traceGain[th].store(Decibels::gainToDecibels(jmax(.0001f,smGain),-80.f),std::memory_order_relaxed);
      trace[th].store(.5f*(dry[0]+dry[1]),std::memory_order_relaxed);th=(th+1)%512;
      traceOut[(th+511)%512].store(ch>1?.5f*(output[0]+output[1]):output[0],std::memory_order_relaxed);
      float measured=kind==imperial?(off?1.f:appliedLimiterGain):smGain;
      gr=jmax(gr,-Decibels::gainToDecibels(jmax(.0001f,measured),-80.f));
    }
    if(kind==tiara)for(int band=0;band<5;++band)eqMatchPower[band].store(analysisPower[band],std::memory_order_relaxed);
    traceHead.store(th,std::memory_order_relaxed);level.store(peak);reduction.store(gr);
    inputDb.store(Decibels::gainToDecibels(inPeak,-100.f));
    for(int c=0;c<2;++c){outputChannelDb[c].store(Decibels::gainToDecibels(c<ch?channelPeak[c]:0.f,-100.f));
      inputChannelDb[c].store(Decibels::gainToDecibels(inputPeak[jmin(c,ch-1)],-100.f));}
    gainDb.store(Decibels::gainToDecibels(jmax(.0001f,smGain),-80.f));
    if(kind==imperial)truePeakDb.store(Decibels::gainToDecibels(tp,-100.f));
    if(kind==sovereign)for(int k=0;k<4;++k)learnedNoise[k].store(noise[k],std::memory_order_relaxed);
    if(kind==dynasty||kind==monarch||kind==imperial){
      int tail=kind==dynasty?int(sr*96.1):delaySamples+512;
      tailRemaining.store(peak>1.e-7f?tail:jmax(0,tailRemaining.load()-n));
    }
  }
  XmlElement snapshot()const{XmlElement x("RoyalFX");x.setAttribute("kind",int(kind));x.setAttribute("program",program);for(int i=0;i<count;++i)x.setAttribute(p[i]->getParameterID(),double(p[i]->getValue()));x.setAttribute("mix",double(static_cast<RangedAudioParameter*>(mix)->getValue()));x.setAttribute("bypass",double(static_cast<RangedAudioParameter*>(bypass)->getValue()));
    for(int i=0;i<extraCount;++i)x.setAttribute(extra[i]->getParameterID(),double(extra[i]->getValue()));
    if(kind==tiara)for(int k=0;k<5;++k)x.setAttribute("match"+String(k),double(matchTarget[k].load()));
    if(kind==sovereign)for(int k=0;k<CrownNoiseFFT::bins;++k)x.setAttribute("spectrum"+String(k),double(noiseFFT.profile[k].load()));
    if(kind==sovereign)for(int k=0;k<4;++k)x.setAttribute("noise"+String(k),double(learnedNoise[k].load(std::memory_order_relaxed)));
    return x;}
  bool restore(const XmlElement& x){if(!x.hasTagName("RoyalFX")||x.getIntAttribute("kind",-1)!=int(kind))return false;for(int i=0;i<count;++i){double v=x.getDoubleAttribute(p[i]->getParameterID(),kind==tiara&&i>=10?1:-1);if(v<0||v>1)return false;}
    for(int i=0;i<extraCount;++i){double v=x.getDoubleAttribute(extra[i]->getParameterID(),extra[i]->getDefaultValue());if(!(v>=0&&v<=1))return false;}
    program=jlimit(0,2,x.getIntAttribute("program",0));
    for(int i=0;i<count;++i)p[i]->setValueNotifyingHost(float(x.getDoubleAttribute(p[i]->getParameterID(),kind==tiara&&i>=10?1:0)));
    for(int i=0;i<extraCount;++i)extra[i]->setValueNotifyingHost(float(x.getDoubleAttribute(extra[i]->getParameterID(),extra[i]->getDefaultValue())));
    mix->setValueNotifyingHost(float(x.getDoubleAttribute("mix",1)));bypass->setValueNotifyingHost(float(x.getDoubleAttribute("bypass",0)));
    if(kind==tiara)for(int k=0;k<5;++k)matchTarget[k].store(float(x.getDoubleAttribute("match"+String(k),0)));
    if(kind==sovereign){for(int k=0;k<CrownNoiseFFT::bins;++k)noiseFFT.profile[k].store(float(x.getDoubleAttribute("spectrum"+String(k),0)));noiseFFT.restoreProfile();for(int k=0;k<4;++k)learnedNoise[k].store(float(x.getDoubleAttribute("noise"+String(k),0)),std::memory_order_relaxed);restoreNoise.store(true);}
    return true;}
  void getStateInformation(MemoryBlock& b)override{copyXmlToBinary(snapshot(),b);}
  void setStateInformation(const void* d,int n)override{if(auto x=getXmlFromBinary(d,n))restore(*x);}
  AudioProcessorParameter* getBypassParameter()const override{return bypass;}
  bool hasEditor()const override{return true;}
  AudioProcessorEditor* createEditor()override;
  bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
  int program=0;
  int getNumPrograms()override{return 3;}
  int getCurrentProgram()override{return program;}
  const String getProgramName(int n)override{
    static const char* labels[total][2]={{"Low shelf","Dynamic presence"},{"Warm colour","Driven lead"},
      {"Natural room","Tight drums"},{"Gentle vocal","Bright vocal"},{"Natural tuning","Hard tuning"},
      {"Gentle ride","Fast ride"},{"Light cleanup","Strong cleanup"},{"Smooth half-time","Rhythmic chop"},{"Transparent peak","Loud output"}};
    return n==0?"Default":n>=1&&n<=2?String(labels[kind][n-1]):String();
  }
  void setCurrentProgram(int n)override{
    if(n<0||n>2)return;
    program=n;
    for(int i=0;i<extraCount;++i)extra[i]->setValueNotifyingHost(extra[i]->getDefaultValue());
    for(int i=0;i<count;++i){auto spec=specs[kind][i];float v=spec.initial;
      if(n>0){
            static constexpr float recipes[RoyalFX::total][2][12]={
              {{120,-2, .8f,1,0,-24,4000,1,1,2},{250,-3,1.2f,0,1,-22,2800,2,1,0}},
              {{9,0,8000,0,-1},{22,1,11000,-2,-4}},
              {{-42,-35,3,90,170,80,3},{-30,-70,1,45,90,120,6}},
              {{4500,8500,-28,4,2,80},{6000,14000,-32,10,.5f,45}},
              {{0,0,90,55,75,0},{0,0,10,100,0,0}},
              {{-20,45,600,5,-55},{-15,85,120,12,-48}},
              {{45,5,3,65,0},{80,18,1,100,0}},
              {{2,100,35,1,10000},{1,140,8,1,7500}},
              {{2,-1.5f,150,7},{6,-1,65,4}}
            };

        v=kind==tiara&&i>=10?1.f:jlimit(spec.lo,spec.hi,recipes[kind][n-1][i]);
      }
      auto* param=p[i];param->beginChangeGesture();param->setValueNotifyingHost(param->convertTo0to1(v));param->endChangeGesture();
    }
  }
  void changeProgramName(int,const String&)override{}
};

struct RoyalView final : AudioProcessorEditor, private Timer {
  RoyalFX& fx;
  CrownAssetFace skin;
  struct Scope final : Component {
    RoyalFX& fx;Suite::CrownFace& skin;
    int dragBand=0;
    std::function<void(int)> selectBand;
    Scope(RoyalFX& f,Suite::CrownFace& s):fx(f),skin(s){}
    void paint(Graphics& g)override{
      auto r=getLocalBounds().toFloat().reduced(1);
      auto* art=dynamic_cast<CrownAssetFace*>(&skin);
      bool asset=art&&art->showArt;
      if(!asset){
        g.setColour(Colour(0xff11191d));g.fillRoundedRectangle(r,7);
        g.setColour(Colour(0xff334047));g.drawRoundedRectangle(r,7,1);
      }
      if(fx.kind==RoyalFX::imperial){
        if(!asset){skin.vu(g,r.reduced(3),-fx.reduction.load());return;}
        Graphics::ScopedSaveState clip(g);g.reduceClipRegion(getLocalBounds());
        float t=jlimit(0.f,1.f,1.f-fx.reduction.load()/48.f);
        float a=-.75f+1.5f*t,cx=r.getWidth()*.5f,cy=r.getHeight()*1.49f;
        g.setColour(Colour(0xff342419));
        g.drawLine(cx,cy,cx+std::sin(a)*r.getWidth()*.56f,cy-std::cos(a)*r.getHeight()*1.36f,2.f);
        g.setFont(Font("Segoe UI",r.getHeight()*.095f,Font::plain).withExtraKerningFactor(.12f));
        g.drawText("GAIN REDUCTION",Rectangle<float>(r.getWidth()*.29f,r.getHeight()*.83f,
          r.getWidth()*.43f,r.getHeight()*.13f).toNearestInt(),Justification::centred);
        return;
      }
      auto plot=asset?r.reduced(6,r.getHeight()<65?3:12):r.reduced(14,18);
      g.setFont(skin.font(11));g.setColour(Colour(0xffb5c1c2));
      String status;
      if(fx.kind==RoyalFX::monarch)status="Detected  "+String(fx.detected.load(),1)+" Hz    Target  "+String(fx.targetHz.load(),1)+" Hz";
      else if(fx.kind==RoyalFX::imperial)status="Input  "+String(fx.inputDb.load(),1)+" dB    Output  "+String(Decibels::gainToDecibels(fx.level.load(),-100.f),1)+" dB    "+
        String(fx.lufs.load(),1)+" LUFS    "+String(fx.truePeakDb.load(),1)+" dBTP";
      else if(fx.kind==RoyalFX::gate||fx.kind==RoyalFX::regalia)status="Gain reduction  "+String(fx.reduction.load(),1)+" dB";
      else if(fx.kind==RoyalFX::majesty)status="Gain adjustment  "+String(fx.gainDb.load(),1)+" dB";
      else if(fx.kind==RoyalFX::dynasty)status="Rhythm  "+String(int(fx.val(0))+1)+" / 5    Output waveform";
      else status="Live spectrum  /  "+String(Decibels::gainToDecibels(fx.level.load(),-100.f),1)+" dB";
      if(getHeight()>=65)g.drawFittedText(status,12,1,getWidth()-24,16,Justification::centredLeft,1,.7f);
      g.setColour(skin.shade(Suite::steel).withAlpha(.7f));
      for(int i=1;i<10;++i)g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/10),plot.getY(),plot.getBottom());
      for(int i=1;i<4;++i)g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*i/4),plot.getX(),plot.getRight());
      Path p;int h=fx.traceHead.load(std::memory_order_relaxed);
      if(fx.kind==RoyalFX::tiara||fx.kind==RoyalFX::sceptre||fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::sovereign||fx.kind==RoyalFX::majesty){
        // FFT runs on the message thread; the audio thread only publishes samples.
        for(int pass=0;pass<(fx.kind==RoyalFX::sceptre?2:1);++pass){
        std::array<std::complex<float>,512> bins{};
        for(int i=0;i<512;++i){
          float window=.5f-.5f*std::cos(float(6.28318530718*i/511));
          bins[i]=(pass?fx.traceOut:fx.trace)[(h+i)%512].load(std::memory_order_relaxed)*window;
        }
        for(int i=1,j=0;i<512;++i){int bit=256;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j)std::swap(bins[i],bins[j]);}
        for(int len=2;len<=512;len*=2){
          auto step=std::polar(1.f,float(-6.28318530718/len));
          for(int i=0;i<512;i+=len){std::complex<float> w(1,0);
            for(int j=0;j<len/2;++j){auto u=bins[i+j],v=bins[i+j+len/2]*w;bins[i+j]=u+v;bins[i+j+len/2]=u-v;w*=step;}}
        }
        Path spectrum;
        for(int x=0;x<int(plot.getWidth());++x){
          double hz=20*std::pow(1000.,x/plot.getWidth());
          int bin=jlimit(1,255,int(hz*512/fx.sr));
          float db=Decibels::gainToDecibels(std::abs(bins[bin])/128.f,-90.f);
          float y=plot.getBottom()-jlimit(0.f,1.f,(db+75)/75)*plot.getHeight();
          if(!x)spectrum.startNewSubPath(plot.getX(),y);else spectrum.lineTo(plot.getX()+x,y);
        }
        skin.fillUnder(g,spectrum,plot.getBottom(),plot,pass?.25f:.10f);
        g.setColour(skin.glow().withAlpha(pass?.9f:.32f));g.strokePath(spectrum,PathStrokeType(1.2f));
        }
      }
      if(fx.kind==RoyalFX::tiara){
        RoyalFX::Biquad f1,f2;f1.set(fx.sr,fx.val(0),fx.val(2),fx.val(1),int(fx.val(3)));
        f2.set(fx.sr,fx.val(6),fx.val(8),fx.val(7),int(fx.val(9)));
        auto response=[](const RoyalFX::Biquad& f,std::complex<double> z){
          return (f.b0+f.b1*z+f.b2*z*z)/(1.+f.a1*z+f.a2*z*z);
        };
        for(int x=0;x<int(plot.getWidth());++x){
          double hz=20*std::pow(1000.,x/plot.getWidth());
          auto z=std::polar(1.,-6.28318530718*hz/fx.sr);
          auto a=fx.val(10)>.5f?response(f1,z):std::complex<double>(1,0);
          auto b=fx.val(11)>.5f?response(f2,z):std::complex<double>(1,0);
          double db=20*std::log10(jmax(1.e-8,std::abs(a*b)));
          float y=plot.getCentreY()-jlimit(-20.,20.,db)*plot.getHeight()/40;
          if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);
        }
        skin.fillUnder(g,p,plot.getCentreY(),plot,.30f);
        g.setFont(skin.font(10));g.setColour(skin.shade(Suite::muted));
        if(!asset)for(int hz:{20,50,100,200,500,1000,2000,5000,10000,20000}){
          float x=plot.getX()+float(std::log(hz/20.)/std::log(1000.))*plot.getWidth();
          g.drawText(hz>=1000?String(hz/1000)+"k":String(hz),
                     int(x)-15,int(plot.getBottom())+1,30,12,Justification::centred);
        }
        if(!asset)for(int db:{-20,-10,0,10,20})g.drawText(String(db),1,int(plot.getCentreY()-db*plot.getHeight()/40)-6,18,12,Justification::centredLeft);
        for(int i:{0,6}){float x=plot.getX()+float(std::log(fx.val(i)/20)/std::log(1000.))*plot.getWidth();
          float y=plot.getCentreY()-fx.val(i+1)*plot.getHeight()/40;
          g.setColour((i==0?Colour(0xff72d5ed):Colour(0xffd98feb)).withAlpha(fx.val(i==0?10:11)<.5f?.25f:dragBand==i?1.f:.6f));g.fillEllipse(x-5,y-5,10,10);
          g.setColour(Colour(0xff10171b));g.fillEllipse(x-2,y-2,4,4);}
      }else if(fx.kind==RoyalFX::monarch){
        // The note target and measured fundamental are independent signals.
        float detected=fx.detected.load(),target=fx.targetHz.load();
        for(int n=36;n<=96;n+=12){
          float y=plot.getBottom()-(n-36)*plot.getHeight()/60;
          g.setColour(skin.shade(Suite::steel));g.drawHorizontalLine(int(y),plot.getX(),plot.getRight());
        }
        if(detected>0&&target>0){
          auto yFor=[&](float hz){return plot.getBottom()-jlimit(0.f,60.f,69.f+12*std::log2(hz/440.f)-36)*plot.getHeight()/60;};
          g.setColour(skin.glow().interpolatedWith(Colour(0xff6dcaff),.38f));g.fillEllipse(plot.getCentreX()-6,yFor(detected)-6,12,12);
          g.setColour(skin.glow());g.drawHorizontalLine(int(yFor(target)),plot.getX(),plot.getRight());
        }

        if(detected>0&&target>0){
          static constexpr const char* pitchNames[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
          int midi=int(std::round(69+12*std::log2(target/440.f)));
          g.setColour(Colour(0xffe5e7e3));g.setFont(Font(30.f,Font::bold));
          g.drawText(pitchNames[(midi+120)%12],plot.toNearestInt().removeFromTop(45),Justification::centred);
        }
        g.setFont(skin.font(10));
        // The keyboard selects the key used by the pitch detector.
        static constexpr const char* notes[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
        float kw=plot.getWidth()/12;
        for(int n=0;n<12;++n){auto key=Rectangle<float>(plot.getX()+n*kw,plot.getBottom()-19,kw-2,18);
          g.setColour(n==int(fx.val(0))?skin.glow():skin.shade(Suite::steel));g.fillRoundedRectangle(key,2);
          g.setColour(n==int(fx.val(0))?skin.shade(Suite::base):Colour(0xffe5e7e3));g.drawText(notes[n],key.toNearestInt(),Justification::centred);}
      }else if(false && fx.kind==RoyalFX::majesty){
        float gain=fx.gainDb.load(),lim=jmax(1.f,fx.val(3));
        auto track=plot.reduced(plot.getWidth()*.38f,8.f);
        g.setColour(skin.shade(Suite::steel));g.fillRoundedRectangle(track,5);
        float y=track.getCentreY()-jlimit(-1.f,1.f,gain/lim)*track.getHeight()*.45f;
        g.setColour(skin.glow());g.fillRoundedRectangle(Rectangle<float>(track.getX(),y-3,track.getWidth(),6),3);
        g.setColour(skin.shade(Suite::muted));g.drawText("+"+String(lim,0)+" dB",int(track.getRight())+8,int(track.getY()),70,18,Justification::centredLeft);
        g.drawText("−"+String(lim,0)+" dB",int(track.getRight())+8,int(track.getBottom())-18,70,18,Justification::centredLeft);
      }else if(fx.kind==RoyalFX::imperial){
        float x=plot.getX();
        for(int i=0;i<512;++i){
          float y=plot.getCentreY()-jlimit(-1.f,1.f,fx.traceOut[(h+i)%512].load())*plot.getHeight()*.46f;
          if(i==0)p.startNewSubPath(x,y);else p.lineTo(plot.getX()+plot.getWidth()*i/511,y);
        }
        Path reduction;
        for(int i=0;i<512;++i){float db=fx.traceGain[(h+i)%512].load();
          float y=plot.getY()+jlimit(0.f,1.f,-db/24)*plot.getHeight();
          if(!i)reduction.startNewSubPath(plot.getX(),y);else reduction.lineTo(plot.getX()+plot.getWidth()*i/511,y);}
        g.setColour(skin.glow().interpolatedWith(Colour(0xffba8aff),.40f));g.strokePath(reduction,PathStrokeType(1.4f));
      }else if(fx.kind==RoyalFX::sceptre){
        float drive=Decibels::decibelsToGain(fx.val(0));int mode=int(fx.val(1));
        for(int i=0;i<=200;++i){float x=-1+2*i/200.f,v=x*drive;
          float y=mode==1?std::atan(v*2)*.63662f:mode==2?jlimit(-1.f,1.f,v):std::tanh(v);
          auto pt=Point<float>(plot.getX()+plot.getWidth()*i/200,plot.getCentreY()-y*plot.getHeight()*.45f);
          if(!i)p.startNewSubPath(pt);else p.lineTo(pt);}
      }else if(fx.kind==RoyalFX::gate){
        float threshold=fx.val(0),range=fx.val(1),ratio=fx.val(6);
        for(int x=0;x<int(plot.getWidth());++x){
          float in=-80+80*x/plot.getWidth(),out=in+jmax(range,jmin(0.f,(in-threshold)*(ratio-1)));
          float y=plot.getBottom()-jlimit(0.f,1.f,(out+80)/80)*plot.getHeight();
          if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);
        }
      }else if(fx.kind!=RoyalFX::sceptre&&fx.kind!=RoyalFX::regalia&&fx.kind!=RoyalFX::sovereign&&fx.kind!=RoyalFX::majesty){
        for(int x=0;x<int(plot.getWidth());++x){
          int idx=(h+int(512.*x/plot.getWidth()))%512;
          float v=fx.traceOut[idx].load(std::memory_order_relaxed);
          float y=plot.getCentreY()-jlimit(-1.f,1.f,v*2)*plot.getHeight()*.45f;
          if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);
        }
      }
      if(fx.kind==RoyalFX::regalia){
        auto xFor=[&](float hz){return plot.getX()+float(std::log(hz/20.)/std::log(1000.))*plot.getWidth();};
        float x1=xFor(fx.val(0)),x2=xFor(fx.val(1));
        g.setColour(skin.glow().withAlpha(.16f));g.fillRect(Rectangle<float>(x1,plot.getY(),jmax(1.f,x2-x1),plot.getHeight()));
        g.setColour(skin.glow());g.drawVerticalLine(int(x1),plot.getY(),plot.getBottom());g.drawVerticalLine(int(x2),plot.getY(),plot.getBottom());
      }
      if(fx.kind==RoyalFX::sovereign){
        g.setColour(skin.glow().withAlpha(.7f));
        for(int i=0;i<4;++i){float noise=fx.learnedNoise[i].load(std::memory_order_relaxed);
          float y=plot.getBottom()-jlimit(0.f,1.f,noise*4)*plot.getHeight();
          float x1=plot.getX()+i*plot.getWidth()/4,x2=x1+plot.getWidth()/4;
          g.drawHorizontalLine(int(y),x1,x2-2);}
      }
      if(fx.kind!=RoyalFX::tiara)skin.fillUnder(g,p,fx.kind==RoyalFX::gate?plot.getBottom():plot.getCentreY(),plot,.23f);
      if(fx.kind==RoyalFX::tiara){
        ColourGradient bands(Colour(0xffbd86f5),plot.getX(),0,Colour(0xffef83ac),plot.getRight(),0,false);
        bands.addColour(.38,Colour(0xff4bd5e3));bands.addColour(.68,Colour(0xffedc66b));g.setGradientFill(bands);
      }else g.setColour(skin.glow());
      g.strokePath(p,PathStrokeType(1.8f));
    }
    void mouseDown(const MouseEvent& e)override{
      if(fx.kind==RoyalFX::monarch){
        auto plot=getLocalBounds().toFloat().reduced(14,18);
        if(e.y>=plot.getBottom()-22){int n=jlimit(0,11,int((e.x-plot.getX())*12/plot.getWidth()));
          auto* p=fx.p[0];p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(float(n)));p->endChangeGesture();}
        return;
      }
      if(fx.kind==RoyalFX::gate||fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::sceptre){mouseDrag(e);return;}
      if(fx.kind!=RoyalFX::tiara)return;
      float t=jlimit(0.f,1.f,(float(e.x)-15)/jmax(1,getWidth()-30));
      float hz=float(20*std::pow(1000.,t));
      dragBand=std::abs(std::log(hz/fx.val(0)))<=std::abs(std::log(hz/fx.val(6)))?0:6;
      if(selectBand)selectBand(dragBand);
      if(e.mods.isPopupMenu()){
        auto* gain=fx.p[dragBand+1];gain->setValueNotifyingHost(gain->convertTo0to1(0));
        fx.p[dragBand==0?10:11]->setValueNotifyingHost(0);
        return;
      }
      if(e.getNumberOfClicks()==2){
        // Reuse the closest neutral band for a new node.
        if(std::abs(fx.val(1))<.01f)dragBand=0;
        else if(std::abs(fx.val(7))<.01f)dragBand=6;
        if(selectBand)selectBand(dragBand);
      }
      mouseDrag(e);
    }
    void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w)override{
      if(fx.kind!=RoyalFX::tiara)return;
      auto* q=fx.p[dragBand+2];q->setValueNotifyingHost(q->convertTo0to1(jlimit(.2f,12.f,fx.val(dragBand+2)*std::exp(w.deltaY))));
    }
    void mouseDrag(const MouseEvent& e)override{
      auto set=[&](int i,float val){auto* p=fx.p[i];p->setValueNotifyingHost(p->convertTo0to1(val));};
      float t0=jlimit(0.f,1.f,(float(e.x)-15)/jmax(1,getWidth()-30));
      if(fx.kind==RoyalFX::gate){set(0,-80+80*t0);return;}
      if(fx.kind==RoyalFX::regalia){
        int band=std::abs(std::log((1000+19000*t0)/fx.val(0)))<std::abs(std::log((1000+19000*t0)/fx.val(1)))?0:1;
        set(band,jlimit(fx.specs[fx.kind][band].lo,fx.specs[fx.kind][band].hi,1000+19000*t0));return;
      }
      if(fx.kind==RoyalFX::sceptre){set(0,36*t0);return;}
      if(fx.kind!=RoyalFX::tiara)return;
      set(10+int(dragBand!=0),1);
      float t=jlimit(0.f,1.f,(float(e.x)-15)/jmax(1,getWidth()-30));
      set(dragBand,float(20*std::pow(1000.,t)));
      set(dragBand+1,jlimit(-18.f,18.f,(getHeight()*.5f-e.y)*40/jmax(1,getHeight()-38)));
    }
  } scope;
  std::vector<std::unique_ptr<Slider>> knobs;
  std::vector<std::unique_ptr<SliderParameterAttachment>> attachments;
  std::array<std::unique_ptr<ComboBox>,12> selectors;
  TextButton bandButtons[2],bandPower[2];
  TextButton more{"More"};
  bool advancedPage=false;
  std::vector<std::pair<Rectangle<int>,String>> sections;
  int selectedBand=0;
  void chooseBand(int b){
    selectedBand=b==6?6:0;scope.dragBand=selectedBand;
    bandButtons[0].setToggleState(selectedBand==0,dontSendNotification);
    bandButtons[1].setToggleState(selectedBand==6,dontSendNotification);
    resized();repaint();
  }
  ComboBox presets,appearance;TextButton save{"Save"},power{"Bypass"};
  std::unique_ptr<ButtonParameterAttachment> powerLink;
  Array<File> files;
  explicit RoyalView(RoyalFX& f):AudioProcessorEditor(f),fx(f),skin(int(f.kind),int(std::array<int,9>{3,4,5,6,7,8,9,11,12}[f.kind])),scope(f,skin){
    for(int i=0;i<2;++i){bandButtons[i].setButtonText("Band "+String(i+1));bandPower[i].setButtonText("On");}
    skin.configure(fx.getName());setLookAndFeel(&skin);
    addAndMakeVisible(appearance);KksTheme::bind(appearance,Suite::pref(fx.getName()),0,[this]{
      skin.configure(fx.getName());sendLookAndFeelChange();repaint();});
    addAndMakeVisible(scope);addAndMakeVisible(presets);addAndMakeVisible(save);addAndMakeVisible(power);
    addAndMakeVisible(more);more.setTooltip("Advanced settings");more.onClick=[this]{
      advancedPage=!advancedPage;skin.showArt=!advancedPage;
      more.setButtonText(advancedPage?"Back":"More");
      resized();repaint();
    };
    power.setClickingTogglesState(true);powerLink=std::make_unique<ButtonParameterAttachment>(*fx.bypass,power);
    for(int i=0;i<fx.count;++i){
      auto s=std::make_unique<Slider>();addAndMakeVisible(*s);assetDial(*s);
      s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s->setTextBoxStyle(Slider::TextBoxBelow,false,85,21);
      s->setTextValueSuffix(fx.specs[fx.kind][i].unit);s->setTooltip(fx.specs[fx.kind][i].label);
      StringArray choices;
      if(fx.kind==RoyalFX::tiara&&(i==3||i==9))choices={"Bell","Low shelf","High shelf","Notch"};
      if(fx.kind==RoyalFX::sceptre&&i==1)choices={"Soft","Warm","Hard"};
      if(fx.kind==RoyalFX::monarch&&i==0)choices={"C","C♯","D","E♭","E","F","F♯","G","A♭","A","B♭","B"};
      if(fx.kind==RoyalFX::monarch&&i==1)choices={"Chromatic","Major","Minor","Whole tone"};
      if(fx.kind==RoyalFX::sovereign&&i==4)choices={"Adaptive","Learn","Frozen"};
      if(fx.kind==RoyalFX::dynasty&&i==0)choices={"1/4 beat","1/2 beat","1 beat","2 beats","4 beats"};
      if((fx.kind==RoyalFX::tiara&&i==4)||(fx.kind==RoyalFX::dynasty&&i==3))choices={"Off","On"};
      if(fx.kind==RoyalFX::tiara&&(i==10||i==11))choices={"Off","On"};
      attachments.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.p[i],*s));
      const auto& spec=fx.specs[fx.kind][i];
      if(String(spec.unit).trim()=="Hz")useFrequencyKnobDrag(*s);
      else if(spec.step/(spec.hi-spec.lo)<.025f)
        s->setMouseDragSensitivity(String(spec.unit).trim()=="ms"?700:600);
      if(!choices.isEmpty()){
        auto box=std::make_unique<ComboBox>();addAndMakeVisible(*box);
        box->addItemList(choices,1);box->setSelectedItemIndex(int(fx.val(i)),dontSendNotification);
        box->onChange=[this,i]{auto* p=fx.p[i];p->beginChangeGesture();
          p->setValueNotifyingHost(p->convertTo0to1(float(selectors[i]->getSelectedItemIndex())));p->endChangeGesture();};
        selectors[i]=std::move(box);
      }
      knobs.push_back(std::move(s));
    }
    auto s=std::make_unique<Slider>();addAndMakeVisible(*s);assetDial(*s);s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle(Slider::TextBoxBelow,false,85,21);s->setTextValueSuffix(" %");
    attachments.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.mix,*s));knobs.push_back(std::move(s));
    knobs.back()->setMouseDragSensitivity(600);
    refresh();presets.onChange=[this]{
      int n=presets.getSelectedId();
      if(n>=1&&n<=3)fx.setCurrentProgram(n-1);else if(isPositiveAndBelow(n-100,files.size())){if(auto x=XmlDocument::parse(files[n-100]))fx.restore(*x);}
    };
    save.onClick=[this]{CrownStore::ask(this,[w=SafePointer<RoyalView>(this)](String name){
      if(w){auto x=w->fx.snapshot();CrownStore::save(w->fx.getName(),name,x);w->refresh();}
    });};
    if(fx.kind==RoyalFX::tiara){
      scope.selectBand=[this](int i){chooseBand(i);};
      for(int b=0;b<2;++b){addAndMakeVisible(bandButtons[b]);bandButtons[b].setClickingTogglesState(true);
        bandButtons[b].onClick=[this,b]{chooseBand(b?6:0);};
        addAndMakeVisible(bandPower[b]);bandPower[b].setClickingTogglesState(true);
        bandPower[b].onClick=[this,b]{fx.p[10+b]->setValueNotifyingHost(bandPower[b].getToggleState()?1.f:0.f);};}
    }
    setResizable(true,true);int h=roundToInt(768.*skin.sourceHeight/1536.);
    setResizeLimits(640,roundToInt(640.*skin.sourceHeight/1536.),1100,roundToInt(1100.*skin.sourceHeight/1536.));
    getConstrainer()->setFixedAspectRatio(1536./skin.sourceHeight);setSize(768,h);startTimerHz(20);
    if(fx.kind==RoyalFX::tiara)chooseBand(0);
  }
  ~RoyalView()override{stopTimer();setLookAndFeel(nullptr);}
  void refresh(){presets.clear(dontSendNotification);presets.setTextWhenNothingSelected("Presets");
    static const char* labels[RoyalFX::total][2]={{"Low shelf","Dynamic presence"},{"Warm colour","Driven lead"},
      {"Natural room","Tight drums"},{"Gentle vocal","Bright vocal"},{"Natural tuning","Hard tuning"},
      {"Gentle ride","Fast ride"},{"Light cleanup","Strong cleanup"},{"Smooth half-time","Rhythmic chop"},{"Transparent peak","Loud output"}};
    presets.addItemList({"Default",labels[fx.kind][0],labels[fx.kind][1]},1);files=CrownStore::files(fx.getName());
    if(!files.isEmpty())presets.addSectionHeading("My presets");int i=100;for(auto& f:files)presets.addItem(f.getFileNameWithoutExtension(),i++);
  }
  void timerCallback()override{scope.repaint();if(fx.kind==RoyalFX::sceptre||fx.kind==RoyalFX::majesty||fx.kind==RoyalFX::sovereign)repaint();
    for(int i=0;i<fx.count;++i)if(selectors[i])selectors[i]->setSelectedItemIndex(int(fx.val(i)),dontSendNotification);
    if(fx.kind==RoyalFX::tiara)for(int i=0;i<2;++i)bandPower[i].setToggleState(fx.val(10+i)>.5f,dontSendNotification);
    if(++themeTick>=10){themeTick=0;auto file=Suite::pref(fx.getName());
      String key=String(Suite::read("KingKStudio DAW",0))+"/"+String(int(KksTheme::mode(file)))+"/"+String(KksTheme::own(file,0));
      if(key!=lastTheme){lastTheme=key;skin.configure(fx.getName());sendLookAndFeelChange();repaint();}}}
  int themeTick=0;String lastTheme;

  String controlName(int i)const {
    return i==fx.count?"Mix":fx.specs[fx.kind][i].label;
  }
  Component* control(int i,bool dial){
    if(i<0||i>fx.count)return nullptr;
    if(!dial&&i<fx.count&&selectors[i])return selectors[i].get();
    return knobs[i].get();
  }
  void resized()override{
    auto r=getLocalBounds();if(r.isEmpty())return;
    for(auto& k:knobs)k->setVisible(false);
    for(auto& k:selectors)if(k)k->setVisible(false);
    for(auto& b:bandButtons)b.setVisible(false);
    for(auto& b:bandPower)b.setVisible(false);
    appearance.setVisible(advancedPage);scope.setVisible(!advancedPage);
    auto get=[this](int i,bool d){return control(i,d);};
    auto name=[this](int i){return controlName(i);};
    if(advancedPage){
      skin.advancedHeader(r,presets,save,power,more,appearance);
      skin.advanced(r,fx.count+1,get,name);
    }else{
      skin.header(r,presets,save,power,more);
      skin.primary(r,get,name);
      scope.setBounds(skin.box(skin.layout["s"],r));
    }
  }
  void paint(Graphics& g)override{
    if(advancedPage){
      skin.face(g,getLocalBounds().toFloat());
      skin.drawCaptions(g);
    }else{
      skin.drawFace(g,getLocalBounds());
      skin.drawCaptions(g);
      Graphics::ScopedSaveState state(g);
      g.addTransform(AffineTransform::scale(getWidth()/1536.f,getHeight()/float(skin.sourceHeight)));
      auto peak=[](auto& trace){
        float v=0;for(auto& x:trace)v=jmax(v,std::abs(x.load(std::memory_order_relaxed)));
        return Decibels::gainToDecibels(v,-100.f);
      };
      auto needle=[&](Rectangle<int> clip,float cx,float cy,float radius,float db){
        Graphics::ScopedSaveState clipState(g);g.reduceClipRegion(clip);
        float a=-.77f+1.54f*jlimit(0.f,1.f,(db+24.f)/27.f);
        g.setColour(Colour(0xff33251d));
        g.drawLine(cx,cy,cx+std::sin(a)*radius,cy-std::cos(a)*radius,2.3f);
      };
      auto levelBar=[&](Rectangle<int> r,float db,Rectangle<int> sample){
        float amount=jlimit(0.f,1.f,(db+60.f)/72.f);
        auto lit=skin.source.getClippedImage(sample);
        if(fx.kind==RoyalFX::sceptre){
          int count=24;float step=r.getHeight()/float(count);
          for(int i=0;i<count;++i){
            float y=r.getBottom()-(i+1)*step;
            g.setColour(Colour(0xff211b25));g.fillRect(float(r.getX()),y,float(r.getWidth()),step-2);
            if(i<roundToInt(amount*count))g.drawImage(lit,Rectangle<float>(float(r.getX()),y,float(r.getWidth()),step-2));
          }
        }else{
          g.setColour(Colour(0xff0c1720));g.fillRect(r);
          float height=r.getHeight()*amount;
          g.drawImage(lit,Rectangle<float>(float(r.getX()),r.getBottom()-height,float(r.getWidth()),height));
        }
      };
      if(fx.kind==RoyalFX::tiara){
        levelBar({1333,132,29,269},peak(fx.trace),{1336,290,22,9});
        levelBar({1447,132,29,269},peak(fx.traceOut),{1450,290,22,9});
      }else if(fx.kind==RoyalFX::sceptre){
        needle({396,132,350,134},570,315,151,peak(fx.trace));
        needle({796,132,350,134},970,315,151,peak(fx.traceOut));
        levelBar({1325,390,29,285},peak(fx.trace),{1327,597,25,7});
        levelBar({1446,390,29,285},peak(fx.traceOut),{1448,597,25,7});
      }else if(fx.kind==RoyalFX::majesty){
        needle({1040,466,450,228},1270,755,233,peak(fx.traceOut));
      }else if(fx.kind==RoyalFX::sovereign){
        float in=peak(fx.trace),out=peak(fx.traceOut);
        levelBar({1357,198,24,367},in,{1358,310,21,200});
        levelBar({1447,198,24,367},out,{1448,340,21,200});
        float reduction=jmax(0.f,in-out);
        g.setColour(Colour(0xffe0f3ff));g.setFont(Font("Segoe UI",43.f,Font::plain));
        g.drawText("-"+String(reduction,1)+" dB",725,511,180,55,Justification::centred);
        g.setFont(Font("Segoe UI",17.f,Font::plain));
        g.drawText("NOISE SPEED",733,578,160,22,Justification::centred);
        g.setFont(Font("Segoe UI",25.f,Font::plain));
        g.drawText(String(fx.val(2),1)+" s",743,599,140,32,Justification::centred);
      }
    }
  }
};
#include "RoyalReferenceView.h"
inline AudioProcessorEditor* RoyalFX::createEditor(){return new RoyalReferenceView(*this);}
}
