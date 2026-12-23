if(SystemStats::getEnvironmentVariable("KKS_KIT224","")=="1"){
  s.lanes.clear();s.clips.clear();s.mixerOrder.clear();u.ensureStrips(40);
  constexpr int parent=4;
  u.chosen=parent;
  auto kit=std::make_shared<kks::Slot>();
  kit->desc=kks::description(kks::standard("KingKDrums"));
  if(!kit->load(48000)){test(false,"KKD load");setApplicationReturnValue(1);quit();return;}
  auto& bus=s.lanes[parent];bus.name="Drums";bus.kind="instrument";bus.rack->slots.push_back(kit);
  const auto id=bus.rack->id;
  u.changed();
  auto initial=u.drumBlock();bool adjacent=initial.size()==12;for(int j=0;j<int(initial.size());++j)adjacent&=initial[j]==parent+1+j;test(adjacent,"parent 5 uses 6-17");
  {
    kks::Lane hidden;hidden.kind="instrument";hidden.hiddenInstrument=true;hidden.bus=s.lanes[parent].rack->id;
    s.lanes.push_back(hidden);u.chosen=int(s.lanes.size())-1;
    auto routed=u.drumBlock();bool ok=routed.size()==12;
    for(int j=0;j<int(routed.size());++j)ok&=routed[j]==parent+1+j;
    test(ok,"hidden instrument follows assigned mixer parent");
    s.lanes.pop_back();u.chosen=parent;
  }
  {
    kks::Desk::DrumRoutes routes(u,kit);
    bool ok=routes.confirm.isEnabled();
    for(int j=0;j<12;++j)ok&=routes.boxes[j].getSelectedId()==6+j;
    test(ok,"route chooser consecutive");
    s.lanes[7].gain=-4;routes.confirm.onClick();
    test(!s.lanes[parent].rack->split&&s.lanes[7].gain==-4,"stale default refused");
  }
  s.lanes[8].eq.bands[0].db=2;
  s.lanes[9].name="Vocals";s.lanes[9].bus=s.lanes[11].rack->id;
  auto fx=std::make_shared<kks::Slot>();fx->desc=kks::SpaceFX::describe(false);
  test(fx->load(48000),"occupied insert loaded");
  s.lanes[12].rack->slots.push_back(fx);
  s.lanes[13].crown.room=.3f;
  const auto dest=s.lanes[11].rack->id;
  test(u.drumBlock().empty(),"occupied adjacent strips block automatic split");u.splitDrums();test(!s.lanes[parent].rack->split,"blocked split leaves parent unchanged");
  {
    kks::Desk::DrumRoutes routes(u,kit);
    bool ok=routes.confirm.isEnabled();
    for(int j=0;j<12;++j)ok&=routes.boxes[j].getSelectedId()==0;
    test(!routes.confirm.isEnabled()&&!ok,"chooser has no fallback block");
  }
  auto check=[&](int start){
    static const StringArray names{"Kick","Snare","Toms","Hi-Hat","Crashes","Room","Overheads","Ride","China + Splash","Percussion","Group A","Group B"};
    int count=0;bool ok=s.lanes.size()==40&&s.lanes[parent].rack->split;
    for(int i=0;i<int(s.lanes.size());++i){
      auto& l=s.lanes[i];if(l.parent!=id)continue;
      ++count;int j=i-start;
      ok&=isPositiveAndBelow(j,12)&&l.name==names[j]&&l.kind=="return"&&l.pair==j+1&&l.bus==id&&e.graph.channels[i]->bus==parent;
    }
    return count==12&&ok;
  };
  std::vector<int> manual;for(int j=0;j<12;++j)manual.push_back(14+j);u.splitDrums(manual);test(check(14),"explicit empty destinations preserve drum order");
  auto revision=e.publishedGraph;u.splitDrums();
  test(e.publishedGraph==revision&&check(14),"repeat split no-op");
  test(s.lanes[7].gain==-4&&s.lanes[8].eq.bands[0].db==2&&s.lanes[9].name=="Vocals"&&
       s.lanes[9].bus==dest&&s.lanes[11].rack->id==dest&&s.lanes[12].rack->slots.front()==fx&&
       s.lanes[13].crown.room==.3f,"occupied strips unchanged");
  s.lanes[14].gain=-3;s.lanes[15].pan=-.3f;s.lanes[14].eq.bands[0].db=2;
  auto path=dir.getChildFile("block.kks"),legacy=dir.getChildFile("sparse.kks");
  test(u.lib.save(s,path),"save returns");
  // Same drums in the old sparse placement. Match every stereo sample.
  auto sparse=s;
  for(int i=0;i<12;++i)std::swap(sparse.lanes[14+i],sparse.lanes[27+i]);
  test(u.lib.save(sparse,legacy),"save legacy placement");
  auto render=[&](const File& sessionFile,int start){
    u.install(false,sessionFile);u.chosen=parent;u.splitDrums();
    test(check(start)&&s.lanes[start].gain==-3&&s.lanes[start].eq.bands[0].db==2&&
         std::abs(s.lanes[start+1].pan+.3f)<.0001f,"reopen and repeat at "+String(start+1));
    AudioBuffer<float> audio(2,480*40);
    for(int k=0;k<40;++k){
      MidiBuffer midi;
      if(k==0||k==9||k==17)midi.addEvent(MidiMessage::noteOn(1,k==0?36:k==9?38:42,(uint8)110),0);
      e.graph.render(out,k*.01,48000,120,480,false,-1,nullptr,nullptr,false,-1,parent,&midi);
      for(int c=0;c<2;++c)audio.copyFrom(c,k*480,out,c,0,480);
    }
    return audio;
  };
  auto current=render(path,14),prior=render(legacy,27);
  float peak=current.getMagnitude(0,current.getNumSamples());
  for(int c=0;c<2;++c)current.addFrom(c,0,prior,c,0,current.getNumSamples(),-1);
  float delta=current.getMagnitude(0,current.getNumSamples());
  test(peak>.001f&&delta<1.e-6f,"audio peak "+String(peak,6)+" null "+String(delta,9));
  s.lanes.clear();u.ensureStrips(512);u.chosen=509;
  test(u.drumBlock().empty(),"no room to the right near channel limit");
  for(int i=0;i<512;i+=10)s.lanes[i].mute=true;
  test(u.drumBlock().empty(),"fragmented full mixer has no automatic block");
  setApplicationReturnValue(failures);quit();return;
}