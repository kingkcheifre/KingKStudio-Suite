struct RealtimeSession final : Timer {
  kks::Desk& desk;
  kks::Engine& engine;
  File log;
  std::function<void(int)> finished;
  std::unique_ptr<RealtimeProfile> probe;
  std::unique_ptr<kks::RtStages> stages;
  decltype(kks::Song::clips) clips;
  AudioBuffer<float> output{2,192};
  int phase=0, instrument=-1;
  bool hardware=false, live=false;
  int64 initialXruns=0, initialAggregate=0;
  StringArray labels{"stem-only","KKD-only","combined","dense","split"};
  RealtimeSession(kks::Desk& d,File f,std::function<void(int)> done)
    :desk(d),engine(d.engine),log(f),finished(std::move(done)){}
  void write(const String& s){log.appendText(s);}
  bool clipEquivalence(){
    auto data=std::make_shared<kks::Buffer>(2,4096);
    for(int i=0;i<4096;++i)for(int c=0;c<2;++c)
      data->setSample(c,i,float(.3*std::sin(i*(c?.037:.051))));
    double worst=0;int cases=0;
    for(double rate:{44100.,48000.})for(double offset:{0.,.003,.021})
      for(double start:{0.,.0017,.018})for(double pos:{0.,.001,.017,.05,.09}){
        kks::Lane l;l.data=data;l.rate=rate;l.offset=offset;l.start=start;l.clipGain=-7.3f;
        l.trim=.061; kks::TempoMap clock;std::vector<kks::Envelope> curves;
        kks::Buffer a(2,192),b(2,192);a.clear();b.clear();auto copy=l.data;
        kks::MixGraph::mix(a,copy,l.rate,l.start,l.length(),l.offset,Decibels::decibelsToGain(l.clipGain),0,
          pos,44100,192,&l,120,&curves,true);
        kks::MixGraph::mixClip(b,l,pos,44100,192,120,curves,clock);
        for(int c=0;c<2;++c)for(int i=0;i<192;++i)worst=jmax(worst,double(std::abs(a.getSample(c,i)-b.getSample(c,i))));
        ++cases;
      }
    write("Plain clip reference cases="+String(cases)+" max_sample_error="+String(worst,10)+"\n");
    return worst<=1.e-7;
  }
  void start(){
    log.replaceWithText("KingKStudio real-time profile, 44100 Hz / 192 frames\n");
    if(!clipEquivalence()){write("Clip equivalence failed\n");finished(1);return;}
    auto& dm=engine.devices;
    for(auto* type:dm.getAvailableDeviceTypes()){
      if(type->getTypeName()!="ASIO")continue;
      type->scanForDevices();
      auto names=type->getDeviceNames(false);
      write("ASIO outputs: "+names.joinIntoString(", ")+"\n");
      int i=names.indexOf("Focusrite USB ASIO");
      if(i<0)continue;
      dm.setCurrentAudioDeviceType("ASIO",false);
      auto cfg=dm.getAudioDeviceSetup();cfg.outputDeviceName=names[i];cfg.inputDeviceName=names[i];
      cfg.sampleRate=44100;cfg.bufferSize=192;cfg.useDefaultOutputChannels=true;
      cfg.useDefaultInputChannels=false;cfg.inputChannels.clear();
      auto err=dm.setAudioDeviceSetup(cfg,false);auto actual=dm.getAudioDeviceSetup();
      hardware=err.isEmpty()&&dm.getCurrentAudioDevice()&&actual.outputDeviceName==names[i]
        &&std::abs(actual.sampleRate-44100)<.01&&actual.bufferSize==192;
      write("Requested Focusrite USB ASIO: "+err+"; actual "+actual.outputDeviceName+" / "+String(actual.sampleRate,0)+" / "+String(actual.bufferSize)+"\n");
      if(auto* d=dm.getCurrentAudioDevice())write("Device reported input_latency_samples="+String(d->getInputLatencyInSamples())+" output_latency_samples="+String(d->getOutputLatencyInSamples())+" output_latency_ms="+String(1000.*d->getOutputLatencyInSamples()/d->getCurrentSampleRate(),3)+"\n");
      break;
    }
    if(!hardware)write("Matching physical ASIO device unavailable. Only direct callback measurements follow.\n");
    if(!workload()){finished(1);return;}
    phase=0;live=false;next();
  }
  bool workload(){
    desk.install(false,{});desk.setMode(false);
    desk.insertFx(kks::description(kks::standard("KingKDrums")));desk.closeEditors();
    if(desk.chosen<0||desk.chosen>=int(desk.song.lanes.size())||desk.lane().rack->slots.empty()){
      write("KKD insertion failed\n");return false;
    }
    instrument=desk.chosen;desk.ensureStrips(64);
    auto source=std::make_shared<kks::Buffer>(2,48000*4);
    for(int i=0;i<source->getNumSamples();++i){
      float x=.025f*std::sin(6.283185307179586*220*i/48000.);
      source->setSample(0,i,x);source->setSample(1,i,x*.93f);
    }
    for(int i=0;i<8;++i){auto& l=desk.song.lanes[i];l.kind="audio";l.data=source;l.rate=48000;l.start=0;l.pan=(i-3.5f)/8;}
    desk.song.bpm=180;desk.song.loop=true;desk.song.inPoint=0;desk.song.outPoint=4*60./180.;desk.song.master=-18;
    auto row=desk.beat.active();
    for(int step=0;step<16;++step){if(step%2==0)desk.beat.toggle(row,42,step);if(step%8==0)desk.beat.toggle(row,36,step);if(step%8==4)desk.beat.toggle(row,38,step);}
    desk.stamp(desk.beat.pattern,0,0);clips=desk.song.clips;
    return true;
  }
  bool configure(){
    engine.play(false);
    for(int i=0;i<8;++i)desk.song.lanes[i].mute=phase==1;
    desk.song.clips=phase==0?decltype(clips){}:clips;
    if(phase==3){auto row=desk.beat.active();for(int step=1;step<16;step+=2)desk.beat.toggle(row,42,step);
      for(int step:{3,7,11,15})desk.beat.toggle(row,36,step);}
    if(phase==4&&!desk.song.lanes[instrument].rack->split){
      desk.chosen=desk.bound=instrument;desk.masterSelected=false;desk.splitDrums();
      if(!desk.song.lanes[instrument].rack->split){write("Split failed: "+desk.message+"\n");return false;}
    }
    desk.changed();engine.seek(0);engine.play(true);return true;
  }
  void next(){
    if(!configure()){finished(1);return;}
    stages=std::make_unique<kks::RtStages>();probe=std::make_unique<RealtimeProfile>(engine);
    if(!live){
      engine.devices.removeAudioCallback(&engine);engine.sr=44100;engine.graph.prepare(44100);
      engine.seek(0);engine.play(true);
      probe->rate=44100;kks::rtStages.store(stages.get());
      for(int i=0;i<2000;++i)probe->audioDeviceIOCallbackWithContext(nullptr,0,output.getArrayOfWritePointers(),2,192,{});
      kks::rtStages.store(nullptr);engine.play(false);
      write("direct "+labels[phase]+" "+probe->report()+stageReport());
      engine.devices.addAudioCallback(&engine);
      if(++phase<5){Timer::callAfterDelay(1,[this]{next();});return;}
      if(!hardware){finished(2);return;}
      live=true;phase=0;Timer::callAfterDelay(1,[this]{if(workload())next();else finished(1);});return;
    }
    auto* dev=engine.devices.getCurrentAudioDevice();initialXruns=dev?dev->getXRunCount():-1;
    initialAggregate=engine.devices.getXRunCount();
    engine.devices.removeAudioCallback(&engine);kks::rtStages.store(stages.get());engine.devices.addAudioCallback(probe.get());
    engine.seek(0);engine.play(true);
    const int seconds=jlimit(8,600,SystemStats::getEnvironmentVariable("KKS_RT_SECONDS","8").getIntValue());
    startTimer(seconds*1000);
  }
  String stageReport()const{
    String s="stage_ms";const char* names[]={" stem="," plugin="," mixer="," master="};
    for(int i=0;i<kks::RtStages::stageCount;++i)s+=String(names[i])+String(1000.*stages->elapsed[i].load()/probe->ticks,3);
    return s+"\n";
  }
  void timerCallback() override {
    stopTimer();engine.devices.removeAudioCallback(probe.get());kks::rtStages.store(nullptr);engine.play(false);
    auto* dev=engine.devices.getCurrentAudioDevice();int xr=dev?dev->getXRunCount():-1;
    write("ASIO "+labels[phase]+" "+probe->report()+stageReport()+"driver_xrun_delta="+
      String(initialXruns>=0&&xr>=0?xr-initialXruns:-1)+" aggregate_delta="+String(engine.devices.getXRunCount()-initialAggregate)+"\n");
    engine.devices.addAudioCallback(&engine);
    if(++phase<5){Timer::callAfterDelay(100,[this]{next();});return;}
    finished(0);
  }
};
