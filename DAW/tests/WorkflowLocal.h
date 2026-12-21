// Isolated synthetic audio, PPQ import and host routing tests
{
 MouseWheelDetails w{};w.deltaY=-.2f;
 auto event=[&](int a,int b){
  auto t=Time::getCurrentTime();
  return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(a,b),ModifierKeys(ModifierKeys::ctrlModifier),
    1,0,0,0,0,&u,&u,t,Point<float>(a,b),t,1,false);
 };
 auto z=u.zoom;auto height=u.row;
 u.arrWheel(mouse(400,y,400),w);test(u.first==1&&u.zoom==z,"timeline wheel scroll");
 auto a=u.railRect(2),b=u.railRect(1);
 u.arrWheel(event(a.getCentreX(),a.getCentreY()),w);
 test(u.row==height-8&&u.zoom==z,"ctrl rail height");u.row=height;
 w.deltaY=.2f;double anchor=u.origin+u.span()*.5;
 u.arrWheel(event(552,y),w);test(u.zoom>z&&std::abs(u.origin+u.span()*.5-anchor)<1.e-5,"ctrl anchored zoom");
 u.zoom=z;u.origin=0;
 w.deltaY=-.2f;u.arrWheel(mouse(450,b.getCentreY(),450),w);
 test(u.origin>0,"bottom wheel");u.origin=0;
 auto arrow=[&](int h,int v){auto m=mouse(h,v,h);u.arrDown(m);u.arrUp(m);};
 arrow(a.getCentreX(),a.getY()+4);bool ok=u.first==0;
 arrow(a.getCentreX(),a.getBottom()-4);ok&=u.first==1;
 arrow(b.getRight()-4,b.getCentreY());ok&=u.origin>0;
 arrow(b.getX()+4,b.getCentreY());test(ok&&u.origin==0,"four playlist arrows");
 u.first=0;u.origin=0;
 test(!u.roll.mode.isVisible()&&!u.roll.add.isVisible()&&!u.roll.place.isVisible()&&u.roll.midi.isVisible()&&
   u.roll.midi.getRight()>=u.roll.getWidth()-4&&u.beat.add.isVisible(),"piano toolbar and Beat Rack separation");
}
u.setTool(0);
gesture(x(.125)+2,x(.25)+2,y+12);
test(std::abs(s.lanes[1].start-.25)<1.e-5&&std::abs(s.lanes[1].offset-.175)<1.e-5&&std::abs(s.lanes[1].trim-.375)<1.e-5,"audio left trim");
u.history(false);
gesture(x(.625)-2,x(.5)-2,y+12);
test(std::abs(s.lanes[1].trim-.375)<1.e-5,"audio right trim");
u.history(false);
auto path=src.file.getFullPathName();
auto count=s.lanes.size();
u.openView(0);
auto drop=u.getLocalPoint(&u.windows[0].body,Point<int>{x(.5),u.top+15});
u.filesDropped({path,path,path},drop.x,drop.y);
test(s.lanes.size()==count+3&&s.lanes.back().playlistRow==s.lanes[count].playlistRow+2&&s.lanes[count].start==.5&&s.lanes.back().start==.5,"aligned multitrack file drop");
u.history(false);
test(s.lanes.size()==count,"batch undo");
u.assignClip(true,1,20001);
test(s.lanes[1].bus==s.lanes.back().rack->id,"mixer routing");
auto peak=[&]{
  kks::Export job(s,dir.getChildFile(Uuid().toString()),false,48000,24,0.);
  job.startThread();job.waitForThreadToExit(-1);kks::Lane wav;wav.file=job.dir.getChildFile("00 Stereo mix.wav");
  u.lib.read(wav);return wav.data?wav.data->getMagnitude(0,wav.data->getNumSamples()):0.f;
};
auto dbl=[&](int a,int b){
 auto now=Time::getCurrentTime();
 auto m=MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(a,b),ModifierKeys(ModifierKeys::leftButtonModifier),
   1,0,0,0,0,&u,&u,now,Point<float>(a,b),now,2,false);u.arrDown(m);u.arrUp(m);
};
u.x0=152;u.x1=952;u.first=0;u.origin=0;u.zoom=4;
dbl(x(.3),u.top+27);
test(u.soundWindow.isVisible()&&u.audioView.current()==&s.lanes[1]&&u.audioView.target.getSelectedId()>0,"audio editor and mixer selector");
u.soundWindow.setVisible(false);
int boundary=u.top+u.heightOf(0)-2;
u.arrDown(mouse(u.x0+300,boundary,u.x0+300));
test(u.sizing<0,"no canvas height resize");u.boxing=false;u.arrUp(mouse(u.x0+300,boundary,u.x0+300));
u.arrDown(mouse(50,boundary,50));test(u.sizing==0,"header height resize");u.arrUp(mouse(50,boundary,50));
auto flag=[&](int row,bool solo){
 int cy=u.top+14+row*u.heightOf(0);int cx=u.x0-(solo?17:42);
 gesture(cx,cx,cy);
};
flag(0,false);test(peak()<1.e-6f&&!s.lanes[1].mute,"playlist mute silences audio only");
flag(0,false);flag(1,true);test(peak()<1.e-6f,"playlist solo isolates rows");
flag(0,true);kks::Song flags;auto rows=dir.getChildFile("Rows.kks");
test(peak()>.1f&&u.lib.save(s,rows)&&u.lib.load(rows,flags)&&flags.playlist[0].solo&&flags.playlist[1].solo,"multi-solo recall");
flag(1,true);flag(0,true);
u.openView(1);u.drawPage();
test(u.windows[1].logical()>=280&&u.windows[1].body.getHeight()>=667,"mixer control area");
auto dry=peak();u.chosen=1;u.masterSelected=false;
u.installCrown(-1,false);
if(u.studio){u.studio->draft.lanes[1].gain=-6;u.studio->commitDraft();u.studio.reset();}
auto wet=peak();
test(dry>0&&std::abs(wet/dry-.501f)<.02f,"Engineer insert "+String(dry)+" to "+String(wet));
u.chosen=1;u.installCrown(-1,true);
if(u.studio){u.studio->draft.guard.enabled=true;u.studio->draft.guard.input=-6;u.studio->commitDraft();u.studio.reset();}
auto post=peak();
test(post>0&&post<wet*.65,"Master insert "+String(post));
kks::Song copy;auto file=dir.getChildFile("roundtrip.kks");
bool ok=u.lib.save(s,file)&&u.lib.load(file,copy);
if(ok){s=copy;for(auto& l:s.lanes)u.activate(l);u.sync();}
test(ok&&s.lanes[1].rack->slots.size()==2&&std::abs(peak()-post)<.001,"insert recall");
{
 auto previous=u.session;u.session=file;u.dirty=true;
 auto raw=file.loadFileAsString();auto target=u.recoveryTarget();
 u.autosaveMinutes=5;u.autosaved=Time::getMillisecondCounter()-310000;
 u.recoveryTick();
 bool wrote=u.recovery&&u.recovery->waitForThreadToExit(5000)&&u.recovery->ok;
 kks::Song recovered;
 test(wrote&&target.getFileName()=="AUTOSV_roundtrip.kks"&&file.loadFileAsString()==raw&&u.lib.load(target,recovered)&&
   recovered.lanes[1].rack->slots.size()==2,"atomic recovery and insert recall");
 u.recoveryTick();u.session=File();auto fresh=u.recoveryTarget();
 test(fresh==u.recoveryTarget()&&fresh.getFileName().startsWith("AUTOSV_")&&fresh.getParentDirectory()==kks::sub("Recovery"),"stable unsaved recovery path");
 u.session=previous;
 for(bool isMaster:{false,true}){
   u.openStudio(isMaster);auto* panel=u.studio.get();
   if(panel){panel->draft.master=-7;panel->dismiss.onClick();u.openStudio(isMaster);}
   test(panel&&u.studio.get()==panel&&panel->draft.master==-7&&s.master!=-7,"close retains draft "+String(int(isMaster)));
   if(u.studio){
     u.studio->run(true);
     bool started=u.studio->work&&!e.suspended;
     u.studio->dismiss.onClick();
     // No message-thread wait. Complete only after the job has exited in the isolated cancellation test.
     if(u.studio->work&&u.studio->work->waitForThreadToExit(1500))u.studio->done(*u.studio->work);
     test(started&&!u.studio->work&&!e.suspended&&!u.studio->isVisible()&&s.master!=-7,"safe close during analysis "+String(int(isMaster)));
     if(u.studio->work){setApplicationReturnValue(1);quit();return;}
     u.studio.reset();
   }
 }
 auto original=s.comp;u.openCompressor(-1);
 if(u.compPanel){u.compPanel->current=original;u.compPanel->done.onClick();}
 test(u.compPanel&&!u.compPanel->isVisible()&&s.comp.v==original.v,"compressor close preserves settings");
}
u.install(false,{});s.bpm=120;s.lanes.clear();s.clips.clear();u.chosen=u.bound=-1;u.sync();
auto pat=u.bank.addPattern("Bass line");u.activatePattern(pat);u.beat.addChannel({});
auto channel=u.beat.active();u.openView(2);u.beat.row0=u.beat.selected;
auto midi=dir.getChildFile("Bass.mid");
{MidiFile mf;mf.setTicksPerQuarterNote(480);MidiMessageSequence seq;
 seq.addEvent(MidiMessage::noteOn(1,40,(uint8)100),120);
 seq.addEvent(MidiMessage::noteOff(1,40),600);mf.addTrack(seq);
 FileOutputStream stream(midi);mf.writeTo(stream);}
