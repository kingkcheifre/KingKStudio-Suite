if (args == "--recording-panel" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
    && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))) {
  kks::suiteProbe=true;
  launch(false);
  Timer::callAfterDelay(1000,[this] {
    auto& u=window->frame->desk;
    auto& e=u.engine;
    auto log=kks::root().getChildFile("Panel.txt");
    log.replaceWithText("");
    int failures=0;
    auto check=[&](bool ok,String name){
      log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");
      if(!ok)++failures;
    };
    u.install(false,{});
    u.resetLayout();u.drawPage();
    const int wide=u.workspace.getWidth();
    u.nav[1].onClick();
    check(u.guide&&u.hideRecording.isShowing()&&u.workspace.getWidth()==wide-242,"panel opens from toolbar");
    u.source.clear(dontSendNotification);
    u.source.addItem("Test input A",1);u.source.addItem("Test input B",2);
    u.source.setSelectedId(2,dontSendNotification);u.configure();
    const int channel=u.chosen;
    e.monitorStrip=channel;e.armed=channel;e.monitor=true;
    const bool started=e.begin(kks::root(),"PanelTest",false,0);
    check(started,"start synthetic take");
    if(started){
      AudioBuffer<float> in(2,256),out(2,256);in.clear();
      auto feed=[&](float v){
        FloatVectorOperations::fill(in.getWritePointer(1),v,256);
        e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,out.getArrayOfWritePointers(),2,256,{});
      };
      feed(.1f);
      u.hideRecording.onClick();
      check(!u.guide&&!u.source.isVisible()&&u.nav[1].isShowing()&&u.nav[1].isEnabled()&&u.workspace.getWidth()==wide,"collapse reclaims workspace");
      feed(.2f);
      u.nav[1].onClick();
      feed(.3f);
      check(u.guide&&u.source.isShowing()&&u.source.getSelectedId()==2&&e.input==1&&e.monitor&&
        u.chosen==channel&&e.monitorStrip==channel&&e.armed==channel&&e.running&&u.recording(),"reopen during capture preserves routing and monitor");
      auto takes=e.finish(u.lib);
      check(takes.size()==1&&takes[0].data&&takes[0].data->getNumSamples()==768&&
        std::abs(takes[0].data->getSample(0,128)-.1f)<.0001f&&std::abs(takes[0].data->getSample(0,384)-.2f)<.0001f&&
        std::abs(takes[0].data->getSample(0,640)-.3f)<.0001f,"continuous 24-bit WAV across both toggles");
    }
    for(bool visible:{true,false}){
      if(u.guide!=visible)u.nav[1].onClick();
      u.saveLayout();u.guide=!visible;u.readLayout();u.drawPage();
      check(u.guide==visible&&u.hideRecording.isVisible()==visible,visible?"expanded recall":"collapsed recall");
    }
    setApplicationReturnValue(failures);quit();
  });
  return;
}
