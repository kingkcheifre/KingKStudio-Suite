// Runs only against a caller-provided isolated test directory.
int productionChecks(File folder){
  folder.createDirectory();
  auto log=folder.getChildFile("Production.txt");log.replaceWithText("");
  int failures=0;
  auto check=[&](bool ok,String name){
    log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;
  };
  using namespace kks;
  Library lib;Song s;s.bpm=120;s.master=0;
  for(int k=0;k<2;++k){
    Lane l;l.name="Source "+String(k+1);l.rate=48000;l.playlistRow=k;
    l.data=std::make_shared<Buffer>(2,4800);l.data->clear();
    for(int i=500+k*100;i<3200;i+=97){
      l.data->setSample(0,i,.1f*(k+1));l.data->setSample(1,i,-.05f*(k+1));
    }
    s.lanes.push_back(l);
  }
  ProductionPlan plan;plan.enabled=true;plan.master=false;
  plan.sources={{-1,"Mix",{}},{0,"A",{}},{1,"B",{}}};
  Export render(s,folder.getChildFile("Aligned"),false,48000,32,.02,false,&plan);
  render.begin=.01;render.finish=.07;render.run();
  check(render.progress.load()==1,"isolated multitrack render: "+render.result.upToFirstOccurrenceOf("\n",false,false));
  Lane mix,a,b;mix.file=render.dir.getChildFile("Mix.wav");a.file=render.dir.getChildFile("A.wav");b.file=render.dir.getChildFile("B.wav");
  bool read=lib.read(mix)&&lib.read(a)&&lib.read(b);
  check(read,"read exported WAVs");
  if(read){
    int n=mix.data->getNumSamples();
    check(n==3840&&a.data->getNumSamples()==n&&b.data->getNumSamples()==n,"common range and tail length");
    double error=0;
    for(int c=0;c<2;++c)for(int i=0;i<n;++i)
      error=jmax(error,std::abs(double(mix.data->getSample(c,i)-a.data->getSample(c,i)-b.data->getSample(c,i))));
    check(error<1.e-5,"sum of aligned stems matches premaster, max error "+String(error,8));
  }
  {
    auto rtPlan=plan;rtPlan.realtime=true;
    Export rt(s,folder.getChildFile("Realtime"),false,48000,32,.02,false,&rtPlan);
    rt.begin=.01;rt.finish=.07;rt.run();
    Lane realtime;realtime.file=rt.dir.getChildFile("Mix.wav");
    bool ok=rt.progress.load()==1&&lib.read(realtime)&&read&&
      realtime.data->getNumSamples()==mix.data->getNumSamples();
    double error=0;
    if(ok)for(int c=0;c<2;++c)for(int i=0;i<mix.data->getNumSamples();++i)
      error=jmax(error,std::abs(double(realtime.data->getSample(c,i)-mix.data->getSample(c,i))));
    check(ok&&error<1.e-5,"real-time and offline deterministic mix agree");
  }
  plan.flac=true;plan.sources={{-1,"Lossless",{}}};plan.normalization=1;plan.targetPeak=-3;plan.dither=true;
  Export flac(s,folder.getChildFile("Flac"),false,96000,24,0,false,&plan);flac.run();
  Lane encoded;encoded.file=flac.dir.getChildFile("Lossless.flac");
  check(flac.progress.load()==1&&lib.read(encoded)&&encoded.rate==96000,"96 kHz 24-bit FLAC and linked gain");
  s.lanes[0].eq.bands[0].db=12;
  plan={};plan.enabled=true;plan.master=false;
  plan.sources={{0,"Wet",{},false},{0,"Dry",{},true}};
  Export wetdry(s,folder.getChildFile("WetDry"),false,48000,32,0,false,&plan);
  wetdry.run();Lane wet,dry;wet.file=wetdry.dir.getChildFile("Wet.wav");dry.file=wetdry.dir.getChildFile("Dry.wav");
  bool wetRead=lib.read(wet)&&lib.read(dry);
  double difference=0;
  if(wetRead)for(int i=0;i<wet.data->getNumSamples();++i)
    difference+=std::abs(wet.data->getSample(0,i)-dry.data->getSample(0,i));
  check(wetdry.progress.load()==1&&wetRead&&difference>.01,"wet and dry capture preserve distinct processing");
  s.lanes[0].eq.bands[0].db=0;
#if JUCE_WINDOWS
  {
    MonitorRing producer,consumer;String id=Uuid().toString();
    bool opened=producer.open(id,true)&&consumer.open(id,false);
    Buffer in(2,32);in.clear();in.setSample(0,3,.25f);in.setSample(1,3,.5f);
    float left[32]{},right[32]{};float* outs[]={left,right};
    if(opened){opened=producer.writeBlock(in,32);consumer.readDevice(outs,2,32);}
    check(opened&&left[3]==.25f&&right[3]==.5f,"shared real-time monitor transport");
  }
  SetEnvironmentVariableW(L"KKS_RENDER_TEST_CRASH",L"1");
  plan={};plan.enabled=true;plan.sources={{-1,"Crash",{}}};
  Export fault(s,folder.getChildFile("Crash"),false,48000,24,0,false,&plan);fault.run();
  SetEnvironmentVariableW(L"KKS_RENDER_TEST_CRASH",nullptr);
  check(fault.progress.load()<1&&fault.result.containsIgnoreCase("crashed")&&!fault.dir.exists(),
        "render process fault contained");
  {
    auto cancelPlan=plan;cancelPlan.realtime=true;
    Export cancelled(s,folder.getChildFile("Cancelled"),false,48000,24,3,false,&cancelPlan);
    cancelled.signalThreadShouldExit();cancelled.run();
    check(cancelled.progress.load()<1&&cancelled.result.containsIgnoreCase("cancelled")&&
          !cancelled.dir.getChildFile("Crash.wav").existsAsFile(),"cancelled render publishes no audio");
  }
#endif
  Envelope tempo;tempo.kind=5;tempo.start=0;tempo.duration=.1;tempo.points={{0,1./3},{1,5./9}};
  s.envelopes.push_back(tempo);plan={};plan.enabled=true;plan.sources={{-3,"Click",{}}};
  Export click(s,folder.getChildFile("Click"),false,48000,32,0,false,&plan);click.run();
  Lane clickAudio;clickAudio.file=click.dir.getChildFile("Click.wav");
  check(click.progress.load()==1&&lib.read(clickAudio),"click export");
  if(clickAudio.data){
    TempoMap tm;tm.build(s.bpm,s.envelopes,[](int){return true;});
    double error=0;
    for(int i=0;i<jmin(4000,clickAudio.data->getNumSamples());++i){
      auto expected=Engine::tick(tm.nominalAt(double(i)/48000),s.bpm,s.numerator);
      error=jmax(error,std::abs(double(clickAudio.data->getSample(0,i)-expected)));
    }
    check(error<1.e-5,"tempo-automated click matches project clock");
  }
  auto project=folder.getChildFile("Valid.kks");
  auto missing=std::make_shared<Slot>();missing->desc.name="Unavailable test plugin";
  missing->desc.pluginFormatName="VST3";missing->desc.fileOrIdentifier=folder.getChildFile("missing.vst3").getFullPathName();
  missing->state=MemoryBlock("state",5);s.lanes[0].rack->slots.push_back(missing);
  check(lib.save(s,project),"save project with missing plugin");
  auto previous=project.loadFileAsString();
  check(!lib.save(s,project.getChildFile("invalid.kks"))&&project.loadFileAsString()==previous,"failed save preserves previous project");
  Song reopened;bool loaded=lib.load(project,reopened);
  check(loaded&&!reopened.lanes[0].rack->slots.empty()&&
    reopened.lanes[0].rack->slots[0]->state.getSize()==5,"missing plugin identity and state survive reopen");
  check(loaded&&DependencyReport::inspect(reopened).failed(),"missing dependency is reported");
  {
    auto portable=folder.getChildFile("Portable");auto media=portable.getChildFile("Audio");
    media.createDirectory();auto audio=media.getChildFile("Source.wav");
    bool copied=mix.file.copyFileTo(audio);
    Song collected;Lane lane;lane.file=audio;copied=copied&&lib.read(lane);
    collected.lanes.push_back(lane);
    auto file=portable.getChildFile("Project.kks");
    bool saved=copied&&lib.save(collected,file);
    auto moved=folder.getChildFile("Relocated");
    bool relocated=saved&&portable.moveFileTo(moved);
    const auto moveError=relocated?0:GetLastError();
    log.appendText("Relocation Windows error="+String((int)moveError)+"\n");
    log.appendText("Relocation stages: copied="+String(int(copied))+" saved="+String(int(saved))+
      " moved="+String(int(relocated))+"\n");
    Song restored;
    bool reopenedMedia=relocated&&lib.load(moved.getChildFile("Project.kks"),restored);
    log.appendText("Relocation reopen="+String(int(reopenedMedia))+" lanes="+String(int(restored.lanes.size()))+
      (restored.lanes.empty()?String():" file="+restored.lanes[0].file.getFullPathName()+" data="+String(int(bool(restored.lanes[0].data))))+"\n");
    check(reopenedMedia&&!restored.lanes.empty()&&restored.lanes[0].data&&
          restored.lanes[0].file.isAChildOf(moved),"collected media reopens after relocation");
  }
  auto snap=lib.snapshot(s,folder.getChildFile("Recovery.kks"));
  snap->setAttribute("recoverySession","test");snap->setAttribute("recoveryOf","test");
  Desk::RecoveryWrite recovery(folder.getChildFile("Recovery.kks"),std::move(snap));recovery.run();
  check(recovery.ok&&parseXML(recovery.target)!=nullptr,"validated recovery snapshot");
  RoyalFX fx(RoyalFX::tiara);
  Desk::ParameterEditor editor(fx);
  if(!editor.rows.isEmpty()){
    auto& row=*editor.rows[0];float before=row.parameter.getValue();row.set(before>.5f?0.f:1.f);
    check(std::abs(row.parameter.getValue()-before)>.1f,"generic editor changes actual parameter");
  }else check(false,"generic editor parameters");
  return failures;
}