auto pt=u.getLocalPoint(&u.beat,Point<int>{80,74});
u.filesDropped({midi.getFullPathName()},pt.x,pt.y);
auto note=channel.getChildWithName("Note");
test(int(note["pitch"])==40&&int(note["velocity"])==100&&double(note["beat"])==.25&&double(note["length"])==1,"PPQ file drop "+u.message);
bool assigned=u.bindMidiInstrument(channel,kks::description(kks::standard("CrownBass")));
u.setMode(false);u.placement.pattern="old-selection";u.beginPaint(-1,2,0);
test(!s.clips.empty()&&s.clips.back().pattern==pat["id"].toString(),"current Beat Rack selection overrides stale pattern");
u.dragSpan=0;u.moved=false;
if(s.clips.empty())u.stamp(pat,2,0);
auto bass=peak();
test(assigned&&note.getParent()==channel&&bass>.00001f,"Crown Bass import render "+String(bass));
u.beat.snap=true;u.zoom=4;u.x0=152;u.x1=952;auto& clip=s.clips.back();u.trimLeft=true;u.originalLength=s.length(clip);u.grabAt=0;u.savedPhase=0;u.resizeOrigin=u.origin;
u.resizeInstance(clip,x(.125)-u.x0,u.x0+120);
test(clip.start==.125&&clip.phaseBeats==.25,"pattern left edge phase");
u.trimLeft=false;u.grabAt=clip.start;u.originalLength=clip.duration;u.resizeInstance(clip,x(.25)-u.x0,u.x0+120);
test(clip.duration==u.originalLength+.25,"pattern right edge");
u.assignClip(false,int(s.clips.size())-1,20001);
kks::Song again;
test(u.lib.save(s,file)&&u.lib.load(file,again)&&again.clips.back().output==s.lanes.back().rack->id&&again.clips.back().phaseBeats==.25,"pattern routing and phase recall");
u.first=0;u.origin=0;u.zoom=4;u.x0=152;u.x1=952;
auto lineClick=[&]{dbl(x(.4),u.top+u.heightOf(0)+u.heightOf(1)+20);};
MouseWheelDetails wheel{};wheel.deltaY=1;
u.patternPick.mouseWheelMove(mouse(10,10,10),wheel);
test(u.beat.pattern!=pat&&s.active==u.beat.pattern["id"].toString(),"pattern wheel synchronized");
lineClick();test(u.beat.pattern==pat&&u.page==3&&u.beat.active()==channel,"single instrument double-click");
u.beat.addChannel({});lineClick();test(u.page==2&&u.beat.pattern==pat,"multiple channel double-click");
bool grid=true;
for(int size:{572,631,824,1017})for(int stepCount:{8,16,32,64,128,256}){
 u.beat.setSize(size,270);pat.setProperty("steps",stepCount,nullptr);u.beat.rackGrid();
 for(int i=0;i<u.beat.cols;i++){
   int a=u.beat.gridEdge(i),b=u.beat.gridEdge(i+1);
   grid&=b<=size-6&&b-a>=12&&u.beat.gridColumn(a)==i&&u.beat.gridColumn(b-1)==i;
 }
 grid&=u.beat.cols%4==0;
}
test(grid,"beat grid edges across 24 lengths and widths");
test(u.beat.notesView(channel),"MIDI preview");
auto sample=u.beat.channels().getChild(1);
sample.setProperty("path",path,nullptr);
pat.setProperty("steps",16,nullptr);
u.beat.first=u.beat.row0=0;
u.beat.setSize(572,270);
auto pads=[&]{
 Image img(Image::ARGB,572,270,true);
 Graphics g(img);u.beat.paint(g);return img;
};
auto emptyPads=pads();
int runs=0;bool inside=false;
for(int px=u.beat.left();px<572;++px){
 bool pad=emptyPads.getPixelAt(px,109).getBrightness()>.18f;
 if(pad&&!inside)++runs;
 inside=pad;
}
test(runs==16,"rendered empty pad count "+String(runs));
bool individual=true;
for(int i=0;i<16;++i){
 int px=249+int((i+.5)*317/16);
 auto click=mouse(px,109,px);
 u.beat.mouseDown(click);u.beat.mouseUp(click);
 int hits=0;
 for(auto n:sample)if(n.hasType("Note")&&double(n["beat"])==i*.25)++hits;
 individual&=hits==1;
}
auto fullPads=pads();
int changed=0;
for(int i=0;i<16;++i){
 int px=249+int((i+.5)*317/16);
 if(fullPads.getPixelAt(px,109)!=emptyPads.getPixelAt(px,109))++changed;
}
test(individual&&changed==16&&int(pat["steps"])==16,"individually clicked and lit pads "+String(changed));
if(SystemStats::getEnvironmentVariable("KKS_GRID_ONLY","")=="1"){setApplicationReturnValue(failures);quit();return;}
u.beat.selected=0;
Image canvas(Image::ARGB,u.beat.getWidth(),u.beat.getHeight(),true);
{Graphics g(canvas);u.beat.paint(g);}
test(!u.beat.notesView(sample)&&u.beat.previews&&u.beat.previews->waves.count(path),"waveform queued and drum steps retained");
u.beat.row0=0;u.beat.mouseDown(mouse(300,74,300));test(u.page==3&&u.beat.active()==channel,"note preview opens roll");
auto pump=[&](int blocks){
 float high=0;for(int i=0;i<blocks;++i){e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});high=jmax(high,out.getMagnitude(0,480));}
 return high;
};
auto live=[&](String name){
 e.play(false);e.monitor=false;u.syncRoll();u.pressNote(48);
 float level=pump(36);u.releaseNote(48);u.releaseKeys();pump(100);
 test(!e.playing&&!e.monitor&&level>.00001f,name+" stopped live peak "+String(level));
};
live("Crown Bass");
u.install(false,{});u.rackPick(5,{},{});live("Crown Guitar");u.closeEditors();
u.install(false,{});u.addFactory(0);live("Native");
VST3PluginFormat fmt;OwnedArray<PluginDescription> types;
fmt.findAllTypesForFile(types,kks::standard("KingKStudio Extras/mda-vst3").getFullPathName());
bool external=false;
for(auto* d:types)if(d->isInstrument){
 u.install(false,{});u.insertFx(*d);external=true;live(d->name);break;
}
if(!external)log.appendText("SKIP no mda instrument in fixture\n");
u.closeEditors();u.install(false,{});e.sr=48000;u.setMode(false);
u.insertFx(kks::description(kks::standard("KingKDrums")));
if(u.chosen>=0&&!u.lane().rack->slots.empty()){
 auto fx=u.lane().rack->slots.front();u.openEditor(fx);
 live("KKD");
 auto options=u.rackInstruments();
 test(std::count_if(options.begin(),options.end(),[](auto& d){return d.name=="KingKDrums";})==1&&
      std::all_of(options.begin(),options.end(),[](auto& d){return d.isInstrument&&d.name!="CrownBass"&&d.name!="CrownGuitar";}),
      "unique KKD choice and separate Crown shortcuts with effects excluded");
 // Give the real plugin peer a message-loop turn to finish zoom, focus and region updates.
 Timer::callAfterDelay(650,[this,fx,log,failures]() mutable {
 auto& u=window->frame->desk;auto& s=u.song;auto& e=u.engine;
 auto test=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
 AudioBuffer<float> out(2,480);
 auto pump=[&](int blocks){
   float high=0;for(int i=0;i<blocks;++i){e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});high=jmax(high,out.getMagnitude(0,480));}
   return high;
 };
 for(auto& w:u.editors)if(w->effect==fx&&w->splitKit.onClick){
   auto h=(HWND)window->getWindowHandle();
   RECT client{};GetClientRect(h,&client);
   POINT drag{80,20};ClientToScreen(h,&drag);
   test(u.caption[0].isShowing()&&u.caption[2].getRight()<=u.getWidth()&&u.prefs.getRight()<u.caption[0].getX()&&
     SendMessage(h,WM_NCHITTEST,0,MAKELPARAM(drag.x,drag.y))==HTCAPTION,"integrated caption hit test");
   HWND child=nullptr;
   auto locate=[&](auto&& self,Component& c)->void{
      if(auto* native=dynamic_cast<HWNDComponent*>(&c))child=(HWND)native->getHWND();
      for(auto* sub:c.getChildren())self(self,*sub);
   };
   locate(locate,w->viewer);
   if(child){
     while(auto inner=GetWindow(child,GW_CHILD))child=inner;
     RECT r{};GetClientRect(child,&r);
     log.appendText("KKD client "+String(int(r.right))+"x"+String(int(r.bottom))+"\n");
     // Translate View coordinates through the default shelf/console and InstrumentFrame.
     const float scale=jmin(1042.f/1160,603.f/684);
     SetFocus(child);
     auto tap=[&](float a,float b){
       auto p=MAKELPARAM(roundToInt((695+(a-580)*scale)*r.right/1216),roundToInt(b*scale*r.bottom/795));
       SendMessage(child,WM_MOUSEMOVE,0,p);SendMessage(child,WM_LBUTTONDOWN,MK_LBUTTON,p);SendMessage(child,WM_LBUTTONUP,0,p);
     };
     e.play(false);pump(200);float quiet=pump(10);log.appendText("Floor "+String(quiet)+"\n");
     tap(216,419);float drum=pump(30);pump(200);
     tap(326,436);float kick=pump(30);pump(200);
     test(!e.playing&&kick>.0001f,"kick click stopped "+String(kick));
     tap(1015,91);float groove=pump(180);tap(1015,91);
     test(!e.playing&&quiet<.0001f&&drum>quiet+.0001f,"kit click stopped "+String(drum));
     test(!e.playing&&groove>quiet+.0001f,"groove stopped "+String(groove));
   }else test(false,"KKD child window");
   test(w->viewer.getViewedComponent()&&w->viewer.getViewedComponent()->getWidth()<=w->viewer.getWidth()+2&&
     w->viewer.getViewedComponent()->getHeight()<=w->viewer.getHeight()+2,"hosted KKD fits viewport");
   auto before=s.lanes.size();auto route=[&]{return SendMessageW(h,RegisterWindowMessageW(L"KingKStudio.KitReturns.1"),WPARAM(child),1)!=0;};
   bool routed=route()&&route();
   test(routed&&!w->splitKit.isVisible(),"native editor route and single split control");
   test(s.lanes.size()==before+12,"KKD repeated click");
   break;
 }
test(u.chosen>=0&&u.lane().rack->split,"KKD split from hosted editor");
auto hwnd=(HWND)window->getWindowHandle();
u.caption[1].onClick();
RECT win{};GetWindowRect(hwnd,&win);
test(!IsZoomed(hwnd)&&SendMessage(hwnd,WM_NCHITTEST,0,MAKELPARAM(win.left+1,win.top+60))==HTLEFT,"restore and native resize border");
u.caption[1].onClick();test(IsZoomed(hwnd),"maximize command");
u.caption[0].onClick();test(IsIconic(hwnd),"minimize command");ShowWindow(hwnd,SW_RESTORE);
u.closeEditors();
setApplicationReturnValue(failures);quit();
 });
 return;
}
test(false,"KKD unavailable");
