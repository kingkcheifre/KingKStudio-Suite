if((args=="--marquee217"||args=="--roll216"||args=="--transport207"||args=="--playlist-pass"||args=="--workflow-local") && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"
   && File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;launch(false);
  Timer::callAfterDelay(1000,[this,marquee217=args=="--marquee217",roll216=args=="--roll216",local=args=="--workflow-local",transport=args=="--transport207"]{
    auto& u=window->frame->desk;auto& s=u.song;auto& e=u.engine;
    auto dir=kks::root().getChildFile(Uuid().toString());dir.createDirectory();
    auto log=kks::root().getChildFile(local?"Workflow.txt":"Playlist.txt");log.replaceWithText("");
    int failures=0;
    auto test=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
#include "Workspace226.h"
#include "Stems222.h"
    u.install(false,{});u.setMode(false);s.bpm=120;s.master=0;s.guard.enabled=false;
    if(marquee217){
      auto& r=u.roll;auto pat=u.beat.pattern;auto ch=u.beat.active();
      ch.removeAllChildren(nullptr);pat.setProperty("steps",256,nullptr);
      for(int step:{26,38,42,54})u.bank.addNote(ch,60,step*.25,.25,90);
      u.bank.addNote(ch,64,10.5,.25,90);
      u.activatePattern(pat);u.openView(3);
      // Wait for the queued workspace layout before sampling grid coordinates.
      Timer::callAfterDelay(300,[this,&r,ch,log]{
      r.low=54;r.cols=16;r.first=32;r.ranges();
      int x0=r.px(10),y0=r.py(61),y1=r.py(58);
      auto grid=[&r,x0,y0](int x,int y,bool ctrl=false){
        auto t=Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(x,y),
          ModifierKeys(ModifierKeys::leftButtonModifier|(ctrl?ModifierKeys::ctrlModifier:0)),
          1,0,0,0,0,&r,&r,t,Point<float>(x0,y0),t,1,x!=x0);
      };
      int right=r.left()+r.cols*r.width(),left=r.left();
      r.mouseDown(grid(x0,y0));r.mouseDrag(grid(right,y1));
      // Only one drag event per edge. The real message loop drives the held selection.
      Timer::callAfterDelay(1100,[this,&r,log,grid,x0,y0,y1,right,left,ch]{
        bool forward=r.first>42&&r.marquee.getX()==r.px(10)&&r.group.size()==2&&
          r.group.contains(ch.getChild(2))&&r.group.contains(ch.getChild(3));
        log.appendText(String(forward?"PASS ":"FAIL ")+"held right, first "+String(r.first)+" notes "+String(r.group.size())+"\n");
        r.mouseUp(grid(right,y1));r.first=32;r.ranges();
        r.mouseDown(grid(x0,y0,true));r.mouseDrag(grid(left,y1,true));
        Timer::callAfterDelay(1100,[this,&r,log,grid,left,y1,ch,forward]{
          int at=r.first;r.mouseUp(grid(left,y1,true));
          bool back=at<26&&r.marquee.getRight()==r.px(10)&&r.group.size()==2&&
            r.group.contains(ch.getChild(0))&&r.group.contains(ch.getChild(1));
          log.appendText(String(back?"PASS ":"FAIL ")+"held left, first "+String(at)+" notes "+String(r.group.size())+"\n");
          Timer::callAfterDelay(160,[this,&r,log,at,forward,back]{
            bool released=r.first==at&&r.drag==0&&r.group.size()==2;
            log.appendText(String(released?"PASS ":"FAIL ")+"release stops scroll and keeps notes\n");
            setApplicationReturnValue(forward&&back&&released?0:1);quit();
          });
        });
      });
      });
      return;
    }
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
    if(SystemStats::getEnvironmentVariable("KKS_DRAG227","")=="1"){
      auto shoot=[&](Component& c,String name){
        auto im=c.createComponentSnapshot(c.getLocalBounds());
        FileOutputStream stream(kks::root().getChildFile(name+".png"));
        stream.setPosition(0);stream.truncate();
        test(im.isValid()&&PNGImageFormat().writeImageToStream(im,stream),name);
      };
      auto gestureEvent=[&](int ax,int ay,int bx,int by){
        auto t=Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(bx,by),ModifierKeys(ModifierKeys::leftButtonModifier),
          1,0,0,0,0,&u,&u,t,Point<float>(ax,ay),t,1,ax!=bx||ay!=by);
      };
      auto& r=u.roll;auto pat=u.beat.pattern;auto ch=u.beat.active();
      ch.removeAllChildren(nullptr);pat.setProperty("steps",64,nullptr);
      u.bank.addNote(ch,60,2,.5,95);u.activatePattern(pat);
      if(SystemStats::getEnvironmentVariable("KKS_CLIPS_ONLY","")!="1"){
      u.openView(3);u.drawPage();
      r.first=4;r.low=60-r.rows()/2;r.cols=16;r.snap=true;r.quantum=.25;r.ranges();
      int gx=r.px(2)+r.width()+4,gy=r.py(60)+r.rowHeight/2;
      auto ev=[&](int px,int py){return gestureEvent(gx,gy,px,py);};
      shoot(r,"Note-before");r.mouseDown(ev(gx,gy));
      r.first+=2;r.low++;r.ranges();
      auto last=ev(gx+r.width()*3,gy-r.rowHeight*2);
      r.mouseDrag(last);shoot(r,"Note-held");r.mouseUp(last);shoot(r,"Note-release");
      test(std::abs(double(ch.getChild(0)["beat"])-3.25)<1.e-6&&int(ch.getChild(0)["pitch"])==63,"note grab after scroll");
      }
      u.openView(0);u.windows[0].maximize();u.drawPage();
      u.first=0;u.origin=1;u.zoom=2;u.setTool(0);u.row=60;u.beat.snap=true;
      s.clips={{pat["id"].toString(),0,1.5,.75,false}};
      s.lanes[1].playlistRow=2;s.lanes[1].start=2;u.changed();
      auto& body=u.windows[0].body;
      for(int pass=0;pass<2;++pass){
        String name=pass?"Audio":"Pattern";int py=u.top+pass*120+32;
        // x() maps elapsed visible time. The viewport advances another 250 ms during the gesture.
        int a=x((pass?2.25:1.875)-u.origin),b=x((pass?3.25:2.625)-u.origin);
        u.beat.snap=!pass;
        shoot(body,name+"-before");
        u.arrDown(gestureEvent(a,py,a,py));
        test(!u.boxing&&!u.trimming&&(pass?u.dragLane==1:u.dragClip==0),name+" hit clip body");
        u.origin+=.25;
        auto drop=gestureEvent(a,py,b,py+60);
        u.arrDrag(drop);shoot(body,name+"-held");
        double held=pass?s.lanes[1].start:s.clips[0].start;
        u.arrUp(drop);shoot(body,name+"-release");
        double t=pass?s.lanes[1].start:s.clips[0].start;
        test(std::abs(held-t)<1.e-8&&std::abs(t-(pass?3.25:2.5))<.01&&
          (pass?s.lanes[1].playlistRow:s.clips[0].track)==pass*2+1,name+" grab and release "+String(t,5));
      }
      setApplicationReturnValue(failures);quit();return;
    }
    auto gesture=[&](int from,int to,int y,bool back=false){
      u.arrDown(mouse(from,y,from));
      if(from!=to)u.arrDrag(mouse(to,y,from));
      if(back){u.arrDrag(mouse(from,y,from));u.arrDrag(mouse(to,y,from));}
      u.arrUp(mouse(to,y,from));
    };
    int y=u.top+23;
    if(roll216){
      auto& r=u.roll;auto pat=u.beat.pattern;auto ch=u.beat.active();
      ch.removeAllChildren(nullptr);pat.setProperty("steps",256,nullptr);
      u.bank.addNote(ch,60,0,4,100);u.activatePattern(pat);
      e.seek(.2);e.play(true);
      auto pumpRoll=[&]{e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});};
      pumpRoll();auto start=e.cursor.load();auto* node=e.graph.channels[0].get();
      u.activatePattern(pat,true);u.openView(3);r.setSize(800,410);r.first=32;r.cols=16;r.ranges();
      int mid=r.left()+8*r.width(),right=r.left()+16*r.width();
      r.mouseDown(mouse(mid,45,mid));
      for(int i=0;i<10;++i){r.edgeTime-=60;r.mouseDrag(mouse(right,45,mid));pumpRoll();}
      test(r.first>32&&r.highlight.from==10&&r.highlight.to==(r.first+16)*.25,"forward held ruler drag");
      for(int i=0;i<24;++i){r.edgeTime-=60;r.mouseDrag(mouse(r.left(),45,mid));pumpRoll();}
      test(r.first<32&&r.highlight.to==10&&r.highlight.from==r.first*.25,"reverse held ruler drag");
      r.prepareRollNotes();auto n=ch.getChild(0);n.setProperty("beat",r.first*.25,nullptr);r.prepareRollNotes();
      test(r.visibleNotes[1].size()==1&&r.spans[1][0].start==r.first*.25,"cached note invalidation");
      r.follow(r.first+1,true);test(r.playingNote(n),"active note follows cursor");
      u.windows[3].hide();pumpRoll();
      test(e.playing&&e.cursor.load()>start+.34&&node==e.graph.channels[0].get()&&out.getMagnitude(0,480)>.001f,"song audio advances without graph swap");
      e.play(false);r.mouseUp(mouse(r.left(),45,mid));
      auto cue=u.patternCue();
      test(cue.rangeOnly&&cue.inPoint==r.highlight.from*.5&&cue.outPoint==5,"released range reaches pattern cue");
      setApplicationReturnValue(failures);quit();return;
    }
