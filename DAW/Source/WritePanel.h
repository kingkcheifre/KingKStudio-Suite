struct WritePanel final:Component,Timer {
  Desk& desk;Envelope env;ValueControl control;TextButton keep{"Keep take"},cancel{"Cancel"};
  double start=0,last=0;bool playing=false;int laneIndex=0;std::vector<Point<double>> take;
  AudioProcessorParameter* hosted=nullptr;float before=0;
  WritePanel(Desk& d,int i,Envelope e,AudioProcessorParameter* param):desk(d),env(e),laneIndex(i),hosted(param){
    setSize(550,158);setOpaque(true);
    control.parameter(e.name," %");addAndMakeVisible(control);control.setBounds(18,50,512,38);control.setRange(0,100,.01);control.setTextValueSuffix("%");
    before=float(e.points.front().y);control.setValue(before*100,dontSendNotification);
    addAndMakeVisible(keep);addAndMakeVisible(cancel);keep.setBounds(275,101,129,33);cancel.setBounds(412,101,118,33);
    keep.onClick=[this]{finish(true);};cancel.onClick=[this]{finish(false);};control.onValueChange=[this]{sample();};
    playing=d.engine.playing;start=env.start;last=start;take.push_back({0,before});
    auto preview=d.song;preview.loop=preview.rangeOnly=false;preview.envelopes.push_back(env);
    d.auditionMix(preview,start);startTimerHz(60);
  }
  void paint(Graphics& g)override{
    Suite::Style::finish(g,getLocalBounds().toFloat(),KksTheme::workspace(Colour(0xff232832)),6);
    g.setColour(desk.skin.accent);g.setFont(desk.skin.font(17,true));g.drawFittedText(env.name,18,12,512,30,Justification::centredLeft,1);
    g.setColour(KksTheme::workspace(Colours::white));g.setFont(desk.skin.font(15));g.drawText("WRITE    "+String(last-start,2)+" s   /   "+String(int(take.size()))+" points",18,99,245,35,Justification::centredLeft);
  }
  void sample(){
    double t=desk.engine.cursor.load();if(t<last)return;last=t;
    double v=control.getValue()*.01;
    if(std::abs(v-take.back().y)<.00001)return;
    if(t-start<=take.back().x+.00001)take.back().y=v;
    else {if(t-start-take.back().x>.04)take.push_back({t-start-.016,take.back().y});take.push_back({t-start,v});}
    const ScopedLock lock(desk.engine.devices.getAudioCallbackLock());
    auto& graph=desk.engine.graph;
    if(laneIndex>=int(graph.channels.size()))return;
    auto& curves=laneIndex<0?graph.masterCurves:graph.channels[laneIndex]->curves;
    if(!curves.empty())for(auto& pt:curves.back().points)pt.y=v;
  }
  void timerCallback()override{sample();repaint();}
  void finish(bool commit){
    stopTimer();sample();auto& d=desk;d.engine.play(false);d.publish();if(hosted)hosted->setValueNotifyingHost(before);
    exitModalState(0);setVisible(false);
    if(commit){
      env.duration=jmax(.01,last-start);
      for(auto& pt:take)pt.x/=env.duration;
      if(take.back().x<1)take.push_back({1,take.back().y});
      env.points=take;d.addAutomation(env);
    }
    d.engine.seek(start);if(playing)d.engine.play(true);
  }
};
std::unique_ptr<WritePanel> writer;
void addAutomation(Envelope a){
  remember();a.row=song.nextRow();
  for(auto& c:song.clips)a.row=jmax(a.row,c.track+1);
  for(auto& e:song.envelopes)a.row=jmax(a.row,e.row+1);
  a.row=jmin(511,a.row);first=jmax(0,a.row-1);origin=a.start;
  song.envelopes.push_back(a);changed();openView(0);
}
void automationMenu(int i,bool write){
  if(job||recording()||i>=int(song.lanes.size()))return;
  if(patternMode)setMode(false);
  PopupMenu m,comp;struct Target{Envelope a;AudioProcessorParameter* param;};std::vector<Target> list;
  auto add=[&](PopupMenu& sub,int type,String name,double v,int native=-1,Slot* fx=nullptr,HostedAudioProcessorParameter* param=nullptr){
    Envelope a;a.kind=type;bindCurve(a,i);a.native=native;a.name=(i<0?String("Master"):song.lanes[i].name)+" / "+name;
    if(fx){a.plugin=fx->token;a.parameter=param->getParameterID();}
    a.start=engine.cursor>=song.end()?0:engine.cursor.load();a.duration=write?jmax(.01,song.end()-a.start):960./song.bpm;
    a.points={{0,v},{1,v}};list.push_back({a,param});sub.addItem(int(list.size()),name);
  };
  add(m,0,"Volume",.5);add(m,1,"Pan",.5);
  if(i>=0)add(m,6,"Pitch",.5);
  auto& cfg=i<0?song.comp:song.lanes[i].comp;
  for(int j=0;j<Comp::Count;j++){auto s=Comp::spec[j];add(comp,2,"Compressor / "+String(s.label),(cfg.v[j]-s.low)/(s.high-s.low),j);}
  m.addSubMenu("Crown Compressor",comp);
  for(auto& fx:(i>=0?song.lanes[i].rack:song.masterSpace)->slots)if(auto* plug=fx->plugin.get()){
    PopupMenu options;
    for(int j=0;j<plug->getParameters().size();j++){
      auto* p=plug->getHostedParameter(j);if(!p||!p->isAutomatable()||p->isMetaParameter()||p->getParameterID().isEmpty())continue;
      add(options,3,p->getName(52),p->getValue(),-1,fx.get(),p);
    }
    m.addSubMenu(fx->desc.name,options);
  }
  menu(m,[this,i,write,list](int n){
    if(!isPositiveAndBelow(n-1,int(list.size())))return;
    auto x=list[n-1];
    if(i>=0&&number(x.a.rack)!=i+1)return;
    if(!write){addAutomation(x.a);return;}
    if(song.end()<=0){message="Add music before writing automation";return;}
    writer=std::make_unique<WritePanel>(*this,i,x.a,x.param);addAndMakeVisible(*writer);
    writer->centreWithSize(550,158);writer->enterModalState(true);
  });
}
