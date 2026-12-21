if(SystemStats::getEnvironmentVariable("KKS_WORKFLOW223","")=="1"){
 auto& r=u.roll;auto pattern=u.beat.pattern;pattern.setProperty("steps",64,nullptr);
 s.clips={{pattern["id"].toString(),1,0,8,false}};u.activatePattern(pattern);u.setMode(false);s.loop=true;u.changed();
 u.origin=0;u.zoom=4;u.tool=0;
 int rulerY=160;
 s.inPoint=.25;s.outPoint=.5;u.publish();
 gesture(x(.5),x(.25),rulerY);
 test(!s.inPoint&&!s.outPoint&&!s.rangeOnly&&!u.hasPlaybackRange()&&e.loopIn==0&&e.end>.5,"Arrange collapse");
 MouseWheelDetails wheel{};wheel.deltaY=.5f;auto z=u.zoom;
 u.arrWheel(mouse(x(.25),rulerY,x(.25)),wheel);test(u.zoom>z,"Arrange wheel zoom");
 z=u.zoom;u.arrWheel(mouse(x(.25),u.top+12,x(.25)),wheel);test(u.zoom==z,"Arrange body keeps scroll");
 u.setMode(true);r.setSize(736,480);r.first=0;r.cols=16;r.ranges();
 r.saveHighlight(1,3);pattern.setProperty("rangeOnce",true,nullptr);
 int a=r.left()+4*r.width(),b=r.left()+12*r.width();
 r.mouseDown(mouse(a,45,a));r.mouseDrag(mouse(b,45,a));r.mouseUp(mouse(b,45,a));
 test(!double(pattern["fromBeat"])&&!double(pattern["toBeat"])&&!bool(pattern["rangeOnce"])&&!u.hasPlaybackRange()&&e.loopIn==0&&e.end>1.5,"Roll collapse");
 r.mouseWheelMove(mouse(a,45,a),wheel);test(r.cols==8,"Roll wheel zoom");
 r.mouseWheelMove(mouse(a,130,a),wheel);test(r.cols==8,"Roll body keeps scroll");
 u.setMode(false);s.clips.clear();s.loop=false;src.bus.clear();src.start=0;s.lanes={src};u.chosen=0;
 auto addFx=[&](String name){
   auto f=std::make_shared<kks::Slot>();f->desc=kks::description(kks::standard(name));
   test(f->load(48000),name+" loaded");s.lanes[0].rack->slots.push_back(f);
 };
 addFx("KingKGuitar");u.changed();auto original=s.lanes[0].rack->id;
 u.splitAt(.22);
 test(s.lanes.size()==2&&s.lanes[1].bus==original&&s.lanes[1].rack->slots.empty()&&e.graph.channels[1]->bus==0,"split shares single amp");
 auto file=dir.getChildFile("amp.kks");test(u.lib.save(s,file),"save linked clips");u.install(false,file);
 test(u.loadPaints>0,"loading overlay painted "+String(u.loadPaints));
 test(s.lanes.size()==2&&s.lanes[0].rack->slots.size()==1&&s.lanes[1].rack->slots.empty()&&s.lanes[1].bus==original,"recall amp once");
 u.removeAudioMedia(0);test(s.lanes[0].rack->slots.size()==1,"dependent owner retained");
 s.lanes={src};u.chosen=0;u.removeAudioMedia(0);test(s.lanes[0].rack->slots.empty(),"erase unreferenced amp");
 s.lanes={kks::Lane{}};s.lanes[0].kind="instrument";u.chosen=0;addFx("KingKDrums");
 u.changed();u.splitDrums();u.splitDrums();
 auto drumFile=dir.getChildFile("drums.kks");u.lib.save(s,drumFile);u.install(false,drumFile);
 bool linked=s.lanes.size()==13&&e.graph.drumSources.size()==1;
 for(int i=1;i<int(s.lanes.size());++i)linked&=s.lanes[i].bus==s.lanes[0].rack->id&&e.graph.channels[i]->bus==0&&e.graph.channels[i]->kitSource==0;
 test(linked,"12 KKD routes persist");
 if(linked){
   auto probe=[&](String name,float gain,bool mute,bool solo,bool effect){
     auto& host=s.lanes[0];host.gain=gain;host.mute=mute;host.solo=solo;
     host.eq.bands[0].db=effect?10.f:0.f;
     u.changed();auto& graph=e.graph;
     MidiBuffer notes;notes.addEvent(MidiMessage::noteOn(1,36,(uint8)110),0);
     double signal=0,err=0,post=0,leak=0;
     for(int k=0;k<28;++k){
       graph.render(out,k*.01,48000,120,480,false,-1,nullptr,nullptr,false,-1,0,&notes);
       notes.clear();
       for(int i=0;i<480;++i){
         float sum=0;for(int j=1;j<13;++j)sum+=graph.channels[j]->work.getSample(0,i);
         float parent=graph.channels[0]->work.getSample(0,i);
         signal+=sum*sum;post+=parent*parent;
         err+=std::abs(parent-sum*Decibels::decibelsToGain(gain));leak+=std::abs(out.getSample(0,i)-parent);
       }
     }
     test(leak<.001&&(mute?post==0:signal>.001&&post>.001&&(effect?err>.01:err<.01)),name+" sum "+String(signal,3)+" post "+String(post,3)+" error "+String(err,5)+" leak "+String(leak,4));
   };
   probe("parent fader",-6,false,false,false);probe("parent mute",0,true,false,false);
   probe("parent solo",0,false,true,false);probe("parent EQ",0,false,false,true);
   s.lanes[0].mute=true;auto mutedFile=dir.getChildFile("muted.kks");
   kks::Song checkMute;
   test(u.lib.save(s,mutedFile)&&u.lib.load(mutedFile,checkMute)&&checkMute.lanes[0].mute&&!checkMute.lanes[0].kitMainMuted,"new bus mute persists");
   auto legacy=parseXML(mutedFile);
   for(auto* track:legacy->getChildWithTagNameIterator("Track")){
     track->removeAttribute("kitMainMuted");track->setAttribute("bus",String());
   }
   auto prior=dir.getChildFile("legacy.kks");legacy->writeTo(prior);
   kks::Song migrated,reopened;
   test(u.lib.load(prior,migrated)&&!migrated.lanes[0].mute&&migrated.lanes[0].kitMainMuted&&
        u.lib.save(migrated,mutedFile)&&u.lib.load(mutedFile,reopened)&&reopened.lanes[0].kitMainMuted&&!reopened.lanes[0].mute&&
        reopened.lanes[1].bus==reopened.lanes[0].rack->id,"legacy direct mute independent after resave");
   s.lanes[0].bus=s.lanes[1].rack->id;u.changed();test(e.graph.channels[0]->bus<0,"feedback blocked");
 }
 s.lanes={src};s.lanes[0].rack=std::make_shared<kks::Rack>();s.clips.clear();s.guard.enabled=false;u.changed();
 kks::Desk::RenderOptions opt(u);opt.fields[1].setText(dir.getFullPathName(),false);opt.submit();
 Timer::callAfterDelay(250,[this,&u,&e,dir,log,failures]()mutable{
 auto test=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
 if(u.job&&u.rendering){
   auto& w=*u.rendering;
   test(w.isShowing()&&w.visiblePaints>0&&w.isDraggable()&&w.getParentComponent()==&u&&u.getLocalBounds().contains(w.getBounds())&&w.status.getText().contains("ETA"),"visible export "+String(w.visiblePaints));
   test(u.job->dir.getParentDirectory()==dir&&u.job->dir.getFileName()==Time::getCurrentTime().formatted("%Y-%m-%d"),"dated custom destination");
   bool finished=u.job->waitForThreadToExit(10000);w.tick();
   test(finished&&w.fraction==1&&w.status.getText().contains("100%")&&u.job->result.startsWith("Exported"),"export completion");
   u.rendering.reset();u.job.reset();e.resume();
 }else test(false,"render not started");
 setApplicationReturnValue(failures);quit();});return;
}