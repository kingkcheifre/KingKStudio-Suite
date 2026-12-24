if(args=="--engineering-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  Timer::callAfterDelay(900,[this]{
    using namespace kks;
    auto& d=window->frame->desk;d.install(false,{});d.setMode(false);
    auto dir=kks::root();auto log=dir.getChildFile("Engineering.txt");log.replaceWithText("");int bad=0;
    auto check=[&](bool ok,String label){bad+=!ok;log.appendText((ok?String("PASS "):String("FAIL "))+label+"\n");};
    struct Delay:AudioPluginInstance{
      MixGraph::PathDelay fifo;
      Delay(int delay):AudioPluginInstance(BusesProperties().withInput("Main",AudioChannelSet::stereo(),true).withOutput("Main",AudioChannelSet::stereo(),true)){
        setLatencySamples(delay);fifo.setup(delay);
      }
      void fillInPluginDescription(PluginDescription&)const override{}
      void prepareToPlay(double,int)override{}
      void releaseResources()override{}
      void processBlock(Buffer& b,MidiBuffer&)override{fifo.process(b,b.getNumSamples(),false);}
      void getStateInformation(MemoryBlock&)override{}
      void setStateInformation(const void*,int)override{}
      AudioProcessorEditor* createEditor()override{return nullptr;}
      bool hasEditor()const override{return false;}
      const String getName()const override{return "Delay test";}
      bool acceptsMidi()const override{return false;}
      bool producesMidi()const override{return false;}
      double getTailLengthSeconds()const override{return 0;}
      int getNumPrograms()override{return 1;}
      int getCurrentProgram()override{return 0;}
      void setCurrentProgram(int)override{}
      const String getProgramName(int)override{return {};}
      void changeProgramName(int,const String&)override{}
    };
    auto signal=[](Lane& l,float value){
      l.data=std::make_shared<Buffer>(2,48000);l.rate=48000;
      for(int i=0;i<48000;i++)for(int c=0;c<2;c++)l.data->setSample(c,i,value);
    };
    auto delay=[](Lane& l,int n){auto fx=std::make_shared<Slot>();fx->plugin=std::make_unique<Delay>(n);l.rack->slots.push_back(fx);};
    auto render=[&](const Song& song,int samples,int* latency=nullptr){
      auto g=std::make_unique<MixGraph>();g->build(song,d.lib);g->prepare(48000);
      if(latency)*latency=g->pdc;
      Buffer sum(2,512),result(2,samples);
      for(int j=0;j<samples;j+=512){
        int n=jmin(512,samples-j);g->render(sum,j/48000.,48000,song.bpm,n,true,-1,nullptr,nullptr,false);
        for(int c=0;c<2;c++)result.copyFrom(c,j,sum,c,0,n);
      }
      return result;
    };
    Song parallel;parallel.lanes.resize(4);auto& t=parallel.lanes;
    for(int i:{0,1}){signal(t[i],0);for(int ch=0;ch<2;ch++)t[i].data->setSample(ch,17,.125f);}
    t[2].kind=t[3].kind="bus";t[0].bus=t[2].rack->id;t[0].send=t[3].rack->id;t[0].wet=.5f;
    t[1].bus=t[2].rack->id;t[2].bus=t[3].rack->id;
    delay(t[0],571);delay(t[1],11);delay(t[2],79);delay(t[3],37);
    int latency=0;auto out=render(parallel,1536,&latency);
    check(latency==687&&std::abs(out.getSample(0,704)-.3125f)<1.e-6&&out.getMagnitude(0,704)<1.e-6,"parallel send and cascaded bus alignment at "+String(latency)+" samples");
    {
      Song aligned;aligned.lanes.resize(2);
      for(int i=0;i<2;i++){
        auto& l=aligned.lanes[i];signal(l,0);
        for(int c=0;c<2;c++)l.data->setSample(c,10+27*i,.25f);
      }
      aligned.lanes[0].alignSamples=27;aligned.lanes[1].crown.flip=true;
      auto nullPair=render(aligned,512);
      check(nullPair.getMagnitude(0,512)<.000001,"27 sample phase alignment and polarity null");
    }
    Song keyed;keyed.lanes.resize(2);auto& src=keyed.lanes[1];auto& dst=keyed.lanes[0];
    signal(src,.8f);signal(dst,.05f);src.pan=1;dst.pan=-1;dst.keySource=src.rack->id;
    dst.comp=Comp::factory(0);dst.comp.v[Comp::External]=1;dst.comp.v[Comp::Threshold]=-24;
    auto a=render(keyed,24000);
    check(a.getSample(0,23999)<.025&&a.getSample(1,23999)>.79,"native external key and isolated output");
    dst.comp={};auto fx=std::make_shared<Slot>();fx->desc=description(standard("Crown Compressor"));
    if(fx->load(48000,false,true)){
      dst.rack->slots.push_back(fx);auto& plug=*fx->plugin;
      auto* ext=plug.getHostedParameter(Comp::External);if(ext)ext->setValueNotifyingHost(1);
      auto k=render(keyed,24000);
      check(plug.getTotalNumInputChannels()==4&&k.getSample(0,23999)<.03,"VST3 auxiliary key level "+String(k.getSample(0,23999),5));
      auto* param=plug.getHostedParameter(Comp::Mix);
      if(param){
        Envelope e;e.kind=3;e.plugin=fx->token;e.rack=dst.rack->id;e.parameter=param->getParameterID();e.duration=.5;e.curve=2;e.points={{0,0},{.5,1},{1,1}};
        keyed.envelopes.push_back(e);plug.reset();auto autoMix=render(keyed,24000);
        check(autoMix.getSample(0,11999)>.049&&autoMix.getSample(0,12000)<.03,"host automation step 12000  "+String(autoMix.getSample(0,11999),5)+" to "+String(autoMix.getSample(0,12000),5));
        Song read;auto file=dir.getChildFile("Bound.kks");
        check(d.lib.save(keyed,file)&&d.lib.load(file,read)&&read.envelopes.size()==1&&!read.lanes[0].rack->slots.empty()&&read.envelopes[0].plugin==read.lanes[0].rack->slots[0]->token&&read.envelopes[0].parameter==e.parameter&&read.lanes[0].keySource==read.lanes[1].rack->id,"persistent hosted binding and detector");
      }
    }else check(false,"VST3 sidechain fixture load");
    dst.rack->slots.clear();keyed.envelopes.clear();dst.comp=Comp::factory(0);dst.comp.v[Comp::External]=1;
    Envelope e;e.kind=2;e.rack=dst.rack->id;e.native=Comp::Mix;e.duration=.5;e.curve=2;e.points={{0,0},{.5,1},{1,1}};
    keyed.envelopes.push_back(e);auto nat=render(keyed,24000);
    check(nat.getSample(0,11999)>.049&&nat.getSample(0,12000)<.03,"native automation sample 12000");
    {
      VST3PluginFormat fmt;OwnedArray<PluginDescription> types;
      fmt.findAllTypesForFile(types,standard("KingKStudio Extras/mda-vst3").getFullPathName());
      bool ok=false;
      for(auto* desc:types)if(desc->name.containsIgnoreCase("Limiter")){
        auto slot=std::make_shared<Slot>();slot->desc=*desc;if(!slot->load(48000))continue;
        auto* param=slot->plugin->getHostedParameter(1);if(!param)continue;
        Song test;auto& l=test.lanes.emplace_back();signal(l,.05f);l.rack->slots.push_back(slot);
        Envelope a;a.rack=l.rack->id;a.kind=3;a.plugin=slot->token;a.parameter=param->getParameterID();a.duration=.5;a.points={{0,.2},{.5,.8},{1,.8}};a.curve=2;
        test.envelopes.push_back(a);auto b=render(test,24000);
        auto early=b.getRMSLevel(0,6500,4000),late=b.getRMSLevel(0,18000,4000);
        log.appendText("mda "+param->getName(50)+" RMS "+String(early,6)+" -> "+String(late,6)+"\n");
        ok=std::abs(early-late)>.001f;
      }
      check(ok,"third-party VST3 rendered automation");
    }
    auto& s=d.song;s=keyed;d.chosen=0;d.sync();d.changed();
    std::set<int> seen;check(d.reaches(1,0,seen),"feedback guard follows sidechain edges");
    auto meter=dir.getChildFile("Legacy.kks");
    meter.replaceWithText("<KINGK_SESSION schema=\"4\"><Track name=\"Legacy\"/></KINGK_SESSION>");
    Song old;check(d.lib.load(meter,old)&&!old.lanes.empty()&&!old.lanes[0].comp.v[Comp::On]&&!old.lanes[0].printed&&old.lanes[0].keySource.isEmpty(),"legacy project default bypass");
    auto finishPrint=[&]{if(!d.job)return false;if(!d.job->waitForThreadToExit(20000))return false;d.printDone();return true;};
    auto source=s.lanes[0].data;auto rack=s.lanes[0].rack;
    d.trackPrint(0,true,false);
    check(finishPrint()&&s.lanes[0].printed&&s.lanes[0].data==source,"freeze "+d.message);
    if(s.lanes[0].printed){
      auto cached=render(s,24000);cached.addFrom(0,0,nat,0,0,24000,-1);
      check(cached.getMagnitude(0,0,24000)<.0001f,"frozen null "+String(cached.getMagnitude(0,0,24000),7));
      auto file=dir.getChildFile("Frozen.kks");Song copy;
      check(d.lib.save(s,file)&&d.lib.load(file,copy)&&copy.lanes[0].printed,"freeze reopen");
      d.trackPrint(0,true,false);
      check(!s.lanes[0].printed&&s.lanes[0].rack==rack&&s.lanes[0].data==source&&s.lanes[0].comp.v[Comp::On]&&s.envelopes.size()==1,"unfreeze restores source, automation, rack and compressor");
    }
    s.inPoint=.2;s.outPoint=.45;d.trackPrint(0,false,true);
    check(finishPrint()&&s.lanes.size()==3&&s.lanes.back().mute&&std::abs(s.lanes.back().duration()-.25)<.0001,"render selected quarter second to muted clip");
    auto count=s.lanes.size();d.trackPrint(0,false,true,true);
    check(finishPrint()&&s.lanes.size()==count+1&&s.lanes.back().mute&&
      s.lanes.back().name.contains("consolidated")&&std::abs(s.lanes.back().start-.2)<.0001,
      "consolidated range is aligned and preserves original");
    d.detectHits(1);check(!s.markers.empty(),"transient marker");
    auto prior=s.envelopes.size();Envelope v;v.kind=0;v.rack=s.lanes[1].rack->id;v.duration=1;
    auto w=std::make_unique<Desk::WritePanel>(d,1,v,nullptr);d.engine.cursor=.22;w->control.setValue(35,sendNotificationSync);d.engine.cursor=.45;w->finish(true);
    check(s.envelopes.size()==prior+1&&s.envelopes.back().points.size()>=3,"write gesture");d.history(false);check(s.envelopes.size()==prior,"undo write");d.history(true);check(s.envelopes.size()==prior+1,"redo write");
    d.install(false,{});d.setMode(false);
    d.rackPick(10+patchCount-2,{},{});int idx=d.engine.midiTarget.load();
    if(isPositiveAndBelow(idx,int(s.lanes.size()))){
      auto chan=d.beat.active();d.bank.addNote(chan,52,0,.5,100);auto pattern=d.beat.pattern;
      s.clips.clear();s.clips.push_back({pattern["id"].toString(),0,0,1,false});d.changed();
      auto xml=s.patterns.toXmlString();auto before=render(s,12000);auto oldId=s.lanes[idx].rack->id;
      d.trackPrint(idx,true,false);bool valid=finishPrint()&&s.lanes[idx].printed;
      auto frozen=render(s,12000);float dryPeak=before.getMagnitude(0,12000);
      check(valid&&dryPeak>1.e-6&&frozen.getMagnitude(0,12000)>1.e-6,"instrument freeze renders MIDI");
      if(valid)d.trackPrint(idx,true,false);
      check(valid&&xml==s.patterns.toXmlString()&&oldId==s.lanes[idx].rack->id&&s.lanes[idx].sound.valid()&&render(s,12000).getMagnitude(0,12000)>1.e-6,"instrument and MIDI retained on thaw");
    }else check(false,"instrument setup");
    log.appendText("Failures "+String(bad)+"\n");setApplicationReturnValue(bad?1:0);quit();
  });return;
}
