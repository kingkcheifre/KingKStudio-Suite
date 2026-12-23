// Desk methods. The rack UUID is stable when playlist rows move.
int automationDrag=-1,automationPoint=-1;
double automationStart=0;
void bindCurve(Envelope& a,int dest){
  if(a.kind==5){a.rack="TEMPO";a.name="Project / Tempo";return;}
  a.rack=dest<0?String("MASTER"):song.lanes[dest].rack->id;
  if(a.kind==2&&isPositiveAndBelow(a.native,int(Comp::Count))){a.name=(dest<0?String("Master"):song.lanes[dest].name)+" / Compressor / "+Comp::spec[a.native].label;return;}
  a.name=(dest<0?String("Master"):String(dest+1)+" / "+song.lanes[dest].name)+(a.kind==6?" / Pitch":a.kind==1?" / Pan":" / Volume");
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
// Audio clips expose their own pre-insert gain; patterns expose their
// instrument channel volume because a pattern instance has no audio gain.
bool createClipAutomation(bool audio,int index,int target=-1,bool pitch=false){
  if(recording()||job)return false;
  double start=0,duration=0;int row=-1;
  if(audio){
    if(!isPositiveAndBelow(index,int(song.lanes.size()))||!song.lanes[index].data)return false;
    auto& l=song.lanes[index];target=index;start=l.start;duration=l.length();row=l.playlistRow;
  }else{
    if(!isPositiveAndBelow(index,int(song.clips.size())))return false;
    auto& c=song.clips[index];auto sources=clipSources(false,index);
    if(sources.empty()){message="Assign an instrument to the pattern first.";return false;}
    if(target<0)target=sources.front();
    if(std::find(sources.begin(),sources.end(),target)==sources.end())return false;
    start=c.start;duration=song.length(c);row=c.track;
  }
  if(!isPositiveAndBelow(target,int(song.lanes.size()))||duration<.001)return false;
  auto occupied=[&](int r){
    for(auto& c:song.clips)if(c.track==r)return true;
    for(auto& l:song.lanes)if(l.data&&l.playlistRow==r)return true;
    for(auto& a:song.envelopes)if(a.row==r)return true;
    return false;
  };
  int next=jmax(0,row+1);while(next<512&&occupied(next))++next;
  if(next>=512){message="No free Playlist track for automation.";return false;}
  remember();Envelope a;a.start=start;a.duration=duration;a.row=next;a.kind=pitch?6:audio?4:0;
  bindCurve(a,target);
  if(audio&&!pitch){
    a.name=song.lanes[target].name+" / Clip volume";
    double value=jlimit(0.,1.,(song.lanes[target].clipGain+60.)/84.);
    a.points={{0,value},{1,value}};
  }
  song.envelopes.push_back(a);
  first=jmax(0,next-1);origin=start;changed();openView(0);return true;
}
void clipAutomationMenu(PopupMenu& m,bool audio,int index){
  auto sources=clipSources(audio,index);
  if(audio)m.addItem(40,"Create Pitch Automation",!sources.empty());
  else if(!sources.empty()){
    PopupMenu pitch;
    for(int i:sources)pitch.addItem(31000+i,song.lanes[i].name+" / Pitch");
    m.addSubMenu("Create Pitch Automation",pitch);
  }
  if(sources.size()<=1){m.addItem(31,"Create Automation Clip",!sources.empty());return;}
  PopupMenu choices;
  for(int i:sources)choices.addItem(30000+i,song.lanes[i].name+" / Volume");
  m.addSubMenu("Create Automation Clip",choices);
}
struct CurveTarget { Envelope target; String label; };
std::vector<CurveTarget> curveTargets(){
  std::vector<CurveTarget> out;
  for(int i=-1;i<int(song.lanes.size());++i){
    String channel=i<0?"Master":String(i+1)+"  "+song.lanes[i].name;
    auto add=[&](int kind,String label,int native=-1,Slot* fx=nullptr,HostedAudioProcessorParameter* p=nullptr){
      Envelope a;a.kind=kind;bindCurve(a,i);a.native=native;
      a.name=channel+" / "+label;
      if(fx&&p){a.plugin=fx->token;a.parameter=p->getParameterID();}
      out.push_back({a,a.name});
    };
    add(0,"Volume");add(1,"Pan");
    if(i>=0&&song.lanes[i].data)add(4,"Clip volume");
    if(i>=0)add(6,"Pitch");
    for(int j=0;j<Comp::Count;++j)add(2,"Compressor / "+String(Comp::spec[j].label),j);
    for(auto& fx:(i<0?song.masterSpace:song.lanes[i].rack)->slots)if(auto* plug=fx->plugin.get())
      for(int j=0;j<plug->getParameters().size();++j){
        auto* p=plug->getHostedParameter(j);
        if(p&&p->isAutomatable()&&!p->isMetaParameter()&&p->getParameterID().isNotEmpty())
          add(3,fx->desc.name+" / "+p->getName(52),-1,fx.get(),p);
      }
  }
  return out;
}
bool reassignCurve(int index,const Envelope& target){
  if(recording()||job||!isPositiveAndBelow(index,int(song.envelopes.size())))return false;
  if(target.rack!="MASTER"&&number(target.rack)==0)return false;
  remember();auto& e=song.envelopes[index];
  // All curves are normalized. Keep their shape while mapping into the new
  // parameter's own range in the existing automation DSP.
  e.kind=target.kind;e.rack=target.rack;e.name=target.name;e.native=target.native;
  e.plugin=target.plugin;e.parameter=target.parameter;
  changed();return true;
}
void curveMenu(int ix){
  auto& a=song.envelopes[ix];PopupMenu m;
  m.addItem(1,"Mute",true,a.mute);m.addItem(2,"Duplicate independently");
  m.addItem(3,"Invert");m.addItem(4,"Reset");m.addItem(5,"Delete");
  for(int k=0;k<3;k++)m.addItem(6+k,StringArray{"Linear","Smooth","Stepped"}[k],true,a.curve==k);
  auto choices=curveTargets();
  PopupMenu destinations,group;String last,groupName;
  for(int j=0;j<int(choices.size());++j){
    auto& t=choices[j];auto channel=t.target.rack;
    if(channel!=last&&last.isNotEmpty()){destinations.addSubMenu(groupName,group);group=PopupMenu();}
    if(channel!=last){last=channel;int n=number(channel);groupName=n?String(n)+"  "+song.lanes[n-1].name:"Master";}
    group.addItem(40000+j,t.label.fromFirstOccurrenceOf(" / ",false,false),true,
      a.rack==t.target.rack&&a.kind==t.target.kind&&a.native==t.target.native&&a.plugin==t.target.plugin&&a.parameter==t.target.parameter);
  }
  if(last.isNotEmpty())destinations.addSubMenu(groupName,group);
  if(a.kind!=5)m.addSubMenu("Change controlled parameter",destinations);editActions(m,2,ix);
  menu(m,[this,ix,choices](int op){
    if(op>=40000&&op<40000+int(choices.size())){reassignCurve(ix,choices[op-40000].target);return;}
    if(op>=700){arrangeCommand(op);return;}
    if(!op||!isPositiveAndBelow(ix,int(song.envelopes.size())))return;
    remember();auto& e=song.envelopes[ix];
    if(op==1)e.mute=!e.mute;
    if(op==3)for(auto& p:e.points)p.y=1-p.y;
    if(op==4){double v=e.kind==5?jlimit(0.,1.,(song.bpm-30.)/270.):.5;e.points={{0,v},{1,v}};}
    if(op>=6&&op<=8)e.curve=op-6;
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
    if(e.mods.isRightButtonDown()){curveMenu(i);return true;}
    int y=curveY(rowIndex);
    if(e.y<y+18&&(e.x<curveX(a.start)+18||e.mods.isRightButtonDown())){curveMenu(i);return true;}
    remember();automationDrag=i;automationStart=a.start;
    if(e.y<y+18){automationPoint=curveX(a.start+a.duration)-e.x<8?-2:-1;return true;}
    double t=(at-a.start)/a.duration;
    auto& p=a.points;
    int idx=0;
    for(int k=1;k<int(p.size());k++)if(std::abs(p[k].x-t)<std::abs(p[idx].x-t))idx=k;
    bool near=std::abs(curveX(a.start+p[idx].x*a.duration)-e.x)<7;
    double pointY=curveY(a.row)+heightOf(a.row)-4-p[idx].y*jmax(1,heightOf(a.row)-25);
    if(e.getNumberOfClicks()>1&&near&&std::abs(e.y-pointY)<9&&p.size()>2){
      remember();p.erase(p.begin()+idx);automationDrag=-1;changed();return true;
    }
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
    if(a.kind==6)message=a.name+"   "+String((p.y-.5)*48,1)+" st";
    else if(a.kind==5)message=a.name+"   "+String(30+270*p.y,1)+" BPM";
    else message=a.name+"   "+String((a.kind>=2?p.y:a.kind?p.y*2-1:p.y*2)*100,1)+"%";
  }
  repaint();
}
