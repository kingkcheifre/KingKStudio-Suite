// Floating shell scales one logical canvas. The editor and its work survive hiding.
struct Shell final:DocumentWindow {
  struct Canvas:Component {
    Studio& ui;
    explicit Canvas(Studio& u):ui(u){addAndMakeVisible(u);}
    void resized()override{
      ui.setTransform(RectanglePlacement(RectanglePlacement::centred).getTransformToFit(
        ui.getLocalBounds().toFloat(),getLocalBounds().toFloat()));
    }
  } canvas;
  File file;
  Shell(Studio& u):DocumentWindow(u.getName(),u.ink,DocumentWindow::closeButton|DocumentWindow::maximiseButton),canvas(u),
    file(root().getChildFile(u.master()?"Master.window":"Engineer.window")){
    setUsingNativeTitleBar(true);setResizable(true,true);setResizeLimits(900,575,2400,1560);
    setContentNonOwned(&canvas,false);
    centreWithSize(1090,713);
    if(file.existsAsFile())restoreWindowStateFromString(file.loadFileAsString());
    setVisible(true);toFront(true);
  }
  void rememberPosition(){if(isVisible())file.replaceWithText(getWindowStateAsString());}
  ~Shell()override{rememberPosition();clearContentComponent();}
  void closeButtonPressed()override{canvas.ui.dismiss.onClick();}
};
std::unique_ptr<Shell> shell;
std::unique_ptr<ProductionPass> work;
std::shared_ptr<AnalysisAudio> streams;
TextButton transport[4],report{"Changes"};
struct Ruler final:Component{
  Studio& ui;
  explicit Ruler(Studio& u):ui(u){setMouseCursor(MouseCursor::LeftRightResizeCursor);}
  void paint(Graphics& g)override{
    auto& d=ui.d;auto end=jmax(.001,d.song.end());auto pos=d.engine.cursor.load();
    auto x=[&](double t){return float(getWidth()*jlimit(0.,1.,t/end));};
    g.setColour(KksTheme::workspace(Colour(0xff303947)));g.fillRoundedRectangle(0,9,float(getWidth()),14,4);
    g.setColour(ui.gold.withAlpha(.45f));
    if(d.hasPlaybackRange())g.fillRect(x(d.song.inPoint),6.f,x(d.song.outPoint)-x(d.song.inPoint),20.f);
    g.setColour(ui.gold);g.fillRect(x(pos)-1,2.f,3.f,28.f);
  }
  void mouseDown(const MouseEvent& e)override{mouseDrag(e);}
  void mouseDrag(const MouseEvent& e)override{
    auto& d=ui.d;if(d.recording()||d.job)return;
    if(d.patternMode)d.setMode(false);
    auto t=d.song.end()*jlimit(0.,1.,double(e.x)/getWidth());
    if(d.hasPlaybackRange())t=jlimit(d.song.inPoint,d.song.outPoint,t);
    d.seekPosition(t);if(!d.engine.playing)d.paused=true;repaint();
  }
} scrub{*this};
Label clockText;
static String clockTime(double seconds){
  int t=int(jmax(0.,seconds)*10);
  return String(t/600)+":"+String(t/10%60).paddedLeft('0',2)+"."+String(t%10);
}
void transportTick(){
  scrub.repaint();
  clockText.setText(clockTime(d.engine.cursor.load())+" / "+clockTime(d.song.end()),dontSendNotification);
  transport[0].setToggleState(d.engine.playing,dontSendNotification);
  transport[3].setToggleState(d.song.loop,dontSendNotification);
}
void transportSetup(){
  for(int i=0;i<4;i++){
    auto& b=transport[i];addAndMakeVisible(b);b.setBounds(18+i*75,610,70,31);
    b.setButtonText(StringArray{"Play","Pause","Stop","Loop"}[i]);
    b.setColour(TextButton::buttonOnColourId,gold.darker(.62f));b.onClick=[this,i]{
      if(d.job||d.recording()||d.settings)return;
      if(d.patternMode)d.setMode(false);
      if(i==0){d.playNow();d.restoreComparison();}
      if(i==1)d.pauseNow();
      if(i==2)d.stopButton();
      if(i==3){
        d.song.loop=!d.song.loop;d.toggle(d.loop,d.song.loop);d.dirty=true;
        const ScopedLock lock(d.engine.devices.getAudioCallbackLock());d.engine.loop=d.song.loop;
      }
      transportTick();
    };
  }
  addAndMakeVisible(scrub);scrub.setBounds(334,610,530,32);
  addAndMakeVisible(clockText);clockText.setBounds(876,610,190,32);clockText.setColour(Label::textColourId,gold);
  transportTick();
}
void openWindow(){
  setVisible(true);
  if(!shell)shell=std::make_unique<Shell>(*this);
  else{shell->setVisible(true);shell->toFront(true);}
  startTimerHz(24);
}
void hideWindow(){
  if(shell){shell->rememberPosition();shell->setVisible(false);}
  setVisible(false);stopTimer();
}
void busy(bool value){
  for(auto* c:getChildren())c->setEnabled(!value||c==&buttons[5]||c==&dismiss);
  for(auto& b:transport)b.setEnabled(true);
  enableOverview();
  scrub.setEnabled(true);buttons[5].setButtonText(value?"Cancel analysis":"Reject");
}
double lastMs=0;
String timing;
void progressTick(){
  auto elapsed=(Time::getMillisecondCounterHiRes()-work->began)*.001;
  double f=work->progress.load();
  auto eta=f>.02&&elapsed>1?clockTime(elapsed*(1-f)/f)+" remaining":"Estimating...";
  status=StringArray{"Preparing","References",master()?"Measuring stereo":"Measuring tracks","Interpreting","Checking preview","Checking peaks"}[work->phase.load()]+"    "+String(roundToInt(f*100))+"%    /    "+eta;
}



