#pragma once
namespace kks {
struct GuardSettings {
  bool enabled=false;
  float input=0, threshold=-1, ceiling=-1, attack=.6f, release=110;
  juce::String imperialState;
};
// Stereo-linked, 4x interpolating peak detector. All delay storage is fixed.
struct OutputGuard {
  float taps[3][32]{}, history[2][512]{};
  int pos=0, delay=0, hold=0;
  float gain=1, goal=1, drive=1, limit=1, recovery=0, slope=0;
  OutputGuard(){
    for(int phase=0;phase<3;phase++){
      double sum=0;
      for(int j=0;j<32;j++){
        double x=j-15-(phase+1)*.25, a=x*juce::MathConstants<double>::pi;
        sum+=(taps[phase][j]=float(std::sin(a)/a*(.5+.5*std::cos(a/16))));
      }
      for(float& t:taps[phase]) t/=float(sum);
    }
  }
  void clear(){
    for(auto& ch:history)std::fill_n(ch,512,0.f);
    gain=goal=1;pos=hold=0;slope=0;
  }
  void setup(const GuardSettings& s,double sr){
    int n=s.enabled?juce::jlimit(33,510,32+juce::roundToInt(sr*s.attack*.001)):0;
    if(n!=delay)clear();
    delay=n;drive=juce::Decibels::decibelsToGain(s.input);
    limit=juce::Decibels::decibelsToGain(std::min(s.threshold,s.ceiling)-.2f);
    recovery=float(1-std::exp(-1000./(sr*s.release)));
  }
  void tick(float& l,float& r){
    if(!delay)return;
    history[0][pos]=l*drive;history[1][pos]=r*drive;
    float peak=0;
    for(auto& h:history){
      peak=std::max(peak,std::abs(h[(pos+497)&511]));
      for(auto& phase:taps){
        float v=0;
        for(int j=0;j<32;++j)v+=phase[j]*h[(pos+512-j)&511];
        peak=std::max(peak,std::abs(v));
      }
    }
    float target=peak>limit?limit/peak:1.f;
    if(target<goal){goal=target;slope=std::max(slope,(gain-goal)/(delay-31));hold=delay+32;}
    if(target<1&&target<=gain)hold=delay+32;
    if(hold>0){--hold;gain=std::max(goal,gain-slope);}
    else {gain+=(1-gain)*recovery;goal=gain;slope=0;}
    int read=(pos+512-delay)&511;
    l=history[0][read]*gain;r=history[1][read]*gain;pos=(pos+1)&511;
  }
};
}
