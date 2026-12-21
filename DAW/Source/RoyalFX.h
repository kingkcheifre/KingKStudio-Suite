#pragma once
#include "SpaceFX.h"
#include <complex>
namespace kks {
// Native processors share the hosted parameter, state and editor contract of SpaceFX.
struct RoyalFX final : AudioPluginInstance {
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
    float tick(float x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return float(y);}
  };
  Kind kind;
  std::array<RangedAudioParameter*,12> p{};
  AudioParameterFloat* mix=nullptr;
  AudioParameterBool* bypass=nullptr;
  int count=0,head=0,clock=0,grain=0,delaySamples=0;
  double sr=44100,phase=0;
  Biquad filters[2][5];
  float env=0,hold=0,smGain=1,noise[4]{},lp[2]{},prev[2]{},pitchHz=0,correction=1;
  float midLow[2]{};
  std::vector<float> ring,peakQueue;
  std::vector<int64_t> peakTime;
  int queueFirst=0,queueCount=0;int64_t sampleClock=0;
  float previous2[2]{},correctionTarget=1;
  std::array<std::atomic<float>,512> trace{};
  std::array<std::atomic<float>,512> traceOut{};
  std::array<std::atomic<float>,512> traceGain{};
  std::atomic<int> traceHead{0};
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
  explicit RoyalFX(Kind k):AudioPluginInstance(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),kind(k){
    for(auto& s:specs[k]){
      if(!s.label)break;
      auto id=String("p")+String(count);
      auto* v=new AudioParameterFloat(ParameterID{id,1},s.label,NormalisableRange<float>(s.lo,s.hi,s.step),s.initial,AudioParameterFloatAttributes().withLabel(s.unit));
      p[count++]=v;addHostedParameter(std::unique_ptr<HostedParameter>(v));
    }
    mix=new AudioParameterFloat(ParameterID{"mix",1},"Mix",0,100,100);
    bypass=new AudioParameterBool(ParameterID{"bypass",1},"Bypass",false);
    addHostedParameter(std::unique_ptr<HostedParameter>(mix));addHostedParameter(std::unique_ptr<HostedParameter>(bypass));
  }
  float val(int i)const{return p[i]?p[i]->convertFrom0to1(p[i]->getValue()):0;}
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
    auto s=l.getMainOutputChannelSet();return s==l.getMainInputChannelSet()&&(s==AudioChannelSet::mono()||s==AudioChannelSet::stereo());
  }
  void prepareToPlay(double rate,int)override{
    sr=rate;ring.assign(2*(int(sr*(kind==dynasty?12.1:kind==monarch?.1:kind==imperial?.02:.001))+32),0);
    delaySamples=int(sr*(kind==imperial?.010:.025));peakQueue.assign(delaySamples+4,0);peakTime.assign(delaySamples+4,0);reset();
    if(kind==imperial)prepareMeter();
    setLatencySamples(kind==imperial?int(sr*.010):kind==monarch?delaySamples:0);
  }
  void reset()override{
    std::fill(ring.begin(),ring.end(),0);for(auto& row:filters)for(auto& f:row)f={};
    head=clock=grain=queueFirst=queueCount=0;sampleClock=0;phase=0;env=hold=0;smGain=correction=correctionTarget=1;pitchHz=0;
    std::fill_n(previous2,2,0);
    std::fill_n(noise,4,0);std::fill_n(lp,2,0);std::fill_n(prev,2,0);std::fill_n(midLow,2,0);
    reduction=level=detected=0;tailRemaining=0;
    targetHz=0;inputDb=-100;truePeakDb=-100;lufs=-120;gainDb=0;energy=0;hopSamples=hopPos=hops=meterTicks=0;
    std::fill_n(hopEnergy,4,0.);std::fill_n(histEnergy,1201,0.);std::fill_n(histCount,1201,int64_t(0));
    for(auto& row:outHistory)std::fill_n(row,3,0.f);
    for(int c=0;c<2;++c){shelf[c].z1=shelf[c].z2=cut[c].z1=cut[c].z2=0;}
  }
  double getTailLengthSeconds()const override{return kind==dynasty?12.:kind==monarch?.05:kind==imperial?.01:0.;}
  void releaseResources()override{ring.clear();}
  float read(int ch,double back)const{
    int size=int(ring.size()/2);double at=head-back;while(at<0)at+=size;
    int a=int(at)%size,b=(a+1)%size;float t=float(at-std::floor(at));
    return ring[ch*size+a]+t*(ring[ch*size+b]-ring[ch*size+a]);
  }
  void processBlock(AudioBuffer<float>& b,MidiBuffer&)override{
    ScopedNoDenormals no;int n=b.getNumSamples(),ch=jmin(2,b.getNumChannels()),size=int(ring.size()/2);
    if(!n||!ch||size<4)return;
    if(kind==sovereign&&restoreNoise.exchange(false))
      for(int k=0;k<4;++k)noise[k]=learnedNoise[k].load(std::memory_order_relaxed);
    float v[12]{};for(int i=0;i<count;++i)v[i]=val(i);
    float wet=mix->get()/100.f;bool off=bypass->get();
    auto coef=[this](double ms){return float(-std::expm1(-1000./(sr*jmax(.05,ms))));};
    auto hzcoef=[this](double hz){return float(-std::expm1(-6.2831853*jmin(hz,sr*.47)/sr));};
    float a=.01f,r=.001f,hz=0,hi=0,lo=0,midCoef=0,pre=1,post=1,ceiling=1;
    if(kind==tiara)for(int c=0;c<ch;++c){filters[c][0].set(sr,v[0],v[2],v[1],int(v[3]));filters[c][1].set(sr,v[6],v[8],v[7],int(v[9]));}
    if(kind==sceptre){pre=Decibels::decibelsToGain(v[3]);post=Decibels::decibelsToGain(v[4]);hz=hzcoef(v[2]);}
    if(kind==gate){a=coef(v[2]);r=coef(v[4]);hz=hzcoef(v[5]);}
    if(kind==regalia){a=coef(v[4]);r=coef(v[5]);lo=hzcoef(v[0]);hi=hzcoef(jmax(v[0]+10,v[1]));}
    if(kind==majesty){a=coef(v[2]);r=a*.08f;}
    if(kind==sovereign){a=coef(8);r=coef(v[2]*1000);lo=hzcoef(v[3]);midCoef=hzcoef(1200);hi=hzcoef(3000);}
    if(kind==dynasty)hz=hzcoef(v[4]);
    if(kind==imperial){pre=Decibels::decibelsToGain(v[0]);ceiling=Decibels::decibelsToGain(v[1]);r=coef(v[2]);}
    float peak=0,gr=0,inPeak=0,tp=0;int th=int(traceHead.load(std::memory_order_relaxed));
    for(int i=0;i<n;++i){
      float dry[2]={b.getSample(0,i),b.getSample(ch-1,i)},aligned[2]={dry[0],dry[1]},out[2]={dry[0],dry[1]},d=jmax(std::abs(dry[0]),std::abs(dry[1]));
      if(kind==monarch||kind==imperial)for(int c=0;c<2;++c)aligned[c]=read(c,delaySamples);
      if(kind==tiara){
        float dyn=1;
        if(v[4]>.5f){env+=coef(20)*(d-env);dyn=jlimit(0.f,1.f,(Decibels::gainToDecibels(env,-100.f)-v[5]+6)/12);}
        for(int c=0;c<ch;++c){float x=filters[c][0].tick(dry[c]);out[c]=v[10]>.5f?dry[c]+dyn*(x-dry[c]):dry[c];
          x=filters[c][1].tick(out[c]);if(v[11]>.5f)out[c]=x;}
      }else if(kind==sceptre){
        float drive=Decibels::decibelsToGain(v[0]);
        auto shape=[&](float x){return int(v[1])==1?std::atan(x*2)*.63662f:int(v[1])==2?jlimit(-1.f,1.f,x):std::tanh(x);};
        for(int c=0;c<ch;++c){float x=dry[c]*pre,mid=.5f*(prev[c]+x);
          // Two interpolated waveshaping phases followed by a one-pole reconstruction filter.
          float y=.5f*(shape(mid*drive)+shape(x*drive));prev[c]=x;lp[c]+=hz*(y-lp[c]);out[c]=lp[c]*post;}
      }else if(kind==gate){
        float det=0;for(int c=0;c<ch;++c){lp[c]+=hz*(dry[c]-lp[c]);det=jmax(det,std::abs(dry[c]-lp[c]));}
        env+=(det>env?a:r)*(det-env);if(Decibels::gainToDecibels(env,-100.f)>v[0])hold=v[3]*float(sr*.001);else if(hold>0)--hold;
        float db=Decibels::gainToDecibels(env,-100.f),target=hold>0?1:Decibels::decibelsToGain(jmax(v[1],(db-v[0])*(v[6]-1)));
        smGain+=(target>smGain?a:r)*(target-smGain);for(int c=0;c<ch;++c)out[c]*=smGain;
      }else if(kind==regalia){
        float band[2]{},det=0;for(int c=0;c<ch;++c){lp[c]+=lo*(dry[c]-lp[c]);prev[c]+=hi*(dry[c]-prev[c]);band[c]=prev[c]-lp[c];det=jmax(det,std::abs(band[c]));}
        env+=(det>env?a:r)*(det-env);float db=Decibels::gainToDecibels(env,-100.f);
        float att=Decibels::decibelsToGain(-jmin(v[3],jmax(0.f,db-v[2])));smGain=att;
        for(int c=0;c<ch;++c)out[c]-=(1-att)*band[c];
      }else if(kind==majesty){
        env+=a*(.5f*(dry[0]*dry[0]+dry[1]*dry[1])-env);
        float db=Decibels::gainToDecibels(std::sqrt(jmax(0.f,env)),-100.f);
        float g=db<v[4]?1:Decibels::decibelsToGain(jlimit(-v[3],v[3],(v[0]-db)*v[1]*.01f));
        smGain+=r*(g-smGain);for(int c=0;c<ch;++c)out[c]*=smGain;
      }else if(kind==sovereign){
        float det[4]{},bands[2][4]{};
        for(int c=0;c<ch;++c){float x=dry[c];lp[c]+=lo*(x-lp[c]);prev[c]+=hi*(x-prev[c]);
          midLow[c]+=midCoef*(x-midLow[c]);
          bands[c][0]=lp[c];bands[c][1]=midLow[c]-lp[c];bands[c][2]=prev[c]-midLow[c];bands[c][3]=x-prev[c];
          for(int k=0;k<4;++k)det[k]=jmax(det[k],std::abs(bands[c][k]));}
        float gains[4];for(int k=0;k<4;++k){float speed=coef(v[2]*1000);if(int(v[4])!=2&&(noise[k]==0||int(v[4])==1||det[k]<noise[k]*1.7f))noise[k]+=speed*(det[k]-noise[k]);
          gains[k]=Decibels::decibelsToGain(-v[1]*jlimit(0.f,1.f,(noise[k]*(.5f+v[0]*.025f)-det[k])/(noise[k]+1.e-6f)));}
        for(int c=0;c<ch;++c){out[c]=0;for(int k=0;k<4;++k)out[c]+=bands[c][k]*gains[k];}
      }else if(kind==monarch||kind==dynasty||kind==imperial){
        for(int c=0;c<2;++c)ring[c*size+head]=dry[c];
        if(kind==imperial){
          // Four-point cubic interpolation estimates inter-sample peaks. A monotonic
          // queue keeps the maximum over the complete fixed-latency lookahead.
          float peakNow=0;
          for(int c=0;c<2;++c){
            float a=previous2[c],z=prev[c],x=dry[c],next=x+(x-z);
            peakNow=jmax(peakNow,std::abs(x)*pre);
            for(int k=1;k<4;++k){float t=k*.25f;
              float y=z+.5f*t*(x-a+t*(2*a-5*z+4*x-next+t*(3*(z-x)+next-a)));
              peakNow=jmax(peakNow,std::abs(y)*pre);}
            previous2[c]=z;prev[c]=x;
          }
          int capacity=int(peakQueue.size());
          while(queueCount&&peakTime[queueFirst]<sampleClock-delaySamples){queueFirst=(queueFirst+1)%capacity;--queueCount;}
          while(queueCount){int back=(queueFirst+queueCount-1)%capacity;if(peakQueue[back]>peakNow)break;--queueCount;}
          int tail=(queueFirst+queueCount)%capacity;peakQueue[tail]=peakNow;peakTime[tail]=sampleClock++;++queueCount;
          float maxPeak=peakQueue[queueFirst],target=maxPeak>ceiling?ceiling/maxPeak:1;
          float attack=coef(v[3]*.15);
          smGain+=(target<smGain?attack:r)*(target-smGain);
          for(int c=0;c<ch;++c)out[c]=read(c,delaySamples)*pre*jmin(smGain,target);
        }else if(kind==dynasty){
          double bpm=v[3]>.5f?120:v[1];if(v[3]>.5f)if(auto* h=getPlayHead())if(auto pos=h->getPosition())if(auto t=pos->getBpm())if(*t>0)bpm=*t;
          double period=sr*60/bpm*std::pow(2.,int(v[0])-2),cross=jlimit(2.,period*.25,sr*v[2]*.001);
          phase+=.5;if(phase>=period)phase=0;double blend=jlimit(0.,1.,phase/cross);
          for(int c=0;c<ch;++c){float x=read(c,period-phase);float y=read(c,2*period-phase);out[c]=float(blend)*x+float(1-blend)*y;lp[c]+=hz*(out[c]-lp[c]);out[c]=lp[c];}
        }else{
          // Estimate a monophonic fundamental from a downsampled autocorrelation window.
          if(++clock>=1024){clock=0;int best=0;float bestCorr=0;
            for(int lag=20;lag<300;lag+=2){float sum=0,aa=1.e-8f,bb=1.e-8f;
              for(int j=0;j<512;j+=4){float x=read(0,4+j),y=read(0,4+j+lag);sum+=x*y;aa+=x*x;bb+=y*y;}
              float corr=sum/std::sqrt(aa*bb);if(corr>bestCorr+.015f){bestCorr=corr;best=lag;}}
            if(best&&bestCorr>.65f){pitchHz=float(sr/best);float midi=69+12*std::log2(pitchHz/440.f),target=std::round(midi);
              static constexpr int scales[4]={0xfff,0xab5,0x5ad,0x555};int mask=scales[int(v[1])],key=int(v[0]);
              float dist=100;for(int t=int(std::floor(midi))-6;t<=int(std::ceil(midi))+6;++t)if(mask&(1<<((t-key+120)%12)))if(std::abs(t-midi)<dist){dist=std::abs(t-midi);target=float(t);}
              correctionTarget=std::pow(2.f,((target-midi)*v[3]*.01f+v[5])/12);detected=pitchHz;targetHz=pitchHz*correctionTarget;
            }else{correctionTarget=1;detected=targetHz=0;}
          }
          correction+=coef(v[2]*(.15+v[4]*.018))*(correctionTarget-correction);
          double span=sr*.04;phase+=(1-correction)/span;phase-=std::floor(phase);
          double q=std::fmod(phase+.5,1.),w=.5-.5*std::cos(6.2831853*phase);
          for(int c=0;c<ch;++c)out[c]=float(w*read(c,sr*.005+phase*span)+(1-w)*read(c,sr*.005+q*span));
        }
        if(++head==size)head=0;
      }
      inPeak=jmax(inPeak,d);
      float output[2]{};
      for(int c=0;c<ch;++c){float x=off?aligned[c]:aligned[c]+wet*(out[c]-aligned[c]);output[c]=std::isfinite(x)?x:0;b.setSample(c,i,output[c]);peak=jmax(peak,std::abs(output[c]));
        if(kind==imperial){auto& h=outHistory[c];float a=h[0],z=h[1],next=output[c];tp=jmax(tp,std::abs(next));
          for(int k=1;k<4;++k){float t=k*.25f;float y=z+.5f*t*(next-a+t*(2*a-5*z+4*next-h[2]+t*(3*(z-next)+h[2]-a)));tp=jmax(tp,std::abs(y));}
          h[0]=z;h[1]=next;h[2]=next+(next-z);
        }}
      if(kind==imperial)meter(output[0],ch>1?output[1]:0,ch);
      traceGain[th].store(Decibels::gainToDecibels(jmax(.0001f,smGain),-80.f),std::memory_order_relaxed);
      trace[th].store(.5f*(dry[0]+dry[1]),std::memory_order_relaxed);th=(th+1)%512;
      traceOut[(th+511)%512].store(ch>1?.5f*(output[0]+output[1]):output[0],std::memory_order_relaxed);
      gr=jmax(gr,std::abs(Decibels::gainToDecibels(jmax(.0001f,smGain))));
    }
    traceHead.store(th,std::memory_order_relaxed);level.store(peak);reduction.store(gr);
    inputDb.store(Decibels::gainToDecibels(inPeak,-100.f));
    gainDb.store(Decibels::gainToDecibels(jmax(.0001f,smGain),-80.f));
    if(kind==imperial)truePeakDb.store(Decibels::gainToDecibels(tp,-100.f));
    if(kind==sovereign)for(int k=0;k<4;++k)learnedNoise[k].store(noise[k],std::memory_order_relaxed);
    if(kind==dynasty||kind==monarch||kind==imperial){
      int tail=kind==dynasty?int(sr*12.1):delaySamples+512;
      tailRemaining.store(peak>1.e-7f?tail:jmax(0,tailRemaining.load()-n));
    }
  }
  XmlElement snapshot()const{XmlElement x("RoyalFX");x.setAttribute("kind",int(kind));x.setAttribute("program",program);for(int i=0;i<count;++i)x.setAttribute(p[i]->getParameterID(),double(p[i]->getValue()));x.setAttribute("mix",double(static_cast<RangedAudioParameter*>(mix)->getValue()));x.setAttribute("bypass",double(static_cast<RangedAudioParameter*>(bypass)->getValue()));
    if(kind==sovereign)for(int k=0;k<4;++k)x.setAttribute("noise"+String(k),double(learnedNoise[k].load(std::memory_order_relaxed)));
    return x;}
  bool restore(const XmlElement& x){if(!x.hasTagName("RoyalFX")||x.getIntAttribute("kind",-1)!=int(kind))return false;for(int i=0;i<count;++i){double v=x.getDoubleAttribute(p[i]->getParameterID(),kind==tiara&&i>=10?1:-1);if(v<0||v>1)return false;}
    program=jlimit(0,2,x.getIntAttribute("program",0));
    for(int i=0;i<count;++i)p[i]->setValueNotifyingHost(float(x.getDoubleAttribute(p[i]->getParameterID(),kind==tiara&&i>=10?1:0)));
    mix->setValueNotifyingHost(float(x.getDoubleAttribute("mix",1)));bypass->setValueNotifyingHost(float(x.getDoubleAttribute("bypass",0)));
    if(kind==sovereign){for(int k=0;k<4;++k)learnedNoise[k].store(float(x.getDoubleAttribute("noise"+String(k),0)),std::memory_order_relaxed);restoreNoise.store(true);}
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
  Suite::FxStyle skin;
  struct Scope final : Component {
    RoyalFX& fx;Suite::FxStyle& skin;
    int dragBand=0;
    std::function<void(int)> selectBand;
    Scope(RoyalFX& f,Suite::FxStyle& s):fx(f),skin(s){}
    void paint(Graphics& g)override{
      auto r=getLocalBounds().toFloat().reduced(1);
      skin.surface(g,r,7);
      g.setColour(Suite::steel);g.drawRoundedRectangle(r,7,1);
      auto plot=r.reduced(14,18);
      g.setFont(skin.font(11));g.setColour(Suite::muted);
      String status;
      if(fx.kind==RoyalFX::monarch)status="Detected  "+String(fx.detected.load(),1)+" Hz    Target  "+String(fx.targetHz.load(),1)+" Hz";
      else if(fx.kind==RoyalFX::imperial)status="Input  "+String(fx.inputDb.load(),1)+" dB    Output  "+String(Decibels::gainToDecibels(fx.level.load(),-100.f),1)+" dB    "+
        String(fx.lufs.load(),1)+" LUFS    "+String(fx.truePeakDb.load(),1)+" dBTP";
      else if(fx.kind==RoyalFX::gate||fx.kind==RoyalFX::regalia)status="Gain reduction  "+String(fx.reduction.load(),1)+" dB";
      else if(fx.kind==RoyalFX::majesty)status="Gain adjustment  "+String(fx.gainDb.load(),1)+" dB";
      else if(fx.kind==RoyalFX::dynasty)status="Rhythm  "+String(int(fx.val(0))+1)+" / 5    Output waveform";
      else status="Live spectrum  /  "+String(Decibels::gainToDecibels(fx.level.load(),-100.f),1)+" dB";
      g.drawFittedText(status,12,1,getWidth()-24,16,Justification::centredLeft,1,.7f);
      g.setColour(Suite::steel.withAlpha(.7f));
      for(int i=1;i<10;++i)g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/10),plot.getY(),plot.getBottom());
      for(int i=1;i<4;++i)g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*i/4),plot.getX(),plot.getRight());
      Path p;int h=fx.traceHead.load(std::memory_order_relaxed);
      if(fx.kind==RoyalFX::tiara||fx.kind==RoyalFX::sceptre||fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::sovereign){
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
        g.setColour(skin.accent.withAlpha(pass?.9f:.32f));g.strokePath(spectrum,PathStrokeType(1.2f));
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
        g.setFont(skin.font(10));g.setColour(Suite::muted);
        for(int hz:{20,50,100,200,500,1000,2000,5000,10000,20000}){
          float x=plot.getX()+float(std::log(hz/20.)/std::log(1000.))*plot.getWidth();
          g.drawText(hz>=1000?String(hz/1000)+"k":String(hz),
                     int(x)-15,int(plot.getBottom())+1,30,12,Justification::centred);
        }
        for(int db:{-20,-10,0,10,20})g.drawText(String(db),1,int(plot.getCentreY()-db*plot.getHeight()/40)-6,18,12,Justification::centredLeft);
        for(int i:{0,6}){float x=plot.getX()+float(std::log(fx.val(i)/20)/std::log(1000.))*plot.getWidth();
          float y=plot.getCentreY()-fx.val(i+1)*plot.getHeight()/40;
          g.setColour(skin.accent.withAlpha(fx.val(i==0?10:11)<.5f?.25f:dragBand==i?1.f:.6f));g.fillEllipse(x-5,y-5,10,10);
          g.setColour(Suite::base);g.fillEllipse(x-2,y-2,4,4);}
      }else if(fx.kind==RoyalFX::monarch){
        // The note target and measured fundamental are independent signals.
        float detected=fx.detected.load(),target=fx.targetHz.load();
        for(int n=36;n<=96;n++){
          float y=plot.getBottom()-(n-36)*plot.getHeight()/60;
          g.setColour(Suite::steel);g.drawHorizontalLine(int(y),plot.getX(),plot.getRight());
        }
        if(detected>0&&target>0){
          auto yFor=[&](float hz){return plot.getBottom()-jlimit(0.f,60.f,69.f+12*std::log2(hz/440.f)-36)*plot.getHeight()/60;};
          g.setColour(skin.accent.interpolatedWith(Colour(0xff6dcaff),.38f));g.fillEllipse(plot.getCentreX()-6,yFor(detected)-6,12,12);
          g.setColour(skin.accent);g.drawHorizontalLine(int(yFor(target)),plot.getX(),plot.getRight());
        }
        // The keyboard selects the key used by the pitch detector.
        static constexpr const char* notes[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
        float kw=plot.getWidth()/12;
        for(int n=0;n<12;++n){auto key=Rectangle<float>(plot.getX()+n*kw,plot.getBottom()-19,kw-2,18);
          g.setColour(n==int(fx.val(0))?skin.accent:Suite::steel);g.fillRoundedRectangle(key,2);
          g.setColour(n==int(fx.val(0))?Suite::base:Suite::white);g.drawText(notes[n],key.toNearestInt(),Justification::centred);}
      }else if(fx.kind==RoyalFX::majesty){
        float gain=fx.gainDb.load(),lim=jmax(1.f,fx.val(3));
        auto track=plot.reduced(plot.getWidth()*.38f,8.f);
        g.setColour(Suite::steel);g.fillRoundedRectangle(track,5);
        float y=track.getCentreY()-jlimit(-1.f,1.f,gain/lim)*track.getHeight()*.45f;
        g.setColour(skin.accent);g.fillRoundedRectangle(Rectangle<float>(track.getX(),y-3,track.getWidth(),6),3);
        g.setColour(Suite::muted);g.drawText("+"+String(lim,0)+" dB",int(track.getRight())+8,int(track.getY()),70,18,Justification::centredLeft);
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
        g.setColour(skin.accent.interpolatedWith(Colour(0xffba8aff),.40f));g.strokePath(reduction,PathStrokeType(1.4f));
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
      }else if(fx.kind!=RoyalFX::sceptre&&fx.kind!=RoyalFX::regalia&&fx.kind!=RoyalFX::sovereign){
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
        g.setColour(skin.accent.withAlpha(.16f));g.fillRect(Rectangle<float>(x1,plot.getY(),jmax(1.f,x2-x1),plot.getHeight()));
        g.setColour(skin.accent);g.drawVerticalLine(int(x1),plot.getY(),plot.getBottom());g.drawVerticalLine(int(x2),plot.getY(),plot.getBottom());
      }
      if(fx.kind==RoyalFX::sovereign){
        g.setColour(skin.accent.withAlpha(.7f));
        for(int i=0;i<4;++i){float noise=fx.learnedNoise[i].load(std::memory_order_relaxed);
          float y=plot.getBottom()-jlimit(0.f,1.f,noise*4)*plot.getHeight();
          float x1=plot.getX()+i*plot.getWidth()/4,x2=x1+plot.getWidth()/4;
          g.drawHorizontalLine(int(y),x1,x2-2);}
      }
      if(fx.kind!=RoyalFX::tiara)skin.fillUnder(g,p,fx.kind==RoyalFX::gate?plot.getBottom():plot.getCentreY(),plot,.23f);
      g.setColour(skin.accent);g.strokePath(p,PathStrokeType(1.8f));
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
  std::vector<std::pair<Rectangle<int>,String>> sections;
  int selectedBand=0;
  void chooseBand(int b){
    selectedBand=b==6?6:0;scope.dragBand=selectedBand;
    bandButtons[0].setToggleState(selectedBand==0,dontSendNotification);
    bandButtons[1].setToggleState(selectedBand==6,dontSendNotification);
    resized();repaint();
  }
  ComboBox presets;TextButton save{"Save"},power{"Bypass"};
  std::unique_ptr<ButtonParameterAttachment> powerLink;
  Array<File> files;
  explicit RoyalView(RoyalFX& f):AudioProcessorEditor(f),fx(f),skin(int(f.kind)),scope(f,skin){
    for(int i=0;i<2;++i){bandButtons[i].setButtonText("Band "+String(i+1));bandPower[i].setButtonText("On");}
    skin.theme(Suite::read("KingKStudio DAW",0));setLookAndFeel(&skin);
    addAndMakeVisible(scope);addAndMakeVisible(presets);addAndMakeVisible(save);addAndMakeVisible(power);
    power.setClickingTogglesState(true);powerLink=std::make_unique<ButtonParameterAttachment>(*fx.bypass,power);
    for(int i=0;i<fx.count;++i){
      auto s=std::make_unique<Slider>();addAndMakeVisible(*s);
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
      attachments.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.p[i],*s));
      if(!choices.isEmpty()){
        auto box=std::make_unique<ComboBox>();addAndMakeVisible(*box);
        box->addItemList(choices,1);box->setSelectedItemIndex(int(fx.val(i)),dontSendNotification);
        box->onChange=[this,i]{auto* p=fx.p[i];p->beginChangeGesture();
          p->setValueNotifyingHost(p->convertTo0to1(float(selectors[i]->getSelectedItemIndex())));p->endChangeGesture();};
        selectors[i]=std::move(box);
      }
      knobs.push_back(std::move(s));
    }
    auto s=std::make_unique<Slider>();addAndMakeVisible(*s);s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle(Slider::TextBoxBelow,false,85,21);s->setTextValueSuffix(" %");
    attachments.emplace_back(std::make_unique<SliderParameterAttachment>(*fx.mix,*s));knobs.push_back(std::move(s));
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
    setResizable(true,true);setResizeLimits(570,400,1100,800);setSize(760,480);startTimerHz(20);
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
  void timerCallback()override{scope.repaint();
    for(int i=0;i<fx.count;++i)if(selectors[i])selectors[i]->setSelectedItemIndex(int(fx.val(i)),dontSendNotification);
    if(fx.kind==RoyalFX::tiara)for(int i=0;i<2;++i)bandPower[i].setToggleState(fx.val(10+i)>.5f,dontSendNotification);
    auto theme=Suite::read("KingKStudio DAW",0);
    if(theme!=lastTheme){lastTheme=theme;skin.theme(theme);repaint();}}
  int lastTheme=0;
  void resized()override{
    int w=getWidth(),h=getHeight(),cols=4;
    presets.setBounds(w-240,10,130,28);save.setBounds(w-104,10,42,28);power.setBounds(w-58,10,54,28);
    bool eq=fx.kind==RoyalFX::tiara;
    int graph=jmax(105,eq?h*52/100:h*38/100);scope.setBounds(12,54,w-24,graph);
    int y=64+graph;
    if(eq){for(int i=0;i<2;++i){bandButtons[i].setBounds(14+i*128,y,80,26);bandPower[i].setBounds(96+i*128,y,42,26);}y+=31;}
    std::vector<int> visible;sections.clear();
    for(int i=0;i<int(knobs.size());++i){
      bool show=!eq||i==fx.count||i==4||i==5||(i>=selectedBand&&i<selectedBand+4);
      knobs[i]->setVisible(show&&(i>=fx.count||!selectors[i]));
      if(i<fx.count&&selectors[i])selectors[i]->setVisible(show);
      if(show)visible.push_back(i);
    }
    if(!eq){
      using Group=std::pair<String,std::vector<int>>;
      std::vector<Group> groups;
      switch(fx.kind){
        case RoyalFX::sceptre: groups={{"Colour & drive",{0,1,2}},{"Level",{3,4,fx.count}}};break;
        case RoyalFX::gate: groups={{"Detection",{0,5,6}},{"Envelope",{1,2,3,4,fx.count}}};break;
        case RoyalFX::regalia: groups={{"Detection band",{0,1,2}},{"Reduction",{3,4,5,fx.count}}};break;
        case RoyalFX::monarch: groups={{"Scale",{0,1,5}},{"Correction",{2,3,4,fx.count}}};break;
        case RoyalFX::majesty: groups={{"Target & range",{0,3,4}},{"Response",{1,2,fx.count}}};break;
        case RoyalFX::sovereign: groups={{"Noise profile",{0,2,4}},{"Reduction",{1,3,fx.count}}};break;
        case RoyalFX::dynasty: groups={{"Rhythm",{0,1,3}},{"Transition & tone",{2,4,fx.count}}};break;
        case RoyalFX::imperial: groups={{"Output ceiling",{0,1}},{"Timing & mix",{2,3,fx.count}}};break;
        default: break;
      }
      int width=(w-28)/jmax(1,int(groups.size()));
      for(int k=0;k<int(groups.size());++k){
        Rectangle<int> r(12+k*width,y,width-4,h-y-8);sections.emplace_back(r,groups[k].first);
        auto& items=groups[k].second;int nc=items.size()>3?3:3;
        int nr=(int(items.size())+nc-1)/nc,cw=jmax(1,(r.getWidth()-8)/nc),ch=jmax(54,(r.getHeight()-24)/jmax(1,nr));
        for(int j=0;j<int(items.size());++j){int i=items[j],x=r.getX()+4+j%nc*cw,top=r.getY()+24+j/nc*ch;
          if(i<fx.count&&selectors[i])selectors[i]->setBounds(x+2,top+19,cw-4,25);
          else knobs[i]->setBounds(x,top+17,cw,ch-17);
        }
      }
      return;
    }
    int rows=jmax(1,(int(visible.size())+cols-1)/cols),cell=jmax(54,(h-y-8)/rows);
    for(int j=0;j<int(visible.size());++j){int i=visible[j],x=12+j%cols*(w-24)/cols,top=y+j/cols*cell,cw=(w-24)/cols;
      if(i<fx.count&&selectors[i])selectors[i]->setBounds(x+8,top+22,cw-16,28);
      else knobs[i]->setBounds(x,top+19,cw,cell-19);
    }
  }
  void paint(Graphics& g)override{
    skin.surface(g,getLocalBounds().toFloat());Suite::Style::finish(g,getLocalBounds().removeFromTop(46).toFloat(),skin.panelBody(),5);
    g.setColour(skin.accent);g.setFont(skin.font(20,true));g.drawText(fx.getName(),14,3,260,40,Justification::centredLeft);
    g.setFont(skin.font(14));g.setColour(Suite::white);
    for(auto& section:sections){
      auto r=section.first.toFloat();skin.surface(g,r,5,true);
      g.setColour(skin.accent);g.setFont(skin.font(12,true));
      g.drawText(section.second,section.first.withHeight(21).reduced(6,0),Justification::centredLeft);
    }
    g.setFont(skin.font(13));g.setColour(Suite::white);
    for(int i=0;i<int(knobs.size());++i){
      if(i<fx.count&&selectors[i]){if(!selectors[i]->isVisible())continue;auto r=selectors[i]->getBounds();
        g.drawText(fx.specs[fx.kind][i].label,r.getX(),r.getY()-19,r.getWidth(),18,Justification::centred);continue;}
      if(!knobs[i]->isVisible())continue;auto r=knobs[i]->getBounds();g.drawText(i==fx.count?"Mix":fx.specs[fx.kind][i].label,r.getX(),r.getY()-19,r.getWidth(),18,Justification::centred);}
  }
};
inline AudioProcessorEditor* RoyalFX::createEditor(){return new RoyalView(*this);}
}
