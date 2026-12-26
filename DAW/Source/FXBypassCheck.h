#pragma once
inline int fxBypassCheck(kks::Desk& d,const juce::File& home){
  using namespace kks;using namespace juce;
  String log;int errors=0;
  auto check=[&](bool ok,String s){log+=(ok?"PASS ":"FAIL ")+s+"\n";errors+=!ok;};
  d.install(false,{},1);d.ensureStrips(2);
  auto& lane=d.song.lanes[0];lane.kind="strip";lane.gain=0;
  lane.eq.bands[1].db=12;
  auto fx=std::make_shared<Slot>();fx->desc=SpaceFX::describe(true);
  if(!fx->load(44100)){check(false,"delay load");home.getChildFile("FX-bypass.txt").replaceWithText(log);return errors;}
  fx->trimDb=-9;fx->previousTrim=Decibels::decibelsToGain(-9.f);lane.rack->slots.push_back(fx);
  auto second=std::make_shared<Slot>();second->desc=SpaceFX::describe(false);
  if(!second->load(44100)){check(false,"reverb load");home.getChildFile("FX-bypass.txt").replaceWithText(log);return errors;}
  second->bypass=true;lane.rack->slots.push_back(second);
  Buffer input(2,192),out(2,192);
  for(int i=0;i<192;++i)for(int c=0;c<2;++c)
    input.setSample(c,i,.05f*std::sin(float(i)*.14248f));
  auto render=[&](bool publish=true){
    if(publish)d.changed();Buffer result(2,192*16);
    for(int k=0;k<16;++k){
      d.engine.graph.render(out,k*192./44100,44100,120,192,false,0,
        input.getReadPointer(0),input.getReadPointer(1),true);
      for(int c=0;c<2;++c)result.copyFrom(c,k*192,out,c,0,192);
    }
    return result;
  };
  auto diff=[](Buffer a,const Buffer& b){
    for(int c=0;c<2;++c)a.addFrom(c,0,b,c,0,a.getNumSamples(),-1);
    return a.getMagnitude(0,a.getNumSamples());
  };
  auto active=render();
  auto graphRevision=d.engine.publishedGraph;
  d.toggleMixerFx(0);
  check(d.engine.publishedGraph==graphRevision&&d.engine.graph.channels[0]->lane.fxBypass,
        "channel B updates the live graph without republishing");
  auto channelOff=render(false);
  check(diff(active,channelOff)>.001f,"channel bypass changes processed audio");
  check(channelOff.getMagnitude(0,channelOff.getNumSamples())>.01f,"channel bypass preserves signal");
  d.toggleGlobalFx();auto globalOff=render();
  check(diff(channelOff,globalOff)<1.e-5f,"global bypass leaves channel bypass intact");
  check(second->bypass&&!fx->bypass,"individual insert states preserved");
  d.toggleGlobalFx();d.toggleMixerFx(0);
  check(!d.engine.graph.channels[0]->lane.fxBypass,"channel B restores live processing");
  auto restored=render(false);
  auto restoreDelta=diff(active,restored);
  check(restoreDelta<1.e-4f,"channel and global restoration delta="+String(restoreDelta,8));
  fx->bypass=true;auto insertOff=render();
  check(diff(active,insertOff)>.001f,"individual insert bypass changes audio");
  d.song.eq.bands[1].db=9;auto masterOn=render();
  graphRevision=d.engine.publishedGraph;d.toggleMixerFx(-1);
  check(d.engine.publishedGraph==graphRevision&&d.engine.graph.masterFxBypass,
        "Master B updates the live graph without republishing");
  auto masterOff=render(false);
  check(diff(masterOn,masterOff)>.001f,"master channel bypass changes audio");
  auto file=home.getChildFile("fx-roundtrip.kks");Song loaded;
  bool ok=d.lib.save(d.song,file)&&d.lib.load(file,loaded);
  check(ok&&loaded.masterFxBypass&&!loaded.globalFxBypass&&loaded.lanes[0].rack->slots[0]->bypass
        &&loaded.lanes[0].rack->slots[1]->bypass,"bypass states survive save and reopen");
  home.getChildFile("FX-bypass.txt").replaceWithText(log);return errors;
}
