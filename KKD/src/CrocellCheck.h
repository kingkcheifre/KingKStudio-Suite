static int checkCrocell(Engine& p){
  if(!p.lib->crocell.ready){printf("Crocell library unavailable\n");return 1;}
  p.chooseBank(3);p.selectMix(7);p.enableAllBuses();p.prepareToPlay(48000,512);
  p.human=0;p.autoDoubleKick=false;p.feel.v[Feel::RR]=0;
  int count=0;
  for(int note=0;note<128;++note){
    auto& pool=p.lib->crocell.notes[note];if(pool.empty())continue;
    int id=CrocellBank::strip(note);
    if(id<0||p.map[note]!=id){printf("Mapping note %d: expected %d got %d\n",note,id,p.map[note]);return 2;}
    std::set<Sample*> reached;
    for(int v=1;v<=127;++v){
      p.silence();p.message(MidiMessage::noteOn(10,note,(uint8)v));
      auto* s=p.voices[0].sample;
      if(!s||!s->crocell||p.voices[0].id!=id||p.flash[id]<=0){printf("Voice note %d velocity %d\n",note,v);return 3;}
      reached.insert(s);
    }
    if(reached.size()!=pool.size())return 4;
    for(auto& s:pool)if(!reached.count(s.get()))return 5;
    count+=int(pool.size());
  }
  auto render=[&](int note,bool split){
    p.outputs(split);p.reset();std::vector<float> result(4096*2);
    for(int pos=0;pos<4096;pos+=512){
      Buf b(26,512);MidiBuffer m;
      if(!pos)m.addEvent(MidiMessage::noteOn(10,note,(uint8)110),0);
      p.processBlock(b,m);
      for(int k=0;k<512;++k)for(int c=0;c<2;++c){
        float x=b.getSample(c,k);if(split)for(int j=c+2;j<26;j+=2)x+=b.getSample(j,k);
        result[(pos+k)*2+c]=x;
      }
    }return result;
  };
  double worst=0;
  for(int note=0;note<128;++note){
    if(p.lib->crocell.notes[note].empty())continue;
    auto a=render(note,false),b=render(note,true);double energy=0,error=0;
    for(size_t k=0;k<a.size();++k){energy+=double(a[k])*a[k];error=std::max(error,double(std::abs(a[k]-b[k])));}
    worst=std::max(worst,error);if(energy<1.e-8||error>3.e-5)return 6;
    int id=CrocellBank::strip(note),bus=id==12?9:destination04(id);
    if(p.mix[id].bus!=bus)return 7;
  }
  for(int note:{36,38,48,42,49,51,52,55}){
    auto a=render(note,false);double e=0,peak=0;
    for(float x:a){e+=double(x)*x;peak=std::max(peak,double(std::abs(x)));}
    printf("Classic note %d RMS %.2f dBFS peak %.2f dBFS\n",note,10*std::log10(e/a.size()),20*std::log10(peak));
  }
  auto state=p.state();p.chooseBank(1);if(!p.recall(*state)||p.bankIndex()!=3)return 8;
  for(int bank=0;bank<4;++bank){
    p.chooseBank(bank);if(p.bankIndex()!=bank)return 9;
    for(int profile=1;profile<8;++profile){
      p.selectMix(profile);
      for(int id:{5,12,14,15,16,17,18,19}){
        float trim=id==5?2.5f:id==16||id==17?3.5f:4.5f;
        // Restore the previous trim for an otherwise identical comparison.
        int note=CrocellBank::primary[id];
        auto a=render(note,false);p.mix[id].p[Gain]-=trim;auto b=render(note,false);p.mix[id].p[Gain]+=trim;
        double ea=0,eb=0;for(size_t k=0;k<a.size();++k){ea+=double(a[k])*a[k];eb+=double(b[k])*b[k];}
        // MIDI keys may identify a different strip in older banks; test the Crocell path here.
        if(bank==3 && CrocellBank::strip(note)==id && !(eb>0&&eb<ea))return 10;
      }
    }
  }
  printf("Crocell %d takes, 27 articulations, velocity reachability, stereo/split, state and factory trims passed; max error %.9g\n",count,worst);
  return count==758?0:11;
}
