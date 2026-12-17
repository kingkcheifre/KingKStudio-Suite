// Included in Desk. Times are seconds except for the MIDI source phase.
void chopMenu(PopupMenu& menu) {
  PopupMenu choices;
  int id=600;
  for(auto name:{"Even Chop","Syncopated Chop","Stutter Chop","Mixed Chop"})
    choices.addItem(id++,name);
  menu.addSubMenu("Chop",choices);
}
void chop(bool audio,int index,int style) {
  if (recording()||job||style<0||style>=4) return;
  if (audio ? !isPositiveAndBelow(index,int(song.lanes.size()))||!song.lanes[index].data
            : !isPositiveAndBelow(index,int(song.clips.size()))) return;
  const double length=audio?song.lanes[index].length():song.length(song.clips[index]);
  if(length<.002) return;
  // One bar of sixteenths. Short clips get a finer binary grid.
  static constexpr int steps[][8]={{4,4,4,4},{3,3,2,3,3,2},{1,1,1,1,1,1,1,1},{4,1,1,2,3,1,4}};
  static constexpr int counts[]={4,6,8,7};
  double unit=15./song.bpm;
  while(unit*steps[style][0]>=length-.000001)unit*=.5;
  if(unit<.001)unit=length/(2*steps[style][0]);
  std::vector<double> edges{0};
  for(int i=0,ticks=0;;++i){
    ticks+=steps[style][i%counts[style]];
    const double edge=ticks*unit;
    if(edge>=length-.000001)break;
    if(edges.size()>=(audio?512u:10000u)){
      message="Chop exceeds clip capacity. Split into shorter sections first.";return;
    }
    edges.push_back(edge);
  }
  if(edges.size()<2 || (!audio && song.clips.size()+edges.size()-1>10000))return;
  edges.push_back(length);
  remember();picks.clear();
  if(audio){
    const Lane src=song.lanes[index];
    for(size_t i=0;i+1<edges.size();++i){
      Lane part=src;
      double before=edges[i], after=length-edges[i+1];
      part.start=src.start+before;
      part.trim=edges[i+1]-before;
      part.offset+=(src.reverse&&!src.edit.bypass?after:before)*src.ratio();
      part.cutHead+=before;part.cutTail+=after;
      part.fadeLead+=before;part.fadeTrail+=after;
      if(part.fadeLead>=part.fadeIn)part.fadeIn=part.fadeLead=0;
      if(part.fadeTrail>=part.fadeOut)part.fadeOut=part.fadeTrail=0;
      if(i==0)song.lanes[index]=std::move(part);
      else { copyAudioRack(part);song.lanes.push_back(std::move(part)); }
    }
    chosen=index;selectedClip=-1;audioSource=song.lanes[index].rack->id;
    audioView.pull();
  }else{
    auto original=song.clips[index];
    if(original.cutGroup.isEmpty())original.cutGroup=Uuid().toString();
    std::vector<Instance> slices;
    for(size_t i=0;i+1<edges.size();++i){
      auto part=original;
      part.start+=edges[i];part.duration=edges[i+1]-edges[i];
      part.phaseBeats+=edges[i]*song.bpm/60.;
      slices.push_back(part);
    }
    song.clips.erase(song.clips.begin()+index);
    song.clips.insert(song.clips.begin()+index,slices.begin(),slices.end());
    selectedClip=index;placement=song.clips[index];audioSource.clear();
  }
  changed();
}
void copyAudioRack(Lane& copy){
  if(copy.rack->slots.empty()&&!copy.rack->split)copy.rack=std::make_shared<Rack>();
  else cloneRack(copy);
}
Instance placement;
int brushSource=-1,brushRow=0,brushLeft=0,brushRight=0;
double brushOrigin=0,brushStride=0;
void paintCell(int cell){
  const double start=brushOrigin+cell*brushStride;
  if(start<-.00000001)return;
  if(brushSource==-2){
    if(song.clips.size()>=10000)return;
    const double length=song.length(placement);
    for(auto& c:song.clips)
      if(c.track==brushRow && start<c.start+song.length(c)-1.e-8 && c.start<start+length-1.e-8)return;
    if(!moved){remember();moved=true;}
    auto copy=placement;
    copy.start=jmax(0.,start);copy.track=brushRow;
    song.clips.push_back(copy);
    selectedClip=int(song.clips.size())-1;
    return;
  }
  auto& src=song.lanes[brushSource];
  for(auto& l:song.lanes)
    if(l.playlistRow==brushRow&&l.data&&start<l.start+l.length()-1.e-8&&l.start<start+src.length()-1.e-8)return;
  if(!moved){remember();moved=true;}
  Lane copy=src;copy.start=jmax(0.,start);copy.playlistRow=brushRow;
  copyAudioRack(copy);
  song.lanes.push_back(std::move(copy));
}
void beginPaint(int src,int line,double start){
  if(src<0){
    if(placement.pattern.isEmpty()||!song.patterns.getChildWithProperty("id",placement.pattern).isValid()){
      placement={};placement.pattern=beat.pattern["id"].toString();
    }
    if(placement.pattern.isEmpty())return;
    src=-2;
  }
  double len=src==-2?song.length(placement):song.lanes[src].length(),grid=15./song.bpm;
  if(len<=0)return;
  dragSpan=span();brushSource=src;brushOrigin=start;brushRow=line;
  brushStride=beat.snap?jmax(1.,std::ceil(len/grid-1.e-8))*grid:len;
  brushLeft=brushRight=0;
  paintCell(0);repaint();
}
void extendPaint(double at){
  int cell=jlimit(-4096,4096,int(std::floor((at-brushOrigin)/brushStride+1.e-8)));
  while(cell>brushRight)paintCell(++brushRight);
  while(cell<brushLeft)paintCell(--brushLeft);
  repaint();
}
int fadeDrag=-1;
bool fadeRight=false;
double fadeOrigin=0;
int fadeHandle(const Lane& l,bool right) const{
  double duration=right?l.fadeOut-l.fadeTrail:l.fadeIn-l.fadeLead;
  double t=jlimit(0.,l.length(),duration);
  return roundToInt(x0+(l.start+(right?l.length()-t:t)-origin)*(x1-x0)/span());
}
int fadeHit(const Lane& l,int x,int dy) const{
  if(!l.data||l.edit.bypass||dy<18||dy>28||l.length()*(x1-x0)/span()<14)return 0;
  int a=fadeHandle(l,false),b=fadeHandle(l,true);
  // The title row remains dedicated to the clip menu and the body to move/resize.
  if(jmin(std::abs(x-a),std::abs(x-b))>5)return 0;
  return a==b?(x<=a?1:2):(std::abs(x-a)<std::abs(x-b)?1:2);
}
void drawFades(Graphics& g,const Lane& l,int x,int end,int y,int h,Colour accent){
  if(l.edit.bypass)return;
  g.setColour(accent);
  if(l.fadeIn||l.fadeOut){
    Path path;
    for(int px=x;px<=end;++px){
      double t=jlimit(0.,l.length(),secondsAt(px)-l.start);
      float yy=float(y+h-6-(h-29)*l.envelope(t));
      if(px==x)path.startNewSubPath(float(px),yy);else path.lineTo(float(px),yy);
    }
    g.strokePath(path,PathStrokeType(1.35f));
  }
  if(l.length()*(x1-x0)/span()<14)return;
  for(bool right:{false,true}){
    int px=fadeHandle(l,right);
    if(px<x-1||px>end+1)continue;
    px=jlimit(x+4,end-4,px);
    g.setColour(Colours::black);g.fillRect(px-4,y+19,8,8);
    g.setColour(accent);g.fillRect(px-3,y+20,6,6);
  }
}
