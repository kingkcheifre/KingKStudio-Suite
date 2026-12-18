if(args=="--studio-review"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  auto dir=kks::root();auto log=dir.getChildFile("Studio.txt");log.replaceWithText("");
  auto stage=std::make_shared<int>(0);
  auto next=std::make_shared<std::function<void()>>();
  *next=[this,dir,log,next,stage]{
    auto& d=window->frame->desk;auto& s=d.song;auto& e=d.engine;
    auto wait=[&]{Timer::callAfterDelay(200,*next);};
    if(d.job){wait();return;}
    auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    auto folder=home.getChildFile("KKS Factory 01");
    auto fixture=folder.getChildFile("Loops/Break Beat 120 BPM.wav");
    auto fail=[&](String message){log.appendText("FAIL "+String(*stage)+" "+message+"\n");setApplicationReturnValue(1);quit();};
    auto ui=d.studio.get();
    auto capture=[&](String name){
      auto f=dir.getChildFile(name+".png");TemporaryFile tmp(f);
      {FileOutputStream out(tmp.getFile());if(!PNGImageFormat().writeImageToStream(ui->createComponentSnapshot(ui->getLocalBounds(),true,1.5f),out))return false;}
      return tmp.overwriteTargetFileWithTemporary();
    };
    if(ui&&ui->isVisible()&&*stage>0&&!ui->ready){fail(ui->status);return;}
    if(ui&&ui->isVisible()&&ui->ready&&e.playing){
      AudioBuffer<float> in(2,480),out(2,480);in.clear();
      for(int t=0;t<10;t++)e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,out.getArrayOfWritePointers(),2,480,{});
      ui->timerCallback();
    }
    switch(*stage){
      case 0:{
        d.install(false,{});d.setMode(false);s.guard.enabled=false;s.master=-3;s.lanes.clear();
        for(auto file:{"KKS Factory 01/Kicks/Knock Kick 01.wav","KKS Factory 01/Bass/Pluck Bass C2.wav","KKS Factory 01/Snares/Arena Snare 01.wav","Strings/Guitar/samples/bridge/A2_s2_01.wav","Strings/Guitar/samples/bridge/A2_s2_02.wav","KKS Factory 01/Loops/Break Beat 120 BPM.wav"}){
          auto& l=s.lanes.emplace_back();l.file=home.getChildFile(file);
          if(!d.lib.read(l)){fail(file);return;}
          l.name=StringArray{"Kick","Bass","Snare","Guitar L","Guitar R","Drums"}[int(s.lanes.size()-1)];
          l.gain=-7;
        }
        d.chosen=1;d.sync();d.changed();d.engineer();
        auto& x=*d.studio;x.genre.setSelectedId(3,dontSendNotification);x.prompt.setText("Punchier kick with clear bass, preserve drum transients");
        x.filesDropped({fixture.getFullPathName()},0,0);x.buttons[0].triggerClick();break;
      }
      case 1:{
        log.appendText(ui->status+"\n"+ui->p.input.line()+"\n"+ui->p.output.line()+"\n"+ui->p.notes[1]+"\n");
        if(ui->p.output.tp>0||ui->p.trained<20||ui->draft.lanes[3].pan>=0||ui->draft.lanes[4].pan<=0||s.lanes[3].pan!=0||ui->p.references.empty())return fail("classification/pan/preview");
        bool suggested=false;for(auto& l:ui->draft.lanes)suggested|=l.comp.v[kks::Comp::On]>0;
        if(!suggested)return fail("no compression proposal");
        if(!capture("Engineer"))return fail("capture");
        ui->action(1);if(e.graph.channels[3]->lane.pan!=0)return fail("A");
        ui->action(2);if(e.graph.channels[3]->lane.pan>=0)return fail("B");
        ui->compression().v[kks::Comp::Ratio]=4.25f;
        auto preset=Uuid().toString();
        if(!ui->storeChain(preset))return fail("preset write");
        ui->compression().v[kks::Comp::Ratio]=1;
        ui->recallChain(kks::CrownStore::folder("Engineer").getChildFile(preset+".kcp"));
        if(ui->compression().v[kks::Comp::Ratio]!=4.25f)return fail("preset recall");
        ui->chosen[0]=false;ui->action(3);break;
      }
      case 2:{
        if(s.lanes[1].comp.v[kks::Comp::Ratio]!=4.25f||s.lanes[0].gain!=-7||s.lanes[3].pan>=0)return fail("selection");
        d.history(false);if(s.lanes[3].pan!=0)return fail("undo");
        d.history(true);if(s.lanes[3].pan>=0)return fail("redo");
        d.masterOptions({});auto& x=*d.studio;
        x.prompt.setText("Loud aggressive metalcore, preserve drum transients");
        x.filesDropped({fixture.getFullPathName(),folder.getChildFile("Loops/Twilight Arp C minor 120 BPM.wav").getFullPathName()},0,0);
        x.action(0);break;
      }
      case 3:{
        log.appendText(ui->status+"\n"+ui->p.input.line()+"\n"+ui->p.output.line()+"\n");
        if(ui->p.references.size()!=2||ui->p.output.tp>-.98||!ui->draft.guard.enabled||s.guard.enabled||!capture("Master"))return fail("master");
        ui->module=1;ui->refresh();if(!capture("MasterDynamics"))return fail("dynamics");
        auto& b=ui->eq().bands[1];float x=ui->px(b.hz),y=ui->py(b.db);
        auto mouse=[&](float a,float h){return MouseEvent(Desktop::getInstance().getMainMouseSource(),{a,h},ModifierKeys::leftButtonModifier,1.f,0,0,0,0,ui,ui,Time::getCurrentTime(),{x,y},Time::getCurrentTime(),1,true);};
        ui->mouseDown(mouse(x,y));ui->mouseDrag(mouse(x+24,y-7));ui->mouseUp(mouse(x+24,y-7));
        if(b.hz<1100)return fail("node");
        ui->action(9);if(ui->eq().bands[1].hz!=1000)return fail("local undo");
        ui->action(10);ui->prompt.setText("Darker and less wide");ui->action(0);break;
      }
      case 4:{
        if(ui->draft.eq.bands[1].hz<1100)return fail("follow-up");
        ui->action(4);break;
      }
      case 5:{
        auto f=dir.getChildFile("Assisted.kks");kks::Song loaded;
        if(!d.lib.save(s,f)||!d.lib.load(f,loaded)||loaded.lanes[1].comp.v[kks::Comp::Ratio]!=4.25f||!loaded.guard.enabled||std::abs(loaded.crown.heat[1]-s.crown.heat[1])>.0001||loaded.lanes[3].pan>=0)return fail("recall");
        d.masterOptions({});d.studio->action(5);
        log.appendText("PASS selection, preview A/B, undo, redo, EQ, revision, recall and reject\n");
        quit();return;
      }
    }
    ++*stage;wait();
  };
  Timer::callAfterDelay(1000,*next);return;
}
