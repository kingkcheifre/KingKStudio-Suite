// Included in Studio. Proposals use isolated native processors and stable
// parameter IDs. No live processor is edited while a proposal is reviewed.
std::vector<NativeControl> nativeProposals;
void proposeNative(){
  nativeProposals.clear();
  if(master()||insertSlot>=0)return;
  for(size_t i=0;i<draft.lanes.size()&&i<original.lanes.size();++i){
    auto& dest=draft.lanes[i];auto& src=original.lanes[i];
    if(d.song.suite.protectedRacks.count(src.rack->id)||src.printed)continue;
    std::shared_ptr<Rack> rack;
    for(size_t j=0;j<src.rack->slots.size();++j){
      auto& fx=src.rack->slots[j];
      if(!fx->plugin||fx->bypass||!NativeControl::owned(*fx))continue;
      struct Change {String id;float before,after;};
      std::vector<Change> changes;
      for(int k=0;k<fx->plugin->getParameters().size();++k){
        auto* param=fx->plugin->getHostedParameter(k);
        if(!param||!param->isAutomatable()||param->isMetaParameter()||param->getNumSteps()<128)continue;
        auto name=param->getName(128).trim().toLowerCase();
        int band=-1;
        if(name=="low"||name=="bass"||name=="low gain"||name=="bass gain")band=0;
        if(name=="mid"||name=="mids"||name=="middle"||name=="mid gain")band=1;
        if(name=="high"||name=="treble"||name=="high gain"||name=="treble gain")band=2;
        double delta=0,scale=120.,limit=.035;
        if(band>=0)delta=dest.eq.bands[band].db-src.eq.bands[band].db;
        else if(name=="air"||name=="air gain")delta=dest.eq.bands[2].db-src.eq.bands[2].db;
        else if(dest.comp.v[Comp::On]&&(name=="threshold"||name=="ratio"||name=="comp")){
          if(name=="threshold"){delta=dest.comp.v[Comp::Threshold]-src.comp.v[Comp::Threshold];scale=90.;}
          else if(name=="ratio"){delta=dest.comp.v[Comp::Ratio]-src.comp.v[Comp::Ratio];scale=30.;}
          else {delta=dest.compression-src.compression;scale=3.;}
        }else continue;
        if(std::abs(delta)/scale<.002)continue;
        float before=param->getValue(),after=jlimit(0.f,1.f,before+float(jlimit(-limit,limit,delta/scale)));
        if(std::abs(after-before)>1.e-5f)changes.push_back({param->getParameterID(),before,after});
      }
      if(changes.empty())continue;
      auto copy=NativeControl::copy(fx,src.rack->rate>0?src.rack->rate:d.engine.sr,src.rack->split,src.keySource.isNotEmpty());
      if(!copy){status="Native control unavailable for "+fx->desc.name;continue;}
      if(!rack){rack=std::make_shared<Rack>();rack->id=src.rack->id;rack->rate=src.rack->rate;
        rack->split=src.rack->split;rack->slots=src.rack->slots;}
      bool used=false;
      for(auto& change:changes)if(auto* param=NativeControl::findParameter(*copy,change.id)){
        param->setValueNotifyingHost(change.after);
        NativeControl move;move.rack=rack->id;move.slot=fx->token;move.parameter=change.id;
        move.value[0]=change.before;move.value[1]=change.after;nativeProposals.push_back(move);used=true;
        if(i<p.notes.size())p.notes[i]+=" / "+fx->desc.name+" "+change.id+" adjusted";
      }
      if(used){copy->save();rack->slots[j]=copy;}
    }
    if(rack)dest.rack=rack;
  }
}
void captureNative(Song& result){
  for(auto move:nativeProposals){
    auto lane=std::find_if(result.lanes.begin(),result.lanes.end(),[&](auto& l){return l.rack->id==move.rack;});
    auto old=std::find_if(original.lanes.begin(),original.lanes.end(),[&](auto& l){return l.rack->id==move.rack;});
    if(lane==result.lanes.end()||old==original.lanes.end()||lane->rack==old->rack)continue;
    auto& saved=result.suite.nativeMoves;
    auto prior=std::find_if(saved.begin(),saved.end(),[&](auto& m){
      return m.rack==move.rack&&m.slot==move.slot&&m.parameter==move.parameter;
    });
    if(prior==saved.end())saved.push_back(move);
    else {if(std::abs(prior->value[1]-move.value[0])>1.e-5f)prior->value[0]=move.value[0];
      prior->value[1]=move.value[1];}
  }
}
