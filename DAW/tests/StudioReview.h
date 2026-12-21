if(args=="--studio-review"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  auto dir=kks::root();auto log=dir.getChildFile("Studio.txt");log.replaceWithText("");
  auto stage=std::make_shared<int>(0);
  auto next=std::make_shared<std::function<void()>>();
  *next=[this,dir,log,next,stage]{
    auto& d=window->frame->desk;auto& s=d.song;auto& e=d.engine;
    auto wait=[&]{Timer::callAfterDelay(200,*next);};
    if(d.studio&&d.studio->work){wait();return;}
    auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    auto folder=home.getChildFile("KKS Factory 01");
    auto fixture=folder.getChildFile("Loops/Break Beat 120 BPM.wav");
    auto fail=[&](String message){log.appendText("FAIL "+String(*stage)+" "+message+"\n");setApplicationReturnValue(1);quit();};
    auto ui=d.studio.get();
    auto capture=[&](String name){
      if(SystemStats::getEnvironmentVariable("KKS_NO_CAPTURE","")=="1")return true;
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
        x.filesDropped({fixture.getFullPathName()},0,0);
        auto effect=std::make_shared<kks::Slot>();effect->desc=kks::SpaceFX::describe(true);
        if(!effect->load(e.sr))return fail("delay fixture");
        s.lanes[5].rack->slots.push_back(effect);d.publish();e.play(true);x.action(0);
        if(!x.work||e.suspended||!e.playing||!x.isolated||x.isolated->lanes[5].rack->slots[0]->plugin.get()==effect->plugin.get())return fail("nonblocking snapshot");
        AudioBuffer<float> live(2,128);float peak=0;auto now=Time::getMillisecondCounterHiRes();
        for(int i=0;i<48;i++){
          e.audioDeviceIOCallbackWithContext(nullptr,0,live.getArrayOfWritePointers(),2,128,{});
          peak=jmax(peak,live.getMagnitude(0,128));
        }
        if(peak<=0||!std::isfinite(peak)||e.cursor<=0)return fail("concurrent output");
        log.appendText("48 x 128 frames during analysis "+String(Time::getMillisecondCounterHiRes()-now,3)+" ms / peak "+String(peak,3)+"\n");break;
      }
      case 1:{
        log.appendText(ui->timing+"\n"+ui->status+"\n"+ui->p.input.line()+"\n"+ui->p.output.line()+"\n"+ui->p.notes[1]+"\n");
        if(ui->p.output.tp>0||ui->p.trained<20||ui->draft.lanes[3].pan>=0||ui->draft.lanes[4].pan<=0||s.lanes[3].pan!=0||ui->p.references.empty())return fail("classification/pan/preview");
        bool suggested=false;for(auto& l:ui->draft.lanes)suggested|=l.comp.v[kks::Comp::On]>0;
        if(!suggested)return fail("no compression proposal");
        if(!capture("Engineer"))return fail("capture");
        auto cursor=e.cursor.load();bool running=e.playing;ui->action(1);if(e.graph.channels[3]->lane.pan!=0)return fail("A");
        ui->action(2);if(e.graph.channels[3]->lane.pan>=0)return fail("B");
        if(!ui->simple||!ui->simple->rows.isVisible())return fail("simple view");
        if(ui->p.direction.turn==1){
          ui->prompt.setText("a little less");ui->action(0);wait();return;
        }
        if(ui->p.direction.turn!=2||!ui->streams||!ui->streams->hits)return fail("cached follow-up");
        if(!kks::Direction::interpret("leave the guitars unchanged",0,ui->p.direction,true,false).keep(4))return fail("protection intent");
        auto saved=ui->streams;
        auto rev=d.projectRevision;s.lanes[2].gain=-8;d.changed();d.stripEdited(rev);
        if(saved!=ui->streams||ui->p.baselineValid||ui->draft.lanes[2].gain!=-8||ui->original.lanes[2].gain!=-8)return fail("strip invalidation");
        ui->page.onClick();if(!ui->channel.isVisible()||ui->simple->rows.isVisible())return fail("advanced view");
        ui->module=5;ui->refresh();ui->knobs[4].setValue(12,sendNotificationSync);
        if(std::abs(ui->draft.lanes[1].crown.room-.12f)>.0001||s.lanes[1].crown.room!=0)return fail("room edit");
        ui->compression().v[kks::Comp::Ratio]=4.25f;
        auto preset=Uuid().toString();
        if(!ui->storeChain(preset))return fail("preset write");
        ui->compression().v[kks::Comp::Ratio]=1;
        ui->recallChain(kks::CrownStore::folder("Engineer").getChildFile(preset+".kcp"));
        if(ui->compression().v[kks::Comp::Ratio]!=4.25f)return fail("preset recall");
        if(e.cursor.load()!=cursor||e.playing!=running||ui->work||!d.mixerPreview||!ui->shell||ui->shell->isCurrentlyModal())return fail("live comparison");
        ui->chosen[0]=false;ui->action(3);break;
      }
      case 2:{
        if(s.lanes[1].comp.v[kks::Comp::Ratio]!=4.25f||s.lanes[0].gain!=-7||s.lanes[3].pan>=0)return fail("selection");
        d.history(false);if(s.lanes[3].pan!=0)return fail("undo");
        d.history(true);if(s.lanes[3].pan>=0)return fail("redo");
        auto pan=s.lanes[3].pan;
        d.toggleSuite(false);if(s.lanes[3].pan!=0||e.graph.channels[3]->lane.pan!=0)return fail("bypass");
        s.lanes[4].gain=-11;d.toggleSuite(false);
        if(s.lanes[3].pan!=pan||s.lanes[4].gain!=-11)return fail("manual edit");
        s.guard.enabled=true;d.changed();
        d.masterOptions({});auto& x=*d.studio;
        x.prompt.setText("Loud aggressive metalcore, preserve drum transients");
        x.filesDropped({fixture.getFullPathName(),folder.getChildFile("Loops/Twilight Arp C minor 120 BPM.wav").getFullPathName()},0,0);
        x.action(0);break;
      }
      case 3:{
        log.appendText(ui->timing+"\n"+ui->status+"\n"+ui->p.input.line()+"\n"+ui->p.output.line()+"\n");
        if(!d.otherStudio||!d.otherStudio->shell||!ui->shell||ui->shell->isCurrentlyModal())return fail("independent windows");
        ui->shell->setSize(905,600);ui->report.onClick();
        if(!ui->changes->rows.isShowing()||!ui->isTransformed())return fail("changes or scale");
        ui->report.onClick();
        if(ui->p.references.size()!=2||ui->p.output.tp>-.98||!ui->draft.guard.enabled||!s.guard.enabled||!capture("Master"))return fail("master");
        for(int m=0;m<6;m++){
          ui->module=m;ui->refresh();
          for(auto& q:ui->strip)if(q.isVisible()){
            if(q.getY()<ui->plot.getBottom()||q.getRight()>1056)return fail("auxiliary layout");
            for(auto& k:ui->knobs)if(k.isVisible()&&q.getBounds().intersects(k.getBounds()))return fail("Q overlap");
          }
          if(m==0)for(int i=0;i<3;i++)if(!ui->strip[i].isVisible()||!ui->strip[i].getBounds().contains(ui->knobs[2*i].getBounds().getCentreX(),ui->strip[i].getY()))return fail("EQ groups");
        }
        ui->module=1;ui->refresh();if(!capture("MasterDynamics"))return fail("dynamics");
        auto& b=ui->eq().bands[1];double initialHz=b.hz;float x=ui->px(b.hz),y=ui->py(b.db);
        auto mouse=[&](float a,float h){return MouseEvent(Desktop::getInstance().getMainMouseSource(),{a,h},ModifierKeys::leftButtonModifier,1.f,0,0,0,0,ui,ui,Time::getCurrentTime(),{x,y},Time::getCurrentTime(),1,true);};
        ui->mouseDown(mouse(x,y));ui->mouseDrag(mouse(x+24,y-7));ui->mouseUp(mouse(x+24,y-7));
        if(b.hz<initialHz*1.1||std::abs(ui->px(b.hz)-x-24)>1.5)return fail("node");
        ui->getProperties().set("testNodeHz",b.hz);
        ui->action(9);if(ui->eq().bands[1].hz!=initialHz)return fail("local undo");
        ui->action(10);ui->prompt.setText("Darker and less wide");ui->action(0);break;
      }
      case 4:{
        if(ui->draft.eq.bands[1].hz!=double(ui->getProperties()["testNodeHz"])||ui->p.direction.turn!=2||ui->p.cache.size()!=2)return fail("follow-up");
        ui->action(4);break;
      }
      case 5:{
        auto f=dir.getChildFile("Assisted.kks");kks::Song loaded;
        if(!d.lib.save(s,f)||!d.lib.load(f,loaded)||std::abs(loaded.lanes[1].crown.room-.12f)>.0001||loaded.lanes[1].comp.v[kks::Comp::Ratio]!=4.25f||!loaded.guard.enabled||std::abs(loaded.crown.heat[1]-s.crown.heat[1])>.0001||loaded.lanes[3].pan>=0)return fail("recall");
        loaded.engage(false);if(loaded.lanes[3].pan!=0||loaded.lanes[4].gain!=-11)return fail("bypass after recall");
        d.masterOptions({});auto& editor=*d.studio;
        editor.browseMaster();auto& panel=*editor.libraryPanel;
        panel.choose(1);if(!editor.sideB||!e.playing||!e.graph.crown.four||e.guardConfig.input!=2)return fail("CD audition");
        panel.choose(2);if(e.guardConfig.input!=4)return fail("Commercial audition");
        auto testDir=dir.getChildFile("Personal");testDir.createDirectory();auto custom=testDir.getChildFile("Audition.kcp");
        if(!editor.storeChain("",custom))return fail("save custom");
        editor.factoryVoice(0);
        if(!editor.recallChain(custom)||editor.draft.guard.input!=4)return fail("custom recall");
        panel.command(6);editor.manual.onClick();editor.meter(true);
        AudioBuffer<float> buffer(2,480);buffer.clear();
        for(int n=0;n<10;n++)e.audioDeviceIOCallbackWithContext(nullptr,0,buffer.getArrayOfWritePointers(),2,480,{});
        editor.timerCallback();
        if(!editor.bridge->frames||!editor.bridge->loud||editor.bridge->loud->peak<=0)return fail("live output feed");
        editor.meter(true);
        for(int t=0;t<40;t++){
          for(int j=0;j<4800;j++){float v=.1f*std::sin(MathConstants<double>::twoPi*j/48);e.feed.push({v,v,v,v,1});}
          editor.timerCallback();
        }
        auto& view=*editor.bridge;auto& meter=*view.loud;
        int bin=int(std::max_element(view.db,view.db+512)-view.db);
        log.appendText("Bridge "+String(meter.integrated,2)+" LUFS / "+String(kks::TonePlot::hz(bin/511.),1)+" Hz / "+String(view.corr,2)+" correlation\n");
        if(std::abs(meter.integrated+20)>.2||std::abs(view.corr-1)>.001||std::abs(kks::TonePlot::hz(bin/511.)-1000)>35||std::abs(view.rms[2]-.07071)>.001)return fail("meter calibration");
        editor.transport[1].onClick();if(e.playing)return fail("pause");
        editor.transport[3].onClick();if(e.loop!=s.loop)return fail("loop");
        auto& r=editor.scrub;
        r.mouseDrag(MouseEvent(Desktop::getInstance().getMainMouseSource(),{265,10},ModifierKeys::leftButtonModifier,1.f,0,0,0,0,&r,&r,Time::getCurrentTime(),{265,10},Time::getCurrentTime(),1,true));
        if(std::abs(e.cursor.load()-.5*s.end())>.001)return fail("scrub");
        editor.transport[0].onClick();if(!e.playing)return fail("resume");
        editor.transport[2].onClick();if(e.playing||std::abs(e.cursor.load()-.5*s.end())>.001)return fail("stop");
        editor.transport[2].onClick();if(e.cursor!=0)return fail("second stop");
        editor.action(5);
        log.appendText("PASS selection, preview A/B, undo, redo, EQ, revision, recall and reject\n");
        quit();return;
      }
    }
    ++*stage;wait();
  };
  Timer::callAfterDelay(1000,*next);return;
}
