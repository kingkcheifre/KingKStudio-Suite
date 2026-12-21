// Isolated virtual drivers exercise JUCE's actual device manager and the DAW callback.
if (args == "--device-flow" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","") == "1"
    && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))) {
  kks::suiteProbe = true;
  launch(false);
  Timer::callAfterDelay(1000, [this] {
    struct Port final : AudioIODevice {
      Port(String type) : AudioIODevice("Duplex", type) {}
      AudioIODeviceCallback* cb = nullptr;
      BigInteger ins, outs;
      double rate = 0;
      int size = 0;
      StringArray getOutputChannelNames() override { return {"L","R","Alt L","Alt R"}; }
      StringArray getInputChannelNames() override { return {"Mic","Line"}; }
      Array<double> getAvailableSampleRates() override { return {44100.,48000.,96000.}; }
      Array<int> getAvailableBufferSizes() override { return {128,192,512,1024}; }
      int getDefaultBufferSize() override { return 192; }
      String open(const BigInteger& i,const BigInteger& o,double r,int n) override {
        ins=i; outs=o; rate=r; size=n; return {};
      }
      void close() override { stop(); size=0; }
      bool isOpen() override { return size>0; }
      void start(AudioIODeviceCallback* c) override { cb=c; cb->audioDeviceAboutToStart(this); }
      void stop() override { if(cb) cb->audioDeviceStopped(); cb=nullptr; }
      bool isPlaying() override { return cb!=nullptr; }
      String getLastError() override { return {}; }
      int getCurrentBufferSizeSamples() override { return size; }
      double getCurrentSampleRate() override { return rate; }
      int getCurrentBitDepth() override { return 32; }
      BigInteger getActiveOutputChannels() const override { return outs; }
      BigInteger getActiveInputChannels() const override { return ins; }
      int getOutputLatencyInSamples() override { return 0; }
      int getInputLatencyInSamples() override { return 0; }
    };
    struct Driver final : AudioIODeviceType {
      Driver(String name) : AudioIODeviceType(name) {}
      void scanForDevices() override {}
      StringArray getDeviceNames(bool) const override { return {"Duplex","Busy"}; }
      int getDefaultDeviceIndex(bool) const override { return 0; }
      int getIndexOfDevice(AudioIODevice*,bool) const override { return 0; }
      bool hasSeparateInputsAndOutputs() const override { return false; }
      AudioIODevice* createDevice(const String& out,const String&) override {
        return out=="Duplex" ? new Port(getTypeName()) : nullptr;
      }
    };
    auto& u=window->frame->desk;
    auto& e=u.engine;
    auto& dm=e.devices;
    auto log=kks::root().getChildFile("DeviceFlow.txt"); log.replaceWithText("");
    int failures=0;
    auto check=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
    dm.addAudioDeviceType(std::make_unique<Driver>("Test A"));
    dm.addAudioDeviceType(std::make_unique<Driver>("Test B"));
    dm.setCurrentAudioDeviceType("Test A",true);
    AudioDeviceManager::AudioDeviceSetup cfg;
    cfg.inputDeviceName=cfg.outputDeviceName="Duplex";
    cfg.inputChannels.setRange(0,2,true); cfg.outputChannels=cfg.inputChannels;
    cfg.useDefaultInputChannels=cfg.useDefaultOutputChannels=false;
    cfg.sampleRate=44100; cfg.bufferSize=192;
    dm.setAudioDeviceSetup(cfg,true);
    for(int size : {192,512}) {
      auto selected=cfg;selected.bufferSize=size;
      auto err=dm.setAudioDeviceSetup(selected,true);
      auto saved=dm.createStateXml();
      AudioDeviceManager reopened;
      reopened.addAudioDeviceType(std::make_unique<Driver>("Test A"));
      auto restored=saved?reopened.initialise(2,2,saved.get(),false):String("Missing state");
      auto actual=reopened.getAudioDeviceSetup();
      check(err.isEmpty()&&restored.isEmpty()&&actual.outputDeviceName==selected.outputDeviceName
        &&actual.sampleRate==selected.sampleRate&&actual.bufferSize==size,
        "device settings round trip "+String(size));
    }
    dm.setAudioDeviceSetup(cfg,true);
    dm.addAudioCallback(&e);
    auto block=[&](bool mic) {
      auto* dev=dynamic_cast<Port*>(dm.getCurrentAudioDevice());
      if(!dev || !dev->cb || dev->outs.isZero())return 0.f;
      AudioBuffer<float> b(4,dev->size); b.clear();
      if(mic)for(int i=0;i<dev->size;++i)b.setSample(0,i,.15f*std::sin(i*.1f));
      dev->cb->audioDeviceIOCallbackWithContext(b.getArrayOfReadPointers(),2,b.getArrayOfWritePointers()+2,2,dev->size,{});
      return b.getMagnitude(2,0,dev->size);
    };
    u.refreshDevice();
    e.monitorStrip=-1; e.monitor=true;
    check(block(true)>.01f&&e.sr==44100,"initial mic output 44100/192");
    u.setup(true);
    auto silent=cfg; silent.outputChannels.clear();
    dm.setAudioDeviceSetup(silent,true);
    check(!u.outputReady(),"input-only setup reproduced");
    u.setup(false);
    check(e.monitor&&block(true)>.01f,"pair repaired and previous monitor restored");
    u.rememberOutput();
    auto slot=std::make_shared<kks::Slot>();
    slot->desc=kks::description(kks::standard("CrownBass"));
    bool loaded=slot->desc.isInstrument&&slot->load(e.sr);
    check(loaded,"CrownBass VST3 loaded");
    auto& testSong=u.song; u.patternMode=false;
    testSong.lanes.clear(); testSong.lanes.emplace_back();
    auto rack=testSong.lanes.front().rack;
    if(loaded)rack->slots.push_back(slot);
    e.publish(testSong);
    auto playNote=[&]{
      e.monitor=false;
      e.pianoKey(45,true,{},0);
      float peak=0;for(int i=0;i<24;++i)peak=jmax(peak,block(false));
      e.pianoKey(45,false,{},0);e.silenceKeys();block(false);
      log.appendText("Peak "+String(peak,6)+" rate "+String(loaded?slot->plugin->getSampleRate():0,0)+"\n");
      return loaded&&peak>.00001f&&slot->plugin->getSampleRate()==e.sr;
    };
    for(int pass=0;pass<4;++pass) {
      u.setup(true);
      auto target=cfg;
      if(pass==0)dm.setCurrentAudioDeviceType("Test B",true);
      if(pass==3)dm.setCurrentAudioDeviceType("Test A",true);
      if(pass<3){target.outputChannels.clear();target.outputChannels.setRange(2,2,true);}
      if(pass<2)target.sampleRate=48000;
      if(pass==2)target.sampleRate=96000;
      target.bufferSize=pass==0?128:pass==1?1024:pass==2?512:192;
      auto err=dm.setAudioDeviceSetup(target,true);
      u.setup(false);
      check(err.isEmpty()&&u.outputReady()&&e.sr==target.sampleRate&&dm.getAudioDeviceSetup().bufferSize==target.bufferSize
            &&dm.getAudioDeviceSetup().outputChannels==target.outputChannels&&playNote(),
            "VST3 via mixer "+String(int(target.sampleRate))+"/"+String(target.bufferSize));
    }
    u.setup(true);
    auto busy=cfg;busy.outputDeviceName=busy.inputDeviceName="Busy";
    bool rejected=dm.setAudioDeviceSetup(busy,true).isNotEmpty();
    u.setup(false);
    check(rejected&&u.outputReady()&&playNote(),"failed open restores playback");
    u.setup(true);dm.closeAudioDevice();dm.setAudioDeviceSetup(cfg,true);u.setup(false);
    check(u.verifyUntil>0,"await callback before saving");
    u.finishSwitch(true);
    check(u.outputReady()&&playNote(),"stalled callback rollback");
    e.silenceKeys();
    auto& audio=testSong.lanes.emplace_back();
    audio.data=std::make_shared<AudioBuffer<float>>(1,44100);
    audio.rate=44100;
    for(int i=0;i<44100;++i)audio.data->setSample(0,i,.2f*std::sin(i*.07f));
    e.publish(testSong); e.seek(0); e.play(true);
    check(block(false)>.01f&&e.cursor>0,"timeline audio after recovery");
    e.play(false);e.monitor=true;e.monitorStrip=-1;
    float in[192]{},left[192]{},right[192]{};in[0]=.25f;
    const float* inputs[]={in};float* outputs[]={nullptr,nullptr,left,right};
    e.audioDeviceIOCallbackWithContext(inputs,1,outputs,4,192,{});
    check(left[0]>.01f&&right[0]>.01f,"sparse output pointers");
    dm.removeAudioCallback(&e);dm.closeAudioDevice();
    setApplicationReturnValue(failures);quit();
  });
  return;
}
