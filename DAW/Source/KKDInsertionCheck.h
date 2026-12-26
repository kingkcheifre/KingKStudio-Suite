#pragma once
// Runs only in the isolated preview test profile. Uses the installed KKD plug-in.
inline int kkdInsertionCheck(kks::Desk& d, const juce::File& home) {
  using namespace kks;
  using namespace juce;
  home.createDirectory();
  String log; int failures=0;
  auto check=[&](bool ok,String label){log+=(ok?"PASS ":"FAIL ")+label+"\n";failures+=!ok;};
  d.install(false,{},1); d.ensureStrips(64);
  auto& main=d.song.lanes[0];
  main.kind="strip";main.name="KKD MAIN";
  auto fx=std::make_shared<Slot>();fx->desc=description(standard("KingKDrums"));
  if(!fx->load(44100)){check(false,"KKD load: "+fx->error);home.getChildFile("KKD-insertion.txt").replaceWithText(log);return failures;}
  main.rack->slots.push_back(fx);
  StringArray guitarIds, effectTokens;
  for(int i=1;i<=3;++i){
    auto& l=d.song.lanes[i];l.kind="audio";l.name="Guitar "+String(i);
    l.gain=-3.f*i;l.pan=.2f*i;l.mixerTint=0xff123456;l.mute=i==3;
    auto effect=std::make_shared<Slot>();effect->desc=SpaceFX::describe(false);
    if(!effect->load(44100))check(false,"Guitar effect load");
    effect->bypass=i==2;l.rack->slots.push_back(effect);
    guitarIds.add(l.rack->id);effectTokens.add(effect->token);
  }
  d.song.lanes[4].kind="strip";d.song.lanes[4].name="Guitar bus";
  d.song.lanes[1].bus=d.song.lanes[4].rack->id;
  d.song.lanes[2].send=d.song.lanes[4].rack->id;d.song.lanes[2].wet=.25f;
  d.song.lanes[3].keySource=d.song.lanes[1].rack->id;
  Envelope env;env.rack=guitarIds[0];env.kind=0;env.duration=4;
  env.points={{0,.3},{1,.7}};d.song.envelopes.push_back(env);
  d.chosen=d.bound=0;d.masterSelected=false;
  auto mainId=main.rack->id, busId=d.song.lanes[4].rack->id;
  // Near the end, twelve consecutive positions cannot fit. Nothing may change.
  d.song.mixerOrder.clear();
  for(int i=1;i<64;++i)d.song.mixerOrder.add(d.song.lanes[i].rack->id);
  d.song.mixerOrder.insert(60,mainId);
  auto orderBefore=d.song.mixerOrder.joinIntoString(",");
  d.splitDrums();
  check(!d.song.lanes[0].rack->split&&d.song.mixerOrder.joinIntoString(",")==orderBefore,
        "insufficient capacity leaves project unchanged");
  d.song.mixerOrder.clear();
  d.chosen=d.bound=0;d.masterSelected=false;
  d.splitDrums();
  check(d.song.lanes[0].rack->split,"split succeeded");
  check(d.displayChannel(d.number(mainId))==1,"main remains channel 1");
  for(int i=0;i<3;++i){
    int ix=d.number(guitarIds[i])-1;
    check(ix>=0&&d.displayChannel(ix+1)==14+i,"guitar shifted "+String(i+1));
    if(ix<0)continue;
    auto& l=d.song.lanes[ix];
    check(l.name=="Guitar "+String(i+1)&&l.gain==-3.f*(i+1)&&std::abs(l.pan-.2f*(i+1))<1e-5f
          &&l.mixerTint==0xff123456&&l.mute==(i==2)&&l.rack->slots.size()==1
          &&l.rack->slots[0]->token==effectTokens[i]&&l.rack->slots[0]->bypass==(i==1),
          "guitar state retained "+String(i+1));
  }
  for(int j=2;j<=13;++j){
    int ix=d.channelAt(j)-1;
    check(ix>=0&&d.song.lanes[ix].kind=="return"&&d.song.lanes[ix].parent==mainId
          &&d.song.lanes[ix].pair==j-1,"drum return "+String(j));
  }
  check(d.song.lanes[d.number(guitarIds[0])-1].bus==busId&&
        d.song.lanes[d.number(guitarIds[1])-1].send==busId&&
        d.song.lanes[d.number(guitarIds[2])-1].keySource==guitarIds[0]&&
        d.song.envelopes[0].rack==guitarIds[0],"routing and automation identities retained");
  auto order=d.song.mixerOrder.joinIntoString(",");auto count=d.song.lanes.size();
  d.chosen=d.bound=d.number(mainId)-1;d.masterSelected=false;d.splitDrums();
  check(d.song.mixerOrder.joinIntoString(",")==order&&d.song.lanes.size()==count,"repeat split is a no-op");
  auto file=home.getChildFile("insertion-roundtrip.kks"); Song restored;
  bool loaded=d.lib.save(d.song,file)&&d.lib.load(file,restored);
  check(loaded&&restored.mixerOrder==d.song.mixerOrder,"save and reload channel order");
  if(loaded){
    for(int i=0;i<3;++i){
      auto it=std::find_if(restored.lanes.begin(),restored.lanes.end(),[&](auto& l){return l.rack->id==guitarIds[i];});
      check(it!=restored.lanes.end()&&it->rack->slots.size()==1&&it->rack->slots[0]->token==effectTokens[i]
            &&it->rack->slots[0]->bypass==(i==1),"restore guitar effects "+String(i+1));
    }
    check(!restored.envelopes.empty()&&restored.envelopes[0].rack==guitarIds[0],"restore automation");
  }
  home.getChildFile("KKD-insertion.txt").replaceWithText(log);return failures;
}

