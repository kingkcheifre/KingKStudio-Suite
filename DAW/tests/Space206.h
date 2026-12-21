namespace kks {
inline int space206(){
 auto log=root().getChildFile("Space.txt");log.replaceWithText("");
 int failures=0;
 auto check=[&](bool ok,String name){if(!ok)++failures;log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");};
 {
  Session s;PatternEditor r(s,[]{},[](ValueTree){});r.piano=true;r.setSize(740,460);r.ensure();
  ValueTree ch("Channel");r.channels().addChild(ch,-1,nullptr);r.low=48;r.cols=16;r.snap=true;
  s.addNote(ch,52,1,.5,105);s.addNote(ch,57,1.25,.75,90);
  auto a=ch.getChild(0),b=ch.getChild(1);r.group.add(a);r.group.add(b);
  r.follow(5);check(r.playingNote(a)&&r.playingNote(b),"simultaneous active blocks");
  r.follow(6);check(!r.playingNote(a)&&r.playingNote(b),"exact release boundary");
  r.follow(-1);check(!r.playingNote(b),"stop");
  auto mouse=[&](int x,int start){
   int y=r.py(52)+5;auto t=Time::getCurrentTime();
   return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(x,y),ModifierKeys(ModifierKeys::leftButtonModifier),
       1,0,0,0,0,&r,&r,t,Point<float>(start,y),t,1,x!=start);
  };
  int start=r.px(1)+4,right=r.left()+r.cols*r.width();
  s.undo.clearUndoHistory();r.mouseDown(mouse(start,start));
  for(int i=0;i<20;++i){r.edgeTime-=40;r.mouseDrag(mouse(right+32,start));}
  int first=r.first;double beat=a["beat"];
  r.mouseUp(mouse(right+32,start));
  check(first>12&&beat>4&&beat*4==std::round(beat*4)&&double(b["beat"])==beat+.25&&double(a["length"])==.5&&int(b["velocity"])==90&&ch.getNumChildren()==2&&!r.drag,"forward grouped snapped drag and release");
  s.undo.undo();check(double(a["beat"])==1&&double(b["beat"])==1.25,"drag undo");
  s.undo.redo();check(double(a["beat"])==beat,"drag redo");
  r.first=int(beat*4)-5;start=r.px(beat)+6;r.mouseDown(mouse(start,start));
  for(int i=0;i<10;++i){r.edgeTime-=42;r.mouseDrag(mouse(0,start));}r.mouseUp(mouse(0,start));
  check(double(a["beat"])<beat&&r.first<first&&double(b["beat"])==double(a["beat"])+.25,"backward grouped drag");
  r.first=int(double(a["beat"])*4);start=r.px(double(a["beat"])+.5)-1;r.mouseDown(mouse(start,start));
  for(int i=0;i<26;++i){r.edgeTime-=40;r.mouseDrag(mouse(right,start));}
  r.mouseUp(mouse(right,start));check(double(a["length"])>6&&int(a["velocity"])==105,"scroll resize");
  r.audition(61);check(r.sounding==61,"mouse preview");r.audition(-1);
  auto engine=std::make_unique<Engine>();
  auto send=[&](MidiMessage m){engine->handleIncomingMidiMessage(nullptr,m);};
  send(MidiMessage::noteOn(1,61,uint8(100)));send(MidiMessage::noteOn(2,61,uint8(100)));
  send(MidiMessage::noteOff(1,61));engine->pianoKey(60,true,Lane{},-1);
  check(!engine->lights[1].on[61]&&engine->lights[2].on[61]&&engine->lights[0].on[60],"external channels + virtual keyboard");
  send(MidiMessage::controllerEvent(2,64,127));send(MidiMessage::noteOff(2,61));
  check(engine->lights[2].on[61],"live MIDI sustain");
  send(MidiMessage::allNotesOff(2));
  check(!engine->lights[2].on.any()&&!engine->lights[0].on.any(),"panic clears notes");
  Engine::Lights l;l.note(60,true);l.note(60,true);l.note(60,false);l.note(64,true);
  check(l.on.count()==2,"overlap + chord");l.pedal(true);l.note(60,false);l.note(64,false);
  check(l.on.count()==2,"sustain");l.pedal(false);check(l.on.none(),"pedal up");
 }
 constexpr int sr=44100,n=512;
 MidiBuffer midi;
 Library lib;Song song;song.lanes.emplace_back();
 auto add=[&](bool delay){auto f=std::make_shared<Slot>();f->desc=SpaceFX::describe(delay);check(f->load(sr),"native "+f->desc.name);return f;};
 for(bool delay:{false,true}){
  auto f=add(delay);auto& p=*f->space;String name=p.getName();
  auto set=[&](int ix,float v){auto* q=p.params[ix];q->setValueNotifyingHost(q->convertTo0to1(v));};
  {std::unique_ptr<AudioProcessorEditor> view(p.createEditorIfNeeded());check(view&&view->getWidth()>=570,name+" native editor construction");}
  p.factory(1);auto xml=p.snapshot();File file=log.getSiblingFile(name+".kcp");xml.writeTo(file);
  auto saved=XmlDocument::parse(file);p.factory(0);
  check(saved&&p.restore(*saved)&&p.value(p.Mode)==1,name+" preset XML");
  if(delay){
    f->clock.update(0,sr,120,true);check(std::abs(p.milliseconds()-375)<.01,"dotted eighth");
    set(p.Division,8);f->clock.update(0,sr,60,true);check(std::abs(p.milliseconds()-333.333)<.01,"tempo and triplets");
    set(p.Sync,0);set(p.TimeMs,50);set(p.Depth,60);
  }
  set(p.Mix,100);
  for(int c:{1,2}){
    auto layout=p.getBusesLayout();layout.inputBuses.getReference(0)=layout.outputBuses.getReference(0)=AudioChannelSet::canonicalChannelSet(c);
    check(p.setBusesLayout(layout),name+" channels "+String(c));p.prepareToPlay(sr,n);
    Buffer b(c,n);float peak=0,tail=0;int onset=-1;double energy=0;
    for(int j=0;j<2400;++j){
      b.clear();if(!j)b.setSample(0,0,.8f);p.processBlock(b,midi);
      float v=b.getMagnitude(0,n);peak=jmax(v,peak);energy+=v*v;
      if(j>6)tail=jmax(tail,v);
      if(onset<0&&v>.00001f)for(int i=0;i<n;++i)if(std::abs(b.getSample(0,i))>.00001f){onset=j*n+i;break;}
      if(!p.awake)break;
    }
    check(peak>.00001&&tail>.000001&&std::isfinite(energy)&&!p.awake&&(!delay||std::abs(onset-2205)<=1),
          name+" tail and sleep peak "+String(peak,6)+" onset "+String(onset));
    b.clear();b.setSample(0,0,.6f);p.processBlock(b,midi);check(p.awake,name+" wake");
    p.reset();set(p.Bypass,1);b.clear();b.setSample(0,4,.33f);p.processBlock(b,midi);
    check(b.getSample(0,4)==.33f,name+" bypass");p.reset();set(p.Bypass,0);
  }
  auto d=description(standard(name));Slot host;host.desc=d;
  bool loaded=d.name==name&&host.load(sr);
  check(loaded,name+" VST3 scan and instantiate "+host.error);
  if(loaded){
    Buffer b(2,n);float wet=0;
    for(int j=0;j<90;++j){b.clear();if(!j)b.setSample(0,0,1);host.plugin->processBlock(b,midi);if(j)wet=jmax(wet,b.getMagnitude(0,n));}
    host.save();check(host.state.getSize()&&wet>1.e-6f&&host.plugin->getParameters().size()>=10,name+" VST3 wet signal/state "+String(wet,6));
  }
  set(p.Mix,65);set(p.Level,-3);
  (delay?song.masterSpace:song.lanes[0].rack)->slots.push_back(f);
 }
 auto file=log.getSiblingFile("Space.kks");Song restored;
 Envelope a;a.kind=3;a.rack="MASTER";a.plugin=song.masterSpace->slots.front()->token;a.parameter="mix";a.start=0;a.duration=.1;a.points={{0,.8},{1,.8}};song.envelopes.push_back(a);
 bool ok=lib.save(song,file)&&lib.load(file,restored)&&restored.masterSpace->slots.size()==1&&restored.lanes.size()==1&&restored.lanes[0].rack->slots.size()==1;
 check(ok,"master and channel rack recall");
 if(ok){
   auto f=restored.lanes[0].rack->slots.front(),m=restored.masterSpace->slots.front();
   check(f->load(sr)&&f->space&&m->space&&std::abs(f->space->value(SpaceFX::Level)+3)<.01&&std::abs(m->space->value(SpaceFX::Mix)-65)<.01,"effect parameters");
   MixGraph g;g.build(restored,lib);g.prepare(sr);
   Buffer b(2,n),impulse(2,n);impulse.clear();impulse.setSample(0,0,.65f);
   g.render(b,0,sr,120,n,true,-1,nullptr,nullptr,false,-1,-1,nullptr,&impulse,0);
   check(g.spaceTail&&std::abs(m->space->value(SpaceFX::Mix)-80)<.01,"master automation");
   g.releaseAutomation();check(std::abs(m->space->value(SpaceFX::Mix)-65)<.01,"automation release");
   float tail=0;for(int i=0;i<60;++i){g.render(b,.3,sr,120,n,false,-1,nullptr,nullptr,false);tail=jmax(tail,b.getMagnitude(0,n));}
   check(tail>1.e-6f,"stopped transport native rack tail "+String(tail,6));
 }
 for(int count:{1,2,8}){
   std::vector<std::unique_ptr<SpaceFX>> fx;
   for(int i=0;i<(count==8?8:1);++i){auto& p=fx.emplace_back(std::make_unique<SpaceFX>(count==2||(i%2)));p->prepareToPlay(sr,n);}
   Buffer b(2,n);
   for(bool active:{false,true}){
     double begin=Time::getMillisecondCounterHiRes();int missed=0;
     for(int j=0;j<600;++j){
       double t=Time::getMillisecondCounterHiRes();b.clear();if(active)b.setSample(0,j%n,.25f);
       for(auto& p:fx)p->processBlock(b,midi);
       if(Time::getMillisecondCounterHiRes()-t>1000.*n/sr)++missed;
     }
     double cpu=(Time::getMillisecondCounterHiRes()-begin)*sr/(10.*n*600);
     check(!missed,String(count==1?"Verb":count==2?"Delay":"4+4")+(active?" active ":" idle ")+String(cpu,4)+"% missed "+String(missed));
   }
 }
 return failures;
}
}
