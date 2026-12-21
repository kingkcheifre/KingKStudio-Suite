if(args=="--project-workflow-check"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  auto dir=kks::root();auto log=dir.getChildFile("ProjectWorkflow.txt");log.replaceWithText("");
  auto stage=std::make_shared<int>(0);
  auto next=std::make_shared<std::function<void()>>();
  *next=[this,stage,next,log,dir]{
    using namespace kks;
    auto& d=window->frame->desk;auto& s=d.song;
    auto fail=[&](String msg){log.appendText("FAIL "+msg+"\n");setApplicationReturnValue(1);quit();};
    auto wait=[&]{Timer::callAfterDelay(200,*next);};
    if(d.studio&&d.studio->work){wait();return;}
    if(*stage==0){
      d.install(false,{});d.setMode(false);s.lanes.clear();s.clips.clear();
      auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
      for(auto path:{"KKS Factory 01/Kicks/Knock Kick 01.wav","KKS Factory 01/Snares/Arena Snare 01.wav"}){
        auto& l=s.lanes.emplace_back();l.file=home.getChildFile(path);
        if(!d.lib.read(l))return fail("fixture");l.gain=-8;l.name=l.file.getFileNameWithoutExtension();
      }
      auto fx=std::make_shared<Slot>();fx->desc=description(standard("KingKGuitar"));
      if(!fx->load(d.engine.sr)||!NativeControl::owned(*fx))return fail("native fixture "+fx->desc.manufacturerName);
      s.lanes[0].rack->slots.push_back(fx);s.guard.enabled=true;d.sync();d.changed();
      d.openStudio(true);if(d.studio)return fail("master gate");
      s.suite.protectedRacks.insert(s.lanes[1].rack->id);
      d.openStudio(false);if(!d.studio)return fail("engineer open");
      auto& ui=*d.studio;
      s.suite.protectedRacks.insert(s.lanes[1].rack->id);
      ui.draft.lanes[0].eq.bands[0].db-=3;
      ui.draft.lanes[1].eq.bands[0].db-=3;
      ui.proposeNative();
      if(ui.nativeProposals.empty()||ui.draft.lanes[0].rack==s.lanes[0].rack||
         ui.draft.lanes[1].rack!=s.lanes[1].rack)return fail("isolated native proposal or protection");
      auto proposed=ui.draft;proposed.captureMix(s);ui.captureNative(proposed);
      auto move=proposed.suite.nativeMoves.front();
      proposed.engage(false);
      auto* a=NativeControl::findParameter(*proposed.lanes[0].rack->slots[0],move.parameter);
      if(!a||std::abs(a->getValue()-move.value[0])>1.e-5)return fail("native bypass");
      proposed.engage(true);
      auto* b=NativeControl::findParameter(*proposed.lanes[0].rack->slots[0],move.parameter);
      if(!b||std::abs(b->getValue()-move.value[1])>1.e-5)return fail("native restore");
      b->setValueNotifyingHost(.27f);proposed.engage(false);
      b=NativeControl::findParameter(*proposed.lanes[0].rack->slots[0],move.parameter);
      if(!b||std::abs(b->getValue()-.27f)>1.e-5)return fail("manual native edit");
      auto file=dir.getChildFile("CentralNative.kks");Song loaded;
      if(!d.lib.save(proposed,file)||!d.lib.load(file,loaded)||loaded.suite.nativeMoves.empty()||
         !loaded.suite.protectedRacks.count(s.lanes[1].rack->id))return fail("native recall");
      log.appendText("PASS native isolation, protection, bypass, manual edit and recall\n");
      ui.draft=s;ui.filesDropped({home.getChildFile("KKS Factory 01/Loops/Break Beat 120 BPM.wav").getFullPathName()},0,0);
      ui.action(0);if(!ui.work)return fail("analysis start "+ui.status);
      *stage=1;wait();return;
    }
    if(*stage==1){
      if(!d.studio||!d.studio->ready)return fail("analysis "+(d.studio?d.studio->status:String("closed")));
      auto& ui=*d.studio;
      if(ui.p.references.empty()||s.suite.engineerApproved)return fail("reference or premature approval");
      ui.action(1);ui.action(2);ui.action(4);
      *stage=2;wait();return;
    }
    if(*stage==2){
      if(!s.suite.engineerApproved)return fail("engineer approval");
      auto rev=d.projectRevision;d.changed();if(s.suite.engineerApproved||d.projectRevision==rev)return fail("approval invalidation");
      d.openStudio(true);if(d.studio&&d.studio->master())return fail("stale master gate");
      d.openStudio(false);if(!d.studio)return fail("reopen engineer");
      d.studio->action(0);if(!d.studio->work)return fail("reanalysis start");
      *stage=3;wait();return;
    }
    if(*stage==3){
      if(!d.studio->ready)return fail("reanalysis");
      d.studio->action(4);*stage=4;wait();return;
    }
    if(*stage==4){
      if(!s.suite.engineerApproved)return fail("reapproval");
      d.openStudio(true);if(!d.studio||!d.studio->master())return fail("master open");
      auto levels=s.lanes[0].gain;d.studio->action(0);if(!d.studio->work)return fail("master analysis start");
      d.studio->getProperties().set("testGain",levels);*stage=5;wait();return;
    }
    if(*stage==5){
      if(!d.studio->ready||d.studio->p.references.empty()||s.lanes[0].gain!=float(d.studio->getProperties()["testGain"]))return fail("master analysis isolation");
      log.appendText("PASS reference analysis, approval, invalidation, reanalysis, master gate and isolation\n");
      setApplicationReturnValue(0);quit();
    }
  };
  Timer::callAfterDelay(900,*next);return;
}

