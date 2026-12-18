void chooseKey(int ix){
  auto id=song.lanes[ix].rack->id;PopupMenu keys;
  keys.addSectionHeader("Detector input  /  post-fader");keys.addItem(1,"Internal",true,song.lanes[ix].keySource.isEmpty());
  for(int j=0;j<int(song.lanes.size());j++){
    std::set<int> seen;
    if(!reaches(ix,j,seen))keys.addItem(j+2,String(j+1)+"   "+song.lanes[j].name,true,song.lanes[ix].keySource==song.lanes[j].rack->id);
  }
  menu(keys,[this,id](int n){
    int i=number(id)-1;if(i<0||!n)return;
    int src=n-2;std::set<int> seen;if(src>=0&&(src>=int(song.lanes.size())||reaches(i,src,seen)))return;
    remember();auto& l=song.lanes[i];l.keySource=src<0?String():song.lanes[src].rack->id;l.comp.v[Comp::External]=src>=0;
    engine.suspend();
    for(auto& slot:l.rack->slots)if(auto* p=slot->plugin.get();p&&!slot->desc.isInstrument&&p->getBusCount(true)>1){
      p->releaseResources();p->getBus(true,1)->enable(src>=0);p->prepareToPlay(engine.sr,512);
    }
    changed();engine.resume();
  });
}
std::unique_ptr<CompView> compPanel;
void openCompressor(int i){
  if(job||recording()||i>=int(song.lanes.size()))return;
  auto initial=i<0?song.comp:song.lanes[i].comp;
  auto& panel=*(compPanel=std::make_unique<CompView>(initial,crownLogo()));
  auto access=[this,i](auto fn){
    const ScopedLock lock(engine.devices.getAudioCallbackLock());
    if(i<0)fn(engine.graph.comp,engine.graph.compressor);
    else if(i<int(engine.graph.channels.size())){
      auto& ch=*engine.graph.channels[i];fn(ch.lane.comp,ch.compressor);
    }
  };
  panel.transport=[this]{engine.play(!engine.playing.load());};
  panel.meter=[access]{CompStats result;access([&](auto&,auto& dsp){result=dsp.stats;});return result;};
  panel.apply=[access](const Comp& c){access([&](auto& live,auto&){live=c;});};
  panel.compare=[access](bool v){access([&](auto&,auto& dsp){dsp.audition=v;});};
  panel.close=[this,i,initial,access]{
    auto& view=*compPanel;view.compare(false);
    if(view.current.v!=initial.v){
      remember();(i<0?song.comp:song.lanes[i].comp)=view.current;changed();
    }
    view.stopTimer();view.exitModalState(0);view.setVisible(false);
  };
  if(!initial.v[Comp::On]){panel.checkpoint();panel.current.v[Comp::On]=1;panel.send();}
  addAndMakeVisible(panel);panel.centreWithSize(panel.W,panel.H);panel.toFront(true);panel.enterModalState(true);
}
