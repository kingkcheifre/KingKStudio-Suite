// Isolated test of the real callout and external MIDI drop path.
if(args=="--drum-review"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
   File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  auto log=kks::root().getChildFile("DrumReview.txt");log.replaceWithText("");
  auto end=[this,log](int result){log.appendText("result "+String(result)+"\n");setApplicationReturnValue(result);quit();};
  Timer::callAfterDelay(1500,[this,log,end]{
    auto& desk=window->frame->desk;desk.install(false,{});desk.resetLayout();
    desk.insertFx(kks::description(kks::standard("KingKDrums")));
    if(!desk.projectLoaded()||desk.lane().rack->slots.empty())return end(1);
    auto id=desk.lane().rack->id;
    auto open=[this]()->kks::Desk::DrumRoutes*{
      window->frame->desk.chooseDrumOutputs();
      auto* call=dynamic_cast<CallOutBox*>(Component::getCurrentlyModalComponent());
      if(call)for(auto* child:call->getChildren())if(auto* r=dynamic_cast<kks::Desk::DrumRoutes*>(child))return r;
      return nullptr;
    };
    auto* cancel=open();if(!cancel)return end(2);cancel->cancel.onClick();
    Timer::callAfterDelay(300,[this,open,log,end,id]{
      auto& d=window->frame->desk;
      if(Component::getCurrentlyModalComponent()||d.lane().rack->split)return end(3);
      log.appendText("PASS cancel closes without applying\n");
      auto* ui=open();if(!ui)return end(4);
      auto a=ui->boxes[0].getSelectedId(),b=ui->boxes[1].getSelectedId();
      ui->boxes[0].setSelectedId(b,sendNotificationSync);
      if(ui->confirm.isEnabled())return end(5);
      ui->boxes[1].setSelectedId(a,sendNotificationSync);
      if(!ui->confirm.isEnabled())return end(6);
      auto* box=ui->findParentComponentOfClass<CallOutBox>();if(!box)return end(7);
      auto file=log.getSiblingFile("Routing.png");TemporaryFile tmp(file);
      {FileOutputStream out(tmp.getFile());if(!PNGImageFormat().writeImageToStream(box->createComponentSnapshot(box->getLocalBounds(),true,1.5f),out))return end(8);}
      if(!tmp.overwriteTargetFileWithTemporary())return end(9);
      ui->confirm.onClick();
      Timer::callAfterDelay(350,[this,log,end,a,b,id]{
        auto& d=window->frame->desk;
        if(Component::getCurrentlyModalComponent()||d.song.lanes[a-1].pair!=2||d.song.lanes[b-1].pair!=1)return end(10);
        log.appendText("PASS edited routes confirmed and dialog closed\n");
        d.openView(0);d.targetInstrument(id);d.openView(0);
        auto before=d.song.clips.size();
        auto pt=d.getLocalPoint(&d.windows[0].body,d.windows[0].body.getLocalBounds().getCentre());
        d.filesDropped({log.getSiblingFile("Natural.mid").getFullPathName()},pt.x,pt.y);
        log.appendText(d.message+"\n");
        if(d.song.clips.size()!=before+1||d.beat.active().getNumChildren()==0||d.beat.active()["instrument"].toString()!=id)return end(11);
        log.appendText("PASS KKD groove MIDI placed with instrument link\n");end(0);
      });
    });
  });return;
}
