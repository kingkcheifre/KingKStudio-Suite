#pragma once
namespace kks {
inline int crownFinalCheck(const File& report){
  String result;int failures=0;
  auto check=[&](bool ok,String label){result<<String(ok?"PASS ":"FAIL ")<<label<<"\n";if(!ok)++failures;};
  constexpr double sr=48000;constexpr int block=512;
  {
    CompDSP dsp;Comp c;c.set(Comp::On,1);c.set(Comp::Threshold,-30);c.set(Comp::Ratio,4);
    c.set(Comp::Attack,1);c.set(Comp::Release,100);c.set(Comp::Mix,100);
    Buffer b(2,block);
    for(int k=0;k<20;++k){
      for(int ch=0;ch<2;++ch)for(int i=0;i<block;++i)b.setSample(ch,i,.7f*std::sin(float((k*block+i)*.057)));
      dsp.process(b,nullptr,block,sr,c,false);
    }
    check(dsp.stats.reduction>5,"Compressor reports applied gain reduction");
    b.clear();for(int k=0;k<250;++k)dsp.process(b,nullptr,block,sr,c,false);
    check(dsp.stats.reduction<.1f,"Compressor reduction returns to zero");
  }
  {
    SpaceFX reverb(false);reverb.prepareToPlay(sr,block);
    std::array<std::vector<float>,5> responses;
    for(int room=0;room<5;++room){
      reverb.factory(room);reverb.params[SpaceFX::Mix]->setValueNotifyingHost(1);reverb.reset();
      check(reverb.roomIndex()==room,"Reverb preset selects "+String(SpaceFX::roomName(room)));
      Buffer b(2,block);MidiBuffer midi;
      for(int k=0;k<48;++k){
        b.clear();if(!k){b.setSample(0,0,1);b.setSample(1,0,1);}
        reverb.processBlock(b,midi);
        for(int i=0;i<block;++i)responses[room].push_back(b.getSample(0,i));
      }
    }
    for(int a=0;a<5;++a)for(int b=0;b<a;++b){
      double difference=0;for(size_t i=0;i<responses[a].size();++i)difference+=std::abs(responses[a][i]-responses[b][i]);
      check(difference>.01,"Distinct reverb responses "+String(a)+" / "+String(b)+" ("+String(difference,4)+")");
    }
  }
  {
    GuardSettings settings;ImperialMaster master;master.setup(settings,sr);
    float l=.5f,r=.4f;master.tick(l,r);
    check(master.delay==0&&l==.5f&&r==.4f,"Disabled master passes through");
    settings.enabled=true;settings.input=9;settings.threshold=-6;settings.ceiling=-6;
    master.setup(settings,sr);
    RoyalFX insert(RoyalFX::imperial);insert.prepareToPlay(sr,block);insert.restore(master.fx->snapshot());
    Buffer b(2,block);MidiBuffer midi;float error=0;
    for(int k=0;k<12;++k){
      std::array<std::array<float,block>,2> original{};
      for(int c=0;c<2;++c)for(int i=0;i<block;++i)
        b.setSample(c,i,original[c][i]=.8f*std::sin(float((k*block+i)*.07)));
      insert.processBlock(b,midi);
      for(int i=0;i<block;++i){
        float a=original[0][i],z=original[1][i];master.tick(a,z);
        error=jmax(error,jmax(std::abs(a-b.getSample(0,i)),std::abs(z-b.getSample(1,i))));
      }
    }
    check(error<.0001f,"Master and insert use matching Imperial processing");
    check(master.fx->reduction.load()>1,"Master reports actual limiting");
  }
  report.replaceWithText(result);return failures;
}
}
