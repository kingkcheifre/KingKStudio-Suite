struct Effect final:AudioProcessor {
  AudioParameterFloat* params[Comp::Count]{};
  CompDSP dsp;
  SpinLock lock;CompStats stats;
  std::atomic<bool> compare{false};
  Effect():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withInput("Sidechain",AudioChannelSet::stereo(),false).withOutput("Output",AudioChannelSet::stereo(),true)){
    for(int i=0;i<Comp::Count;i++){
      auto p=Comp::spec[i];
      auto range=NormalisableRange<float>(p.low,p.high,p.step);
      addParameter(params[i]=new AudioParameterFloat(ParameterID{p.key,1},p.label,range,i==Comp::On?1:p.initial,AudioParameterFloatAttributes().withLabel(p.unit)));
    }
  }
  bool isBusesLayoutSupported(const BusesLayout& l)const override{
    auto aux=l.getChannelSet(true,1);
    return l.getMainInputChannelSet()==AudioChannelSet::stereo()&&l.getMainOutputChannelSet()==AudioChannelSet::stereo()&&(aux.isDisabled()||aux==AudioChannelSet::stereo()||aux==AudioChannelSet::mono());
  }
  Comp get()const{Comp c;for(int i=0;i<Comp::Count;i++)c.v[i]=params[i]->get();return c;}
  void put(const Comp& c,bool user){
    for(int i=0;i<Comp::Count;i++){
      auto p=params[i];if(std::abs(c.v[i]-p->get())<.0001f)continue;
      if(user)p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(c.v[i]));if(user)p->endChangeGesture();
    }
  }
  void prepareToPlay(double,int)override{reset();}
  void reset()override{dsp={};}
  void releaseResources()override{}
  void processBlock(Buffer& b,MidiBuffer&)override{
    ScopedNoDenormals safe;auto main=getBusBuffer(b,false,0);auto key=getBusBuffer(b,true,1);
    dsp.audition=compare.load();dsp.process(main,key.getNumChannels()?&key:nullptr,b.getNumSamples(),getSampleRate(),get(),false);
    SpinLock::ScopedTryLockType guard(lock);if(guard.isLocked())stats=dsp.stats;
  }
  void getStateInformation(MemoryBlock& data)override{XmlElement x("Crown");get().save(x);copyXmlToBinary(x,data);}
  void setStateInformation(const void* data,int n)override{if(auto x=getXmlFromBinary(data,n)){Comp c;c.read(*x);put(c,false);}}
  struct UI:AudioProcessorEditor{
    Effect& fx;CompView panel;
    UI(Effect& p):AudioProcessorEditor(p),fx(p),panel(p.get(),ImageFileFormat::loadFrom(BinaryData::Crown_png,BinaryData::Crown_pngSize)){
      panel.read=[this]{return fx.get();};panel.apply=[this](const Comp& c){fx.put(c,true);};
      panel.meter=[this]{SpinLock::ScopedLockType g(fx.lock);return fx.stats;};panel.compare=[this](bool b){fx.compare=b;};panel.done.setVisible(false);
      addAndMakeVisible(panel);setResizable(true,false);setResizeLimits(700,414,1940,1148);getConstrainer()->setFixedAspectRatio(double(panel.W)/panel.H);setSize(panel.W,panel.H);
    }
    void resized()override{panel.setTransform(AffineTransform::scale(jmin(float(getWidth())/panel.W,float(getHeight())/panel.H)));}
    ~UI()override{fx.compare=false;}
  };
  AudioProcessorEditor* createEditor()override{return new UI(*this);}
  bool hasEditor()const override{return true;}
  const String getName()const override{return "Crown Compressor";}
  bool acceptsMidi()const override{return false;}
  bool producesMidi()const override{return false;}
  double getTailLengthSeconds()const override{return 0;}
  int getNumPrograms()override{return 1;}
  int getCurrentProgram()override{return 0;}
  void setCurrentProgram(int)override{}
  const String getProgramName(int)override{return "Default";}
  void changeProgramName(int,const String&)override{}
};
