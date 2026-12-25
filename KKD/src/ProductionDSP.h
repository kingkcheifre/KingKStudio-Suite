// Zero-latency, linked multichannel processing for the native Muldjord kit.
// Filter coefficients are prepared only when a control or sample rate changes.
namespace DrumProduction {
struct Coeff {
  double b0=1,b1=0,b2=0,a1=0,a2=0;
};
struct Filter {
  double z1=0,z2=0;
  double run(double x,const Coeff& c) noexcept {
    double y=c.b0*x+z1;
    z1=c.b1*x-c.a1*y+z2;
    z2=c.b2*x-c.a2*y;
    return y;
  }
};
inline Coeff normalize(double b0,double b1,double b2,double a0,double a1,double a2) {
  return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}
inline Coeff highpass(double rate,double hz) {
  double w=2*juce::MathConstants<double>::pi*hz/rate,c=std::cos(w),s=std::sin(w);
  double a=s/(2*.70710678);
  return normalize((1+c)/2,-(1+c),(1+c)/2,1+a,-2*c,1-a);
}
inline Coeff bell(double rate,double hz,double q,double db) {
  if(std::abs(db)<.001)return {};
  double A=std::pow(10.,db/40),w=2*juce::MathConstants<double>::pi*hz/rate;
  double c=std::cos(w),a=std::sin(w)/(2*q);
  return normalize(1+a*A,-2*c,1-a*A,1+a/A,-2*c,1-a/A);
}
inline Coeff shelf(double rate,double hz,double db,bool high) {
  if(std::abs(db)<.001)return {};
  double A=std::pow(10.,db/40),w=2*juce::MathConstants<double>::pi*hz/rate;
  double c=std::cos(w),a=std::sin(w)*std::sqrt(2.)/2,t=2*std::sqrt(A)*a;
  if(high)return normalize(A*((A+1)+(A-1)*c+t),-2*A*((A-1)+(A+1)*c),
    A*((A+1)+(A-1)*c-t),(A+1)-(A-1)*c+t,2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-t);
  return normalize(A*((A+1)-(A-1)*c+t),2*A*((A-1)-(A+1)*c),
    A*((A+1)-(A-1)*c-t),(A+1)+(A-1)*c+t,-2*((A-1)+(A+1)*c),(A+1)+(A-1)*c-t);
}
struct Shape {
  float hp,mud,mudDb,attackHz,attackDb,lowHz,airHz,threshold,ratio,attackMs,releaseMs,body,click;
};
// Kick, snare, tom, hats, cymbals, master and auxiliary channels.
static constexpr Shape shapes[]={
 {27,310,-3.2f,3200,3.1f,65,8500,-22,3.1f,12,65,.16f,.12f},
 {65,490,-2.8f,1900,2.8f,180,7800,-23,3.4f,15,95,.12f,.13f},
 {38,330,-2.2f,4200,2.0f,95,8000,-24,2.6f,19,115,.05f,.04f},
 {105,410,-1.1f,7200,-1.5f,300,10500,-27,1.7f,8,85,0,0},
 {95,370,-1.4f,6800,-1.1f,240,10500,-27,1.8f,10,130,0,0},
 {22,260,-.5f,3400,0,65,9500,-18,1.7f,18,110,0,0}
};
inline int role(int strip) {
  if(strip<2)return 0;
  if(strip<5||strip==23)return 1;
  if(strip>=5&&strip<=8)return 3;
  if(strip>=9&&strip<=13&&strip!=12)return 2;
  if(strip<20)return 4;
  return 5;
}
struct StripDSP {
  Filter filters[6][5];
  Coeff coeff[5],body,click;
  double rate=0;
  float low=999,air=999;
  int shape=-1,profile=-1;
  float color=1;
  float detector=0,fast=0,bodyState=0,clickState=0;
  float attack=0,release=0,quick=0,slow=0,threshold=0,exponent=0;
  void reset() noexcept {
    for(auto& channel:filters)for(auto& f:channel)f={};
    detector=fast=bodyState=clickState=0;
    bodyFilter={};clickFilter={};
  }
  bool active() const noexcept {
    if(std::abs(detector)+std::abs(fast)+std::abs(bodyState)>1.e-7f)return true;
    for(auto& channel:filters)for(auto& f:channel)
      if(std::abs(f.z1)+std::abs(f.z2)>1.e-7f)return true;
    return std::abs(bodyFilter.z1)+std::abs(bodyFilter.z2)
         + std::abs(clickFilter.z1)+std::abs(clickFilter.z2)>1.e-7f;
  }
  void configure(int r,double sr,float lo,float hi,int preset,float amountColor=1) {
    if(shape==r&&rate==sr&&low==lo&&air==hi&&profile==preset&&color==amountColor)return;
    shape=r;rate=sr;low=lo;air=hi;profile=preset;color=amountColor;
    auto& s=shapes[r];
    static constexpr float strength[]={0,.92f,1.10f,.76f,.88f,.68f,.73f,1.f};
    float amount=strength[juce::jlimit(0,7,preset)];
    coeff[0]=highpass(sr,s.hp);
    coeff[1]=bell(sr,s.mud,1.05,s.mudDb*amount*color);
    coeff[2]=bell(sr,s.attackHz,1.15,s.attackDb*amount*color);
    coeff[3]=shelf(sr,s.lowHz,lo,false);
    coeff[4]=shelf(sr,s.airHz,hi,true);
    // Separate, phase-coherent bands from the same strike reinforce the close signal.
    body=bell(sr,r==0?65:185,.8,6);
    click=bell(sr,r==0?3400:2100,1.2,6);
    attack=float(std::exp(-1/(sr*s.attackMs*.001)));
    release=float(std::exp(-1/(sr*s.releaseMs*.001)));
    quick=float(std::exp(-1/(sr*.0025)));
    slow=float(std::exp(-1/(sr*.030)));
    threshold=float(std::pow(10.,s.threshold/20.));
    exponent=1-1/s.ratio;
  }
  float dynamics(float peak,float gain,float comp,float punch) noexcept {
    auto& s=shapes[shape];
    detector=peak>detector ? attack*detector+(1-attack)*peak : release*detector+(1-release)*peak;
    fast=quick*fast+(1-quick)*peak;
    bodyState=slow*bodyState+(1-slow)*peak;
    float reduction=detector>threshold ? std::pow(threshold/detector,exponent*comp*1.65f) : 1;
    float transient=juce::jlimit(.72f,1.32f,1+punch*(fast-bodyState)/(bodyState+.025f)*.42f);
    float wet=juce::jlimit(0.f,.38f,comp*.48f);
    return gain*transient*((1-wet)*reduction+wet*std::sqrt(reduction));
  }
  void process(float* x,int channels,float gain,float comp,float punch,float drive) noexcept {
    auto& s=shapes[shape];
    float peak=0;
    for(int c=0;c<channels;++c) {
      for(int j=0;j<5;++j)x[c]=filters[c][j].run(x[c],coeff[j]);
      peak=juce::jmax(peak,std::abs(x[c]));
    }
    // Reinforcement uses the identical close strike and has no added latency.
    if(shape<2&&channels==6) {
      // Close is mono for the native kick and snare microphones.
      float close=.5f*(x[0]+x[1]);
      float lowBand=bodyFilter.run(close,body)-close;
      float highBand=clickFilter.run(close,click)-close;
      float layer=color*(profile==0?.15f:1.f)*(s.body*lowBand+s.click*highBand);
      x[0]+=layer;x[1]+=layer;
      peak=juce::jmax(peak,std::abs(x[0]),std::abs(x[1]));
    }
    float f=dynamics(peak,gain,comp,punch);
    float saturation=juce::jlimit(0.f,1.f,drive)*2.8f;
    for(int c=0;c<channels;++c) {
      float y=x[c]*f;
      if(saturation>0) {
        float d=1+saturation;
        y=std::tanh(y*d)/d;
      }
      x[c]=y;
    }
  }
private:
  Filter bodyFilter,clickFilter;
};
struct MasterDSP {
  StripDSP controls;
  Filter filters[26][5];
  void reset() noexcept {
    controls.reset();
    for(auto& channel:filters)for(auto& f:channel)f={};
  }
  void process(juce::AudioBuffer<float>& out,int offset,int n,double rate,const float* p,int profile,bool protectOutput=false) {
    controls.configure(5,rate,p[Low],p[Air],profile);
    const int channels=juce::jmin(26,out.getNumChannels());
    float gain=juce::Decibels::decibelsToGain(p[Gain],-59.9f);
    for(int k=0;k<n;++k) {
      float v[26]{},sum[2]{};
      for(int c=0;c<channels;++c) {
        double x=out.getSample(c,offset+k);
        for(int j=0;j<5;++j)x=filters[c][j].run(x,controls.coeff[j]);
        v[c]=x;sum[c&1]+=x;
      }
      float f=controls.dynamics(juce::jmax(std::abs(sum[0]),std::abs(sum[1])),gain,p[Comp],p[Punch]);
      // The same gain is applied to every return, preserving split reconstruction.
      float d=1+juce::jlimit(0.f,1.f,p[Drive])*2;
      float peak=juce::jmax(std::abs(sum[0]*f),std::abs(sum[1]*f));
      float z=peak*d;
      if(p[Drive]>0&&z>1.e-6f)f*=std::tanh(z)/z;
        if(protectOutput && peak>.98f)f*=.98f/peak;
      for(int c=0;c<channels;++c)out.setSample(c,offset+k,v[c]*f);
    }
  }
};
// Reject unrelated close-mic bleed while retaining the recorded stereo ambience.
inline float micWeight(int id,int mic) {
  if(mic==0||mic==1||mic==5||mic==6)return 1;
  if(id<2) {
    int primary=id==0?4:3;
    if(mic==primary)return 1;
    if(mic==3||mic==4)return -.13f;
    return mic==15?1.f:0.f;
  }
  if(id==2||id==3||id==4)return mic==10||mic==9 ? 1.f : 0.f;
  if(id>=5&&id<=8)return mic==2?1.f:0.f;
  if(id==9)return mic==11?1.f:0.f;
  if(id==10)return mic==12?1.f:0.f;
  if(id==11)return mic==13?1.f:0.f;
  if(id==13)return mic==14?1.f:0.f;
  if(id==12)return mic==7?1.f:0.f;
  if(id==16||id==17)return mic==8?1.f:0.f;
  return 0;
}
}
