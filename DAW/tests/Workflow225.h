if(SystemStats::getEnvironmentVariable("KKS_NAV225","")=="1"){
 auto event=[&](int px,int py,int ax,int ay,int mods){
   auto t=Time::getCurrentTime();
   return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(px,py),ModifierKeys(mods),
     1,0,0,0,0,&u,&u,t,Point<float>(ax,ay),t,1,px!=ax||py!=ay);
 };
 int left=ModifierKeys::leftButtonModifier,right=ModifierKeys::rightButtonModifier;
 MouseWheelDetails wheel{};wheel.deltaY=-.5f;
 auto pat=u.beat.pattern;auto ch=u.beat.active();
 ch.removeAllChildren(nullptr);pat.setProperty("steps",1024,nullptr);
 for(int key:{31,54,80})u.bank.addNote(ch,key,1,.25,90);
 u.activatePattern(pat);u.openView(3);
 auto& r=u.roll;r.low=48;r.first=0;r.cols=16;r.ranges();
 int a=r.left()+4,b=r.px(2),cy=r.py(55);
 auto point=[&](int xx,int yy){return event(xx,yy,a,cy,left|ModifierKeys::ctrlModifier);};
 r.mouseDown(point(a,cy));r.mouseDrag(point(b,61));
 for(int n=0;n<18;n++)r.scrollMarquee(r.edgeTime+50);
 test(r.low>48&&r.group.contains(ch.getChild(2))&&r.marquee.getBottom()==r.py(55),"Roll held top selects upper pitch at fixed anchor");
 r.mouseDrag(point(b,r.divider()-3));
 for(int n=0;n<34;n++)r.scrollMarquee(r.edgeTime+50);
 test(r.low<31&&r.group.contains(ch.getChild(0))&&r.group.contains(ch.getChild(1))&&!r.group.contains(ch.getChild(2)),"Roll held bottom extends lower selection");
 auto old=r.low;wheel.deltaY=.5;r.mouseWheelMove(point(b,cy),wheel);
 test(r.low>old&&r.marquee.getY()==r.py(55),"Roll wheel keeps musical origin");
 r.mouseUp(point(b,r.divider()-3));r.saveHighlight(1,3);
 auto clear=event(a,73,a,73,right);r.mouseDown(clear);r.mouseUp(clear);
 test(r.group.isEmpty()&&ch.getNumChildren()==3&&!double(pat["toBeat"]),"empty grid clears only highlights");
 auto rows=r.rows();wheel.deltaY=-.5;
 for(int j=0;j<5;j++)r.mouseWheelMove(mouse(r.left(),45,r.left()),wheel);
 test(r.cols>=512&&r.rows()>rows&&r.rowHeight>=10&&r.first==0,"wide zoom reveals more pitches");
 int pitch=r.low+4,xx=r.px(76),yy=r.py(pitch)+3;
 r.mouseDown(mouse(xx,yy,xx));r.mouseUp(mouse(xx,yy,xx));
 auto added=ch.getChild(3);
 test(int(added["pitch"])==pitch&&double(added["beat"])==76,"dense grid exact time and pitch");
 Image image(Image::ARGB,r.getWidth(),r.getHeight(),true);
 {Graphics g(image);r.paintEntireComponent(g,false);}
 log.appendText("show "+String(int(r.isShowing()))+" y "+String(r.getY())+" cols "+String(r.cols)+" first "+String(r.first)+" pixels "+image.getPixelAt(xx,yy).toString()+" "+image.getPixelAt(xx-6,yy).toString()+"\n");
 test(r.isShowing()&&r.getY()==125&&!r.hitTest(400,10)&&image.getPixelAt(20,10).isTransparent()&&
   image.getPixelAt(20,62).getAlpha()&&image.getPixelAt(xx,yy)!=image.getPixelAt(xx-6,yy),"live Roll paint single toolbar, keys and note pixels");
 auto erase=event(xx,yy,xx,yy,right);r.mouseDown(erase);r.mouseUp(erase);
 test(ch.getNumChildren()==3,"occupied grid right-click retains erase");
 wheel.deltaY=.5;for(int j=0;j<5;j++)r.mouseWheelMove(mouse(r.left(),45,r.left()),wheel);
 test(r.rowHeight==20&&r.cols==16,"zoom round trip");
 u.openView(0);u.first=0;u.origin=0;u.tool=0;u.zoom=4;
 s.clips={{pat["id"].toString(),14,0,8,false}};u.changed();
 int ax=x(.01),ay=u.top+8,bx=x(.6),by=u.arrFloor()-2;
 auto drag=[&](int py){return event(bx,py,ax,ay,left);};
 u.arrDown(mouse(ax,ay,ax));u.arrDrag(drag(by));
 for(int j=0;j<17;j++)u.scrollBox();
 test(u.boxing&&u.first==17&&u.boxStart.y<u.top&&u.picks.size()>=2,"Arrange held bottom keeps offscreen clips");
 u.arrWheel(drag(by),wheel);test(u.first==16,"Arrange wheel during marquee");
 u.arrDrag(drag(u.top+2));for(int j=0;j<20;j++)u.scrollBox();
 test(!u.first&&u.boxStart.y==ay&&u.picks.size()==1&&u.picks.front().row==0,"Arrange reverse to anchor");
 u.arrUp(drag(u.top+2));s.inPoint=.2;s.outPoint=1;s.rangeOnly=true;
 u.selectRange(0,15,0,1);auto rc=event(ax,ay,ax,ay,right);u.arrDown(rc);u.arrUp(rc);
 test(u.picks.empty()&&!s.rangeOnly&&!s.outPoint&&s.clips.size()==1&&s.lanes[1].data,"Arrange blank right-click clears without deletion");
 u.expanded.addIfNotAlreadyThere("Plugin Library");u.expanded.addIfNotAlreadyThere("All instruments");u.expanded.addIfNotAlreadyThere("Factory Instruments");u.expanded.addIfNotAlreadyThere("Crown Strings");
 u.tree();
 for(int i:{0,1}){
   String name=i?"Crown Bass":"Crown Guitar";int patch=kks::patchCount-3+i;
   int entries=0;
   for(auto& item:u.entries)if(item.factory==patch||(item.plugin>=0&&u.legacyStrings(u.catalog[item.plugin])))entries++;
   test(entries==1&&String(kks::patches[patch].name)==name&&u.nativeKey(patch).contains("Virtual"),name+" single browser choice with legacy key");
   u.rackPick(5+i,{},{});
   int ix=u.number(u.beat.active()["instrument"].toString())-1;
   if(ix<0){test(false,name+" missing binding");continue;}
   auto& l=s.lanes[ix];
   test(l.sound.id==patch&&l.rack->slots.empty()&&u.instrument.stringsMode==3+i&&u.instrument.amp.getButtonText()==(i?"KKB Cab":"KKG Amp"),name+" native editor, cab, one generator");
   l.sound.extra=1;l.sound.technique=4;l.sound.drop=2;l.sound.tone=3;l.sound.fretSpan=5;
   l.sound.performance.values[0]=3;
   auto id=l.rack->id;u.instrumentWindow.hide();
   auto file=dir.getChildFile(name+".kks");u.store(file);u.install(false,file);
   auto& cfg=s.lanes[ix].sound;
   test(u.number(id)==ix+1&&cfg.id==patch&&cfg.extra==1&&cfg.drop==2&&cfg.technique==4&&cfg.tone==3&&cfg.fretSpan==5&&cfg.performance.values[0]==3,name+" numeric project ID, tuning and articulation recall");
 }
 auto plugin=kks::description(kks::standard("CrownBass"));
 auto legacy=std::make_shared<kks::Slot>();legacy->desc=plugin;
 if(legacy->load(48000)){
   int ix=u.availableStrip();auto& lane=s.lanes[ix];lane.kind="instrument";lane.rack->slots.push_back(legacy);
   auto param=legacy->plugin->getParameters()[0];param->setValueNotifyingHost(1.f);MidiBuffer notes;out.clear();legacy->plugin->processBlock(out,notes);float value=param->getValue();
   auto file=dir.getChildFile("Hosted.kks");u.store(file);u.install(false,file);
   auto& saved=s.lanes[ix];
   log.appendText("host slots "+String(int(saved.rack->slots.size()))+" expected "+String(value)+" actual "+String(saved.rack->slots.empty()||!saved.rack->slots.front()->plugin?-1.f:saved.rack->slots.front()->plugin->getParameters()[0]->getValue())+" "+u.message+"\n");
   test(value==1.f&&!saved.sound.valid()&&saved.rack->slots.size()==1&&saved.rack->slots.front()->crownStrings()&&saved.rack->slots.front()->plugin&&
    std::abs(saved.rack->slots.front()->plugin->getParameters()[0]->getValue()-value)<.001f,"legacy hosted project preserves single processor and parameter");
 }else test(false,"legacy hosted load");
 setApplicationReturnValue(failures);quit();return;
}