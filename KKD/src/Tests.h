#if defined(KKD_TESTS)
#include <cstdio>
#include "../../ReviewViews.h"
#include "../../EditorFitChecks.h"
#include "ProductionRender.h"
#include "ProductionLiveCheck.h"
#include "ApprovedCheck.h"
#include "MetalCheck.h"
#include "CrocellCheck.h"
#include "ProductionMatrixCheck.h"
int checks() {
  ScopedJuceInitialiser_GUI gui;
  double loadStarted=Time::getMillisecondCounterHiRes();
  auto e = std::make_unique<Engine>();
  if(SystemStats::getEnvironmentVariable("KKD_LOAD_TIMING","")=="1") std::fprintf(stderr,"KKD engine and sample-map initialization: %.2f ms\n",Time::getMillisecondCounterHiRes()-loadStarted);
  auto &p = *e;
  if(SystemStats::getEnvironmentVariable("KKD_PRODUCTION_V2_CHECK","")=="1")return checkProductionV2(p);
  if(SystemStats::getEnvironmentVariable("KKD_CROCELL_CHECK","")=="1")return checkCrocell(p);
  if(SystemStats::getEnvironmentVariable("KKD_BANK_CHECK","")=="1")return checkBankSelection(p);
  if(SystemStats::getEnvironmentVariable("KKD_METAL_CHECK","")=="1")return checkMetalShells(p);
  auto metalRender=SystemStats::getEnvironmentVariable("KKD_METAL_RENDER","");
  if(metalRender.isNotEmpty())
    return renderProduction(p,File(SystemStats::getEnvironmentVariable("KKD_MIDI_DIR","")),File(metalRender));
  // Existing checks compare the original Muldjord production renders.
  p.lib->metalReady=false;
  auto approved=SystemStats::getEnvironmentVariable("KKD_APPROVED_CHECK","");
  if(approved.isNotEmpty())return checkApprovedProduction(p,File(approved));
  auto live=SystemStats::getEnvironmentVariable("KKD_LIVE_CHECK","");
  if(live.isNotEmpty())return checkProductionLive(p,File(live));
  auto renderDir=SystemStats::getEnvironmentVariable("KKD_RENDER_DIR","");
  if(renderDir.isNotEmpty())
    return renderProduction(p,File(SystemStats::getEnvironmentVariable("KKD_MIDI_DIR","")),File(renderDir));
  if(SystemStats::getEnvironmentVariable("CROWN_FIT","")=="1")return EditorFit::run(p,1216,795);
  auto dir = File::getCurrentWorkingDirectory();
  int errors = 0;
  auto check = [&](bool val, String name) {
    printf("%s %s\n", val ? "OK" : "FAIL", name.toRawUTF8());
    if (!val)
      errors++;
    fflush(stdout);
  };
  if(SystemStats::getEnvironmentVariable("KKD_MULDJORD_CHECK","")=="1"){
    check(p.nativeKit && p.mixReady==7 && p.lib->full.takes==302,"Full kit and Classic default");
    if(!p.nativeKit)return errors;
    p.prepareToPlay(48000,512);
    p.outputs(false);
    p.human=0;
    p.feel.v[Feel::RR]=0;
    p.autoDoubleKick=false;
    for(int id:{0,1,2,4,5,7,9,10,11,12,13,14,15,16,17,18}){
      int key=MuldjordBank::note[id];
      auto& pool=p.bakedMode()?p.lib->baked[7].notes[key]:p.lib->full.notes[key];
      std::set<Sample*> reached;
      for(int vel=1;vel<=127;++vel){
        p.silence();
        p.message(MidiMessage::noteOn(10,key,(uint8)vel));
        reached.insert(p.voices[0].sample);
      }
      bool all=reached.size()==pool.size();
      for(auto& sound:pool)all &= reached.count(sound.get())!=0;
      check(all && p.flash[id]>0,"All recorded takes on note "+String(key));
    }
    check(p.lib->splashReady,"All Naked Drums Splash microphones loaded");
    const int keys[20]={36,35,38,40,37,42,23,46,44,48,47,45,59,41,49,57,51,53,52,55};
    View mappingView(p);
    for(int id=0;id<20;++id){
      p.silence();
      p.message(MidiMessage::noteOn(10,keys[id],(uint8)115));
      bool source=false;
      auto* sample=p.voices[0].sample;
      if(id==19)source=sample==p.lib->splash[1][0][0].get();
      else if(id==3||id==6||id==8)source=sample==p.lib->s[id][4][0].get();
      else for(auto& s:(p.bakedMode()?p.lib->baked[7].notes[MuldjordBank::note[id]]:p.lib->full.notes[MuldjordBank::note[id]]))source|=sample==s.get();
      check(p.map[keys[id]]==id && source && p.flash[id]>0,
            "MIDI source and feedback "+String(keys[id]));
      check(mappingView.locate(mappingView.centre(id))==id,"Artwork target "+String(id));
    }
    p.silence();p.message(MidiMessage::noteOn(10,112,(uint8)115));
    bool bell=false;
    for(auto& s:(p.bakedMode()?p.lib->baked[7].notes[55]:p.lib->full.notes[55]))bell|=p.voices[0].sample==s.get();
    check(p.map[112]==47&&bell&&p.flash[12]>0&&p.flash[20]>0,"Left ride bell source");
    p.silence();p.message(MidiMessage::noteOn(10,55,(uint8)115));
    check(p.voices[0].sample==p.lib->splash[1][0][0].get()&&
          p.voices[1].sample==p.lib->splash[1][0][1].get()&&
          p.voices[2].sample==p.lib->splash[1][0][2].get()&&p.flash[19]>0&&p.flash[15]==0,
          "GM 55 plays three Splash microphones only");
    auto clickTarget=[&](Point<float> point,int selected,int sounding,bool bell=false){
      p.silence();
      auto now=Time::getCurrentTime();
      MouseEvent event(Desktop::getInstance().getMainMouseSource(),point,
                       ModifierKeys(ModifierKeys::leftButtonModifier),1.f,0,0,0,0,
                       &mappingView,&mappingView,now,point,now,1,false);
      mappingView.mouseDown(event);
      bool selection=mappingView.id==selected;
      Buf audio(2,512);MidiBuffer midi;
      p.processBlock(audio,midi);
      auto* sample=p.voices[0].sample;
      bool source=false;
      if(sounding==19){
        for(auto& layer:p.lib->splash)for(auto& take:layer)source|=sample==take[0].get();
      }else if(sounding==3||sounding==6||sounding==8){
        for(auto& take:p.lib->s[sounding])source|=sample==take[0].get();
      }else{
        int key=bell?55:MuldjordBank::note[sounding];
        for(auto& take:(p.bakedMode()?p.lib->baked[7].notes[key]:p.lib->full.notes[key]))source|=sample==take.get();
      }
      return selection&&source&&p.flash[sounding]>0&&(!bell||p.flash[20]>0)
             &&audio.getMagnitude(0,512)>0;
    };
    for(int id=0;id<20;++id)
      check(clickTarget(mappingView.centre(id),id,id),"Click selection, source, audio and flash "+String(id));
    check(clickTarget(mappingView.platePoint(273,114),12,12,true),"Left ride bell click");
    check(p.map[52]==18 && p.lib->full.notes[52].size()==12,"China map and recordings");
    View view(p);
    check(view.locate(view.centre(18))==18,"Far right China hit");
    for(int profile=0;profile<8;++profile){
      p.selectMix(profile);p.silence();
      Buf audio(2,512);MidiBuffer midi;
      midi.addEvent(MidiMessage::noteOn(10,52,(uint8)118),0);
      float peak=0;
      for(int block=0;block<20;++block){
        p.processBlock(audio,midi);
        peak=jmax(peak,audio.getMagnitude(0,512));
      }
      check(peak>0 && peak<1 && p.flash[18]>0,"China audio and flash "+mixReadyNames[profile]);
    }
    p.inputs[8].db=-6;p.inputs[8].solo=true;
    auto state=p.state();p.selectMix(2);
    check(p.recall(*state)&&p.nativeKit&&p.inputs[8].db==-6&&p.inputs[8].solo&&
          p.mixReady==7&&!p.autoDoubleKick,"Full kit recall");
    p.resetInputs();
    p.enableAllBuses();
    p.human=0;
    p.feel.v[Feel::RR]=0;
    p.autoDoubleKick=false;
    for (double rate : {44100.,48000.,96000.}) {
      p.prepareToPlay(rate,512);
      for (int profile=0;profile<8;++profile) {
        p.selectMix(profile);
        auto render=[&](bool multi) {
          p.outputs(multi);p.reset();
          std::vector<float> result;
          Buf out(26,512);
          for(int block=0;block<12;++block) {
            MidiBuffer midi;
            if(!block) for(auto hit:std::array<std::pair<int,int>,4>{{{36,0},{38,100},{48,200},{52,300}}})
              midi.addEvent(MidiMessage::noteOn(10,hit.first,(uint8)115),hit.second);
            p.processBlock(out,midi);
            for(int k=0;k<512;++k)for(int c=0;c<2;++c) {
              float sum=out.getSample(c,k);
              if(multi)for(int j=c+2;j<26;j+=2)sum+=out.getSample(j,k);
              result.push_back(sum);
            }
          }
          return result;
        };
        auto stereo=render(false), split=render(true);
        float error=0,peak=0;
        for(size_t i=0;i<stereo.size();++i) {
          error=jmax(error,std::abs(stereo[i]-split[i]));
          peak=jmax(peak,std::abs(stereo[i]));
        }
        printf("Split %.0f Hz profile %d error %.9g peak %.6f\\n",rate,profile,error,peak);
        check(peak>0&&error<2.e-5f,"Native stereo versus summed returns");
      }
    }
    return errors;
  }
  // Existing reference tests below use the original factory content.
  if(p.nativeKit && SystemStats::getEnvironmentVariable("CROWN_VIEWS","")!="1"){
    p.chooseBank(false);p.mixReady=-1;p.factory(0);
  }
  if(SystemStats::getEnvironmentVariable("KKD_MIX213","")=="1"){
    p.enableAllBuses();p.prepareToPlay(48000,512);p.outputs(true);p.human=0;
    Buf out(26,512);
    auto render=[&](int id,int preset){
      p.reset();p.selectMix(preset);double energy=0;
      for(int block=0;block<8;block++){
        MidiBuffer events;if(!block)p.preview=id|(115<<8);p.processBlock(out,events);
        for(int c=0;c<2;c++)energy+=out.getRMSLevel(2*destination04(id)+c,0,512);
      }
      return energy;
    };
    auto verify=[&](int id){
      auto dry=render(id,0);bool ok=dry>0;
      for(int j=1;j<=7;j++){
        auto v=render(id,j);ok&=std::isfinite(v)&&v>0&&std::abs(v-dry)>1.e-6;
      }
      check(ok&&std::abs(render(id,0)-dry)<1.e-6,"split dry and seven profiles "+String(id));
    };
    check(p.lib->count==360,"factory content");
    {
      View view(p);view.tab=1;view.id=9;view.page=1;view.refresh();
      auto* choice=view.mixChoice;
      bool ok=choice&&choice->getNumItems()==8&&choice->getName()=="Mixer Preset";
      if(ok){
        for(auto* item:view.items)if(item!=choice&&item->getBounds().intersects(choice->getBounds()))ok=false;
        choice->setSelectedItemIndex(1,sendNotificationSync);view.refresh();
        int controls=0;
        for(auto* item:view.items)if(auto* s=dynamic_cast<Slider*>(item);s&&s->getProperties().contains("mixKey")){
          auto& props=s->getProperties();int i=props["strip"],k=props["mixKey"];
          ok&=std::abs(s->getValue()-p.mix[i].p[k])<.001;
          if(i==9)controls|=1<<k;
        }
        ok&=controls==127&&p.mix[9].p[Gain]==-3&&p.mix[9].p[Pan]<-.4f;
      }
      check(ok,"Mixer dropdown and seven actual strip controls");
    }
    for(int id:{0,2,9,14}){
      p.selectMix(1);p.reset();double total=0,early=0,body=0,low=0,air=0,lf=0,hf=0,pk=0;
      std::array<double,300> decay{};
      for(int n=0;n<300;n++){
        MidiBuffer events;if(!n)p.preview=id|(115<<8);p.processBlock(out,events);
        for(int j=0;j<512;j++){
          double v=out.getSample(2*destination04(id),j);
          lf+=.025842*(v-lf);hf+=.466512*(v-hf);
          low+=lf*lf;air+=(v-hf)*(v-hf);total+=v*v;decay[n]+=v*v;pk=jmax(pk,std::abs(v));
          if(n*512+j<960)early+=v*v;else if(n*512+j<5760)body+=v*v;
        }
      }
      int last=300;double tail=0;while(last&&tail<.01*total)tail+=decay[--last];
      printf("Modern %d peak %.3f low/total %.3f air/total %.3f attack/body %.2f dB decay %.0f ms\n",id,pk,low/total,air/total,10*log10(5*early/body),last*512/48.);
      check(pk>0&&pk<1&&std::isfinite(total),"modern return headroom "+String(id));
    }
    for(int id:{0,2,9,14})verify(id);
    auto imported=std::make_shared<Sample>();
    if(imported->read(p.lib->s[2][0][0]->file)){
      p.zones[2].push_back({imported,1,127,false,0,1,0});verify(2);
    }else check(false,"sample import");
    p.selectMix(5);p.mix[2].p[Gain]=-4.5f;p.mix[2].p[Drive]=.19f;MemoryBlock state;p.getStateInformation(state);
    p.selectMix(1);p.setStateInformation(state.getData(),int(state.getSize()));
    check(p.mixReady==5&&p.mix[2].bus==2&&!p.zones[2].empty(),"recall mix, import and routing");
    check(p.mix[2].p[Gain]==-4.5f&&p.mix[2].p[Drive]==.19f,"manual controls survive preset recall");
    p.factory(0);auto xml=p.state();xml->removeAttribute("mixReady");p.recall(*xml);
    auto old=p.state();old->setAttribute("mixReady",1);float original=p.mix[0].p[Gain];p.recall(*old);
    auto saved=p.state();p.recall(*saved);
    check(std::abs(p.mix[0].p[Gain]-original+2)<.001,"old preset offset applied exactly once");
    p.recall(*xml);
    check(p.mixReady==-1,"legacy mix unchanged");
    p.outputs(false);p.reset();p.preview=2;MidiBuffer midi;p.processBlock(out,midi);
    check(out.getMagnitude(0,0,512)>0,"stereo output");
    return errors;
  }
  if(SystemStats::getEnvironmentVariable("KKD_FIRST_HIT","")=="1"){
    p.prepareToPlay(48000,512);p.outputs(false);
    for(int size:{192,480,1024}){
      Buf buf(2,size);float floor=1;
      for(int i=0;i<16;++i){
        p.silence();MidiBuffer midi;
        if(i%2==0)midi.addEvent(MidiMessage::allNotesOff(1),0);
        if(i%3==0)midi.addEvent(MidiMessage::allSoundOff(1),0);
        p.preview=2|(100<<8);
        p.processBlock(buf,midi);
        float level=buf.getMagnitude(0,size);
        midi.clear();
        for(int j=0;j<8;++j){p.processBlock(buf,midi);level=jmax(level,buf.getMagnitude(0,size));}
        floor=jmin(floor,level);
      }
      check(floor>.0001f,"snare minimum across 16 stopped resets "+String(size)+" samples "+String(floor));
    }
    return errors;
  }
  auto local=SystemStats::getEnvironmentVariable("KKD_TEST_KIT","");
  if(local.isNotEmpty()){
    auto plan=scanFolder(File(local));
    check(plan.size()==129&&p.applyPlan(plan)==129,"129 files");
    p.feel.v[Feel::RR]=1;p.reseed();
    auto play=[&](int id,int vel){
      for(auto& v:p.voices)v={};
      p.hit(id,vel,false);String out;
      for(auto& v:p.voices)if(v.sample)out+=v.sample->file.getFileName()+";";
      return out;
    };
    for(auto vel:{12,44,78,116}){
      String tag=vel==12?"Super Soft":vel==44?"Soft":vel==78?"Medium":"Hard";
      for(int j=1;j<=5;++j)check(play(2,vel)=="Snare "+tag+" "+String(1+(j-1)%4)+".wav;","band & take "+tag);
    }
    check(play(p.mappedHit(84),90).startsWith("Flam")&&play(p.mappedHit(85),90).startsWith("Roll"),"articulations");
    check(play(14,100).startsWith("Crash 1 ")&&play(p.mappedHit(86),100).startsWith("Crash 3 "),"crashes");
    for(int j=1;j<=5;++j){
      String n(j);auto actual=play(18,90);
      check(actual=="China OH "+n+".wav;"+(j==2?String():"China Room "+n+".wav;"),"mic sync "+actual);
    }
    return errors;
  }
  if(SystemStats::getEnvironmentVariable("CROWN_VIEWS","")=="1"){
    check(p.effectiveRate()==120,"initial tempo");
    p.prepareToPlay(48000,512);p.outputs(false);p.human=0;
    Editor ui(p);ui.setSize(1350,882);auto& view=ui.view;view.tab=0;view.refresh();
    for(int i=0;i<20;i++){
      auto xy=view.centre(i);
      check(view.locate(xy)==i,"strike target "+String(i));
    }
    check(view.locate({25,155})<0,"ignore empty floor");
    auto click=[&](int modifiers){
      p.silence();auto t=Time::getCurrentTime();auto at=view.centre(2);
      view.mouseDown(MouseEvent(Desktop::getInstance().getMainMouseSource(),at,ModifierKeys(modifiers|ModifierKeys::leftButtonModifier),1,0,0,0,0,&view,&view,t,at,t,1,false));
      Buf buf(2,512);MidiBuffer midi;float peak=0;
      for(int j=0;j<4;j++){buf.clear();p.processBlock(buf,midi);peak=jmax(peak,buf.getMagnitude(0,512));}
      return peak;
    };
    float soft=click(ModifierKeys::shiftModifier),hard=click(ModifierKeys::ctrlModifier);
    check(soft>0&&hard>soft&&p.flash[2]>.01f,"unarmed mouse audition and velocity");
    p.mix[2].mute=true;check(click(0)<.00001f,"muted audition");p.mix[2].mute=false;
    auto render=[&](int page,String name){view.tab=page;view.refresh();ui.resized();check(ReviewViews::save(ui,name),name);};
    render(0,"Kit");render(3,"Customize");render(1,"Mixer");render(2,"Grooves");
    view.lab.composeDialog();
    if(auto* w=dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent())){
      check(ReviewViews::save(*w,"Composer"),"composer dialog");w->exitModalState(0);
    }else ++errors;
    return errors;
  }
  check(p.lib->count == 360, "Factory bank");
  {
    auto original = p.state();
    p.feel.v[Feel::RR] = 0;
    p.autoDoubleKick = true;
    auto independent = p.state();
    p.autoDoubleKick = false;
    p.recall(*independent);
    p.hit(0, 100);
    p.hit(0, 100);
    check(p.alternate == 2 && !p.feel.v[Feel::RR], "Alternating feet without RR");
    independent->removeAttribute("autoDoubleKick");
    p.recall(*independent);
    check(!p.autoDoubleKick, "Legacy RR off disables alternating feet");
    p.feel.v[Feel::RR] = 100;
    p.hit(0, 100);
    p.hit(0, 100);
    check(!p.alternate && p.rr[0][2] == 2, "RR without alternating feet");
    p.recall(*original);
  }
  check(p.clips.size() == 156, "grooves");
  Buf b(2, 512);
  MidiBuffer m;
  auto run = [&](int note, int velocity, int time = 0) {
    m.clear();
    if (note >= 0)
      m.addEvent(MidiMessage::noteOn(10, note, (uint8)velocity), time);
    p.processBlock(b, m);
    return b.getRMSLevel(0, 0, 512);
  };
  bool crown=SystemStats::getEnvironmentVariable("KKD_CROWN_TEST","")=="1";
  for (int sr : {44100, 48000, 96000}) {
    p.prepareToPlay(sr, 512);
    p.human = 0;
    float a = run(38, 32, 123);
    check(b.getMagnitude(0, 123) == 0 && a > 0, "timing " + String(sr));
    p.silence();
    float h = run(38, 126);
    check(h > a * 1.5, "velocity");
    p.silence();
    run(36, 126);
    check(p.voices[0].id == 0, "right kick");
    auto first = p.voices[0].sample;
    run(36, 126);
    bool left = false;
    for (auto &v : p.voices)
      if (v.sample && v.id == 1)
        left = true;
    check(left, "left kick");
    p.silence();
    run(36, 126);
    check(first != p.voices[0].sample, "round robin");
    p.silence();
    run(49, 120);
    m.addEvent(MidiMessage::aftertouchChange(10, 49, 100), 0);
    p.processBlock(b, m);
    for (int i = 0; i < 4; i++)
      run(-1, 0);
    check(b.getMagnitude(0, 512) < .000001f, "aftertouch choke");
    p.silence();
    run(46, 113);
    m.addEvent(MidiMessage::controllerEvent(10, 4, 127), 12);
    p.processBlock(b, m);
    for (int i = 0; i < 4; i++)
      run(-1, 0);
    check(b.getMagnitude(0, 512) < .000001f, "pedal choke");
    p.silence();
    for (int i = 0; i < 128; i++)
      m.addEvent(MidiMessage::noteOn(10, 38, (uint8)115), i * 3);
    p.processBlock(b, m);
    check(b.getMagnitude(0, 512) <= 1 && std::isfinite(b.getSample(0, 500)), "polyphony");
  }
  p.prepareToPlay(48000, 512);
  if(crown){
    Clip a,b;
    Composer::generate(a,1,2,70,106,31,165,8);
    Composer::generate(b,1,2,70,106,31,165,8);
    bool stable=a.notes.size()==b.notes.size()&&!a.notes.empty();double last=-1;
    for(size_t i=0;stable&&i<a.notes.size();i++){
      auto h=a.notes[i],other=b.notes[i];stable=h.beat>=last&&h.beat<a.length&&h.beat==other.beat&&h.key==other.key&&h.vel==other.vel;
      last=h.beat;
    }
    check(stable,"repeatable sorted metal transitions");
    auto head=a.notes.front();
    Composer::generate(a,0,3,55,90,19,120,4);
    check(a.notes.front().key==head.key&&a.notes.front().beat==head.beat,"fill preserves opening");
    Clip fast;Composer::generate(fast,4,0,100,112,42,240,4);
    check(fast.notes.size()==64,"blast beat alternating hands and feet");
    Clip reach;reach.notes={{0,42,110},{0,38,110},{0,51,110}};Composer::resolve(reach,120);
    check(reach.notes.back().beat>.16&&reach.notes.back().vel<110,"reach and recovery constrain simultaneous hits");
    check(p.tempoLink,"new host tempo link");
    p.snareCC=16;p.message(MidiMessage::controllerEvent(10,16,114));
    p.leak[2][0]=30;p.curve=135;p.pedalLow=28;p.pedalHigh=88;p.pedalSounds=true;
    MemoryBlock state;p.getStateInformation(state);
    p.leak[2][0]=0;p.curve=100;p.position=0;p.setStateInformation(state.getData(),int(state.getSize()));
    check(p.leak[2][0]==30&&p.position==114&&p.curve==135&&p.pedalHigh==88,"profile and bleed recall");
    p.silence();run(38,115);
    check(p.scratch.getMagnitude(0,0,512)>.00001f,"snare to kick bleed");
    p.silence();p.message(MidiMessage::controllerEvent(10,4,0));p.message(MidiMessage::controllerEvent(10,4,120));
    check(p.voices[0].sample&&p.voices[0].id==8,"pedal chick");
    p.message(MidiMessage::controllerEvent(10,4,0));
    bool splash=false;for(auto& v:p.voices)if(v.sample&&v.id==7)splash=true;
    check(splash,"pedal splash");
    check(identify({},"Snare/Off-Centre/Hard.wav").id==45&&
          identify({},"Snare/Center/Soft.wav").id==44&&identify({},"Snare/Edge/Take.wav").id==46&&
          identify({},"Snare/Center/Flam.wav").id==41,"position and flam inference");
    auto centre=p.lib->s[2][0][0],middle=p.lib->s[2][2][0],edge=p.lib->s[2][4][0];
    if(centre&&middle&&edge){
      p.zones[2]={{centre,1,127,false,0,1,4},{middle,1,127,false,0,1,5},{edge,1,127,false,0,1,6}};
      p.human=0;
      auto strike=[&](int n,int cc,Sound expected){
        p.silence();p.message(MidiMessage::controllerEvent(10,16,cc));
        p.message(MidiMessage::noteOn(10,n,uint8(103)));
        return p.voices[0].sample==expected.get()&&std::abs(p.voices[0].step-expected->rate/48000.)<1.e-5;
      };
      check(strike(38,0,centre)&&strike(38,54,middle)&&strike(38,120,edge),"recorded snare zones without modeled pitch");
      p.map[90]=46;
      check(strike(90,0,edge),"fixed articulation overrides CC");
      MemoryBlock mapped;p.getStateInformation(mapped);p.map[90]=-1;p.setStateInformation(mapped.getData(),int(mapped.getSize()));
      check(p.map[90]==46&&p.zones[2].size()==3&&p.zones[2].back().articulation==6,"position mapping and zones recall");
    }else check(false,"recorded snare fixtures");
    return errors;
  }
  for (int i = 0; i < 20; i++) {
    p.silence();
    check(run(gm[i], 126) > 1e-6f, drums[i]);
  }
  p.mapping(1);
  check(p.map[44] == 6 && p.map[65] == 8 && p.map[83] == 99, "MT");
  p.mapping(2);
  check(p.map[37] == 2 && p.map[71] == 18, "GGD");
  p.mapping(3);
  check(p.map[52] == 18 && p.map[55] == 15, "SD3");
  p.mapping(4);
  check(p.map[55] == 19 && p.map[52] == 16, "EZ3");
  p.mapping(0);
  p.learn = 18;
  run(77, 99);
  check(p.map[77] == 18, "MIDI learn");
  p.silence();
  p.mix[2].bus = 1;
  bool enabled = p.getBus(false, 1)->enable(true);
  Buf buses(4, 512);
  m.addEvent(MidiMessage::noteOn(10, 38, (uint8)120), 11);
  p.processBlock(buses, m);
  printf("output %d main %f aux %f\n", int(enabled), buses.getMagnitude(0, 0, 512),
         buses.getMagnitude(2, 0, 512));
  check(enabled && buses.getMagnitude(0, 0, 512) == 0 && buses.getMagnitude(2, 0, 512) > .001,
        "stereo routing");
  p.getBus(false, 1)->enable(false);
  p.factory(2);
  p.mix[0].p[Tune] = 3;
  p.pattern = 22;
  p.song = {0, 22};
  p.arrange = true;
  auto f = dir.getChildFile("roundtrip.mid");
  check(p.exportMidi(f) && p.importMidi(f) &&
            p.clips.back().notes.size() == p.clips[0].notes.size() + p.clips[22].notes.size(),
        "MIDI I/O");
  MemoryBlock blob;
  p.getStateInformation(blob);
  p.factory(0);
  p.song.clear();
  p.setStateInformation(blob.getData(), int(blob.getSize()));
  check(p.kit == 2 && p.mix[0].p[Tune] == 3 && p.song.size() == 2 && p.map[77] == 18 &&
            p.clips.size() == 157,
        "state");
  p.arrange = false;
  p.pattern = 10;
  p.tempo = 175;
  for (int k = 0; k < 4; k++) {
    p.factory(k);
    p.beat = 0;
    p.play = true;
    auto file = dir.getChildFile("mix" + String(k) + ".wav");
    file.deleteFile();
    std::unique_ptr<AudioFormatWriter> w(
        WavAudioFormat().createWriterFor(file.createOutputStream().release(), 48000, 2, 16, {}, 0));
    auto start = Time::getMillisecondCounterHiRes();
    float peak = 0;
    double rms = 0;
    for (int i = 0; i < 375; i++) {
      run(-1, 0);
      peak = jmax(peak, b.getMagnitude(0, 512));
      rms += b.getRMSLevel(0, 0, 512);
      w->writeFromAudioSampleBuffer(b, 0, 512);
    }
    printf("Preset %d peak %.3f rms %.4f time %.2f ms per 4 s\n", k, peak, rms / 375,
           Time::getMillisecondCounterHiRes() - start);
    check(peak < 1 && rms > 1, "factory render");
  }
  p.play = false;
  p.factory(0);
  auto sf = dir.getChildFile("demo.sfz");
  sf.replaceWithText("<group> key=38\n<region> lovel=1 hivel=70 sample=bank/2-0-0.flac\n<region> "
                     "lovel=71 hivel=127 sample=bank/2-4-0.flac\n");
  check(p.sfz(sf) == 2, "SFZ velocity zones");
  check(p.addFile(dir.getChildFile("mix0.wav"), 2, true, true), "WAV layer");
  {
    auto file = dir.getChildFile("demo.ogg");
    file.deleteFile();
    std::unique_ptr<AudioFormatWriter> writer(OggVorbisAudioFormat().createWriterFor(
        file.createOutputStream().release(), 48000, 2, 16, {}, 3));
    if (writer)
      writer->writeFromAudioSampleBuffer(b, 0, 512);
  }
  check(p.addFile(dir.getChildFile("demo.ogg"), 4, false, true), "OGG import");
  auto folder = dir.getChildFile("portable");
  folder.createDirectory();
  auto x = p.state(folder);
  p.factory(0);
  check(x && p.recall(*x, folder) && p.zones[2].size() == 3 && p.zones[4].size() == 1, "portable kit");
  p.factory(0);
  p.mapping(0);
  p.human = .04f;
  auto grooves = dir.getChildFile("Grooves");
  grooves.createDirectory();
  bool ok = true;
  for (int i = 0; i < 120; i++) {
    p.pattern = i;
    ok &= p.exportMidi(grooves.getChildFile(String(i + 1).paddedLeft('0', 3) + ".mid"));
  }
  check(ok, "export 120 MIDI clips");
  p.pattern = 0;
  Editor ui(p);
  auto &rack = ui.view;
  for (int page : {0, 1}) {
    rack.tab = page ? 1 : 3;
    rack.refresh();
    int rotary = 0, vertical = 0;
    for (auto *item : rack.items)
      if (auto *s = dynamic_cast<Slider *>(item)) {
        bool f = s->getSliderStyle() == Slider::LinearVertical;
        if (f)
          vertical++;
        else if (s->isRotary())
          rotary++;
        auto old = s->getValue();
        auto str = s->getTextFromValue(old);
        check(std::abs(s->getValueFromText(str) - old) < .001, "numeric round trip");
        check(s->getValueFromText("nonsense") == old, "invalid input rejected");
        check(s->getValueFromText("999999") <= s->getMaximum(), "input range");
        check(s->isDoubleClickReturnEnabled() && s->getDoubleClickReturnValue() >= s->getMinimum() &&
                  s->getDoubleClickReturnValue() <= s->getMaximum(),
              "reset range");
        if (s->getProperties().contains("strip")) {
          int strip = int(s->getProperties()["strip"]);
          int key = int(s->getProperties()["mixKey"]);
          if (key == Gain) {
            s->setValue(s->getValueFromText("-7.5 dB"), sendNotificationSync);
            check(p.mix[strip].p[Gain] == -7.5f, "direct gain entry");
          } else {
            s->setValue((s->getMinimum() + s->getMaximum()) * .5, sendNotificationSync);
            check(std::abs(p.mix[strip].p[key] - s->getValue()) < .001, "direct strip entry");
          }
          s->setValue(old, sendNotificationSync);
        }
      }
    check(rotary == (page ? 7 : 8) && vertical == (page ? 8 : 0), "rotary and fader count");
  }
  rack.tab = 0;
  rack.refresh();
  check(SuiteChecks::themes(ui, dir, "KingKDrums"), "six kit themes");
  dir.getChildFile("mixer").createDirectory();
  rack.tab = 1;
  rack.refresh();
  check(SuiteChecks::themes(ui, dir.getChildFile("mixer"), "KingKDrums"), "six mixer themes");
  {
    auto &view = ui.view;
    auto &box = view.mainTempo;
    KeyPress space(KeyPress::spaceKey);
    p.follow = p.play = false;
    p.tempo = 165;
    check(!view.handleSpace(space, &box.field) && !p.play, "no preview while typing");
    check(view.handleSpace(space, &view) && p.play, "space starts focused preview");
    view.handleSpace(space, &view);
    check(p.play, "space autorepeat suppressed");
    view.spaceDown = false;
    check(view.handleSpace(space, &view) && !p.play, "space stops preview");
    view.spaceDown = false;
    auto enter = [&](String s) {
      box.field.setText(s, false);
      box.dirty = true;
      box.commit();
    };
    enter("201.25");
    check(p.tempo == 201.25f, "direct BPM");
    box.adjust(1, false);
    check(p.tempo == 202.25f, "plus one");
    box.adjust(-1, true);
    check(p.tempo == 192.25f, "minus ten");
    box.adjust(-1, false);
    box.adjust(1, true);
    check(p.tempo == 201.25f, "minus one and plus ten");
    enter("0");
    check(p.tempo == 40, "min BPM");
    enter("999");
    check(p.tempo == 300, "max BPM");
    enter("");
    enter("1.2.3");
    check(p.tempo == 300, "invalid BPM rejected");
    enter("120");
    p.pattern = 0;
    p.arrange = false;
    p.silence();
    p.beat = 0;
    p.play = true;
    Clip original = p.clips[0];
    p.clips[0].notes = {{0, 38, 120}, {.125, 38, 120}, {.25, 38, 120}};
    int before = p.rr[2][2];
    for (int k = 0; k < 3; k++)
      run(-1, 0);
    double cursor = p.beat;
    enter("180");
    check(p.play && p.beat == cursor && p.rr[2][2] == before + 1, "tempo edit preserves playhead");
    for (int k = 0; k < 6; k++)
      run(-1, 0);
    check(p.rr[2][2] == before + 3 && std::abs(p.beat - .256) < 1e-8,
          "tempo edit triggers each event once");
    p.beat = 0;
    p.tempo = 120;
    p.clips[0].notes = {{512. / 24000, 38, 120}};
    before = p.rr[2][2];
    run(-1, 0);
    box.adjust(1, true);
    run(-1, 0);
    run(-1, 0);
    check(p.rr[2][2] == before + 1, "tempo edit on block boundary");
    p.clips[0] = original;
    p.play = false;
    p.silence();
    struct TestHost final : AudioPlayHead {
      PositionInfo pos;
      Optional<PositionInfo> getPosition() const override { return pos; }
    } host;
    p.setPlayHead(&host);
    host.pos.setBpm(93.5);
    host.pos.setIsPlaying(true);
    host.pos.setPpqPosition(2.);
    p.beat = 0;
    p.play = true;
    run(-1, 0);
    check(std::abs(p.beat - 130. * 512 / (60 * 48000)) < 1.e-8, "independent preview");
    p.follow = true;
    p.play = false;
    run(-1, 0);
    view.updateTempo();
    check(std::abs(p.beat - (2. + 93.5 * 512 / (60 * 48000))) < 1.e-8 && box.field.getText() == "93.5",
          "DAW tempo and PPQ");
    box.adjust(-1, true);
    check(!view.handleSpace(space, &view) && p.tempo == 130 && !p.play,
          "DAW owns transport and local BPM protected");
    host.pos.setBpm(215.);
    host.pos.setPpqPosition(4.);
    run(-1, 0);
    check(std::abs(p.beat - (4. + 215. * 512 / (60 * 48000))) < 1.e-8, "host tempo change");
    host.pos.setIsPlaying(false);
    host.pos.setPpqPosition(0.);
    p.silence();
    run(-1, 0);
    check(p.beat == 0 && b.getMagnitude(0, 512) == 0, "host stop");
    auto preset = p.state();
    p.follow = false;
    p.tempo = 99;
    check(p.recall(*preset) && p.follow && p.tempo == 130, "kit tempo and sync recall");
    MemoryBlock saved;
    p.getStateInformation(saved);
    p.follow = false;
    p.tempo = 99;
    p.setStateInformation(saved.getData(), (int)saved.getSize());
    check(p.tempo == 130 && p.follow && !p.play, "project tempo and sync recall");
    p.setPlayHead(nullptr);
    p.follow = false;
    p.tempo = 165;
    view.updateTempo();
  }

  for (int i = 0; i < 7; i++) {
    ui.view.tab = i;
    ui.view.refresh();
    auto im = ui.createComponentSnapshot(ui.getLocalBounds());
    FileOutputStream stream(dir.getChildFile("view" + String(i) + ".png"));
    stream.setPosition(0);
    stream.truncate();
    check(PNGImageFormat().writeImageToStream(im, stream), "snapshot " + String(i));
  }
  {
    ui.view.tab = 0;
    ui.view.refresh();
    p.follow = p.play = false;
    p.factory(0);
    p.mapping(0);
    p.human = 0;
    p.prepareToPlay(48000, 512);
    p.outputs(false);
    auto tmp = dir.getNonexistentChildFile("Review04", "", false);
    tmp.createDirectory();
    auto sample = tmp.getChildFile("Metal");
    auto kick = sample.getChildFile("Kick");
    kick.createDirectory();
    for (int i = 0; i < 4; i++) {
      auto f = kick.getChildFile("Kick_Vel0" + String(1 + i / 2) + "_RR0" + String(1 + i % 2) + ".wav");
      dir.getChildFile("mix" + String(i) + ".wav").copyFileTo(f);
    }
    auto source = dir.getChildFile("mix1.wav");
    for (auto path : {"Snare/Rimshot/Hard.wav", "HiHat/Pedal/pedal.wav", "Toms/Floor/Floor.wav",
                      "Percussion/Cowbell.wav", "Overheads/Kick.wav", "Room/Kick.wav"}) {
      auto f = sample.getChildFile(path);
      f.getParentDirectory().createDirectory();
      source.copyFileTo(f);
    }
    auto rows = scanFolder(sample);
    check(rows.size() == 10 && rows.front().id == 0 && rows[0].high == 63 && rows[2].low == 64 &&
              rows[3].high == 127,
          "Nested kit and velocity partitions");
    ui.wizard.show(rows);
    auto snapshot = [&](String name) {
      FileOutputStream file(dir.getChildFile(name + ".png"));
      file.setPosition(0);
      file.truncate();
      PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()), file);
    };
    snapshot("Review");
    ui.wizard.commit(false);
    check(p.zones[0].size() == 6 && p.zones[23].size() == 1 && p.zones[12].size() == 1 &&
              p.zones[3].size() == 1 && p.zones[8].size() == 1,
          "Reviewed mapping with close, room and overhead");
    p.silence();
    run(36, 1);
    auto a = p.voices[0].sample;
    p.silence();
    run(36, 1);
    check(a && a != p.voices[0].sample, "Imported velocity 1 alternate takes");
    p.silence();
    run(36, 127);
    check(p.voices[0].sample && p.voices[0].sample->file.getFileName().contains("Vel02"),
          "Velocity 127 high layer");
    auto archive = tmp.getChildFile("Source.zip");
    {
      ZipFile::Builder builder;
      for (auto &r : rows)
        builder.addFile(r.file, 2, r.file.getRelativePathFrom(sample));
      FileOutputStream stream(archive);
      stream.setPosition(0);
      stream.truncate();
      builder.writeToStream(stream, nullptr);
    }
    MemoryBlock before, after;
    archive.loadFileAsData(before);
    auto unzipped = unpack(archive);
    archive.loadFileAsData(after);
    check(unzipped.isDirectory() && before == after && p.applyPlan(scanFolder(unzipped)) == 10,
          "ZIP import and immutable source");
    auto portable = tmp.getChildFile("Portable");
    portable.createDirectory();
    auto portableKit = p.state(portable);
    check(portableKit && p.recall(*portableKit, portable) && p.zones[0].size() == 6,
          "Portable references");
    auto absent = p.zones[0][0].sound->file;
    auto location = tmp.getChildFile("New location");
    location.createDirectory();
    auto moved = location.getChildFile(absent.getFileName());
    auto saved = p.state();
    check(absent.moveFileTo(moved) && p.recall(*saved) && p.missing.size() == 1 &&
              p.relink(location) == 1 && p.missing.isEmpty(),
          "Missing retained and relinked");
    auto instructions = p.sfzPlan(sf);
    check(instructions.size() == 2 && p.applyPlan(instructions) == 2 && p.zones[2].size() == 2,
          "Reviewed SFZ retains velocity mapping");
    p.mapping(6);
    check(p.map[36] == 0 && p.map[38] == 2 && p.map[42] == 5, "Slate GM subset");
    p.mapping(0);
    p.listen(source);
    p.silence();
    float audible = 0;
    for (int j = 0; j < 80; j++)
      audible = jmax(audible, run(-1, 0));
    check(audible > .0001f, "Stereo audition PCM");
    p.audition.reset();
    p.factory(0);
    p.outputs(true);
    p.enableAllBuses();
    p.prepareToPlay(48000, 512);
    Buf channels(26, 512);
    for (auto [key, target] :
         std::map<int, int>{{36, 1}, {38, 2}, {48, 3}, {42, 4}, {49, 5}, {51, 8}, {52, 9}}) {
      p.silence();
      m.clear();
      m.addEvent(MidiMessage::noteOn(10, key, uint8(122)), 0);
      float levels[13]{};
      for (int step04 = 0; step04 < 20; step04++) {
        p.processBlock(channels, m);
        for (int i = 0; i < 13; i++)
          levels[i] = jmax(levels[i], channels.getMagnitude(i * 2, 0, 512));
      }
      bool isolated = levels[target] > .00001f;
      for (int j = 0; j < 13; j++)
        if (j != target && j != 6 && j != 7 && levels[j] > 1.e-7f)
          isolated = false;
      check(isolated, "Discrete output " + String(target) + " peak " + String(levels[target], 6) +
                          " room " + String(levels[6], 6) + " OH " + String(levels[7], 6));
    }
    p.groups = 1;
    p.mix[2].group = 24;
    p.mix[24].bus = 11;
    p.silence();
    m.addEvent(MidiMessage::noteOn(10, 38, uint8(120)), 0);
    p.processBlock(channels, m);
    check(channels.getMagnitude(22, 0, 512) > .0001 && channels.getMagnitude(4, 0, 512) == 0,
          "User bus replaces direct path");
    p.outputs(false);
    p.silence();
    m.addEvent(MidiMessage::noteOn(10, 38, uint8(120)), 0);
    p.processBlock(channels, m);
    check(channels.getMagnitude(0, 0, 512) > .0001 && channels.getMagnitude(22, 0, 512) == 0,
          "Stereo mode collapses active buses");
    ui.console.pull();
    ui.shelf.go(-1);
    snapshot("Console");
  }
  {
    p.factory(0);
    p.arrange = false;
    p.mapping(0);
    p.human = .04f;
    p.follow = false;
    p.play = false;
    p.outputs(false);
    for (int j = 1; j < 13; j++)
      p.getBus(false, j)->enable(false);
    ui.view.tab = 2;
    ui.view.refresh();
    auto &lab = ui.view.lab;
    lab.choose(151);
    lab.seed.setValue(8267, sendNotificationSync);
    auto musical = dir.getChildFile("Natural.mid");
    auto variation = dir.getChildFile("Variation.mid");
    p.exportMidi(musical);
    auto draw = [&](String s) {
      FileOutputStream fo(dir.getChildFile(s + ".png"));
      fo.setPosition(0);
      fo.truncate();
      PNGImageFormat().writeImageToStream(ui.createComponentSnapshot(ui.getLocalBounds()), fo);
    };
    draw("Groove05");
    p.pads[28] = 19;
    p.keyboard = true;
    p.padStrength = 90;
    auto saved = p.state();
    auto capture05 = [&]() {
      p.prepareToPlay(48000, 512);
      p.beat = 0;
      p.play = true;
      Buf mix(2, 512 * 320);
      for (int i = 0; i < 320; i++) {
        run(-1, 0);
        for (int c = 0; c < 2; c++)
          mix.copyFrom(c, i * 512, b, c, 0, 512);
      }
      p.play = false;
      return mix;
    };
    auto original = capture05();
    p.recall(*saved);
    auto repeated = capture05();
    p.exportMidi(variation);
    auto equal = [](Buf &a, Buf &b) {
      for (int c = 0; c < 2; c++)
        if (memcmp(a.getReadPointer(c), b.getReadPointer(c), size_t(a.getNumSamples()) * sizeof(float)))
          return false;
      return true;
    };
    p.reset();
    p.play = true;
    run(-1, 0);
    check(!memcmp(original.getReadPointer(0), b.getReadPointer(0), 512 * sizeof(float)),
          "Reset reproduces initial groove buffer");
    p.play = false;
    check(original.getMagnitude(0, original.getNumSamples()) > .01 && equal(original, repeated) &&
              musical.hasIdenticalContentTo(variation),
          "Sample-identical seeded performance and MIDI after reload");
    {
      auto output = dir.getChildFile("Natural.wav").createOutputStream();
      if (output) {
        output->setPosition(0);
        output->truncate();
        std::unique_ptr<AudioFormatWriter> wr(
            WavAudioFormat().createWriterFor(output.get(), 48000, 2, 16, {}, 0));
        if (wr) {
          output.release();
          wr->writeFromAudioSampleBuffer(original, 0, original.getNumSamples());
        }
      }
    }
    p.feel.seed++;
    auto other = capture05();
    p.exportMidi(variation);
    check(!equal(original, other) && !musical.hasIdenticalContentTo(variation),
          "Different seed changes feel");
    check(p.pads[28] == 19 && p.padStrength == 90, "Numpad reassignment and velocity saved");
    auto event05 = [&](int x, int y, int mod) {
      return MouseEvent(Desktop::getInstance().getMainMouseSource(), Point<float>(float(x), float(y)),
                        ModifierKeys(mod), 1, 0, 0, 0, 0, &lab, &lab, Time::getCurrentTime(),
                        Point<float>(x, y), Time::getCurrentTime(), 1, false);
    };
    auto n = lab.clip().notes.size();
    lab.mouseDown(event05(113, 111, ModifierKeys::leftButtonModifier));
    lab.mouseDrag(event05(209, 111, ModifierKeys::leftButtonModifier));
    check(lab.clip().notes.size() == n + 4, "Grid continuous drag paint");
    lab.mouseDown(event05(113, 111, ModifierKeys::rightButtonModifier));
    check(lab.clip().notes.size() == n + 3, "Secondary erase");
    lab.undo(false);
    check(lab.clip().notes.size() == n + 4, "Grid undo");
    lab.undo(true);
    check(lab.clip().notes.size() == n + 3, "Grid redo");
    lab.mouseDown(event05(113, 71, ModifierKeys::leftButtonModifier));
    lab.mouseDrag(event05(225, 71, ModifierKeys::leftButtonModifier));
    check(p.length() == 1, "Loop ruler range");
    lab.buttons[10].onClick();
    p.silence();
    p.preview = -1;
    p.beat = 0;
    ui.console.rec05.onClick();
    n = lab.clip().notes.size();
    check(!ui.keyPressed(KeyPress('Z'), &lab.search) &&
              !ui.keyPressed(KeyPress('Q'), &ui.view.mainTempo.field),
          "Performance excluded while editing");
    bool pair =
        ui.keyPressed(KeyPress('Z'), &ui.view) && ui.keyPressed(KeyPress(KeyPress::returnKey), &ui.view);
    float v = run(-1, 0);
    check(pair && v > .00001f && p.flash[0] > .5f && p.flash[19] > .5f &&
              lab.clip().notes.size() == n + 2,
          "Simultaneous keyboard and remapped pad PCM + recording");
    ui.console.rec05.onClick();
    ui.down.clear();
    ui.view.tab = 6;
    ui.view.refresh();
    draw("Pads05");
    p.pads[28] = 18;
    p.keyboard = false;
    ui.view.switchKit(2, {}, true);
    check(p.kit == 2 && p.preview == 2 && ui.view.signature() == ui.view.cleanKit,
          "Kit recovery save, switch and audition");
    ui.view.tab = 2;
    ui.view.refresh();
    lab.choose(122);
    lab.search.setText("Metalcore", false);
    lab.filter();
    check(lab.list.getNumItems() == 6, "Filtered groove lookup");
    lab.choose(126);
    lab.buttons[1].onClick();
    check(p.pattern == 127, "Next selected filtered groove");
    lab.buttons[5].onClick();
    lab.choose(128);
    lab.buttons[6].onClick();
    check(lab.clip().notes.size() == p.clips[127].notes.size(), "Copy and paste groove");
    auto length = lab.clip().length;
    lab.size.setValue(4, sendNotificationSync);
    check(lab.clip().length == 4, "Pattern length");
    lab.undo(false);
    check(lab.clip().length == length, "Restore edited length");
    p.play = false;
    p.preview = -1;
  }
  if (SystemStats::getEnvironmentVariable("KKD_AUDIO_CHECK", "") == "1") {
    struct Probe : AudioIODeviceCallback {
      Engine &e;
      std::atomic<float> peak{};
      std::atomic<int> callbacks{};
      Probe(Engine &d) : e(d) {}
      void audioDeviceAboutToStart(AudioIODevice *d) override {
        e.prepareToPlay(d->getCurrentSampleRate(), d->getCurrentBufferSizeSamples());
        e.preview = 2;
      }
      void audioDeviceStopped() override { e.releaseResources(); }
      void audioDeviceIOCallbackWithContext(const float *const *, int, float *const *out, int no, int n,
                                            const AudioIODeviceCallbackContext &) override {
        if (no != 2)
          return;
        Buf live(out, no, n);
        MidiBuffer mb;
        e.processBlock(live, mb);
        live.applyGain(.035f);
        peak = jmax(peak.load(), live.getMagnitude(0, n));
        callbacks++;
      }
    } probe(p);
    p.enableAllBuses();
    for (int j = 1; j < 13; j++)
      p.getBus(false, j)->enable(false);
    p.factory(0);
    p.outputs(false);
    p.play = false;
    AudioDeviceManager manager;
    auto error = manager.initialise(0, 2, nullptr, true);
    if (auto *dev = manager.getCurrentAudioDevice()) {
      manager.addAudioCallback(&probe);
      Thread::sleep(650);
      manager.removeAudioCallback(&probe);
      printf("Device %s callbacks %d peak %.6f\n", dev->getName().toRawUTF8(), probe.callbacks.load(),
             probe.peak.load());
    }
    check(error.isEmpty() && probe.peak > 0, "Live Windows stereo output " + error);
    manager.closeAudioDevice();
  }
  printf("Failures %d\n", errors);
  return errors;
}
#endif
