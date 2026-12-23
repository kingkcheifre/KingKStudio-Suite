#pragma once
namespace kks {
inline int crownTargetCheck(const File& report) {
  String log;int failures=0;
  auto check=[&](bool ok,String label){log<<String(ok?"PASS ":"FAIL ")<<label<<"\n";if(!ok)++failures;};
  Slot host;host.desc=RoyalFX::describe(RoyalFX::tiara);
  if(!host.load(48000)){report.replaceWithText("FAIL Tiara host load\n");return 1;}
  auto* fx=dynamic_cast<RoyalFX*>(host.plugin.get());
  if(!fx){report.replaceWithText("FAIL Tiara processor\n");return 1;}
  auto set=[](RangedAudioParameter* p,float v){p->setValueNotifyingHost(p->convertTo0to1(v));};
  const int freq[]={0,6,100,105,110},gain[]={1,7,101,106,111},q[]={2,8,102,107,112};
  const int shape[]={3,9,103,108,113},enabled[]={10,11,104,109,114};
  auto param=[&](int id)->RangedAudioParameter*{return id<100?fx->p[id]:fx->extra[id-100];};
  for(int id:enabled)check(param(id)->convertFrom0to1(param(id)->getValue())>.5f,"Default enabled band "+String(id));
  auto measure=[&](double hz,bool reset){
    if(reset)fx->reset();
    AudioBuffer<float> b(2,256);MidiBuffer midi;double in=0,out=0;int sample=0;
    for(int block=0;block<160;++block){
      for(int i=0;i<256;++i,++sample){
        float x=.1f*std::sin(6.28318530718*hz*sample/48000.);
        b.setSample(0,i,x);b.setSample(1,i,x);
        if(block>=96)in+=double(x)*x;
      }
      host.plugin->processBlock(b,midi);
      if(block>=96)for(int i=0;i<256;++i){double y=b.getSample(0,i);out+=y*y;}
    }
    return 10*std::log10(jmax(1.e-20,out/in));
  };
  set(fx->extra[RoyalFX::T::Mode],0);set(fx->extra[RoyalFX::T::Slope],0);
  set(fx->extra[RoyalFX::T::Output],0);set(fx->mix,100);set(fx->bypass,0);set(fx->p[4],0);
  constexpr float frequencies[]={200,800,2400,4800,9600};
  for(int band=0;band<5;++band){
    for(int id:enabled)set(param(id),0);
    set(param(enabled[band]),1);set(param(freq[band]),frequencies[band]);set(param(q[band]),1);
    for(int type=0;type<4;++type)for(float db:{-9.f,9.f}){
      set(param(shape[band]),float(type));set(param(gain[band]),db);
      double hz=frequencies[band]*(type==1?.25:type==2?2.:1.);
      double measured=measure(hz,true);
      double predicted=20*std::log10(jmax(1.e-10,std::abs(fx->eqResponse(hz))));
      bool ok=std::isfinite(measured)&&(type==3?measured< -25:std::abs(measured)>4&&measured*db>0);
      if(type!=3)ok=ok&&std::abs(measured-predicted)<.7;
      check(ok,"Band "+String(band+1)+" shape "+String(type)+" gain "+String(db,0)+
        " measured "+String(measured,2)+" dB, response "+String(predicted,2)+" dB");
    }
  }
  for(int id:enabled)set(param(id),0);
  set(param(enabled[0]),1);set(param(freq[0]),800);set(param(q[0]),1);set(param(shape[0]),0);set(param(gain[0]),9);
  double boost=measure(800,true);
  set(param(gain[0]),-9);double cut=measure(800,false);
  set(fx->bypass,1);double bypass=measure(800,true);
  check(boost>8&&cut< -8&&std::abs(bypass)<.05,"Playback change and bypass "+String(boost,2)+"/"+String(cut,2)+"/"+String(bypass,2)+" dB");
  // Check the actual linear-phase processing path at a well-resolved frequency.
  set(fx->bypass,0);set(fx->extra[RoyalFX::T::Mode],2);set(param(freq[0]),2400);set(param(gain[0]),9);
  double linear=measure(2400,true);check(linear>5,"Linear phase boost "+String(linear,2)+" dB");
  RoyalFX limiter(RoyalFX::imperial);limiter.prepareToPlay(48000,256);
  check(limiter.outputChannelDb[0].load()<=-99 && limiter.outputChannelDb[1].load()<=-99,"Limiter initial silence meters");
  AudioBuffer<float> stereo(2,256);MidiBuffer midi;
  for(int block=0;block<40;++block){
    for(int i=0;i<256;++i){float x=std::sin(6.28318530718*1000*(block*256+i)/48000.);
      stereo.setSample(0,i,.2f*x);stereo.setSample(1,i,.02f*x);}
    limiter.processBlock(stereo,midi);
  }
  float left=limiter.outputChannelDb[0].load(),right=limiter.outputChannelDb[1].load();
  check(std::abs((left-right)-20)<.2f,"Limiter unequal stereo separation "+String(left-right,2)+" dB");
  for(int block=0;block<40;++block){stereo.clear();limiter.processBlock(stereo,midi);}
  check(limiter.outputChannelDb[0].load()<=-99 && limiter.outputChannelDb[1].load()<=-99,"Limiter silence meters");
  limiter.reset();check(limiter.outputChannelDb[0].load()<=-99 && limiter.outputChannelDb[1].load()<=-99,"Limiter reset meters");
  report.replaceWithText(log);return failures;
}
}
