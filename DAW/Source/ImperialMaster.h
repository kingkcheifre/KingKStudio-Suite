#pragma once
namespace kks {
// The dedicated master uses the same processor and frame routine as an insert.
struct ImperialMaster {
  std::shared_ptr<RoyalFX> fx;
  int delay=0;
  float gain=1,pre[2]{1,1},ceiling=1,threshold=1,attack=1,release=1,post=1;
  bool linked=true,soft=false;
  int stereo=0;
  double rate=0;
  int meterFrames=0;float meterPeak[2]{},meterGain=1;
  void clear(){if(fx)fx->reset();gain=1;}
  void setup(const GuardSettings& s,double sr){
    int oldDelay=delay;
    if(!s.enabled){delay=0;gain=1;if(fx)fx->bypass->setValueNotifyingHost(1);return;}
    if(!fx)fx=std::make_shared<RoyalFX>(RoyalFX::imperial);
    if(rate!=sr){rate=sr;fx->prepareToPlay(sr,512);}
    auto set=[](RangedAudioParameter* p,float v){p->setValueNotifyingHost(p->convertTo0to1(v));};
    auto* p=fx.get();
    bool restored=false;
    if(s.imperialState.isNotEmpty())if(auto xml=XmlDocument::parse(s.imperialState))restored=p->restore(*xml);
        if(restored){
      // Legacy mastering tools can still change these fields after an
      // Imperial state has been saved. Apply only the fields they changed.
      auto legacy=XmlDocument::parse(s.imperialState);
      auto changed=[&](const char* key,float value){
        return std::abs(float(legacy->getDoubleAttribute(key,value))-value)>.001f;
      };
      if(changed("legacyInput",s.input))set(p->extra[RoyalFX::I::Input],s.input);
      if(changed("legacyRelease",s.release))set(p->p[2],s.release);
      if(changed("legacyAttack",s.attack))set(p->p[3],juce::jmax(1.f,s.attack));
      if(changed("legacyThreshold",s.threshold)||changed("legacyCeiling",s.ceiling)){
        float limit=juce::jmin(s.threshold,s.ceiling)-.2f;
        float base=juce::jlimit(-12.f,0.f,limit),offset=limit-base;
        set(p->p[1],base);set(p->extra[RoyalFX::I::Threshold],offset);
        set(p->extra[RoyalFX::I::Output],offset);
      }
    }else{
      set(p->p[0],0);set(p->extra[RoyalFX::I::Input],s.input);
      float limit=juce::jmin(s.threshold,s.ceiling)-.2f;
      float base=juce::jlimit(-12.f,0.f,limit),offset=limit-base;
      set(p->p[1],base);set(p->extra[RoyalFX::I::Threshold],offset);
      set(p->extra[RoyalFX::I::Output],offset);
      set(p->p[2],s.release);set(p->p[3],juce::jmax(1.f,s.attack));
    }
    p->bypass->setValueNotifyingHost(0);
    delay=p->requestedLatency();
    for(int c=0;c<2;++c)pre[c]=Decibels::decibelsToGain(p->val(0)+(p->xv(RoyalFX::I::Link)>.5f?
      p->xv(RoyalFX::I::Input):p->xv(c?RoyalFX::I::InputRight:RoyalFX::I::InputLeft)));
    ceiling=Decibels::decibelsToGain(p->val(1));
    threshold=ceiling*Decibels::decibelsToGain(p->xv(RoyalFX::I::Threshold));
    int mode=int(p->xv(RoyalFX::I::Mode));
    attack=float(-std::expm1(-1000./(sr*p->val(3)*(mode==2?.08:.15))));
    release=float(-std::expm1(-1000./(sr*p->val(2)*(mode==0?1.4:mode==2?.65:1.))));
    post=Decibels::decibelsToGain(p->xv(RoyalFX::I::Output)-p->xv(RoyalFX::I::Threshold));
    linked=p->xv(RoyalFX::I::Link)>.5f;soft=p->xv(RoyalFX::I::SoftClip)>.5f;stereo=int(p->xv(RoyalFX::I::Stereo));
    if(delay!=oldDelay)clear();
  }
  void tick(float& l,float& r){
    if(!delay||!fx)return;
    float dry[2]={l,r},out[2]{};
    fx->imperialFrame(dry,out,2,delay,pre,ceiling,threshold,attack,release,post,linked,soft,stereo);
    if(++fx->head==int(fx->ring.size()/2))fx->head=0;
    l=out[0];r=out[1];gain=fx->appliedLimiterGain;
    meterGain=juce::jmin(meterGain,gain);
    meterPeak[0]=juce::jmax(meterPeak[0],std::abs(l));
    meterPeak[1]=juce::jmax(meterPeak[1],std::abs(r));
    if(++meterFrames>=juce::jmax(1,int(rate/100))){
      fx->reduction.store(-Decibels::gainToDecibels(juce::jmax(.0001f,meterGain),-80.f),std::memory_order_relaxed);
      for(int c=0;c<2;++c){
        fx->outputChannelDb[c].store(Decibels::gainToDecibels(meterPeak[c],-100.f),std::memory_order_relaxed);
        meterPeak[c]=0;
      }
      fx->level.store(juce::jmax(std::abs(l),std::abs(r)),std::memory_order_relaxed);
      meterFrames=0;meterGain=1;
    }
  }
};
}