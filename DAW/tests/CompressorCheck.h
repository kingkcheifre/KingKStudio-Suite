if(args=="--compressor-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  using namespace kks;
  suiteProbe=true;auto dir=kks::root();auto log=dir.getChildFile("Compressor.txt");log.replaceWithText("");int bad=0;
  auto check=[&](bool pass,String name){log.appendText((pass?String("PASS "):String("FAIL "))+name+"\n");bad+=!pass;};
  auto snap=[&](Component& ui,String name){auto f=dir.getChildFile(name+".png");TemporaryFile tmp(f);
    {FileOutputStream out(tmp.getFile());if(!PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()),out))return false;}
    return tmp.overwriteTargetFileWithTemporary();};
  Comp c=Comp::factory(0);c.v[0]=-24;c.v[1]=4;c.v[2]=.05;c.v[4]=0;
  check(std::abs(c.reduction(-4)-15)<.001,"4:1 static transfer");
  Buffer b(2,512),key(2,512);CompDSP dsp;
  auto render=[&](Comp cfg,float source,float side,int blocks){
    for(int t=0;t<blocks;t++){
      for(int j=0;j<512;j++)for(int ch=0;ch<2;ch++){b.setSample(ch,j,source);key.setSample(ch,j,side);}
      dsp.process(b,&key,512,48000,cfg,!t);
    }
    return b.getSample(0,511);
  };
  float peak=render(c,.5f,0,20);check(std::abs(dsp.stats.reduction-13.485)<.02,"steady gain reduction "+String(dsp.stats.reduction,3)+" dB");
  c.v[7]=0;check(render(c,.5f,0,3)==.5f,"dry null");c.v[7]=50;check(std::abs(render(c,.5f,0,20)-(.5f+peak)*.5f)<.0001,"parallel wet/dry");
  c.v[7]=100;c.v[Comp::External]=1;
  float dry=render(c,.05f,0,20),duck=render(c,.05f,.9f,20);
  check(dry>.049f&&duck<.01f,"external detector "+String(dry,4)+" -> "+String(duck,4));
  c.v[Comp::External]=0;c.v[Comp::Attack]=10;
  std::set<int> responses;
  for(int i=0;i<4;i++){c.v[Comp::Mode]=float(i);auto y=render(c,.8f,0,1);log.appendText(Comp::styles()[i]+" "+String(y,5)+"\n");responses.insert(roundToInt(y*10000));}
  check(responses.size()==4,"distinct transient responses");
  c.v[Comp::Multi]=1;c.v[Comp::Mode]=0;c.v[1]=1;check(std::abs(render(c,.34f,0,5)-.34f)<.00001,"unity crossover reconstruction");
  c.v[1]=4;c.v[Comp::Rms]=1;c.v[Comp::Auto]=1;render(c,.42f,0,45);check(dsp.stats.threshold>-10,"measured auto mode");
  c=Comp::factory(5);
  CompView view(c,crownLogo());view.meter=[&]{return dsp.stats;};
  for(int i=0;i<245;i++){for(int j=0;j<512;j++)for(int k=0;k<2;k++)b.setSample(k,j,float(.8*std::sin(.037*(512*i+j))*std::exp(-.12*(i%25))));
    dsp.process(b,nullptr,512,48000,c,!i);view.timerCallback();}
  if(SystemStats::getEnvironmentVariable("KKS_NO_CAPTURE","")=="1")
    check(view.done.isVisible()&&bool(view.done.onClick),"native close control");
  else check(snap(view,"Compressor"),"native shared editor");
  Slot slot;slot.desc=description(standard("Crown Compressor"));
  if(slot.load(48000)){
    auto& plug=*slot.plugin;auto* threshold=plug.getHostedParameter(0);
    check(plug.getLatencySamples()==0&&plug.getParameters().size()>=Comp::Count,"VST3 parameter exposure and zero latency");
    if(threshold)threshold->setValueNotifyingHost(.5f);
    Buffer audio(jmax(2,plug.getTotalNumInputChannels()),512);MidiBuffer m;
    for(int i=0;i<60;i++){audio.clear();for(int ch=0;ch<2;ch++)for(int j=0;j<512;j++)audio.setSample(ch,j,.55f);plug.processBlock(audio,m);}
    float y=audio.getSample(0,511);
    check(y>0&&y<.3f,"VST3 actual output "+String(y,5));
    MemoryBlock bytes;plug.getStateInformation(bytes);check(bytes.getSize()>0,"VST3 host state");
    std::unique_ptr<AudioProcessorEditor> editor(plug.createEditorIfNeeded());check(editor&&editor->getWidth()>600&&editor->getHeight()>350,"hosted VST3 editor creation");
  }else check(false,"VST3 load "+slot.error);
  log.appendText("Failures "+String(bad)+"\n");setApplicationReturnValue(bad?1:0);quit();return;
}
