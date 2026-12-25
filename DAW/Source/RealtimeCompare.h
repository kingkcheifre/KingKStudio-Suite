// A and B are overlays on the live desk. No project substitution, transport
// commands or plugin reinstantiation for a global Engineer/Master comparison.
Song observed;
bool comparing=false,approved=false,stale=false;
String processorStamp;
String fingerprint()const{
  String key;
  auto add=[&](auto& rack){
    for(auto& f:rack->slots){
      key+=f->token+(f->bypass?"-":"+")+String(f->trimDb.load(),8);
      if(f->plugin&&!f->bypass){
        MemoryBlock state;f->plugin->getStateInformation(state);
        key+=String(state.getSize())+"/"+String::toHexString(state.toBase64Encoding().hashCode64());
      }
      if(f->plugin&&!f->bypass)for(auto* param:f->plugin->getParameters())
        if(param->isAutomatable())key+=String(param->getValue(),8)+",";
    }
  };
  add(d.song.masterSpace);
  for(auto& l:d.song.lanes){add(l.rack);key+=String(l.file.getLastModificationTime().toMilliseconds());}
  return key;
}
void invalidate(){
  isolated.reset();streams.reset();p.baselineValid=false;ready=false;dirty=true;
}
bool rebase(bool stripOnly=false){
  if(draftRevision==d.projectRevision)return !stale;
  auto& now=d.song;
  if(work||insertSlot>=0||now.lanes.size()!=observed.lanes.size())return false;
  for(size_t i=0;i<now.lanes.size();i++)if(now.lanes[i].rack->id!=observed.lanes[i].rack->id)return false;
  for(auto* snapshot:{&original,&draft}){
    Song next=now;
    if(!master()){
      for(size_t i=0;i<now.lanes.size();i++){
        auto& dest=next.lanes[i];auto& prior=snapshot->lanes[i];
        auto point=[](const Lane& l){return MixPoint{l.gain,l.pan,l.compression,l.eq,l.comp,l.crown};};
        auto from=point(observed.lanes[i]),to=point(prior);from.switchTo(dest,to);
        if(observed.lanes[i].crown.role==dest.crown.role)dest.crown.role=prior.crown.role;
      }
      if(now.master==observed.master)next.master=snapshot->master;
    }else{
      next.crown=snapshot->crown;next.eq=snapshot->eq;next.comp=snapshot->comp;
      next.width=snapshot->width;next.glue=snapshot->glue;next.guard=snapshot->guard;
      auto keep=[](auto& dst,auto a,auto b){if(a!=b)dst=b;};
      for(int j=0;j<3;j++){
        auto& t=next.eq.bands[j];auto& a=observed.eq.bands[j];auto& b=now.eq.bands[j];
        keep(t.db,a.db,b.db);keep(t.q,a.q,b.q);keep(t.hz,a.hz,b.hz);keep(t.bypass,a.bypass,b.bypass);
      }
      keep(next.eq.bypass,observed.eq.bypass,now.eq.bypass);
      for(int j=0;j<Comp::Count;j++)keep(next.comp.v[j],observed.comp.v[j],now.comp.v[j]);
      for(auto m:GuardEditor::fields)keep(next.guard.*m,observed.guard.*m,now.guard.*m);
      keep(next.guard.enabled,observed.guard.enabled,now.guard.enabled);keep(next.guard.imperialState,observed.guard.imperialState,now.guard.imperialState);
    }
    *snapshot=std::move(next);
  }
  observed=now;draftRevision=d.projectRevision;back.clear();forward.clear();
  if(stripOnly&&!master()&&isolated){
    // A console gain or pan edit leaves the instrument, file and MIDI inputs untouched.
    // AnalysisAudio rechecks the native strip and all downstream keys on the worker.
    p.baselineValid=false;dirty=true;ready=false;
  }else invalidate();
  return true;
}
void detachPreview(){
  if(!comparing)return;
  comparing=false;d.restoreComparison();
}
void compare(bool b){
  if(d.job||d.recording()||d.patternMode||!rebase()){status="Project changed. Reopen this assistant.";return;}
  comparing=true;sideB=b;playB=b;liveEdit=false;
  buttons[1].setToggleState(!b,dontSendNotification);buttons[2].setToggleState(b,dontSendNotification);
  d.restoreComparison();
  if(bridge)meter(true);
}
void overlay(Song& mix){
  auto& source=sideB?draft:original;
  if(insertSlot>=0){
    auto appliedMix=applied(source);
    if(masterRackInsert)mix.masterSpace=appliedMix.masterSpace;else mix.lanes[index].rack=appliedMix.lanes[index].rack;return;
  }
  if(master()){
    mix.eq=source.eq;mix.crown=source.crown;mix.comp=source.comp;
    mix.glue=source.glue;mix.width=source.width;mix.guard=source.guard;
    if(!d.song.guard.enabled)mix.guard.enabled=false;
  }else if(mix.suite.engineerOn){
    mix.master=source.master;
    for(size_t i=0;i<mix.lanes.size();i++){
      auto& dest=mix.lanes[i];auto& src=source.lanes[i];
      dest.eq=src.eq;dest.pan=src.pan;dest.gain=src.gain;dest.crown=src.crown;dest.comp=src.comp;dest.compression=src.compression;
      dest.rack=src.rack;
    }
  }
}
