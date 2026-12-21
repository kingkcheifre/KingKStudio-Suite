// Command-only transport fixture, private profile and simulated device.
{
 auto& r=u.roll;
 auto close=[](double a,double b){return std::abs(a-b)<1.e-6;};
 auto space=[&]{u.keyPressed(KeyPress(KeyPress::spaceKey));};
 auto pump=[&](int blocks){
   float peak=0;
   for(int i=0;i<blocks;++i){
     e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});
     peak=jmax(peak,out.getMagnitude(0,480));
   }
   return peak;
 };
 auto p=u.beat.pattern;auto id=p["id"].toString();
 p.setProperty("steps",64,nullptr);
 auto channel=u.beat.active();u.bank.addNote(channel,60,1,2,91);
 s.clips={{id,1,2,8,false},{id,2,14,6,false,2}};
 u.activatePattern(p);u.selectedClip=1;s.loop=false;u.changed();u.grabKeyboardFocus();
 r.setSize(736,480);r.first=8;r.low=44;r.cols=16;r.ranges();
 auto ruler=[&](int start,int finish){
   auto px=[&](int step){return r.left()+(step-r.first)*r.width();};
   r.mouseDown(mouse(px(start),45,px(start)));
   if(start!=finish)r.mouseDrag(mouse(px(finish),45,px(start)));
   r.mouseUp(mouse(px(finish),45,px(start)));
 };
 auto before=p.createCopy();ruler(12,12);
 test(close(e.cursor,14.5)&&close(r.playColumn,12)&&!r.cursorRunning&&r.first==8&&p.isEquivalentTo(before),"stopped ruler phase and selected instance without edits");
 u.origin=13;u.first=1;space();pump(4);
 test(e.playing&&close(e.cursor,14.54),"Song starts from selection");
 ruler(16,16);test(e.playing&&close(e.cursor,15)&&close(r.playColumn,16),"playing ruler seek");
 pump(3);u.pauseNow();double stop=e.cursor.load();pump(5);
 test(!e.playing&&u.paused&&close(stop,15.03)&&close(e.cursor,stop)&&!r.cursorRunning,"Pause holds exact position");
 space();test(e.playing&&close(stop,e.cursor)&&u.first==1&&u.origin==13&&r.first==8&&r.low==44,"resume preserves both viewports");
 test(!u.canDeletePattern(p),"deletion blocked during playback");
 space();test(!e.playing&&!u.paused&&close(e.cursor,15)&&u.origin==13&&r.first==8&&u.zoom==4,"Space stops without scrolling");
 space();pump(4);space();test(close(e.cursor,15),"repeated Space returns to moving ruler selection");
 u.stop.onClick();test(e.cursor==0&&r.first==8&&u.origin==13,"physical stop after Space");
 u.seekPosition(5.25);u.play.onClick();pump(3);u.stop.onClick();
 test(!e.playing&&close(e.cursor,5.25),"Arrange Stop returns to start");
 u.stop.onClick();test(e.cursor==0&&!u.paused,"second Stop rewinds");
 u.setMode(true);r.first=8;ruler(14,14);space();pump(5);u.pauseNow();
 test(!e.playing&&close(e.cursor,1.8)&&close(r.playColumn,14.4),"Pattern independent position");
 space();pump(2);test(close(e.cursor,1.82),"Pattern resume");
 u.stop.onClick();test(close(e.cursor,1.75),"Pattern stop after pause/resume");
 space();pump(2);space();test(close(e.cursor,1.75),"Pattern Space retains start");
 u.stop.onClick();test(e.cursor==0,"Pattern physical reset after Space");ruler(14,14);space();
 r.first=96;ruler(104,104);pump(2);test(e.playing&&close(e.cursor,13.02)&&r.first==96&&p.isEquivalentTo(before),"seek beyond source without changing MIDI");
 space();r.first=0;ruler(4,12);ruler(8,8);
 test(close(p["fromBeat"],1)&&close(p["toBeat"],3)&&close(e.cursor,1),"range drag retained on click");
 s.loop=false;u.publish();u.seekRoll(2.98);space();test(close(e.cursor,.5),"roll starts at left boundary");
 pump(102);test(!e.playing,"roll range one shot");u.halt();
 s.loop=true;space();pump(102);test(e.playing&&close(e.cursor,.52),"roll range loop wraps");r.first=64;space();
 test(close(e.cursor,.5)&&r.first==64,"roll stop retains viewport");r.first=0;
 u.setMode(false);s.loop=false;s.inPoint=3;s.outPoint=3.2;u.changed();u.seekPosition(3.1);space();
 test(close(e.cursor,3),"Arrange starts at left boundary");pump(22);test(!e.playing,"Arrange range one shot");
 u.halt();s.loop=true;space();pump(23);test(e.playing&&close(e.cursor,3.03),"Arrange loop");space();
 test(close(e.cursor,3)&&u.origin==13,"Arrange stop retains viewport");
 s.loop=false;s.inPoint=s.outPoint=0;u.changed();
 u.setMode(false);u.updateExtent();
 auto& bar=u.positionBar;int right=bar.getWidth()-1;
 bar.mouseDown(mouse(39,5,39));test(close(e.cursor,4),"scrubber down");
 bar.mouseDrag(mouse(78,5,39));bar.flush();test(close(e.cursor,8)&&bar.pixel==78,"scrubber drag and display");
 bar.mouseUp(mouse(156,5,39));test(close(e.cursor,16)&&close(r.playColumn,24),"scrubber release synchronizes ruler");
 space();for(int i=0;i<100;i++){u.seekSong(.01+i*.009);pump(1);}
 test(e.playing&&close(e.cursor,18.03)&&!e.graph.reset,"rapid seeks and audio callback");
 space();u.setTempo(60);test(close(u.songExtent,40),"tempo changes bar extent");u.setTempo(120);
 for(int i=0;i<6;i++){
   u.skin.theme(i);u.setSize(i%2?1360:1920,i%2?768:1080);u.layout();
   test(bar.getX()>u.modeBtn.getRight()&&bar.getRight()<u.minus.getX()&&bar.findColour(Slider::trackColourId)==u.skin.accent,"theme and bounds "+String(i));
 }
 s.clips.back().start=7200;u.changed();u.seekSong(.5);test(close(e.cursor,3603),"long arrangement");
 s.clips.back().start=14;u.changed();test(close(u.songExtent,20),"shorter arrangement");
 s.clips.back().duration=5;u.changed();u.seekSong(.975);u.run();pump(1);
 test(e.playing&&close(e.cursor,19.51)&&close(s.end(),19),"silent end of measure preserves project length");
 u.run();s.clips.back().duration=6;u.changed();
 u.halt();u.remember();
 auto keep=u.bank.addPattern("Keep");keep.appendChild(ValueTree("Channels"),nullptr);
 auto spare=u.bank.addPattern("Unused");
 u.finishDeletion(spare,false);test(spare.getParent()==s.patterns&&s.clips.size()==2,"cancel");
 test(!u.deleteWarning(spare["id"].toString()).contains("instances")&&u.deleteWarning(id).contains("instances"),"context-sensitive warning");
 u.finishDeletion(spare,true);test(!spare.getParent().isValid()&&u.beat.pattern==p,"unused pattern deletion");
 u.cpPatterns=s.clips;u.placement=s.clips.front();s.lanes[0].pattern=id;s.lanes[0].trim=8;
 u.finishDeletion(p,true);
 test(u.beat.pattern==keep&&u.roll.pattern==keep&&s.active==keep["id"].toString()&&s.clips.empty()&&u.cpPatterns.empty()&&u.placement.pattern.isEmpty()&&s.lanes[0].pattern.isEmpty()&&s.lanes[1].data,"used active pattern deletion preserves audio");
 test(!u.bank.undo.canUndo()&&!u.past.back().patterns.getChildWithProperty("id",id).isValid()&&u.past.back().clips.empty(),"deleted identity absent from undo");
 kks::Song copy;auto f=dir.getChildFile("Delete.kks");
 test(u.lib.save(s,f)&&u.lib.load(f,copy)&&copy.clips.empty()&&copy.patterns.getNumChildren()==1&&copy.active==s.active,"save and reload");
 u.finishDeletion(keep,true);test(s.patterns.getNumChildren()==1&&u.beat.pattern.isValid()&&u.beat.pattern!=keep&&u.beat.pattern.getParent()==s.patterns,"last pattern replacement");
 s.lanes.clear();s.envelopes.clear();u.changed();u.seekPosition(0);u.seekSong(.9);
 test(u.songExtent==0&&e.cursor==0&&bar.pixel==-1,"empty song");
 {
   auto& l=s.lanes.emplace_back();l.sound.id=0;l.kind="instrument";
   auto m=u.beat.pattern;auto voice=ValueTree("Channel");
   m.getChildWithName("Channels").appendChild(voice,nullptr);
   voice.setProperty("instrument",l.rack->id,nullptr);u.bank.addNote(voice,60,0,3,99);
   s.clips.push_back({m["id"].toString(),0,0,2,false});u.changed();u.seekPosition(.31);
   u.run();float held=pump(6);u.run();pump(4);float silence=pump(3);
   u.run();float resume=pump(4);u.seekPosition(1.85);pump(3);float released=pump(4);
   test(held>.0001f&&silence<.00001f&&resume>.0001f&&released<.00001f,
     "MIDI chase / stop / resume / seek "+String(held)+" "+String(silence)+" "+String(resume)+" "+String(released));
   u.halt();s.clips.clear();s.lanes.clear();
 }
 for(bool delay:{true,false}){
  s.lanes={src};s.lanes[0].bus.clear();s.lanes[0].start=0;
  s.lanes[0].rack=std::make_shared<kks::Rack>();
  auto fx=s.lanes[0].rack->slots.emplace_back(std::make_shared<kks::Slot>());
  fx->desc=kks::SpaceFX::describe(delay);
  if(!fx->load(48000)){test(false,"native effect load");continue;}
  u.changed();u.seekPosition(0);u.run();pump(9);u.pauseNow();auto tail=pump(50);
  test(!e.playing&&close(e.cursor,.09)&&tail>.00001f,fx->desc.name+" pause tail "+String(tail,6));
 }
 u.halt();
 s.lanes={src};s.lanes[0].bus.clear();s.lanes[0].start=0;s.master=0;u.chosen=0;u.masterSelected=true;
 s.guard.enabled=true;s.guard.ceiling=-6;s.guard.input=16;u.changed();
 int delay=e.guardFX.delay;
 auto fx=std::make_shared<kks::Slot>();fx->desc=kks::SpaceFX::describe(false);
 if(fx->load(48000)){
   u.editMaster(7,-1,fx);
   test(s.guardRow()==8&&e.guardFX.delay==delay&&delay>0&&!e.graph.movedGuard.delay,"single final limiter");
   u.editMaster(8,7);test(s.guardRow()==7&&s.rowIndex(8)==0&&e.graph.movedGuard.delay==delay&&!e.guardFX.delay,"swap limiter and reverb, no double processing");
   auto project=dir.getChildFile("Rack.kks");kks::Song restored;
   test(u.lib.save(s,project)&&u.lib.load(project,restored)&&restored.guardRow()==7&&restored.rowIndex(8)==0&&restored.guard.ceiling==-6,"rack order and limiter recall");
   auto legacy=parseXML(project);legacy->deleteAllChildElementsWithTagName("MixRecall");
   auto prev=dir.getChildFile("LegacyRack.kks");
   test(legacy->writeTo(prev)&&u.lib.load(prev,restored)&&restored.suite.studioRow==-1&&restored.guardRow()==7&&restored.rowIndex(8)==0&&restored.guardBefore()==0,"pre-210 rack without suite rows");
   u.editMaster(8,-1);u.seekPosition(0);u.run();float limited=pump(12);u.halt();
   u.editMaster(7,-1);u.run();float raw=pump(12);u.halt();
   test(limited>raw&&limited<.51&&!e.guardFX.delay&&!e.graph.movedGuard.delay,"limiter DSP then removal "+String(limited)+" / "+String(raw));
   u.editMaster(8,-1,{},true);test(s.guardRow()==8&&s.guard.enabled&&s.guard.ceiling==-6,"restore limiter settings");
 }else test(false,"master effect load");
 auto hosted=std::make_shared<kks::Slot>();hosted->desc=kks::description(kks::standard("KingKBass"));
 if(hosted->load(48000)){
   s.guard.enabled=false;u.editMaster(3,-1,hosted);u.halt();u.run();auto processed=pump(8);u.halt();
   u.powerInsert(hosted);u.run();auto dry=pump(8);u.halt();
   test(processed>0&&std::abs(processed-dry)>.001&&close(dry,.25),"hosted master audio and bypass "+String(processed)+" / "+String(dry));
   auto project=dir.getChildFile("Hosted.kks");kks::Song saved;
   test(u.lib.save(s,project)&&u.lib.load(project,saved)&&saved.rowIndex(3)==0&&saved.masterSpace->slots[0]->bypass,"hosted master rack recall");
   u.editMaster(3,-1);
 }else test(false,"hosted effect load");
 u.openView(1);u.drawPage();
 int sliders=0;
 for(auto* item:u.controls)if(auto* f=dynamic_cast<kks::Desk::ConsoleSlider*>(item);f&&f->isVertical()){
   f->setValue(-15,sendNotificationSync);
   auto event=mouse(5,5,5).withNewPosition(Point<float>(5,5));
   auto t=Time::getCurrentTime();
   MouseEvent middle(event.source,{5,5},ModifierKeys(ModifierKeys::middleButtonModifier),1,0,0,0,0,f,f,t,{5,5},t,1,false);
   f->mouseDown(middle);f->mouseUp(middle);
   test(close(f->getValue(),sliders?0:-3),"middle reset "+String(sliders)+" actual "+String(f->getValue()));
   f->setValue(-18,sendNotificationSync);
   MouseEvent twice(event.source,{5,5},ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,f,f,t,{5,5},t,2,false);
   f->mouseDown(twice);f->mouseUp(twice);
   test(close(f->getValue(),sliders?0:-3),"double reset "+String(sliders));
   ++sliders;
   if(sliders==2)break;
 }
 test(sliders==2,"master and channel faders");
 double typed=0;
 kks::ParameterEntry entry(u,"Gain",0," dB",-60,6,[&](double v){typed=v;});
 entry.input.setText("7");entry.finish(true);entry.input.setText("-2.1");entry.finish(false);
 test(typed==0&&!kks::ParameterEntry::valid("1.2.3"),"invalid entry and cancellation");
 entry.finish(true);test(close(typed,-2.1)&&kks::ParameterEntry::percent(0)=="100%"&&kks::ParameterEntry::percent(-60)=="0%","exact entry and gain readout");
 setApplicationReturnValue(failures);quit();return;
}