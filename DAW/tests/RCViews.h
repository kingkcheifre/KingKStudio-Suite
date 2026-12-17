// Offline-only render and editor geometry checks. Run twice with a private fixture directory.
int rcViews(){
  using namespace kks;
  auto& d=window->frame->desk;
  auto& frame=*window->frame;
  auto dir=File::getCurrentWorkingDirectory().getChildFile("Verification");
  dir.createDirectory();
  auto project=dir.getChildFile("Geometry.kks");
  bool restart=project.existsAsFile();
  auto log=dir.getChildFile(restart?"Restart.txt":"Views.txt");
  log.replaceWithText("");
  int failures=0;
  auto check=[&](bool ok,String msg){log.appendText((ok?"PASS ":"FAIL ")+msg+"\n");if(!ok)++failures;};
  frame.setSize(1366,768);d.install(false,{});d.resetLayout();d.drawPage();
  auto fits=[&](Desk::Internal& w){
    auto* child=w.viewer.getViewedComponent();
    return child&&w.viewer.getLocalBounds()==child->getLocalBounds()&&
      !w.viewer.getHorizontalScrollBar().isVisible()&&!w.viewer.getVerticalScrollBar().isVisible()&&
      d.workspace.getLocalBounds().contains(w.getBounds());
  };
  if(!restart){
    for(auto resolution:{Point<int>(1366,768),{1920,1080},{2560,1440},{3440,1440}}){
      for(float dpi:{1.f,1.25f,1.5f}){
        frame.setSize(roundToInt(resolution.x/dpi),roundToInt(resolution.y/dpi));
        auto image=frame.createComponentSnapshot(frame.getLocalBounds(),true,dpi);
        auto stem="Canvas-"+String(resolution.x)+"-"+String(roundToInt(dpi*100));
        check(std::abs(image.getWidth()-resolution.x)<=1&&std::abs(image.getHeight()-resolution.y)<=1&&
              d.getComponentAt(d.palette.getBounds().getCentre())!=nullptr,stem);
        {FileOutputStream out(dir.getChildFile(stem+".png"));PNGImageFormat().writeImageToStream(image,out);}
      }
    }
    frame.setSize(1366,768);d.drawPage();
    auto& w=d.windows[2];w.normal={55,100,575,240};d.openView(2);
    d.glass=36;snapshot("Glass");check(w.frost.isValid()&&w.glassAvailable,"Real sibling backdrop");
    auto count=w.builds;
    for(int i=0;i<6;i++)frame.createComponentSnapshot(frame.getLocalBounds());
    check(count==w.builds,"Idle backdrop cache");
    d.glass=0;snapshot("Opaque");check(!w.frost.isValid()&&!w.glassAvailable,"Opaque fallback");
    d.glass=22;d.editorFraction=.78f;d.saveLayout();
    Song test;
    for(auto name:{"KingKVox","KingKVox","KingKGuitar","KingKDrums"}){
      Lane lane;auto fx=std::make_shared<Slot>();fx->desc=description(standard(name));
      if(!fx->load(48000)){check(false,"Load "+String(name));return 1;}
      lane.rack->slots.push_back(fx);
      d.openEditor(fx);
      if(d.editors.empty())return 2;
      auto& pane=*d.editors.back();
      auto size=d.workspace.getLocalBounds();
      check(fits(pane)&&pane.getWidth()<=.8*size.getWidth()+2&&pane.getHeight()<=.8*size.getHeight()+2,
            String(name)+" default "+pane.getBounds().toString());
      int i=int(test.lanes.size());
      pane.setBounds(23+i*32,18+i*15,468+55*i,290+22*i);
      auto normal=pane.getBounds();
      if(i==1)pane.maximize();
      auto target=pane.getBounds();
      pane.hide();d.openEditor(fx);
      check(fits(pane)&&target==pane.getBounds()&&pane.maxim==(i==1),String(name)+" reopen "+target.toString()+" / "+pane.getBounds().toString());
      if(i==1){pane.maximize();check(pane.getBounds()==normal,"Restore normal bounds");pane.maximize();}
      pane.hide();test.lanes.push_back(lane);
    }
    check(d.lib.save(test,project),"Store project layout");
    d.closeEditors();
  }
  Song loaded;
  if(!d.lib.load(project,loaded)||loaded.lanes.size()!=4)return 3;
  int i=0;
  for(auto&lane:loaded.lanes){
    if(lane.rack->slots.empty())return 4;
    auto fx=lane.rack->slots.front();auto target=fx->windowState;
    if(!fx->load(48000))return 5;
    d.openEditor(fx);auto& pane=*d.editors.back();
    check(fits(pane)&&pane.maxim==(i==1)&&pane.normal==target.bounds&&std::abs(target.scale-pane.requestedScale)<.001&&pane.normal.getX()==23+i*32,
          "Instance "+String(i)+" "+target.bounds.toString()+" actual "+pane.normal.toString());
    ++i;
  }
  d.workspace.setSize(470,304);
  for(auto& pane:d.editors){pane->followEditor();check(fits(*pane),"Constrained "+pane->title.upToFirstOccurrenceOf("    ",false,false));}
  d.closeEditors();
  log.appendText("Failures "+String(failures)+"\n");return failures;
}
