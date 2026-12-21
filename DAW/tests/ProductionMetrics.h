if(args=="--production-metrics"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;
  auto log=kks::root().getChildFile("Metrics.txt");log.replaceWithText("");int failures=0;
  auto check=[&](bool yes,String name){log.appendText(String(yes?"PASS ":"FAIL ")+name+"\n");if(!yes)++failures;};
  auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
  auto bank=home.getChildFile("KKS Factory 01");kks::Library lib;kks::Song s;s.master=-6;
  if(SystemStats::getEnvironmentVariable("KKS_LONG_MIX","")=="1"){
    constexpr int rate=48000,frames=360*rate;
    s.guard.enabled=true;s.master=-6;
    int lane=0;
    for(auto label:{"Kick","Snare","Bass","Rhythm Guitar L","Rhythm Guitar R","Lead Vocal","Clean Guitar","Cymbals"}){
      auto& l=s.lanes.emplace_back();l.name=label;l.rate=rate;
      l.data=std::make_shared<AudioBuffer<float>>(1,frames);auto* dst=l.data->getWritePointer(0);
      for(int n=0;n<rate;n++){
        double t=n/double(rate),f=std::array<double,8>{64,205,82,328,330,440,660,7000}[lane];
        dst[n]=float((lane<2?.55*std::exp(-18*std::fmod(t,.5)):lane==2?.24:.085)*std::sin(6.283185307*t*f));
      }
      for(int sec=1;sec<360;sec++){
        float gain=(sec/24+lane)%4==0?.12f:1.f;
        if(lane==6)gain=sec>=313&&sec<319?2:0;
        for(int j=0;j<rate;j++)dst[sec*rate+j]=dst[j]*gain;
      }
      ++lane;
    }
    for(bool master:{false,true}){
      kks::Production plan;plan.mastering=master;plan.style=2;plan.prompt="Metalcore, tight low end and punchy drums";
      kks::Song draft=s;std::shared_ptr<kks::AnalysisAudio> cache;
      int rounds=SystemStats::getEnvironmentVariable("KKS_REVISION","")=="1"?2:1;
      for(int turn=0;turn<rounds;turn++){
        if(turn){plan.revision=true;plan.prompt="a little less";}
        auto pass=std::make_unique<kks::ProductionPass>(s,draft,rate,plan,true,true);
        if(turn){pass->renders=cache;pass->reuseDraft=true;}
        pass->startThread(Thread::Priority::low);pass->waitForThreadToExit(-1);
        log.appendText(String(master?"Master ":"Engineer ")+String(turn)+" ms "+String(Time::getMillisecondCounterHiRes()-pass->began,1)+" render "+String(pass->renderMs,1)+" meter "+String(pass->meterMs,1)+" decide "+String(pass->decisionMs,1)+" passes "+String(pass->passes)+" "+pass->result+" "+pass->plan.output.line()+"\n");
        check(pass->ready&&std::isfinite(pass->match)&&pass->plan.output.lu>-70,"long analysis");
        if(!master&&pass->ready)check(pass->plan.tracks[6].peak>.01,"late six-second entry");
        if(!pass->ready)break;
        plan=pass->plan;draft=pass->proposed;cache=pass->renders;
      }
    }
    setApplicationReturnValue(failures?1:0);quit();return;
  }
  if(kks::standard("KingKBass").exists()){
    kks::Slot slot;slot.desc=kks::description(kks::standard("KingKBass"));
    bool ok=slot.load(48000);
    check(ok&&slot.suiteEffect()&&!slot.desc.isInstrument&&!slot.plugin->acceptsMidi(),"KingKBass audio insert "+slot.error);
    if(ok){
      AudioProcessorParameter* model=nullptr;
      for(auto* q:slot.plugin->getParameters())if(q->getName(64)=="Amplifier")model=q;
      check(model&&model->getNumSteps()==12,"12 bass amplifiers");
      if(model){
        AudioBuffer<float> b(2,512);MidiBuffer events;double last=-1;
        for(int m=0;m<4;m++){
          model->setValueNotifyingHost(float(m)/11);
          for(int block=0;block<32;block++){
            for(int j=0;j<512;j++){
              double t=(block*512+j)/48000.;
              for(int c=0;c<2;c++)b.setSample(c,j,float(.125*sin(345.575*t)+.04*sin(3455.75*t)));
            }
            slot.plugin->processBlock(b,events);
          }
          double rms=b.getRMSLevel(0,0,512);
          check(rms>.001&&rms<1&&std::abs(last-rms)>1.e-5,model->getCurrentValueAsText()+" RMS "+String(rms,5));last=rms;
        }
        slot.plugin->getStateInformation(slot.state);
        kks::Slot recall;recall.desc=slot.desc;recall.state=slot.state;
        bool found=false;if(recall.load(48000))for(auto* q:recall.plugin->getParameters())if(q->getName(64)=="Amplifier")found=std::abs(q->getValue()-3.f/11)<.001;
        check(found,"KKB insert state recall");
      }
    }
  }
  {
    kks::Song dry;dry.master=-10;
    for(auto name:{"Vocal","Guitar"}){
      auto& l=dry.lanes.emplace_back();l.name=name;l.gain=0;l.rate=48000;
      l.data=std::make_shared<AudioBuffer<float>>(2,96000);
      for(int j=0;j<96000;j++){
        float x=std::sin(juce::MathConstants<double>::twoPi*kks::TonePlot::hz(45./79)*j/48000.);
        bool lead=l.name=="Vocal";
        l.data->setSample(0,j,(lead?.48f:1.08f)*x);
        l.data->setSample(1,j,(lead?.48f:.4f)*x);
      }
    }
    kks::Production plan;plan.prompt="room reverb on vocals";
    auto pass=std::make_unique<kks::ProductionPass>(dry,dry,48000,plan,true);
    pass->run();auto& result=pass->plan;auto& guitar=pass->proposed.lanes[1];
    check(pass->ready&&result.tracks[1].clips>0&&guitar.gain<0&&guitar.pan>0,"clipping and stereo imbalance correction");
    check(result.notes[1].contains("narrow peak")&&result.notes[1].contains("with Vocal")&&guitar.eq.bands[1].db<0,"measured guitar resonance and vocal masking");
    check(pass->proposed.lanes[0].crown.room>0&&!guitar.crown.room,"targeted vocal ambience");
    auto focus=result;focus.prompt="Make the vocals more prominent without burying the guitars";
    auto balanced=dry;balanced.lanes[0].gain=-12;balanced.lanes[1].gain=-8;
    focus.suggest(balanced,lib.formats);
    auto up=balanced.lanes[0].gain;
    check(up>-12&&balanced.lanes[1].gain==-8&&balanced.lanes[1].pan==0,"prominence with protected guitar");
    focus.revision=true;focus.prompt="A little less of that";focus.suggest(balanced,lib.formats);
    check(balanced.lanes[0].gain<up&&balanced.lanes[0].gain>-12&&balanced.lanes[1].gain==-8&&focus.direction.turn==2,"follow-up resolves vocal subject, direction and protection");
    auto lifted=focus;lifted.prompt="Make them more prominent";auto lower=*dry.lanes[0].data;lower.applyGain(.32f);
    lifted.tracks[0]={};lifted.tracks[0].push(lower,lower.getNumSamples(),48000);
    auto quiet=balanced,normal=balanced;auto same=lifted;same.tracks[0]=result.tracks[0];
    same.suggest(normal,lib.formats);lifted.suggest(quiet,lib.formats);
    check(std::abs(quiet.lanes[0].gain-normal.lanes[0].gain)>.01,"same instruction adapts to measured vocal energy");
    normal.lanes[1].crown.role="Bass";same.suggest(normal,lib.formats);
    check(same.roles[1]==2&&same.notes[1].contains("Manual")&&same.notes[0].contains("%"),"role confidence and override");
    auto metal=kks::Direction::interpret("Modern Memphis May Fire",0,{},false,false);
    check(metal.goal.heavy&&metal.goal.space>0&&metal.goal.punch>0,"metalcore style guidance");
  }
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
    auto wet=measure(false,"Guitars with lush room reverb","",3);
    auto& proposal=wet->proposed.lanes[3].crown;
    XmlElement state("Test");proposal.save(state);kks::CrownBands restored;restored.read(state);
    check(restored.room>.05&&s.lanes[3].crown.room==0&&wet->proposed.lanes[4].crown.room==0,"room proposal, recall and isolation");
    kks::EngineerRoom room;room.prepare(48000,restored.room);
    AudioBuffer<float> pulse(2,8192);pulse.clear();pulse.setSample(0,0,.5f);room.apply(pulse,8192,true);
    check(pulse.getMagnitude(1,8191)>.00001,"actual room tail");
    {
      auto bypassed=s;bypassed.guard.enabled=false;bypassed.guard.input=3;
      kks::Production plan;plan.mastering=true;plan.input=mix->plan.input;plan.suggest(bypassed,lib.formats);
      check(!bypassed.guard.enabled&&bypassed.guard.input==3,"analysis preserves bypass");
      kks::CrownBands c;c.expand();c.air=1.7f;c.split[1]=1930;c.timing[1].ratio=3.5f;
      XmlElement xml("test");c.save(xml);kks::CrownBands restoredBands;restoredBands.read(xml);
      check(restoredBands.four&&restoredBands.air==c.air&&restoredBands.split[1]==1930&&restoredBands.timing[1].ratio==3.5f,"four-way settings recall");
      AudioBuffer<float> signal(2,8192);
      for(int j=0;j<8192;j++){float a=.65f*std::sin(.15f*j),b=.23f*std::cos(1.5f*j);signal.setSample(0,j,a+b);signal.setSample(1,j,a-b);}
      for(int mod=0;mod<4;mod++){
        kks::CrownBands params;params.expand();
        if(!mod)params.squeeze[1]=.9f;if(mod==1)params.air=.1f;if(mod==2)params.heat[1]=.5f;if(mod==3)params.duck[1]=4;
        auto delta=[&]{auto data=signal;kks::CrownSplit split;split.apply(data,params,48000,8192,true);
          data.addFrom(0,0,signal,0,0,8192,-1);return data.getRMSLevel(0,0,8192);};
        auto amount=delta();params.off[mod]=true;
        check(amount>.001f&&delta()<.00001f,"module "+String(mod)+" RMS difference "+String(amount,5)+" and bypass");
      }
      c.mono=true;kks::CrownSplit split;split.apply(signal,c,48000,8192,true);signal.addFrom(0,0,signal,1,0,8192,-1);
      check(signal.getMagnitude(0,0,8192)<.00001f,"mono side cancellation");
    }
    s.guard.enabled=true;
    kks::Production goal;goal.mastering=goal.explicitTarget=true;goal.target=-16;goal.intensity=1.;
    auto draft=s;draft.guard.ceiling=-2.3f;
    auto verify=std::make_unique<kks::ProductionPass>(s,draft,48000,goal,true);verify->run();
    check(verify->ready&&verify->plan.output.tp<=-2.29&&std::abs(verify->plan.output.lu+16)<1.0,"custom targets "+verify->plan.output.line());
    auto a=measure(true,"Loud aggressive metalcore, preserve transients","Break Beat 120 BPM");
    auto b=measure(true,"Quiet dark and narrow","Break Beat 120 BPM");
    auto c=measure(true,"Quiet dark and narrow","Twilight Arp C minor 120 BPM");
    check(a->plan.output.lu>b->plan.output.lu+.5&&a->plan.output.tp<=-1,"prompt-dependent loudness and ceiling");
    auto adaptive=a->plan;auto seed=a->proposed;
    adaptive.revision=true;adaptive.input=a->plan.output;
    adaptive.prompt="Make the master wider without compromising mono compatibility";adaptive.suggest(seed,lib.formats);
    check(seed.crown.four&&seed.crown.image[0]<=a->proposed.crown.image[0]&&seed.crown.air!=a->proposed.crown.image[2],"mono-safe fourth band");
    adaptive.prompt="Try to replicate this mix";adaptive.suggest(seed,lib.formats);
    check(std::abs(adaptive.aim-jlimit(-24.,-7.,adaptive.references[0].lu))<.001,"measured reference loudness target");
    auto high=seed.crown.duck[2],mid=seed.crown.duck[1];adaptive.prompt="Reduce harshness without making the guitars dull";
    adaptive.suggest(seed,lib.formats);check(seed.crown.duck[2]>high||seed.crown.duck[1]>mid,"adaptive de-harsh");
    auto drums=measure(false,"Make the drums punchier without making the entire mix louder","");
    check(drums->plan.direction.hold&&drums->plan.output.lu<=drums->plan.input.lu+.1&&drums->proposed.lanes[3].gain==s.lanes[3].gain,"drum-only punch, loudness held");
    auto tight=measure(false,"Tighten the kick and bass relationship","");
    check(tight->proposed.lanes[1].crown.duck[0]>0&&tight->proposed.lanes[3].gain==s.lanes[3].gain,"targeted kick bass control");
    check(c->plan.output.lu<c->plan.input.lu,"quiet instruction overrides louder reference");
    auto response=a->plan;response.revision=true;response.input=response.output;
    auto changed=a->proposed;changed.eq.bands[0].db=2.4321;
    response.prompt="A little less of that";response.suggest(changed,lib.formats);
    check(changed.eq.bands[0].db==2.4321&&std::abs(changed.guard.input)<std::abs(a->proposed.guard.input),"relative master instruction preserves manual EQ");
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
