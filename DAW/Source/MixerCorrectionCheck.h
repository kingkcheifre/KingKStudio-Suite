#pragma once
namespace kks {
inline int factoryMasterCheck(const File& dir){
  dir.createDirectory();
  String report;int failed=0;
  auto check=[&](bool ok,String name){report<<String(ok?"PASS ":"FAIL ")<<name<<"\n";failed+=!ok;};
  Desk d(false);
  auto verify=[&](String label){
    bool empty=true;
    for(int row=0;row<8;++row)empty&=d.song.rowIndex(row)<0;
    for(auto& lane:d.song.lanes)if(lane.rack&&!lane.rack->slots.empty())empty=false;
    check(empty&&d.song.masterSpace->slots.empty()&&!d.song.guard.enabled&&d.song.guardRow()==-1,label+" slots");
    ImperialMaster final;final.setup(d.song.finalGuard(),48000);
    check(d.song.guardBefore()==-1&&!d.song.finalGuard().enabled&&final.delay==0,label+" no retired automatic limiter");
  };
  verify("Startup");
  d.install(false,File(),1);verify("New project");
  // Round-trip a deliberately non-default saved chain without applying factory defaults.
  Song custom;
  auto slot=std::make_shared<Slot>();slot->desc.name="Test insert";slot->desc.pluginFormatName="Test";
  slot->bypass=true;custom.masterSpace->slots.push_back(slot);custom.masterRows[slot->token]=2;
  auto file=dir.getChildFile("custom-chain.kks");Song loaded;
  bool restored=d.lib.save(custom,file)&&d.lib.load(file,loaded);
  check(restored&&loaded.guardRow()==-1&&loaded.guardBefore()==-1&&loaded.masterSpace->slots.size()==1&&
        loaded.masterRow(0)==2&&loaded.masterSpace->slots[0]->bypass,"Saved custom chain retains positions and bypass");
  dir.getChildFile("factory-master-check.txt").replaceWithText(report);
  return failed;
}
inline int mixerCorrectionCheck(const File& home){
  home.createDirectory();
  String report;int failures=0;
  auto check=[&](bool ok,String label){
    report<<String(ok?"PASS ":"FAIL ")<<label<<"\n";
    if(!ok)++failures;
  };
  Desk d(false);
  d.setSize(1920,1080);
  d.openView(1);
  auto& w=d.windows[1];
  w.maxim=true;w.mini=false;w.fit();d.drawPage();
  check(d.expandedMixer(),"Maximized console layout");
  check(!d.song.guard.enabled&&d.song.guardRow()==-1&&d.song.masterSpace->slots.empty()&&
        d.song.suite.engineerRow<0&&d.song.suite.studioRow<0&&!d.song.suite.engineerOn&&!d.song.suite.studioOn,
        "Startup has no automatic Master limiter or inserts");
  check(d.song.guardBefore()==-1&&!d.song.finalGuard().enabled,"Retired automatic limiter does not process the master chain");
  bool empty=true;for(auto& l:d.song.lanes)if(l.rack&&!l.rack->slots.empty())empty=false;
  check(empty,"Numbered startup insert chains are empty");
  XmlElement legacy("Song");MixRecall old;old.read(legacy);
  check(old.engineerOn&&old.studioOn&&!old.centralMaster,"Legacy projects retain original processing defaults");
  for(int density=0;density<3;++density){
    d.density=density;d.eqPanelWidth=Desk::defaultEQWidth;d.drawPage();
    int target=density==0?20:density==1?15:10;
    check(d.visible==target,"Default channel count "+String(target));
    int width=d.strip;
    d.eqPanelWidth=Desk::defaultEQWidth+2*width;d.drawPage();
    check(d.strip==width&&d.visible<target,"Expanded EQ preserves strip width "+String(target));
  }
  d.eqPanelWidth=Desk::minimumEQWidth;d.drawPage();
  check(d.mixerDivider&&d.mixerDivider->getX()>=0&&d.mixerDivider->getRight()<=w.body.getWidth(),"Minimum EQ width fits");
  d.eqPanelWidth=Desk::defaultEQWidth+2*d.strip;d.drawPage();
  check(d.mixerDivider&&d.mixerDivider->getX()>=0&&d.mixerDivider->getRight()<=w.body.getWidth(),"Maximum EQ width fits");
  if(d.mixerDivider){
    d.mixerDivider->save();int saved=d.eqPanelWidth;
    d.eqPanelWidth=Desk::defaultEQWidth;d.eqWidthLoaded=false;d.loadEQWidth();
    check(d.eqPanelWidth==saved,"EQ width preference round trip");
  }
  d.eqPanelWidth=Desk::defaultEQWidth;d.masterSelected=true;d.drawPage();
  Desk::EQView* eq=nullptr;
  for(auto* c:d.controls)if(auto* q=dynamic_cast<Desk::EQView*>(c))eq=q;
  check(eq&&eq->console&&eq->graphArea().getHeight()>=48&&eq->groupTop()+3*76<=eq->getHeight()+2,
        "Console graph fills space above bottom-anchored band groups");
  if(eq){
    eq->rotary[0][1].setValue(6,sendNotificationSync);
    check(std::abs(d.song.eq.bands[0].db-6)<.001,"Rotary writes existing Master EQ band");
  }
  w.maximize();d.drawPage();
  check(!w.maxim,"Restore from maximized");
  w.normal.setHeight(jmin(350,d.workspace.getHeight()));w.fit();d.drawPage();
  check(!d.expandedMixer(),"Short window uses traditional layout");
  w.normal.setHeight(jmin(560,d.workspace.getHeight()));w.fit();d.drawPage();
  check(d.expandedMixer(),"Tall window uses console without maximizing");
  w.maximize();d.drawPage();w.maximize();d.drawPage();
  check(!w.maxim&&d.expandedMixer(),"Maximize and restore retain tall console");
  w.maxim=false;w.normal.setHeight(w.minHeight());w.fit();d.drawPage();
  check(d.minimumMixer()&&d.strip==68,"Minimum height uses compact strips only");
  int threshold=int(std::ceil(d.workspace.getHeight()*.60));
  w.normal.setHeight(threshold-1);w.fit();d.drawPage();
  check(!d.expandedMixer()&&!d.minimumMixer(),"Below 60 percent uses windowed layout");
  w.normal.setHeight(threshold);w.fit();d.drawPage();
  d.consoleCandidateSince=Time::getMillisecondCounterHiRes()-150;d.drawPage();
  check(d.expandedMixer(),"At 60 percent uses console layout after stable crossing");
  w.normal.setHeight(threshold-1);w.fit();d.drawPage();
  check(!d.expandedMixer(),"Console never remains active below 60 percent");
  int steps=d.beat.steps(),cell=d.beat.rackCellWidth();
  d.beat.setSize(700,200);int edge=d.beat.gridEdge(1)-d.beat.gridEdge(0);
  d.beat.setSize(1200,200);
  check(d.beat.gridEdge(1)-d.beat.gridEdge(0)==edge&&d.beat.rackCellWidth()==cell&&d.beat.steps()==steps,
        "Beat cells retain width and pattern length during resizing");
  d.resetLayout();d.drawPage();
  auto ws=d.workspace.getLocalBounds();
  check(d.windows[2].normal.getWidth()==jmin(ws.getWidth(),PatternEditor::rackWindowWidth(16,d.beat.rackWidth))&&
        std::abs(d.windows[2].normal.getHeight()-ws.getHeight()*.30)<3&&
        std::abs(d.windows[0].normal.getWidth()-ws.getWidth()*.63)<3&&
        std::abs(d.windows[1].normal.getHeight()-ws.getHeight()*.50)<3,"Factory workspace proportions and compact Beat Rack");
  auto width=d.windows[2].normal.getWidth();int length=d.beat.steps();
  d.setSize(1600,900);d.drawPage();
  check(d.windows[2].normal.getWidth()==jmin(d.workspace.getWidth(),PatternEditor::rackWindowWidth(16,d.beat.rackWidth))&&d.beat.steps()==length,
        "Factory width remains compact after application resize");
  home.getChildFile("Mixer-correction-check.txt").replaceWithText(report);
  return failures;
}
}
