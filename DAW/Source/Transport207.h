// Desk transport positions are seconds. Piano roll coordinates are quarter notes.
int auditionSteps=0;
double songExtent=0,blankAnchor=-1,blankBeat=0;
struct PositionBar final : Component, SettableTooltipClient {
  std::function<void(double)> jump;
  int pixel=-1;
  double pending=-1;
  double fraction(int x)const{return jlimit(0.,1.,double(x)/jmax(1,getWidth()-1));}
  void flush(){
    double f=std::exchange(pending,-1.);
    if(f>=0&&jump)jump(f);
  }
  void mouseDown(const MouseEvent& e)override{
    if(e.mods.isLeftButtonDown()){pending=fraction(e.x);flush();}
  }
  void mouseDrag(const MouseEvent& e)override{if(e.mods.isLeftButtonDown())pending=fraction(e.x);}
  void mouseUp(const MouseEvent& e)override{
    if(e.getDistanceFromDragStart()>0&&e.mods.isLeftButtonDown())pending=fraction(e.x);
    flush();
  }
  void showPosition(double t,double end){
    int p=end>0?roundToInt((getWidth()-1)*jlimit(0.,1.,t/end)):-1;
    if(p!=pixel){pixel=p;repaint();}
  }
  void paint(Graphics& g)override{
    auto track=getLocalBounds().toFloat().reduced(2,4);
    g.setColour(KksTheme::workspace(Suite::steel));g.fillRoundedRectangle(track,2);
    if(pixel<0)return;
    float x=jlimit(track.getX(),track.getRight(),float(pixel));
    g.setColour(findColour(Slider::trackColourId));
    g.fillRoundedRectangle(track.withRight(x),2);
    g.fillRoundedRectangle(x-2,1,4,float(getHeight()-2),1);
  }
} positionBar;
void updateExtent(){
  double bar=240.*song.numerator/(song.bpm*song.denominator);
  double end=song.end();
  songExtent=end>0?bar*jmax(1.,std::ceil(end/bar-1.e-9)):0;
}
double localPosition(double t){
  if(patternMode&&!recording())return t;
  if(!roll.pattern.isValid())return -1;
  auto id=roll.pattern["id"].toString();
  double local=-1;
  for(int i=0;i<int(song.clips.size());++i){
    auto& c=song.clips[i];
    if(!c.muted&&c.pattern==id&&t>=c.start&&t<c.start+song.length(c)){
      local=t-c.start+c.phaseBeats*60./song.bpm;
      if(i==selectedClip)break;
    }
  }
  if(local<0)for(auto& l:song.lanes)
    if(l.trim>0&&l.pattern==id&&t>=l.start&&t<l.start+l.trim)return t-l.start;
  if(local<0&&blankAnchor>=0&&t>=blankAnchor)
    local=t-blankAnchor+blankBeat*60./song.bpm;
  return local;
}
void syncPosition(){
  double now=engine.cursor.load(),local=localPosition(now);
  double step=local*song.bpm/15.;
  if(local>=0&&!patternMode&&blankAnchor<0)step=std::fmod(step,double(roll.steps()));
  roll.follow(local<0?-1.:step,engine.playing);
  positionBar.showPosition(patternMode?songCursor:now,songExtent);
}
void seekPosition(double t){
  if(recording()||job||settings)return;
  engine.seek(t,!patternMode?songExtent:0);
  returnPoint=t;stopArmed=false;
  if(!engine.playing){started=paused=false;}
  if(!patternMode){songCursor=t;placeTime=snapTime(t);}
  syncPosition();repaint();
}
void seekSong(double fraction){
  if(recording()||job||settings||songExtent<=0)return;
  if(patternMode)setMode(false);
  blankAnchor=-1;
  seekPosition(jlimit(0.,1.,fraction)*songExtent);
}
void seekRoll(double beats){
  if(recording()||job||settings||!roll.pattern.isValid())return;
  double t=beats*60./song.bpm;
  if(patternMode){
    // Extend only the audition copy. Seeking never edits the user's pattern.
    if(beats*4>=jmax(roll.steps(),auditionSteps)){
      int bar=jmax(1,roll.barSteps);
      auditionSteps=jmin(PatternEditor::maxSteps,(int(beats*4)/bar+1)*bar);
      publish();
    }
    seekPosition(t);return;
  }
  auto id=roll.pattern["id"].toString();
  double now=engine.cursor.load(),period=song.period(id),target=t,best=1.e100;
  double fallback=t,nearest=1.e100;blankAnchor=-1;
  auto consider=[&](double start,double len,double phase,bool selected){
    double rel=t-phase;
    double distance=selected?-1:std::abs(start-now);
    if(distance<nearest){nearest=distance;fallback=jmax(0.,start+rel);}
    if(beats*4<roll.steps()){
      rel-=std::floor(rel/period)*period;
      if(rel+period<len){
        double cycles=jlimit(0.,std::floor((len-rel-1.e-9)/period),std::round((now-start-rel)/period));
        rel+=cycles*period;
      }
    }
    if(rel<0||rel>=len)return;
    double cost=selected?-1:std::abs(start+rel-now);
    if(cost<best){best=cost;target=start+rel;}
  };
  for(int i=0;i<int(song.clips.size());++i){
    auto& c=song.clips[i];
    if(!c.muted&&c.pattern==id)consider(c.start,song.length(c),c.phaseBeats*60./song.bpm,i==selectedClip);
  }
  for(auto& l:song.lanes)if(l.pattern==id&&l.trim>0)consider(l.start,l.trim,0,false);
  if(best==1.e100){
    // Empty time remains silent. Never create a clip or switch transport modes.
    target=fallback;blankAnchor=target;blankBeat=beats;
  }
  seekPosition(target);
}
