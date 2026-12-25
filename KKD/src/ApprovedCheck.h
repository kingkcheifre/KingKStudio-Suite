// Focused offline verification of the installed production playback path.
static int checkApprovedProduction(Engine& p,const File& folder) {
  if(!folder.createDirectory().wasOk()||!p.nativeKit)return 1;
  p.enableAllBuses();p.prepareToPlay(44100,512);
  p.human=0;p.autoDoubleKick=false;p.feel.v[Feel::RR]=0;
  struct Test {int profile,id,note,velocity;};
  std::vector<Test> tests;
  for(int profile=1;profile<=7;++profile)tests.push_back({profile,2,38,125});
  for(int v:{25,65,100})tests.push_back({7,2,38,v});
  for(auto x:std::vector<std::pair<int,int>>{{0,36},{1,35},{4,37},{5,42},{7,46},
       {9,48},{10,47},{11,45},{12,59},{13,41},{14,49},{15,57},{16,51},
       {17,53},{18,52},{47,112}})tests.push_back({7,x.first,x.second,125});
  double worst=0;
  for(auto test:tests){
    p.selectMix(test.profile);
    p.mix[22].p[Gain]=0; // Compare the approved files at unity master gain.
    if(!p.bakedMode()||p.mappedHit(test.note)!=test.id)return 2;
    auto render=[&](bool split){
      p.outputs(split);p.reset();
      std::vector<float> result(44100*4*2);
      for(int pos=0;pos<44100*4;pos+=512){
        int n=juce::jmin(512,44100*4-pos);Buf out(26,n);MidiBuffer midi;
        if(pos==0)midi.addEvent(MidiMessage::noteOn(10,test.note,(uint8)test.velocity),0);
        p.processBlock(out,midi);
        for(int k=0;k<n;++k)for(int c=0;c<2;++c){
          float v=out.getSample(c,k);
          if(split)for(int j=c+2;j<26;j+=2)v+=out.getSample(j,k);
          result[(pos+k)*2+c]=v;
        }
      }
      return result;
    };
    auto stereo=render(false),split=render(true);
    double error=0,peak=0;
    for(size_t i=0;i<stereo.size();++i){
      error=std::max(error,double(std::abs(stereo[i]-split[i])));
      peak=std::max(peak,double(std::abs(stereo[i])));
    }
    worst=std::max(worst,error);
    printf("profile=%d note=%d vel=%d peak=%.7f split_error=%.9g\n",
           test.profile,test.note,test.velocity,peak,error);
    if(peak<1.e-5||error>2.e-5)return 3;
    auto file=folder.getChildFile(String(test.profile)+"-"+String(test.note)+"-"+String(test.velocity)+".wav");
    if(file.existsAsFile())return 4;
    auto stream=file.createOutputStream();if(!stream)return 5;
    WavAudioFormat wav;
    auto* raw=wav.createWriterFor(stream.get(),44100,2,24,{},0);if(!raw)return 6;
    stream.release();std::unique_ptr<AudioFormatWriter> writer(raw);
    Buf buf(2,44100*4);
    for(int k=0;k<44100*4;++k)for(int c=0;c<2;++c)buf.setSample(c,k,stereo[k*2+c]);
    if(!writer->writeFromAudioSampleBuffer(buf,0,buf.getNumSamples()))return 7;
  }
  printf("Approved production tests %d; worst split error %.9g\n",int(tests.size()),worst);
  p.selectMix(7);p.outputs(false);
  auto probe=[&](){
    p.reset();std::vector<float> a(44100*2);
    for(int pos=0;pos<44100;pos+=512){
      int n=juce::jmin(512,44100-pos);Buf out(26,n);MidiBuffer midi;
      if(!pos)midi.addEvent(MidiMessage::noteOn(10,38,(uint8)125),0);
      p.processBlock(out,midi);
      for(int k=0;k<n;++k)for(int c=0;c<2;++c)a[(pos+k)*2+c]=out.getSample(c,k);
    }
    return a;
  };
  auto difference=[](const std::vector<float>& a,const std::vector<float>& b){
    double d=0;for(size_t i=0;i<a.size();++i){double v=a[i]-b[i];d+=v*v;}return std::sqrt(d/a.size());
  };
  auto base=probe();
  p.inputs[10].mute=true;auto muted=probe();p.inputs[10].mute=false;
  p.inputs[9].invert=false;auto polarity=probe();p.inputs[9].invert=true;
  p.inputs[5].mute=true;auto overhead=probe();p.inputs[5].mute=false;
  p.mix[2].p[Decay]=.08f;auto decay=probe();p.mix[2].p[Decay]=6;
  p.mix[2].p[Tune]=12;auto tuned=probe();p.mix[2].p[Tune]=0;
  if(difference(base,muted)<1e-5||difference(base,polarity)<1e-5||
     difference(base,overhead)<1e-5||difference(base,decay)<1e-5||
     difference(base,tuned)<1e-5)return 8;
  p.inputs[10].db=-6;p.mix[2].p[Gain]=-3;
  auto saved=p.state();auto before=probe();p.selectMix(2);
  if(!p.recall(*saved)||!p.bakedMode())return 9;
  auto after=probe();if(difference(before,after)>1e-7)return 10;
  for(int note:{90,91}){
    p.reset();p.message(MidiMessage::noteOn(10,note,(uint8)125));
    int count=0,delayed=0;
    for(auto& v:p.voices)if(v.sample){++count;delayed+=v.delay>0;}
    if(count!=(note==90?2:16)||delayed!=count-1)return 11;
  }
  p.selectMix(7);p.prepareToPlay(48000,512);p.outputs(false);p.reset();
  double start=Time::getMillisecondCounterHiRes(),peak=0;
  for(int pos=0;pos<48000*8;pos+=512){
    int n=juce::jmin(512,48000*8-pos);Buf out(26,n);MidiBuffer midi;
    if(pos%6144==0)midi.addEvent(MidiMessage::noteOn(10,38,(uint8)115),0);
    if(pos%2048==0)midi.addEvent(MidiMessage::noteOn(10,36,(uint8)115),0);
    p.processBlock(out,midi);
    for(int c=0;c<2;++c)peak=std::max(peak,double(out.getMagnitude(c,0,n)));
  }
  printf("Controls, recall, flam/roll passed. Eight-second 48k render %.1f ms, peak %.6f\n",
         Time::getMillisecondCounterHiRes()-start,peak);
  return 0;
}
