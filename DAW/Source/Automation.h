// Desk methods. The rack UUID is stable when playlist rows move.
int automationDrag=-1,automationPoint=-1;
double automationStart=0;
void bindCurve(Envelope& a,int dest){
  a.rack=dest<0?String("MASTER"):song.lanes[dest].rack->id;
  if(a.kind==2&&isPositiveAndBelow(a.native,int(Comp::Count))){a.name=(dest<0?String("Master"):song.lanes[dest].name)+" / Compressor / "+Comp::spec[a.native].label;return;}
  a.name=(dest<0?String("Master"):String(dest+1)+" / "+song.lanes[dest].name)+(a.kind?" / Pan":" / Volume");
}
void makeCurve(int dest,int kind){
  if(recording()||dest>=int(song.lanes.size()))return;
  remember();Envelope a;a.kind=kind;bindCurve(a,dest);
  a.start=engine.cursor.load();a.duration=960./song.bpm;
  a.row=song.nextRow();
  for(auto& c:song.clips)a.row=jmax(a.row,c.track+1);
  for(auto& e:song.envelopes)a.row=jmax(a.row,e.row+1);
  a.row=jmin(511,a.row);first=jmax(0,a.row-1);origin=a.start;
  song.envelopes.push_back(a);changed();openView(0);
}
void curveMenu(int ix){
  auto& a=song.envelopes[ix];PopupMenu m,targets;
  m.addItem(1,"Mute",true,a.mute);m.addItem(2,"Duplicate independently");
  m.addItem(3,"Invert");m.addItem(4,"Reset");m.addItem(5,"Delete");
  for(int k=0;k<3;k++)m.addItem(6+k,StringArray{"Linear","Smooth","Stepped"}[k],true,a.curve==k);
  targets.addItem(100,"0   Master",true,a.rack=="MASTER");
  int id=101;for(auto& l:song.lanes){targets.addItem(id,String(id-100)+"   "+l.name,true,l.rack->id==a.rack);id++;}
  if(a.kind<3)m.addSubMenu("Mixer destination",targets);editActions(m,2,ix);
  menu(m,[this,ix](int op){
    if(op>=700){arrangeCommand(op);return;}
    if(!op||!isPositiveAndBelow(ix,int(song.envelopes.size())))return;
    remember();auto& e=song.envelopes[ix];
    if(op==1)e.mute=!e.mute;
    if(op==3)for(auto& p:e.points)p.y=1-p.y;
    if(op==4)e.points={{0,.5},{1,.5}};
    if(op>=6&&op<=8)e.curve=op-6;
    if(op>=100&&op-101<int(song.lanes.size()))bindCurve(e,op-101);
    if(op==2){auto copy=e;copy.start+=copy.duration;song.envelopes.push_back(copy);}
    if(op==5)song.envelopes.erase(song.envelopes.begin()+ix);
    changed();
  });
}
int curveY(int rowIndex){
  int y=top;for(int k=first;k<rowIndex;k++)y+=heightOf(k);return y;
}
double curveX(double t){return x0+(t-origin)*(x1-x0)/span();}
void paintCurves(Graphics& g){
  Graphics::ScopedSaveState state(g);
  g.reduceClipRegion(x0,top,x1-x0,arrFloor()-top);
  for(auto& e:song.envelopes){
    if(e.row<first)continue;
    int y=curveY(e.row),h=heightOf(e.row),x=int(curveX(e.start)),end=int(curveX(e.start+e.duration));
    if(y>=arrFloor()||end<=x0||x>=x1)continue;
    auto col=e.mute?dim:e.kind?Colour(0xff6bb3ff):Colour(0xff69dfab);
    Graphics::ScopedSaveState clip(g);g.reduceClipRegion(x,y,jmax(1,end-x),h);
    g.setColour(col.darker(2.65f));g.fillRect(x,y+1,end-x,h-2);
    g.setColour(col.darker(.98f));g.fillRect(x,y+1,end-x,16);
    g.setColour(ink);g.fillPath(clipArrow(x,y));g.setFont(skin.font(12,true));
    g.drawText("AUTO  /  "+e.name,x+18,y+1,jmax(1,end-x-19),16,Justification::centredLeft);
    auto py=[&](double v){return float(y+h-4-v*jmax(1,h-25));};
    Path path;g.setColour(col);
    for(int j=jmax(x,x0);j<=jmin(end,x1);++j){
      float v=py(e.value(secondsAt(j)));
      if(j==jmax(x,x0))path.startNewSubPath(float(j),v);else path.lineTo(float(j),v);
    }
    g.strokePath(path,PathStrokeType(1.6f));
    for(auto p:e.points)g.fillEllipse(float(curveX(e.start+p.x*e.duration))-3,py(p.y)-3,6,6);
  }
}
bool curveDown(const MouseEvent& e,int rowIndex,double at){
  if(rowIndex<0||e.x<x0)return false;
  for(int i=int(song.envelopes.size());--i>=0;){
    auto& a=song.envelopes[i];
    if(a.row!=rowIndex||at<a.start||at>a.start+a.duration)continue;
    int y=curveY(rowIndex);
    if(e.y<y+18&&(e.x<curveX(a.start)+18||e.mods.isRightButtonDown())){curveMenu(i);return true;}
    remember();automationDrag=i;automationStart=a.start;
    if(e.y<y+18){automationPoint=curveX(a.start+a.duration)-e.x<8?-2:-1;return true;}
    double t=(at-a.start)/a.duration;
    auto& p=a.points;
    int idx=0;
    for(int k=1;k<int(p.size());k++)if(std::abs(p[k].x-t)<std::abs(p[idx].x-t))idx=k;
    bool near=std::abs(curveX(a.start+p[idx].x*a.duration)-e.x)<7;
    if(e.mods.isRightButtonDown()){
      if(near&&idx>0&&idx+1<int(p.size()))p.erase(p.begin()+idx);
      automationDrag=-1;changed();return true;
    }
    if(!near){
      auto it=std::lower_bound(p.begin(),p.end(),t,[](auto pt,double x){return pt.x<x;});
      idx=int(it-p.begin());p.insert(it,{t,.5});
    }
    automationPoint=idx;moveCurve(e);return true;
  }
  return false;
}
void moveCurve(const MouseEvent& e){
  if(!isPositiveAndBelow(automationDrag,int(song.envelopes.size())))return;
  auto& a=song.envelopes[automationDrag];double step=15./song.bpm;
  auto grid=[&](double x){return e.mods.isAltDown()?x:std::round(x/step)*step;};
  if(automationPoint==-1){
    a.start=jmax(0.,grid(automationStart+e.getDistanceFromDragStartX()*span()/(x1-x0)));
    int r=laneAt(e.y);if(r>=0)a.row=r;
  }else if(automationPoint==-2)a.duration=jmax(step,grid(secondsAt(e.x)-a.start));
  else if(isPositiveAndBelow(automationPoint,int(a.points.size()))){
    auto& p=a.points[automationPoint];
    if(automationPoint>0&&automationPoint+1<int(a.points.size())){
      double lo=a.points[automationPoint-1].x+.000001,hi=a.points[automationPoint+1].x-.000001;
      if(lo<hi)p.x=jlimit(lo,hi,grid(secondsAt(e.x)-a.start)/a.duration);
    }
    auto h=heightOf(a.row);p.y=jlimit(0.,1.,double(curveY(a.row)+h-4-e.y)/jmax(1,h-25));
    message=a.name+"   "+String((a.kind>=2?p.y:a.kind?p.y*2-1:p.y*2)*100,1)+"%";
  }
  repaint();
}
