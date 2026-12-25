static int checkProductionV2(Engine& p) {
  if(!p.lib->full.ready||!p.lib->metalReady||!p.lib->crocell.ready)return 1;
  p.enableAllBuses();p.prepareToPlay(48000,512);
  p.human=0;p.autoDoubleKick=false;p.feel.v[Feel::RR]=0;
  constexpr int length=16896;
  auto render=[&](int note,int vel,bool split){
    p.outputs(split);p.reset();std::vector<float> a(length*2);
    for(int pos=0;pos<length;pos+=512){
      int n=jmin(512,length-pos);Buf out(26,n);MidiBuffer midi;
      if(!pos)midi.addEvent(MidiMessage::noteOn(10,note,(uint8)vel),0);
      p.processBlock(out,midi);
      for(int k=0;k<n;++k)for(int c=0;c<2;++c){
        float x=out.getSample(c,k);
        if(split)for(int j=c+2;j<26;j+=2)x+=out.getSample(j,k);
        a[(pos+k)*2+c]=x;
      }
    }
    return a;
  };
  int failures=0;double worst=0;
  printf("bank,profile,note,velocity,peak_dbfs,rms_dbfs,attack_rms_dbfs,split_error\n");
  for(int bank=0;bank<4;++bank){
    p.chooseBank(bank);
    if(p.bankIndex()!=bank)return 2;
    for(int profile=0;profile<8;++profile){
      p.selectMix(profile);
      for(int note:{36,38,48,42,49,55})for(int vel:{45,110}){
        auto a=render(note,vel,false);double e=0,attack=0,peak=0;
        for(int k=0;k<length*2;++k){
          double x=a[k];if(!std::isfinite(x))++failures;
          e+=x*x;peak=std::max(peak,std::abs(x));
          if(k<8160)attack+=x*x;
        }
        double err=0;
        if(vel==110){
          auto b=render(note,vel,true);
          for(size_t k=0;k<a.size();++k)err=std::max(err,double(std::abs(a[k]-b[k])));
          if(err>5e-5)++failures;
        }
        worst=std::max(worst,err);
        if(e<1e-12||peak>=1.0001)++failures;
        printf("%d,%d,%d,%d,%.3f,%.3f,%.3f,%.9g\n",bank,profile,note,vel,
          20*std::log10(std::max(peak,1e-12)),10*std::log10(std::max(e/a.size(),1e-24)),
          10*std::log10(std::max(attack/8160,1e-24)),err);
      }
      auto groove=[&](bool split){
        p.outputs(split);p.reset();constexpr int frames=49152;
        std::vector<float> a(frames*2);
        for(int pos=0;pos<frames;pos+=512){
          Buf out(26,512);MidiBuffer midi;
          for(int step=0;step<32;++step){
            int at=step*1536;if(at<pos||at>=pos+512)continue;
            auto add=[&](int note,int vel){midi.addEvent(MidiMessage::noteOn(10,note,(uint8)vel),at-pos);};
            add(step%8==7?49:42,step%4?85:110);
            if(step%4==0||step%8==3)add(36,115);
            if(step%8==4)add(38,120);
            if(step>=24&&step%2==0)add(48,105);
            if(step%8==7)add(38,45);
          }
          p.processBlock(out,midi);
          for(int k=0;k<512;++k)for(int c=0;c<2;++c){
            float x=out.getSample(c,k);
            if(split)for(int j=c+2;j<26;j+=2)x+=out.getSample(j,k);
            a[(pos+k)*2+c]=x;
          }
        }
        return a;
      };
      double started=Time::getMillisecondCounterHiRes();
      auto stereo=groove(false),split=groove(true);
      double peak=0,energy=0,error=0;
      for(size_t k=0;k<stereo.size();++k){
        double x=stereo[k];peak=std::max(peak,std::abs(x));energy+=x*x;
        error=std::max(error,double(std::abs(stereo[k]-split[k])));
      }
      if(!std::isfinite(energy)||peak>=1.0001||error>5e-5)++failures;
      fprintf(stderr,"groove bank=%d profile=%d peak=%.6f rms=%.3f split=%.9g ms=%.1f\n",
        bank,profile,peak,10*std::log10(std::max(energy/stereo.size(),1e-24)),error,Time::getMillisecondCounterHiRes()-started);
    }
    auto state=p.state();auto before=render(38,110,false);
    p.selectMix(0);if(!p.recall(*state))return 3;
    auto after=render(38,110,false);
    for(size_t k=0;k<before.size();++k)if(std::abs(before[k]-after[k])>5e-5){++failures;break;}
  }
  fprintf(stderr,"Production matrix failures=%d worst split error=%.9g\n",failures,worst);
  return failures?4:0;
}

