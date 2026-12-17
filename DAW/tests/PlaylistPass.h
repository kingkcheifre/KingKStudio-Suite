if(args=="--playlist-pass" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
   && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  Timer::callAfterDelay(1000,[this]{
    auto& u=window->frame->desk;auto& s=u.song;auto& e=u.engine;
    auto dir=kks::root().getChildFile(Uuid().toString());dir.createDirectory();
    auto log=kks::root().getChildFile("Playlist.txt");log.replaceWithText("");
    int failures=0;
    auto test=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
    u.install(false,{});u.setMode(false);s.bpm=120;s.master=0;s.guard.enabled=false;
    e.sr=48000;e.route(0,0);
    if(!e.begin(dir,"Signal",false,0)){setApplicationReturnValue(2);quit();return;}
    AudioBuffer<float> in(2,480),out(2,480);
    in.clear();FloatVectorOperations::fill(in.getWritePointer(0),.25f,480);
    for(int i=0;i<120;++i)e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,out.getArrayOfWritePointers(),2,480,{});
    auto takes=e.finish(u.lib);
    if(takes.empty()){setApplicationReturnValue(3);quit();return;}
    auto src=takes[0];src.offset=.05;src.start=.125;src.trim=.5;src.playlistRow=0;
    s.lanes.clear();s.lanes.emplace_back();s.lanes[0].kind="bus";src.bus=s.lanes[0].rack->id;
    s.lanes.push_back(src);u.chosen=1;u.sync();u.first=0;u.origin=0;u.zoom=4;u.beat.snap=true;
    u.x0=152;u.x1=952;u.row=60;
    auto x=[&](double t){return u.x0+roundToInt(t*(u.x1-u.x0)/u.span());};
    auto mouse=[&](int px,int py,int start){
      auto t=Time::getCurrentTime();
      return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(px,py),ModifierKeys(ModifierKeys::leftButtonModifier),
          1,0,0,0,0,&u,&u,t,Point<float>(start,py),t,1,start!=px);
    };
    auto gesture=[&](int from,int to,int y,bool back=false){
      u.arrDown(mouse(from,y,from));
      if(from!=to)u.arrDrag(mouse(to,y,from));
      if(back){u.arrDrag(mouse(from,y,from));u.arrDrag(mouse(to,y,from));}
      u.arrUp(mouse(to,y,from));
    };
    int y=u.top+23;
    u.setTool(0);gesture(x(.3),x(.3),y+10);
    test(u.sourceLane()==1,"audio selected");
    gesture(x(.125)+4,x(.25)+4,y);gesture(x(.625)-4,x(.5)-4,y);
    test(std::abs(s.lanes[1].fadeIn-.125)<1.e-6&&std::abs(s.lanes[1].fadeOut-.125)<1.e-6,"direct fade handles");
    auto faded=s.lanes[1];
    gesture(x(.25),x(.125),y);gesture(x(.5),x(.625),y);
    test(s.lanes[1].fadeIn==0&&s.lanes[1].fadeOut==0,"corner reset");
    s.lanes[1]=faded;u.changed();
    u.setTool(3);u.setTool(0);
    gesture(x(.7),x(.7),y+10);
    test(s.lanes.size()==3&&s.lanes.back().start==.625&&s.lanes.back().bus==src.bus&&s.lanes.back().offset==src.offset,"Select audio after tool switch");
    u.history(false);
    auto history=u.past.size();
    u.setTool(4);gesture(x(.65),x(1.8),y+9,true);
    test(s.lanes.size()==5&&s.lanes.back().start==1.625&&s.lanes.back().bus==src.bus&&s.lanes.back().fadeIn==faded.fadeIn&&
         s.lanes.back().data==src.data&&s.lanes.back().offset==src.offset&&u.past.size()==history+1,"snap paint / reverse drag / routing / no duplicates");
    u.history(false);test(s.lanes.size()==2,"one undo");u.history(true);test(s.lanes.size()==5,"one redo");u.history(false);
    auto render=[&]{
      kks::Export job(s,dir.getChildFile(Uuid().toString()),false,48000,24,0.);
      job.startThread();job.waitForThreadToExit(-1);kks::Lane wav;wav.file=job.dir.getChildFile("00 Stereo mix.wav");
      u.lib.read(wav);return wav.data;
    };
    auto wav=render();
    test(wav&&wav->getNumSamples()>=30000&&std::abs(wav->getSample(0,9000)-.125)<.001&&
         std::abs(wav->getSample(0,18000)-.25)<.001&&std::abs(wav->getSample(0,27000)-.125)<.001,"WAV fade levels");
    for(int kind=0;kind<4;++kind){
      s.lanes[1].trim=1;s.lanes[1].reverse=kind%2;s.lanes[1].edit.trem=.4;s.lanes[1].fadeIn=.35;
      auto before=render();
      u.chop(true,1,kind);
      auto after=render();
      bool ok=s.lanes.size()>2&&before&&after&&before->getNumSamples()==after->getNumSamples();
      if(ok)for(int i=0;i<before->getNumSamples();++i)if(std::abs(before->getSample(0,i)-after->getSample(0,i))>.00001f){ok=false;break;}
      test(ok&&s.lanes.back().bus==src.bus,"audio chop continuity "+String(kind));
      u.history(false);
    }
    auto p=u.beat.pattern;auto c=u.beat.active();
    c.removeAllChildren(nullptr);c.setProperty("path","",nullptr);c.setProperty("instrument","",nullptr);
    u.bank.addNote(c,53,0,2.75,95);u.bank.addNote(c,62,3,.5,96);
    auto id=p["id"].toString();s.clips.clear();u.activatePattern(p);u.setTool(4);
    u.zoom=1;gesture(x(.125),x(4.3),y+60);
    test(s.clips.size()>=2,"pattern brush unchanged");
    s.clips.clear();s.clips.push_back({id,1,0,2,false});
    for(int kind=0;kind<4;++kind){
      u.chop(false,0,kind);
      kks::MixGraph graph;graph.build(s,u.lib);
      auto& hits=graph.channels.back()->hits;
      test(s.clips.size()>1&&hits.size()==2&&hits[0].length==1.375&&hits[1].start==1.5,"pattern sustain + timing "+String(kind));
      if(kind==3){
        auto f=dir.getChildFile("Chop.kks");kks::Song loaded;
        test(u.lib.save(s,f)&&u.lib.load(f,loaded)&&loaded.clips.back().phaseBeats==s.clips.back().phaseBeats&&
          loaded.lanes[1].fadeIn==s.lanes[1].fadeIn&&loaded.lanes[1].bus==src.bus,"project recall");
      }
      u.history(false);
    }
    s.clips.clear();s.clips.push_back({id,1,.25,.5,false,1.5,"part"});
    u.setTool(0);u.first=0;u.origin=0;u.zoom=2;u.x0=152;u.x1=952;
    gesture(x(.5),x(.5),y+60);
    u.setTool(7);u.setTool(0);gesture(x(1.04),x(1.04),y+60);
    test(s.clips.size()==2&&s.clips.back().start==1.&&s.clips.back().duration==.5&&s.clips.back().phaseBeats==1.5,"Select pattern slice after tool change");
    u.setTool(4);gesture(x(1.6),x(3.2),y+60,true);
    test(s.clips.size()==6&&s.clips.back().start==3.&&s.clips.back().phaseBeats==1.5,"fast Paint fills each pattern cell once");
    u.history(false);test(s.clips.size()==2,"pattern stroke undo");
    u.history(true);test(s.clips.size()==6,"pattern stroke redo");
    u.setTool(0);gesture(x(.4),x(.4),y+10);
    u.setTool(4);gesture(x(1.4),x(1.4),y+10);
    test(s.lanes.size()==3&&s.lanes.back().start==1.375,"pattern to audio and Paint click");
    u.install(false,{});u.drawPage();
    auto& rack=u.beat;
    auto callback=rack.addFromRow;int calls=0;
    rack.addFromRow=[&]{++calls;};
    rack.row0=rack.channels().getNumChildren();
    rack.mouseDown(mouse(19,74,19));rack.mouseUp(mouse(19,74,19));
    test(callback&&calls==1,"Beat Rack drop row left click");rack.addFromRow=callback;
    auto sound=[&]{
      int ix=e.midiTarget;
      if(ix<0||ix!=u.chosen||e.monitor)return false;
      e.pianoKey(45,true,{},ix);float peak=0;
      for(int i=0;i<36;++i){
        e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});
        peak=jmax(peak,out.getMagnitude(0,480));
      }
      e.pianoKey(45,false,{},ix);e.silenceKeys();
      return peak>.00001f;
    };
    u.rackPick(10+kks::patchCount-2,{},{});
    test(sound(),"native instrument routed and audible samples");
    int prior=e.midiTarget;
    auto plugin=kks::description(kks::standard("CrownBass"));
    u.rackPick(101,{}, {plugin});
    test(e.midiTarget!=prior&&sound(),"hosted instrument assigned new playable destination");
    u.rackPick(101,{src.file},{});
    test(e.sampleTarget.data&&e.sampleStrip>=0&&e.midiTarget<0,"sample picker assignment");
    setApplicationReturnValue(failures);quit();
  });return;
}
