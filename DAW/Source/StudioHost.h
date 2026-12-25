std::unique_ptr<Studio> studio,otherStudio;
void stripEdited(uint64 before){
  for(auto* editor:{studio.get(),otherStudio.get()})
    if(editor&&!editor->work&&!editor->stale&&editor->draftRevision==before&&editor->insertSlot<0)
      editor->rebase(true);
  if(mixerPreview)restoreComparison(false);
}
void restoreComparison(bool refresh=true){
  if(patternMode||recording()||job)return;
  auto mix=std::make_unique<Song>(song);bool any=false;double trim=0;
  for(auto* editor:{studio.get(),otherStudio.get()})if(editor&&editor->comparing){
    if(!editor->rebase()){editor->comparing=false;continue;}
    editor->overlay(*mix);any=true;
    if(editor->ready)trim+=jmin(0.,editor->sideB?editor->match:-editor->match);
  }
  auto& e=engine;
  // Allocate reverb on the message thread and swap only changed rooms.
  std::vector<EngineerRoom> rooms(mix->lanes.size());
  if(e.graph.channels.size()<mix->lanes.size())return;
  for(size_t i=0;i<mix->lanes.size();i++){
    auto& ch=*e.graph.channels[i];
    if(ch.lane.rack->id!=mix->lanes[i].rack->id)return;
    if(ch.lane.crown.room!=mix->lanes[i].crown.room)rooms[i].prepare(e.sr,mix->lanes[i].crown.room);
  }
  {
    const ScopedLock lock(e.devices.getAudioCallbackLock());auto& g=e.graph;
    e.smoothComparison();e.compareLevel=Decibels::decibelsToGain(float(trim));
    e.master=Decibels::decibelsToGain(mix->master,-60.f);
    for(size_t i=0;i<mix->lanes.size();i++){
      auto& ch=*g.channels[i];auto& l=ch.lane;auto& next=mix->lanes[i];
      if(l.crown.room!=next.crown.room)ch.room.fx.swap(rooms[i].fx);
      l.eq=next.eq;l.gain=next.gain;l.pan=next.pan;l.compression=next.compression;
      l.comp=next.comp;l.crown=next.crown;
      if(l.rack!=next.rack){l.rack=next.rack;ch.links.clear();MixGraph::linkParameters(ch);}
    }
    g.masterEQ=mix->eq;g.crown=mix->crown;g.comp=mix->comp;g.glue=mix->glue;g.width=mix->width;
    g.orderSuite(*mix);
    if(g.guardIndex!=mix->guardBefore())g.setupGuard(*mix,e.sr);
    else if(g.guardIndex>=0)g.movedGuard.setup(mix->guard,e.sr);
    e.guardConfig=mix->finalGuard();e.guardFX.setup(e.guardConfig,e.sr);
    if(g.latencyChanged())g.timing();
  }
  mixerPreview=any?std::move(mix):nullptr;
  if(refresh&&page==1&&!ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())refreshPage();
}
void closeAssistants(){
  studio.reset();otherStudio.reset();mixerPreview.reset();engine.compareLevel=1;
}
void openStudio(bool master,int slot=-1,bool masterRack=false){
  if(master&&slot<0&&!song.suite.engineerApproved){
    message="Analyze and approve Crown Engineer changes before mastering.";return;
  }
  if(job||recording()||(!master&&song.lanes.empty())){message="Add music and stop recording before analysis";return;}
  if(patternMode)setMode(false);
  if(studio&&studio->master()!=master)std::swap(studio,otherStudio);
  if(studio&&studio->insertSlot==slot&&studio->masterRackInsert==masterRack&&!studio->stale&&
      (slot<0||studio->index==chosen)&&studio->draftRevision==projectRevision){
    studio->openWindow();return;
  }
  if(studio){if(studio->work){studio->dismiss.onClick();return;}studio->detachPreview();}
  studio=std::make_unique<Studio>(*this,master,slot,masterRack);studio->openWindow();
}