#include "Workflow225.h"
#include "Workflow224.h"
#include "Workflow223.h"
#include "Workflow220.h"
    if(transport){
#include "Transport207.h"
    }
    if(local){
#include "WorkflowLocal.h"
      setApplicationReturnValue(failures);quit();return;
    }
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
    u.setTool(0);
    gesture(x(.125),x(.5),166);
    test(s.inPoint==.125&&s.outPoint==.5,"arrange range");
    gesture(x(.5),x(.375),166);gesture(x(.125),x(.25),166);
    test(s.inPoint==.25&&s.outPoint==.375,"range edge adjustment");
    u.rangeCommand(1);test(e.playing&&e.cursor==.25&&e.end==.375&&!e.loop,"play once");
    u.rangeCommand(2);test(e.loop&&e.loopIn==.25,"loop range");e.play(false);
    for(double tail:{0.,.125}){
      kks::Export part(s,dir.getChildFile(Uuid().toString()),false,48000,24,tail);
      part.begin=.25;part.finish=.375;part.startThread();part.waitForThreadToExit(-1);
      kks::Lane clip;clip.file=part.dir.getChildFile("00 Stereo mix.wav");u.lib.read(clip);
      test(clip.data&&clip.data->getNumSamples()==6000+int(48000*tail)&&clip.data->getSample(0,1000)>.2f&&
        (!tail||std::abs(clip.data->getSample(0,9000))<.0001f),"bounded render / no later dry audio");
    }
    u.rangeCommand(4);test(!s.outPoint&&!s.loop,"clear range");
    {
      kks::MixGraph probe;probe.build(s,u.lib);probe.prepare(48000);probe.measure=true;
      AudioBuffer<float> block(2,512);
      for(int i=0;i<40;i++)probe.render(block,.14+i*512./48000.,48000,s.bpm,512,true,-1,nullptr,nullptr,false);
      auto meter=probe.channels[1]->meter;
      test(meter.frames==20480&&meter.rms()>-18&&meter.share(0)>.9,"Engineer live channel levels / bands");
      auto mix=s;mix.lanes[0].kind="strip";mix.lanes[0].bus.clear();mix.lanes[1].bus.clear();
      auto report=kks::Engineer::recommend(mix,{meter,meter},1,1);
      test(report.contains("masking")&&mix.lanes[1].gain<s.lanes[1].gain&&mix.lanes[1].pan>0,"Engineer masking / gain / placement");
      kks::Dynamics d;block.clear();FloatVectorOperations::fill(block.getWritePointer(0),1.1f,512);
      kks::MixReading loud;loud.push(block,512,48000);d.process(block,512,48000,1,true);
      test(loud.clips==512&&block.getSample(0,511)<.5f,"Engineer clipping / linked compression");
      auto session=dir.getChildFile("Engineer.kks");kks::Song restored;
      mix.lanes[1].compression=.42f;
      test(u.lib.save(mix,session)&&u.lib.load(session,restored)&&std::abs(restored.lanes[1].compression-.42f)<.0001,"Engineer session");
      u.auditionMix(mix,.25);test(e.graph.channels[1]->lane.compression==.42f&&s.lanes[1].compression==0,"isolated B preview");
      u.auditionMix(s,.25);test(e.graph.channels[1]->lane.compression==0,"A restore");e.play(false);
      auto unchanged=s;kks::Engineer::recommend(unchanged,{meter,meter},3,0);
      test(unchanged.lanes[1].gain==s.lanes[1].gain,"Engineer zero intensity");
    }
    #include "MasterPassTest.h"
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
#include "RollPass.h"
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
    auto child=rack.active(),hosted=rack.channels().getChild(rack.selected-1),native=rack.channels().getChild(rack.selected-2);
    int sampleIndex=e.sampleStrip,pluginIndex=u.number(hosted["instrument"].toString())-1;
    u.addLayer();auto source=rack.active();
    test(u.linkChild(source,child,true)&&u.linkChild(source,native,true)&&u.linkChild(source,hosted,true),"link sample, native and hosted");
    test(!u.linkChild(source,child,true)&&!u.linkChild(source,source,true),"reject duplicate and recursive layer");
    u.moveChild(source,2,-1);
    auto children=kks::layerChildren(source);
    test(children.size()==3&&children[1]==hosted,"child order");
    child.setProperty("layerTune",12,nullptr);child.setProperty("layerVelocity",50,nullptr);
    child.setProperty("pan",-1.,nullptr);child.setProperty("volume",.5,nullptr);
    u.bank.addNote(source,60,0,1,100);
    s.clips.clear();s.clips.push_back({rack.pattern["id"].toString(),0,0,1,false});
    u.changed();
    kks::MixGraph batch;batch.build(s,u.lib);
    auto& sampleHits=batch.channels.at(sampleIndex)->hits;
    test(sampleHits.size()==1&&sampleHits[0].pitch==72&&sampleHits[0].velocity==25&&sampleHits[0].pan==-1.f,"sample route tune velocity volume and pan");
    test(batch.channels.at(pluginIndex)->hits.size()==1&&batch.channels.at(prior)->hits.size()==1,"one scheduled hit per instrument");
    u.bank.addNote(child,72,0,1,90);
    kks::MixGraph collision;collision.build(s,u.lib);
    test(collision.channels.at(sampleIndex)->hits.size()==1,"direct child and layer collision");
    child.removeChild(child.getNumChildren()-1,nullptr);
    child.setProperty("layerSolo",true,nullptr);
    test(kks::layerChildren(source).size()==1,"solo child");
    child.setProperty("layerMute",true,nullptr);
    test(kks::layerChildren(source).empty(),"muted solo silent");
    child.setProperty("layerMute",false,nullptr);u.changed();
    auto keyboard=[&](bool usb){
      if(usb)e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOn(1,60,uint8(100)));
      else e.pianoKey(60,true,{},e.midiTarget,100);
      float peak=0;
      for(int block=0;block<12;++block){
        e.audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,480,{});
        peak=jmax(peak,out.getMagnitude(0,480));
      }
      if(usb)e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOff(1,60));
      else e.pianoKey(60,false,{},e.midiTarget);
      return peak>.00001f;
    };
    test(e.midiTarget==-2&&keyboard(false),"live sample layer");
    child.setProperty("layerSolo",false,nullptr);u.changed();
    test(e.layerParts.size()==3&&keyboard(true),"simulated MIDI layer");
    hosted.setProperty("layerSolo",true,nullptr);u.changed();
    test(e.layerParts.size()==1&&e.layerParts[0].target==pluginIndex&&keyboard(false),"live hosted solo");
    hosted.setProperty("layerSolo",false,nullptr);
    u.changed();
    u.releaseKeys();
    auto& strip=s.lanes.at(pluginIndex);
    auto oldRack=strip.rack;
    strip.name="Batch A";strip.autoLabel.clear();strip.mixerColour=4;
    strip.bus=s.lanes.at(sampleIndex).rack->id;
    // Keep the send on a different destination from the main bus.
    strip.send=s.lanes[0].rack->id;strip.wet=.4f;
    auto& env=s.envelopes.emplace_back();env.rack=oldRack->id;
    auto oldPos=u.mixerPosition(pluginIndex);
    u.moveMixer(pluginIndex,-1);
    u.moveMixer(pluginIndex,1);
    test(u.mixerPosition(pluginIndex)==oldPos&&strip.send==s.lanes[0].rack->id&&strip.wet==.4f,"move right retains send");
    u.moveMixer(pluginIndex,-1);
    test(u.mixerPosition(pluginIndex)==oldPos-1&&s.lanes[pluginIndex].rack==oldRack&&
         !oldRack->slots.empty()&&s.envelopes.back().rack==oldRack->id,"move preserves insert and automation");
    std::set<int> seen;
    test(u.reaches(pluginIndex,sampleIndex,seen),"reject inverse route");
    u.chosen=sampleIndex;
    auto project=dir.getChildFile("Batch.kks");kks::Song copy;
    bool recalled=u.lib.save(s,project)&&u.lib.load(project,copy);
    test(recalled&&copy.lanes.at(pluginIndex).name=="Batch A"&&copy.lanes.at(pluginIndex).mixerColour==4&&
      copy.lanes.at(pluginIndex).bus==strip.bus&&copy.mixerOrder==s.mixerOrder,"mixer recall");
    auto saved=copy.patterns.getChildWithProperty("id",rack.pattern["id"]).getChildWithName("Channels").getChild(rack.selected);
    auto restored=kks::layerChildren(saved);
    test(restored.size()==3&&int(restored[0]["layerTune"])==12&&int(restored[0]["layerVelocity"])==50&&
      restored[1]["instrument"]==hosted["instrument"],"layer recall");
    test(u.linkChild(source,child,false)&&kks::layerChildren(source).size()==2&&child.getParent()==rack.channels(),"unlink preserves original");
    u.resetMixer(pluginIndex);
    test(u.lane().rack->id==oldRack->id&&!u.lane().rack->slots.empty()&&u.lane().bus.isEmpty(),"reset keeps generator");
    setApplicationReturnValue(failures);quit();
  });return;
}
