// Run only against the isolated staged bundle and a temporary profile.
if(args=="--crown-flow"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
   File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME",""))){
  kks::suiteProbe=true;
  launch(false);
  Timer::callAfterDelay(1500,[this]{
    auto& u=window->frame->desk;
    auto log=kks::root().getChildFile("CrownFlow.txt");log.replaceWithText("");
    int failures=0;
    auto check=[&](bool ok,String name){log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");if(!ok)++failures;};
    u.install(false,{});u.resetLayout();u.refreshPage();u.tree();
    auto mouse=[&](Point<int> pt,Point<int> origin){
      auto t=Time::getCurrentTime();
      return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt.toFloat(),ModifierKeys(ModifierKeys::leftButtonModifier),
        1,0,0,0,0,&u,&u,t,origin.toFloat(),t,1,pt!=origin);
    };
    auto drag=[&](int index,Point<int> target){
      if(index<0||index>=int(u.entries.size()))return false;
      u.scroll=jmax(0,index-2);
      Point<int> src(42,201+23*(index-u.scroll));
      u.mouseDown(mouse(src,src));u.mouseDrag(mouse(target,src));
      bool valid=u.dragging&&u.draggingAudio;
      u.mouseUp(mouse(target,src));return valid&&!u.dragging;
    };
    auto dest=[&](int row){return u.getLocalPoint(&u.beat,Point<int>(174,76+33*(row-u.beat.row0)));};
    auto factory=[&](int i){
      for(int k=0;k<int(u.entries.size());k++)if(u.entries[k].factory==i)return k;
      return -1;
    };
    int count=u.beat.channels().getNumChildren();
    check(drag(factory(kks::patchCount-3),dest(0))&&u.beat.channels().getNumChildren()==count+1&&
      u.instrumentWindow.isVisible()&&u.roll.performance,"drag Virtual Guitar to Beat Rack");
    auto channel=u.beat.active();
    if(channel.hasProperty("instrument")){
      auto rackId=channel["instrument"].toString();
#include "../tests/Acceptance.h"
      auto mixer=u.number(rackId);
      u.bank.addNote(channel,45,.25,.375,83);
      u.roll.groupEdit(50);u.roll.groupEdit(104);u.roll.groupEdit(122);
      auto intact=[&]{
        auto c=u.beat.active();auto n=c.getChild(0);
        return c["instrument"].toString()==rackId&&u.number(rackId)==mixer&&c.getNumChildren()==1&&
          int(n["pitch"])==45&&double(n["beat"])==.25&&double(n["length"])==.375&&int(n["velocity"])==83&&int(n["technique"])==4&&int(n["stroke"])==2;
      };
      for(int patch:{kks::patchCount-2,kks::patchCount-1}){
        u.instrumentWindow.hide();u.openView(2);u.tree();
        check(drag(factory(patch),dest(u.beat.selected))&&intact()&&u.instrumentWindow.isVisible()&&
          u.instrument.stringsMode==-kks::patches[patch].program,"replace with "+String(kks::patches[patch].name)+" retaining notes, lane and articulation");
        if(u.instrument.stringsMode==4)checkNeck();
      }
      u.instrumentWindow.hide();
      for(auto name:{"CrownGuitar","CrownBass"}){
        auto desc=kks::description(kks::standard(name));
        if(!desc.isInstrument){check(false,String(name)+" absent");continue;}
        check(std::count_if(u.catalog.begin(),u.catalog.end(),[&](const auto& d){return d.name==name;})==1,String(name)+" auto-indexed once");
        u.expanded.addIfNotAlreadyThere("Plugin Library");u.expanded.addIfNotAlreadyThere("All instruments");
        u.tree();u.openView(2);
        int entry=-1;
        for(int k=0;k<int(u.entries.size());k++){
          auto& row=u.entries[k];
          if(row.plugin>=0&&u.catalog[row.plugin].name==name&&row.group=="Registered"){entry=k;break;}
        }
        bool ok=drag(entry,dest(u.beat.selected));
        auto& slots=u.song.lanes[mixer-1].rack->slots;
        check(ok&&intact()&&u.roll.performance&&!slots.empty()&&slots.front()->desc.name==name,String(name)+" library drag and mapped lane");
        if(slots.empty())continue;
        auto measure=[&](int technique,int stroke,bool reset){
          kks::Slot unit;unit.desc=desc;
          if(!unit.load(48000))return -1.f;
          AudioBuffer<float> b(2,256);float late=0,attack=0;
          for(int i=0;i<64;++i){
            MidiBuffer midi;b.clear();
            if(i==0){
              if(technique)midi.addEvent(MidiMessage::controllerEvent(1,117,technique),0);
              if(stroke)midi.addEvent(MidiMessage::controllerEvent(1,119,stroke),0);
              midi.addEvent(MidiMessage::noteOn(5,45,uint8(95)),0);
            }
            if(i==20&&reset)midi.addEvent(MidiMessage::allNotesOff(1),0);
            unit.plugin->processBlock(b,midi);
            if(i<16)attack=jmax(attack,b.getMagnitude(0,256));
            if(i>45)late=jmax(late,b.getMagnitude(0,256));
          }
          return attack>.00001f?late:-1.f;
        };
        float open=measure(4,1,false),muted=measure(1,1,false),up=measure(4,2,false),stop=measure(4,1,true);
        check(open>.0001f&&muted>=0&&muted<open*.15f,String(name)+" CC117 open/mute "+String(open,6)+"/"+String(muted,6));
        check(up>0&&std::abs(open-up)>.001f,String(name)+" CC119 stroke "+String(up,6));
        check(stop>=0&&stop<.00001f,String(name)+" transport panic "+String(stop,6));
      }
      auto path=kks::root().getChildFile("Performance.kks");u.store(path);u.install(false,path);
      check(intact()&&u.roll.performance&&u.engine.midiTarget==mixer-1,"saved hosted instrument, lane and note recall");
      if(isPositiveAndBelow(mixer-1,int(u.song.lanes.size()))){
        auto& loaded=u.song.lanes[mixer-1].rack->slots;
        check(!loaded.empty()&&loaded.front()->plugin&&loaded.front()->desc.name=="CrownBass","reloaded VST3 active");
      }
    }
    setApplicationReturnValue(failures);quit();
  });return;
}
