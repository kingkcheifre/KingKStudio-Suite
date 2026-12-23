#pragma once
namespace kks {
inline int automationCheck(const File& dir) {
  if(dir.createDirectory().failed())return 1;
  int failures=0;String report;
  auto check=[&](bool ok,const String& what){report<<(ok?"PASS ":"FAIL ")<<what<<"\n";failures+=!ok;};
  Envelope e;e.kind=5;e.rack="TEMPO";e.start=2;e.duration=4;e.points={{0,(60.-30)/270},{1,(180.-30)/270}};
  TempoMap map;map.build(120,{e},[](int){return true;});
  check(std::abs(map.realAt(2)-2)<1.e-9,"base tempo before region");
  check(std::abs(map.realAt(6)-(2+4*std::log(3.)))<1.e-8,"linear BPM integral");
  bool round=true;for(double t=0;t<12;t+=.03125)round &= std::abs(map.nominalAt(map.realAt(t))-t)<1.e-8;
  check(round,"seek and clock inverse");
  check(map.bpmAt(0)==120&&map.bpmAt(map.realAt(7))==120,"base tempo restored");
  e.curve=2;e.points={{0,0},{.5,1},{1,1}};map.build(120,{e},[](int){return true;});
  check(std::abs(map.bpmAt(map.realAt(3))-30)<1.e-8&&std::abs(map.bpmAt(map.realAt(5))-300)<1.e-8,"stepped tempo");
  map.build(120,{e},[](int){return false;});
  check(map.segments.empty()&&map.realAt(5)==5,"muted tempo is inactive");
  Song song;song.bpm=120;song.envelopes.push_back(e);
  Envelope pitch;pitch.kind=6;pitch.rack="test-rack";pitch.name="Pitch";pitch.points={{0,.5},{1,1}};
  song.envelopes.push_back(pitch);
  Library lib;auto file=dir.getChildFile("AutomationCheck.kks");
  bool saved=lib.save(song,file);Song loaded;
  check(saved&&lib.load(file,loaded)&&loaded.envelopes.size()==2&&loaded.envelopes[0].kind==5&&loaded.envelopes[1].kind==6&&loaded.envelopes[1].rack=="test-rack","pitch and tempo project recall");
  Lane l;l.start=0;l.trim=1;l.rate=48000;l.data=std::make_shared<Buffer>(2,48000);
  for(int i=0;i<48000;i++)for(int c=0;c<2;c++)l.data->setSample(c,i,float(std::sin(2*MathConstants<double>::pi*440*i/48000)));
  pitch.start=0;pitch.duration=1;pitch.points={{0,.75},{1,.75}};
  Buffer dry(2,512),wet(2,512);dry.clear();wet.clear();TempoMap plain;
  MixGraph::mixClip(dry,l,.2,48000,512,120,{},plain);
  MixGraph::mixClip(wet,l,.2,48000,512,120,{pitch},plain);
  check(dry.getMagnitude(0,512)>.8f&&wet.getMagnitude(0,512)>.8f&&
    std::abs(dry.getSample(0,100)-wet.getSample(0,100))>.05f,"non-destructive pitched sample output");
  dry.clear();MixGraph::mixClip(dry,l,1.1,48000,512,120,{pitch},plain);
  check(dry.getMagnitude(0,512)==0,"pitch preserves clip duration");
  Envelope slow;slow.kind=5;slow.start=0;slow.duration=1;slow.points={{0,30./270},{1,30./270}};
  TempoMap stretched;stretched.build(120,{slow},[](int){return true;});
  int crossings=0;float previous=0;
  for(int at=0;at<4800;at+=512){
    int n=jmin(512,4800-at);wet.clear();
    MixGraph::mixClip(wet,l,.5+at/48000.,48000,n,120,{},stretched);
    for(int j=0;j<n;j++){float v=wet.getSample(0,j);if(previous<=0&&v>0)crossings++;previous=v;}
  }
  check(std::abs(stretched.realAt(1)-2)<1.e-8&&crossings>=35&&crossings<=52,"tempo stretches duration while retaining sample pitch");
  auto stretchedTone=StretchRender::make(l,stretched,{},false);
  auto toneCrossings=[](const std::shared_ptr<Lane>& tone){
    if(!tone||!tone->data||tone->data->getNumSamples()<34000)return 0;
    int count=0;float prev=0;
    for(int i=24000;i<33600;i++){float v=tone->data->getSample(0,i);if(prev<=0&&v>0)++count;prev=v;}
    return count;
  };
  int hz=toneCrossings(stretchedTone);
  check(stretchedTone&&stretchedTone->data->getNumSamples()==96000&&hz>=83&&hz<=93,
        "rendered tempo stretch preserves 440 Hz and doubles duration");
  Lane pitched=l;pitched.edit.pitch=12;
  auto shiftedTone=StretchRender::make(pitched,stretched,{},false);
  int shiftedHz=toneCrossings(shiftedTone);
  check(shiftedTone&&shiftedTone->data->getNumSamples()==96000&&shiftedHz>=169&&shiftedHz<=183,
        "rendered simultaneous octave pitch and tempo automation");
  Song routed;routed.bpm=120;Lane source=l,bus;bus.kind="bus";bus.name="Bus";
  source.bus=bus.rack->id;routed.lanes.push_back(source);routed.lanes.push_back(bus);
  pitch.rack=bus.rack->id;pitch.start=0;pitch.duration=1;routed.envelopes.push_back(pitch);
  MixGraph graph;graph.build(routed,lib);graph.prepare(48000);
  Buffer sum(2,512);
  for(int at=0;at<8192;at+=512)graph.render(sum,at/48000.,48000,120,512,true,-1,nullptr,nullptr,false);
  check(graph.channels.size()>=2&&graph.channels[1]->routedPitch&&graph.pdc>=960&&sum.getMagnitude(0,512)>.1f,
        "routed channel pitch and delay compensation");
  graph.tempo.build(120,{slow},[](int){return true;});
  Envelope stepped;stepped.kind=0;stepped.curve=2;stepped.start=0;stepped.duration=1;
  stepped.points={{0,.2},{.5,.8},{1,.8}};
  auto mapped=graph.clockCurve(stepped);
  check(mapped.curve==2&&std::abs(mapped.value(graph.tempo.realAt(.25))-.2)<1.e-8,
        "existing stepped automation remains stepped under tempo mapping");
  ValueTree channel("Channel");channel.setProperty("sampleEdited",true,nullptr);
  channel.setProperty("samplerMod1Env",true,nullptr);channel.setProperty("samplerMod1Sustain",0.,nullptr);
  channel.setProperty("samplerMod0Amount",.25,nullptr);
  Lane sampler=l;applyBeatSample(channel,sampler);
  check(sampler.sampler.mods[1].envelope&&!sampler.sampler.mods[0].envelope&&
        sampler.sampler.mods[0].amount==.25,"independent sampler target settings");
  Buffer shaped(2,512);shaped.clear();auto sourceAudio=sampler.data;
  MixGraph::mix(shaped,sourceAudio,48000,0,1,0,1,0,.2,48000,512,&sampler);
  check(shaped.getMagnitude(0,512)<1.e-6f,"sampler volume envelope affects output");
  sampler.sampler.mods[1].envelope=false;sampler.sampler.mods[0].amount=0;
  shaped.clear();MixGraph::mix(shaped,sourceAudio,48000,0,1,0,1,0,.2,48000,512,&sampler);
  check(shaped.getMagnitude(0,512)>.8f,"disabled sampler modulation leaves source audible");
  Song samplerSong;ValueTree pattern("Pattern"),channels("Channels");
  channels.appendChild(channel,nullptr);pattern.appendChild(channels,nullptr);samplerSong.patterns.appendChild(pattern,nullptr);
  auto samplerFile=dir.getChildFile("SamplerCheck.kks");Song samplerLoaded;
  bool samplerSaved=lib.save(samplerSong,samplerFile)&&lib.load(samplerFile,samplerLoaded);
  auto recalled=samplerLoaded.patterns.getChild(0).getChildWithName("Channels").getChild(0);
  check(samplerSaved&&bool(recalled.getProperty("samplerMod1Env",false))&&
        double(recalled.getProperty("samplerMod0Amount",0.))==.25,"sampler target settings project recall");
  samplerFile.deleteFile();
  report<<"Failures: "<<failures<<"\n";dir.getChildFile("results.txt").replaceWithText(report);
  file.deleteFile();return failures;
}
}
