#include <numeric>
// Profiles only the explicitly selected, isolated project fixture.
struct ProjectRealtimeSession final : Timer {
  kks::Desk& desk;
  kks::Engine& engine;
  File log;
  std::function<void(int)> finished;
  std::unique_ptr<RealtimeProfile> probe;
  std::unique_ptr<kks::RtStages> stages;
  std::unique_ptr<kks::StemDispatchStats> workers;
  std::vector<String> names;
  int phase=0,driverStart=-1,aggregateStart=0,step=-1;
  double duration=0,phaseStart=0,originalEnd=0,originalLoopIn=0;
  bool originalLoop=false;
  bool gateFailed=false;
  double sampleSeconds=0;
  ProjectRealtimeSession(kks::Desk& d,File f,std::function<void(int)> done)
    :desk(d),engine(d.engine),log(f),finished(std::move(done)){}
  void write(const String& s){log.appendText(s);}
  void registerSlots(){
    names.clear();
    auto add=[&](auto& slots,const String& lane){
      for(auto& fx:slots){
        if(stages->slotCount>=int(stages->slots.size()))continue;
        int i=stages->slotCount++;
        stages->slots[i].slot=fx.get();names.push_back(lane+" / "+fx->desc.name);
      }
    };
    for(auto& l:desk.song.lanes)add(l.rack->slots,l.name);
    add(desk.song.masterSpace->slots,"Master");
  }
  void start(){
    log.replaceWithText("KingKStudio real project profile\n");
    sampleSeconds=jlimit(0.,120.,SystemStats::getEnvironmentVariable("KKS_RT_SAMPLE_SECONDS","0").getDoubleValue());
    File f(SystemStats::getEnvironmentVariable("KKS_RT_PROJECT",""));
    if(!f.existsAsFile()){write("Missing fixture\n");finished(1);return;}
    auto& dm=engine.devices;
    bool matched=false;
    for(auto* type:dm.getAvailableDeviceTypes()){
      if(type->getTypeName()!="ASIO")continue;
      type->scanForDevices();auto names=type->getDeviceNames(false);int i=names.indexOf("Focusrite USB ASIO");
      if(i<0)continue;
      dm.setCurrentAudioDeviceType("ASIO",false);
      auto cfg=dm.getAudioDeviceSetup();cfg.outputDeviceName=names[i];cfg.inputDeviceName=names[i];
      cfg.sampleRate=44100;cfg.bufferSize=192;cfg.useDefaultOutputChannels=true;
      cfg.useDefaultInputChannels=false;cfg.inputChannels.clear();
      auto err=dm.setAudioDeviceSetup(cfg,false);auto actual=dm.getAudioDeviceSetup();
      matched=err.isEmpty()&&dm.getCurrentAudioDevice()&&actual.outputDeviceName==names[i]
        &&std::abs(actual.sampleRate-44100)<.01&&actual.bufferSize==192;
      write("Device "+actual.outputDeviceName+" / "+String(actual.sampleRate,0)+" / "+String(actual.bufferSize)+" "+err+"\n");
      break;
    }
    if(!matched){write("Required ASIO device unavailable\n");finished(2);return;}
    auto opened=Time::getMillisecondCounterHiRes();
    desk.install(false,f);
    auto firstMs=Time::getMillisecondCounterHiRes()-opened;
    write("first "+desk.loadTrace+"\n");
    if(desk.session!=f){write("Project load failed: "+desk.message+"\n");finished(1);return;}
    opened=Time::getMillisecondCounterHiRes();desk.install(false,f);
    auto warmMs=Time::getMillisecondCounterHiRes()-opened;
    write("warm "+desk.loadTrace+"\n");
    write("first_open_ms="+String(firstMs,2)+" warm_open_ms="+String(warmMs,2)+
      " (first open does not flush OS file cache)\n");
    gateFailed=firstMs>=10000||warmMs>=5000||desk.session!=f;
    int missing=0,plugins=0;
    for(auto& l:desk.song.lanes){
      if(l.file!=File()&&!l.data)++missing;
      for(auto& fx:l.rack->slots)if(fx->desc.fileOrIdentifier.isNotEmpty()){
        ++plugins;if(!fx->plugin)++missing;
      }
    }
    if(missing){write("Missing media or plugins="+String(missing)+"\n");finished(1);return;}
    duration=engine.end;originalEnd=engine.end;originalLoopIn=engine.loopIn;originalLoop=engine.loop;
    write("Project lanes="+String(int(desk.song.lanes.size()))+" plugins="+String(plugins)+
      " eligible_stems="+String(int(engine.graph.stems.size()))+" workers="+String(engine.graph.workers?engine.graph.workers->count:0)+
      " duration_s="+String(duration,3)+"\n");
    if(duration<=0||originalLoop){write("Unexpected empty or looping baseline\n");finished(1);return;}
    beginPhase();
  }
  void beginPhase(){
    stages=std::make_unique<kks::RtStages>();workers=std::make_unique<kks::StemDispatchStats>();
    registerSlots();probe=std::make_unique<RealtimeProfile>(engine,true);
    auto& dm=engine.devices;auto* dev=dm.getCurrentAudioDevice();
    driverStart=dev?dev->getXRunCount():-1;aggregateStart=dm.getXRunCount();
    dm.removeAudioCallback(&engine);
    kks::rtStages.store(stages.get());kks::stemStats.store(workers.get());
    dm.addAudioCallback(probe.get());engine.seek(sampleSeconds>0?duration*.35:0);engine.play(true);
    phaseStart=Time::getMillisecondCounterHiRes();step=-1;startTimer(100);
    write(phase==0?"BEGIN full playback\n":"BEGIN interaction playback\n");
  }
  void timerCallback() override{
    auto ms=Time::getMillisecondCounterHiRes()-phaseStart;
    if(phase==0){
      if(sampleSeconds>0&&ms>=sampleSeconds*1000){gateFailed=true;write("Diagnostic sample ended; full gate not run\n");endPhase();return;}
      if(!engine.playing.load()&&ms>1000){endPhase();return;}
      if(ms>(duration+45)*1000){write("Full playback timed out\n");endPhase(true);return;}
    }else{
      if(sampleSeconds>0&&ms>=10000){write("Diagnostic interaction sample ended\n");endPhase();return;}
      int action=int(ms/5000);
      if(action!=step){
        step=action;
        if(action==1){engine.seek(duration*.45);write("seek 45%\n");}
        if(action==2){desk.openView(1);write("open Mixer\n");}
        if(action==3){
          bool opened=false;
          for(auto& l:desk.song.lanes)for(auto& fx:l.rack->slots)
            if(!opened&&fx->plugin&&fx->desc.name=="KingKGuitar")opened=fx->show();
          write("plugin editor opened="+String(int(opened))+"\n");
        }
        if(action==4){desk.closeEditors();desk.openView(0);write("close editor, open Playlist\n");}
        if(action==5){
          {const ScopedLock lock(engine.devices.getAudioCallbackLock());
            engine.loop=true;engine.loopIn=duration*.35;engine.end=duration*.40;}
          engine.seek(duration*.35);write("loop 35%-40%\n");
        }
        if(action==6){desk.openView(1);write("open Mixer during loop\n");}
        if(action==8){desk.openView(0);write("open Playlist after seek\n");}
        if(action==7){
          {const ScopedLock lock(engine.devices.getAudioCallbackLock());
            engine.loop=originalLoop;engine.loopIn=originalLoopIn;engine.end=originalEnd;}
          engine.seek(duration*.72);write("restore loop, seek 72%\n");
        }
        if(action>=9){endPhase();return;}
      }
    }
  }
  void endPhase(bool failed=false){
    stopTimer();auto& dm=engine.devices;
    dm.removeAudioCallback(probe.get());
    kks::rtStages.store(nullptr);kks::stemStats.store(nullptr);
    auto* dev=dm.getCurrentAudioDevice();int xr=dev?dev->getXRunCount():-1;
    int aggregate=dm.getXRunCount()-aggregateStart;
    String report=(phase==0?"FULL ":"INTERACTION ")+probe->report();
    gateFailed|=!probe->utilization().pass||aggregate!=0||(driverStart>=0&&xr>=0&&xr-driverStart!=0);
    report+="driver_xrun_delta="+String(driverStart>=0&&xr>=0?xr-driverStart:-1)+
      " aggregate_delta="+String(aggregate)+"\n";
    const char* labels[]={"stem","plugin","mixer","master"};
    auto tick=Time::getHighResolutionTicksPerSecond();
    report+="stage_ms";
    for(int i=0;i<kks::RtStages::stageCount;++i)
      report+=" "+String(labels[i])+"="+String(1000.*stages->elapsed[i].load()/tick,3);
    report+="\nworker_dispatches="+String(workers->calls.load())+
      " waits="+String(workers->waits.load())+" wait_ms="+String(1000.*workers->waitTicks.load()/tick,3)+
      " routed_ms="+String(1000.*workers->routedTicks.load()/tick,3)+
      " job_ms="+String(1000.*workers->jobTicks.load()/tick,3)+"\n";
    for(int i=0;i<stages->slotCount;++i){
      auto& s=stages->slots[i];
      report+="slot "+names[size_t(i)]+" calls="+String(s.calls.load())+
        " total_ms="+String(1000.*s.ticks.load()/tick,3)+" peak_ms="+String(1000.*s.peak.load()/tick,4)+"\n";
    }
    write(report);
    engine.play(false);dm.addAudioCallback(&engine);
    if(failed){finished(1);return;}
    if(phase++==0){Timer::callAfterDelay(300,[this]{beginPhase();});return;}
    finished(gateFailed?1:0);
  }
};
