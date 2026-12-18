if(args=="--production-metrics"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;
  auto log=kks::root().getChildFile("Metrics.txt");log.replaceWithText("");int failures=0;
  auto check=[&](bool yes,String name){log.appendText(String(yes?"PASS ":"FAIL ")+name+"\n");if(!yes)++failures;};
  auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
  auto bank=home.getChildFile("KKS Factory 01");kks::Library lib;kks::Song s;s.master=-6;
  int track=0;
  for(auto file:{"KKS Factory 01/Kicks/Knock Kick 01.wav","KKS Factory 01/Bass/Pluck Bass C2.wav","KKS Factory 01/Snares/Arena Snare 01.wav","Strings/Guitar/samples/bridge/A2_s2_01.wav","Strings/Guitar/samples/bridge/A2_s2_02.wav","KKS Factory 01/Loops/Break Beat 150 BPM.wav"}){
    kks::Lane src;src.file=home.getChildFile(file);if(!lib.read(src)){check(false,file);break;}
    auto& l=s.lanes.emplace_back();l.name=StringArray{"Kick","Bass","Snare","Guitar L","Guitar R","Drums"}[track];l.rate=48000;
    l.data=std::make_shared<AudioBuffer<float>>(2,384000);l.data->clear();
    for(int j=0;j<384000;j++){
      int period=track==5?76800:track==2?38400:track==0?19200:9600;
      int t=j%period;if(track==2&&j<19200)continue;
      if(track==2)t=(j-19200)%period;
      int pos=int(t*src.rate/48000.);
      if(pos>=src.data->getNumSamples())continue;
      float v=src.data->getSample(0,pos);if(track==3||track==4)v=.55f*std::tanh(6*v);
      v*=jmin(1.f,(period-t)/200.f)*(j>192000?1.f:.7f);
      for(int c=0;c<2;c++)l.data->setSample(c,j,v);
    }
    l.gain=track==5?-17:-10;track++;
  }
  if(track==6){
    auto measure=[&](bool master,String prompt,String ref,int only=-1){
      kks::Production p;p.mastering=master;p.prompt=prompt;p.only=only;
      if(ref.isNotEmpty())p.refs.add(bank.getChildFile("Loops/"+ref+".wav"));
      auto start=Time::getMillisecondCounterHiRes();auto m=std::make_unique<kks::ProductionPass>(s,s,48000,p,true);
      m->run();auto& a=m->plan.input;auto& b=m->plan.output;
      check(m->ready&&b.tp<=0,prompt+" / "+ref+"   "+String(Time::getMillisecondCounterHiRes()-start,1)+" ms   "+a.line()+" -> "+b.line()+"   match "+String(m->match,3)+"   crest "+String(b.tp-b.audio.rms(),2));
      return m;
    };
    auto mix=measure(false,"Metalcore kick punch, preserve transients","");
    auto& bass=mix->proposed.lanes[1];
    check(bass.crown.duck[0]>0&&bass.eq.bands[0].db<0,"kick/bass static "+String(bass.eq.bands[0].db,2)+" dB, adaptive depth "+String(bass.crown.duck[0],2)+" dB");
    {
      kks::Roles model;model.learn(lib.formats);
      kks::Lane track;track.name="Track 17";track.file=bank.getChildFile("Kicks/Knock Kick 01.wav");
      lib.read(track);AudioBuffer<float> test(2,32768);test.clear();
      int n=jmin(32768,track.data->getNumSamples());
      for(int ch=0;ch<2;ch++)test.copyFrom(ch,0,*track.data,0,0,n);
      kks::MixReading sig;sig.push(test,n,track.rate);track.file=File();String why;
      int id=model.classify(track,sig,why);check(id==1,"anonymous factory kick "+why+" (in-bank sanity check)");
      kks::CrownSplit shape;kks::StripFilter eq;
      auto buf=*s.lanes[1].data;
      kks::MixReading raw,post;raw.push(buf,buf.getNumSamples(),48000);
      eq.apply(buf,bass.eq,48000,buf.getNumSamples(),true);shape.apply(buf,bass.crown,48000,buf.getNumSamples(),true);
      post.push(buf,buf.getNumSamples(),48000);
      auto delta=10*std::log10(post.bands[0]/raw.bands[0]);check(delta<-.05,"bass low-band change "+String(delta,3)+" dB before fader");
    }
    auto selected=measure(false,"Dark Sworn In and Knocked Loose guitars","",3);
    check(selected->proposed.lanes[4].gain==s.lanes[4].gain&&selected->proposed.lanes[3].eq.bands[2].db<0,"selected only / compound profile");
    auto a=measure(true,"Loud aggressive metalcore, preserve transients","Break Beat 120 BPM");
    auto b=measure(true,"Quiet dark and narrow","Break Beat 120 BPM");
    auto c=measure(true,"Quiet dark and narrow","Twilight Arp C minor 120 BPM");
    check(a->plan.output.lu>b->plan.output.lu+.5&&a->plan.output.tp<=-1,"prompt-dependent loudness and ceiling");
    check(std::abs(b->proposed.eq.bands[0].db-c->proposed.eq.bands[0].db)>.02,"reference EQ "+String(b->proposed.eq.bands[0].db,3)+" vs "+String(c->proposed.eq.bands[0].db,3)+" dB");
    {
      auto matched=a->proposed;
      kks::Loudness checkLevel(48000);a->graph.reset=true;
      double trim=Decibels::decibelsToGain(a->match);
      kks::OutputGuard out;out.setup(matched.guard,48000);
      AudioBuffer<float> block(2,512);
      for(int j=0;j<384000;j+=512){
        a->graph.render(block,double(j)/48000,48000,matched.bpm,512,true,-1,nullptr,nullptr,false);
        block.applyGain(Decibels::decibelsToGain(matched.master));
        for(int t=0;t<512;t++)out.tick(block.getWritePointer(0)[t],block.getWritePointer(1)[t]);
        block.applyGain(float(trim));checkLevel.add(block,512);
      }
      checkLevel.finish();double delta=checkLevel.integrated-a->plan.input.lu;
      check(std::abs(delta)<.1,"remeasured gain match error "+String(delta,4)+" LU");
    }
    kks::Loudness cal(48000),anti(48000);AudioBuffer<float> tone(2,480);
    for(int j=0;j<480;j++)for(int i=0;i<2;i++)tone.setSample(i,j,.1f*std::sin(2.*MathConstants<double>::pi*j/48));
    for(int j=0;j<400;j++)cal.add(tone,480);cal.finish();
    check(std::abs(cal.integrated+20)<.15&&std::abs(cal.shortTerm+20)<.15,"stereo 1kHz "+String(cal.integrated,3)+" LUFS");
    tone.applyGain(1,0,480,-1.f);anti.add(tone,480);
    check(anti.spectrum.corr()<-.999&&cal.spectrum.corr()>.999,"mono and anti-phase");
    kks::CrownSplit split;kks::OutputGuard lim;lim.setup(a->proposed.guard,48000);
    auto start=Time::getMillisecondCounterHiRes();
    for(int block=0;block<1000;block++){
      for(int i=0;i<2;i++)tone.copyFrom(i,0,*s.lanes[3].data,i,(block%800)*480,480);
      split.apply(tone,a->proposed.crown,48000,480,!block);
      for(int j=0;j<480;j++)lim.tick(tone.getWritePointer(0)[j],tone.getWritePointer(1)[j]);
    }
    check(tone.getMagnitude(0,480)<=1,"10 s bands + guard wall "+String(Time::getMillisecondCounterHiRes()-start,2)+" ms, latency "+String(lim.delay)+" samples");
  }
  log.appendText("Failures "+String(failures)+"\n");setApplicationReturnValue(failures?1:0);quit();return;
}
