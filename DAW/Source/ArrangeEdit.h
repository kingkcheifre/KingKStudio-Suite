// Included inside Desk. Audio references use the persistent rack ID.
struct Pick {
 int type,index;
 double start,end;
 int row;
 String id;
};
std::vector<Pick> picks;
std::vector<Instance> cpPatterns;
std::vector<Lane> cpAudio;
std::vector<Envelope> cpCurves;
double copyStart=0,placeTime=0,resizeOrigin=0;
int copyRow=0,placeRow=0;
bool boxing=false,multiDrag=false,panList=false,panBrowser=false;
bool multiTrim=false;
std::vector<std::pair<int,Instance>> trimPatterns;
std::vector<std::pair<int,Lane>> trimAudio;
void prepareMultiTrim(bool left,double anchor,double length){
 multiTrim=true;trimLeft=left;grabAt=anchor;originalLength=length;resizeOrigin=origin;
 trimPatterns.clear();trimAudio.clear();
 for(auto p:picks){
  if(p.type==0)trimPatterns.emplace_back(p.index,song.clips[p.index]);
  if(p.type==1)trimAudio.emplace_back(p.index,song.lanes[p.index]);
 }
}
void resizeMulti(const MouseEvent& e){
 auto point=PatternEditor::liveDragPoint(windows[0].body,e);
 scrollHeldClip(point);
 double edge=grabAt+(trimLeft?0:originalLength);
 double at=edge+(point.x-e.getMouseDownPosition().x)*span()/(x1-x0)+origin-resizeOrigin;
 double delta=(e.mods.isShiftDown()?at:snapTime(at))-edge;
 double lo=-1.e20,hi=1.e20;
 for(auto& [i,c]:trimPatterns){
  double len=song.length(c);
  if(trimLeft){lo=jmax(lo,-c.start);hi=jmin(hi,len-.001);}
  else lo=jmax(lo,.001-len);
 }
 for(auto& [i,l]:trimAudio){
  double len=l.length(),minLen=jmin(len,1./(l.rate*l.ratio()));
  double space=jmax(0.,(l.duration()-l.offset)/l.ratio()-len);
  bool rev=l.reverse&&!l.edit.bypass;
  if(trimLeft){lo=jmax(lo,-jmin(l.start,rev?space:l.offset/l.ratio()));hi=jmin(hi,len-minLen);}
  else {lo=jmax(lo,minLen-len);hi=jmin(hi,rev?l.offset/l.ratio():space);}
 }
 if(lo>hi)return;
 delta=jlimit(lo,hi,delta);
 for(auto& [i,src]:trimPatterns){
  auto& c=song.clips[i];c=src;double len=song.length(src);
  c.duration=len+(trimLeft?-delta:delta);
  if(trimLeft){c.start=src.start+delta;double loop=jmax(.25,song.period(c.pattern)*song.bpm/60.);
   c.phaseBeats=std::fmod(src.phaseBeats+delta*song.bpm/60.+loop*10000,loop);}
 }
 for(auto& [i,src]:trimAudio){
  auto& l=song.lanes[i];l=src;bool rev=src.reverse&&!src.edit.bypass;
  double cut=trimLeft?delta:-delta;
  l.start=src.start+(trimLeft?delta:0);l.trim=src.length()-cut;
  l.offset=jmax(0.,src.offset+(trimLeft!=rev?cut*src.ratio():0.));
  l.cutHead=jmax(0.,src.cutHead+(trimLeft?cut:0.));
  l.cutTail=jmax(0.,src.cutTail+(trimLeft?0.:cut));
 }
 windows[0].body.repaint();
}
Point<int> boxEnd,boxStart;
int panRow=0,panScroll=0;
double panTime=0;
std::vector<Pick> items()const{
 std::vector<Pick> out;
 int i=0;for(auto& c:song.clips)out.push_back({0,i++,c.start,c.start+song.length(c),c.track,c.pattern});
 i=0;for(auto& c:song.lanes){if(c.data&&c.playlistRow>=0)out.push_back({1,i,c.start,c.start+c.length(),c.playlistRow,c.rack->id});++i;}
 i=0;for(auto& c:song.envelopes)out.push_back({2,i++,c.start,c.start+c.duration,c.row,c.rack});
 return out;
}
bool pickedItem(int type,int ix)const{
 for(auto& a:picks)if(a.type==type&&a.index==ix)return true;
 return false;
}
void selectItem(int type,int ix){
 if(pickedItem(type,ix))return;
 picks.clear();for(auto a:items())if(a.type==type&&a.index==ix){picks.push_back(a);placeTime=a.start;placeRow=a.row;}
}
void selectRange(int lo,int hi,double a,double b){
 picks.clear();for(auto p:items())if(p.row>=lo&&p.row<=hi&&p.start<b&&p.end>a)picks.push_back(p);
}
void drawPick(Graphics& g){
 Graphics::ScopedSaveState save(g);
 g.reduceClipRegion(x0,top,x1-x0,arrFloor()-top);
 g.setColour(KksTheme::workspace(Colours::white.withAlpha(.8f)));
 for(auto p:items())if(p.row>=first&&p.row<trackCount()&&pickedItem(p.type,p.index)){
  int y=top;for(int k=first;k<p.row&&y<arrFloor();++k)y+=heightOf(k);
  if(y<arrFloor())g.drawRect(int(curveX(p.start)),y+1,jmax(2,int(curveX(p.end)-curveX(p.start))),heightOf(p.row)-3,2);
 }
 if(boxing){Rectangle<int> box(boxStart,boxEnd);g.setColour(KksTheme::workspace(Colours::white.withAlpha(.16f)));g.fillRect(box);g.setColour(KksTheme::workspace(Colours::white));g.drawRect(box);}
}
void movePicks(double delta,int rows){
 for(auto p:picks){delta=jmax(delta,-p.start);rows=jlimit(-p.row,trackCount()-1-p.row,rows);}
 for(auto p:picks){
  if(p.type==0){auto& v=song.clips[p.index];v.start=p.start+delta;v.track=p.row+rows;}
  if(p.type==1){auto& v=song.lanes[p.index];v.start=p.start+delta;v.playlistRow=p.row+rows;}
  if(p.type==2){auto& v=song.envelopes[p.index];v.start=p.start+delta;v.row=p.row+rows;}
 }
}
bool canPaste()const{return !cpPatterns.empty()||!cpAudio.empty()||!cpCurves.empty();}
void arrangeCommand(int n){
 if(recording()||job)return;
 if(n==705||n==706){picks.clear();history(n==706);return;}
 auto current=items();
 if(n==700){picks=current;repaint();return;}
 std::erase_if(current,[&](auto p){return !pickedItem(p.type,p.index);});
 picks=current;
 if(n==701||n==702){
  if(current.empty())return;
  cpPatterns.clear();cpAudio.clear();cpCurves.clear();copyStart=current.front().start;copyRow=current.front().row;
  for(auto p:current){
   copyStart=jmin(copyStart,p.start);copyRow=jmin(copyRow,p.row);
   if(!p.type)cpPatterns.push_back(song.clips[p.index]);
   if(p.type==1)cpAudio.push_back(song.lanes[p.index]);
   if(p.type==2)cpCurves.push_back(song.envelopes[p.index]);
  }
  if(n==701)return;
 }
 if(n==703&&canPaste()){
  int bottom=copyRow;for(auto& v:cpPatterns)bottom=jmax(bottom,v.track);
  for(auto& v:cpAudio)bottom=jmax(bottom,v.playlistRow);
  for(auto& v:cpCurves)bottom=jmax(bottom,v.row);
  int dy=jmin(placeRow-copyRow,trackCount()-1-bottom);double dt=placeTime-copyStart;
  if(dy+copyRow<0||song.lanes.size()+cpAudio.size()>512){message="Selection exceeds project limits";return;}
  remember();picks.clear();
  for(auto v:cpPatterns){v.start+=dt;v.track+=dy;picks.push_back({0,int(song.clips.size())});song.clips.push_back(v);}
  for(auto v:cpAudio){v.start+=dt;v.playlistRow+=dy;copyAudioRack(v);picks.push_back({1,int(song.lanes.size())});song.lanes.push_back(v);}
  for(auto v:cpCurves){v.start+=dt;v.row+=dy;picks.push_back({2,int(song.envelopes.size())});song.envelopes.push_back(v);}
 }else if((n==704||n==702)&&!current.empty()){
  for(auto p:current)if(p.type==1&&(owners(p.index)||engine.armed==p.index)){
   message="Shared or armed strip: disarm or reroute before deleting";return;
  }
  remember();releaseKeys();if(std::any_of(current.begin(),current.end(),[](auto p){return p.type==1;})){closeEditors();soundWindow.hide();engine.armed=-1;}
  for(auto it=current.rbegin();it!=current.rend();++it){
   int i=it->index;
   if(!it->type)song.clips.erase(song.clips.begin()+i);
   if(it->type==1){auto id=song.lanes[i].rack->id;
    std::erase_if(song.envelopes,[&](auto& a){return a.rack==id;});
    song.lanes[i]=Lane{};song.lanes[i].kind="strip";song.lanes[i].name=emptyLabel(i);}
   if(it->type==2)song.envelopes.erase(song.envelopes.begin()+i);
  }
  picks.clear();selectedClip=-1;
 }else return;
 sync();changed();
}
void editActions(PopupMenu& m,int type,int index){
 selectItem(type,index);m.addSeparator();m.addItem(701,"Copy");m.addItem(702,"Cut");m.addItem(703,"Paste",canPaste());
 m.addItem(704,"Delete selection");m.addItem(705,"Undo",!past.empty());m.addItem(706,"Redo",!future.empty());
}
void recentProject(File f){
 if(f==File())return;
 recent.removeString(f.getFullPathName(),true);recent.insert(0,f.getFullPathName());
 while(recent.size()>20)recent.remove(recent.size()-1);
 root().getChildFile("recent.txt").replaceWithText(recent.joinIntoString("\n"));tree();
}
double trimDelta(double dx,int x,bool fine){
 if(x>=x1-13)origin+=span()*.022;
 else if(x<=x0+13)origin=jmax(0.,origin-span()*.022);
 double anchor=grabAt+(trimLeft?0:originalLength),at=anchor+dx+origin-resizeOrigin;
 return (fine?at:snapTime(at))-anchor;
}
void resizeInstance(Instance& c,int dx,int x,bool fine=false){
 double delta=trimDelta(dx*span()/(x1-x0),x,fine);
 if(!trimLeft){c.duration=jmax(.001,originalLength+delta);return;}
 delta=jlimit(-grabAt,jmax(0.,originalLength-.001),delta);
 c.start=grabAt+delta;c.duration=originalLength-delta;
 double phase=savedPhase+delta*song.bpm/60.;
 const double loop=jmax(.25,song.period(c.pattern)*song.bpm/60.);
 if(phase<0)phase+=std::ceil(-phase/loop)*loop;
 c.phaseBeats=phase;
}
void resizeAudio(Lane& l,double dx,int x,bool fine){
 const bool rev=l.reverse&&!l.edit.bypass;
 const double speed=l.ratio(),minLen=jmin(originalLength,1./(l.rate*speed));
 double space=jmax(0.,(l.duration()-oldOffset)/speed-originalLength);
 const double delta=trimDelta(dx,x,fine);
 double cut=trimLeft?jlimit(-jmin(grabAt,rev?space:oldOffset/speed),originalLength-minLen,delta)
                    :jlimit(-(rev?oldOffset/speed:space),originalLength-minLen,-delta);
 l.start=grabAt+(trimLeft?cut:0.);
 l.trim=originalLength-cut;
 l.offset=jmax(0.,oldOffset+(trimLeft!=rev?cut*speed:0.));
 l.cutHead=jmax(0.,savedHead+(trimLeft?cut:0.));
 l.cutTail=jmax(0.,savedTail+(trimLeft?0.:cut));
}
