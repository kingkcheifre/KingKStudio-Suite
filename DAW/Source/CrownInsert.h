// Session-local effects. Run in the same ordered, delay-compensated path as hosted inserts.
struct CrownInsert final : AudioPluginInstance {
  struct Settings {
    ChannelEQ eq;
    Comp comp;
    CrownBands bands;
    GuardSettings guard;
    float gain=0,pan=0,amount=0,width=1;
    void project(Song& s,int channel,bool mastering) const {
      if(mastering){
        s.eq=eq;s.comp=comp;s.crown=bands;s.guard=guard;s.width=width;s.glue=amount;
      }else{
        auto& l=s.lanes[channel];l.eq=eq;l.comp=comp;l.crown=bands;
        l.gain=gain;l.pan=pan;l.compression=amount;
      }
    }
    static Settings extract(const Song& s,int channel,bool mastering){
      Settings a;
      if(mastering){
        a.eq=s.eq;a.comp=s.comp;a.bands=s.crown;a.guard=s.guard;a.width=s.width;a.amount=s.glue;
      }else{
        auto& l=s.lanes[channel];a.eq=l.eq;a.comp=l.comp;a.bands=l.crown;
        a.gain=l.gain;a.pan=l.pan;a.amount=l.compression;
      }
      return a;
    }
  } settings;
  bool mastering,clear=true;
  double rate=48000;
  StripFilter filter;
  CompDSP compressor;
  CrownSplit split;
  EngineerRoom room;
  Dynamics dynamics;
  OutputGuard limiter;
  explicit CrownInsert(bool m):AudioPluginInstance(BusesProperties().withInput("Main",AudioChannelSet::stereo(),true)
    .withOutput("Main",AudioChannelSet::stereo(),true)),mastering(m){}
  const String getName()const override{return mastering?"Crown Master":"Crown Engineer";}
  void fillInPluginDescription(PluginDescription& d)const override{
    d.name=d.descriptiveName=getName();d.pluginFormatName="KingKStudio";d.manufacturerName="KingKStudio";
    d.fileOrIdentifier="native:"+d.name;d.uniqueId=mastering?0x4b434d31:0x4b434531;
    d.numInputChannels=d.numOutputChannels=2;d.isInstrument=false;d.category="Effect";
  }
  static bool matches(const PluginDescription& d){
    return d.pluginFormatName=="KingKStudio"&&(d.name=="Crown Master"||d.name=="Crown Engineer");
  }
  void reset() override{clear=true;limiter.clear();}
  void prepareToPlay(double sr,int)override{
    rate=sr;room.prepare(sr,settings.bands.room);reset();limiter.setup(settings.guard,sr);setLatencySamples(limiter.delay);
  }
  void releaseResources()override{}
  void processBlock(Buffer& b,MidiBuffer&)override{
    int n=b.getNumSamples();
    filter.apply(b,settings.eq,rate,n,clear);
    compressor.process(b,nullptr,n,rate,settings.comp,clear);
    split.apply(b,settings.bands,rate,n,clear);
    dynamics.process(b,n,rate,settings.amount,clear);
    room.apply(b,n,clear);
    clear=false;
    auto* l=b.getWritePointer(0);auto* r=b.getWritePointer(1);
    float g=Decibels::decibelsToGain(settings.gain,-60.f);
    for(int i=0;i<n;i++){
      float side=(l[i]-r[i])*.5f*(settings.width-1);
      l[i]=(l[i]+side)*g*jmin(1.f,1-settings.pan);
      r[i]=(r[i]-side)*g*jmin(1.f,1+settings.pan);
      limiter.tick(l[i],r[i]);
    }
  }
  void getStateInformation(MemoryBlock& b)override{
    XmlElement x("CrownInsert");auto& a=settings;
    a.eq.save(x);a.comp.save(x);a.bands.save(x);
    x.setAttribute("gain",a.gain);x.setAttribute("pan",a.pan);x.setAttribute("width",a.width);x.setAttribute("amount",a.amount);
    x.setAttribute("limit",a.guard.enabled);x.setAttribute("input",a.guard.input);x.setAttribute("threshold",a.guard.threshold);
    x.setAttribute("ceiling",a.guard.ceiling);x.setAttribute("attack",a.guard.attack);x.setAttribute("release",a.guard.release);
    copyXmlToBinary(x,b);
  }
  void setStateInformation(const void* data,int bytes)override{
    auto x=getXmlFromBinary(data,bytes);if(!x||!x->hasTagName("CrownInsert"))return;
    auto& a=settings;a.eq.read(*x);a.comp.read(*x);a.bands.read(*x);
    auto read=[&](String k,float lo,float hi,float fallback){
      auto v=float(x->getDoubleAttribute(k,fallback));return std::isfinite(v)?jlimit(lo,hi,v):fallback;
    };
    a.gain=read("gain",-60,12,0);a.pan=read("pan",-1,1,0);a.width=read("width",0,2,1);a.amount=read("amount",0,1,0);
    a.guard.enabled=mastering&&x->getBoolAttribute("limit");
    a.guard.input=read("input",-18,18,0);a.guard.threshold=read("threshold",-24,0,-1);
    a.guard.ceiling=read("ceiling",-12,0,-1);a.guard.attack=read("attack",.1f,4,.6f);a.guard.release=read("release",10,1000,110);
    prepareToPlay(rate,512);
  }
  static Insert make(bool master,double sr,const Settings& values){
    auto f=std::make_shared<Slot>();auto p=std::make_unique<CrownInsert>(master);
    p->settings=values;p->fillInPluginDescription(f->desc);p->prepareToPlay(sr,512);
    f->plugin=std::move(p);return f;
  }
  // Copy the rack and replace just this node so undo keeps the previous instance.
  static Song renderPlan(const Song& base,const Song& edit,int i,int slot,bool master,double sr){
    Song s=base;auto& r=i<0?s.masterSpace:s.lanes[i].rack;
    auto copy=std::make_shared<Rack>();copy->id=r->id;copy->split=r->split;copy->slots=r->slots;
    bool processorMaster=i<0?copy->slots[slot]->desc.name=="Crown Master":master;
    auto fx=make(processorMaster,sr,Settings::extract(edit,i,master));
    fx->token=copy->slots[slot]->token;fx->bypass=copy->slots[slot]->bypass;
    copy->slots[slot]=fx;r=copy;
    return s;
  }
  AudioProcessorEditor* createEditor()override{return nullptr;}
  bool hasEditor()const override{return false;}
  bool acceptsMidi()const override{return false;}
  bool producesMidi()const override{return false;}
  double getTailLengthSeconds()const override{return settings.bands.room>0?2.:0.;}
  int getNumPrograms()override{return 1;}
  int getCurrentProgram()override{return 0;}
  void setCurrentProgram(int)override{}
  const String getProgramName(int)override{return {};}
  void changeProgramName(int,const String&)override{}
};
