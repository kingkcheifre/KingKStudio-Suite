// Numbered rows are independent of the compact processing vector.
// Negative menu targets distinguish the master from a lane during asynchronous scans.
String insertTarget(int j){
  return j<=-100?song.masterSpace->id:projectLoaded()?lane().rack->id:String();
}
int freeMasterRow()const{
  for(int i=0;i<9;++i)if(song.guardRow()!=i&&song.rowIndex(i)<0)return i;
  return -1;
}
void editMaster(int row,int dest,Insert added={},bool limiter=false){
  if(job||recording()||row<0||row>9||dest>9)return;
  auto old=song.masterSpace;
  int guard=song.guardRow(),at=song.rowIndex(row);
  if(row!=guard&&at<0&&!added&&!limiter)return;
  if(limiter&&guard>=0)return;
  auto next=std::make_shared<Rack>();next->id=old->id;next->rate=old->rate;
  remember();
  auto previous=song.masterRows;song.masterRows.clear();
  for(int i=0;i<int(old->slots.size());i++){
    auto f=old->slots[i];int pos=previous.count(f->token)?previous.at(f->token):i;
    if(pos==row&&dest<0){detach(f);continue;}
    song.masterRows[f->token]=pos==row?dest:pos==dest?row:pos;
    next->slots.push_back(f);
  }
  if(guard==row){guard=dest;if(dest<0)song.guard.enabled=false;}
  else if(guard>=0&&guard==dest)guard=row;
  if(limiter){guard=row;song.guard.enabled=true;}
  if(added){song.masterRows[added->token]=row;next->slots.push_back(added);}
  song.limiterRow=guard;
  std::sort(next->slots.begin(),next->slots.end(),[this](auto& a,auto& b){return song.masterRows.at(a->token)<song.masterRows.at(b->token);});
  song.masterSpace=next;changed();refreshPage();
}
struct GuardEditor final:Component,Timer {
  using Member=float GuardSettings::*;
  static constexpr Member fields[]={&GuardSettings::input,&GuardSettings::threshold,&GuardSettings::ceiling,&GuardSettings::attack,&GuardSettings::release};
  SafePointer<Desk> owner;
  std::shared_ptr<RoyalFX> processor;
  std::unique_ptr<AudioProcessorEditor> editor;
  String last;
  ImperialMaster& runtime(){return owner->engine.graph.guardIndex>=0?owner->engine.graph.movedGuard:owner->engine.guardFX;}
  void bind(){
    auto& r=runtime();
    if(!r.fx){auto enabled=owner->song.guard;enabled.enabled=true;r.setup(enabled,owner->engine.sr);r.setup(owner->song.guard,owner->engine.sr);}
    if(processor==r.fx)return;
    editor.reset();processor=r.fx;
    editor.reset(processor->createEditor());addAndMakeVisible(*editor);
    editor->setBounds(getLocalBounds());
    last=processor->snapshot().toString();
  }
  GuardEditor(Desk& d):owner(&d){
    auto& g=d.song.guard;
    {const ScopedLock lock(d.engine.devices.getAudioCallbackLock());bind();
      processor->bypass->setValueNotifyingHost(g.enabled?0.f:1.f);}
    setSize(editor->getWidth(),editor->getHeight());
    last=processor->snapshot().toString();startTimerHz(10);
  }
  ~GuardEditor()override{stopTimer();editor.reset();}
  void resized()override{if(editor)editor->setBounds(getLocalBounds());}
  void timerCallback()override{
    if(!owner)return;
    {const ScopedLock lock(owner->engine.devices.getAudioCallbackLock());bind();}
    auto x=processor->snapshot();auto now=x.toString();if(now==last)return;
    last=now;auto& g=owner->song.guard;
    owner->remember();
    g.enabled=!processor->bypass->get();
    g.input=juce::jlimit(-18.f,18.f,processor->val(0)+processor->xv(RoyalFX::I::Input));
    g.threshold=0;g.ceiling=processor->val(1);g.attack=juce::jlimit(.1f,4.f,processor->val(3));
    g.release=processor->val(2);
    x.setAttribute("legacyInput",g.input);x.setAttribute("legacyThreshold",g.threshold);
    x.setAttribute("legacyCeiling",g.ceiling);x.setAttribute("legacyAttack",g.attack);
    x.setAttribute("legacyRelease",g.release);g.imperialState=x.toString();
    owner->changed();
  }
};void toggleMixerFx(int channel){
  if(job||recording()||channel < -1||channel>=consoleCount())return;
  remember();
  if(channel>=int(song.lanes.size()))touchStrip(channel);
  if(channel>=int(song.lanes.size()))return;
  bool bypass;
  if(channel<0)bypass=song.masterFxBypass=!song.masterFxBypass;
  else bypass=song.lanes[channel].fxBypass=!song.lanes[channel].fxBypass;

  // Change only the chain gate in the live graph. Rebuilding the graph here
  // replaces playback state while the transport is running. Insert power
  // flags remain untouched, so disengaging B restores the exact insert states.
  bool applied=false;
  {
    const ScopedLock lock(engine.devices.getAudioCallbackLock());
    auto& graph=engine.graph;
    engine.liveBypassCapture.mark(channel,bypass);
    if(channel<0){
      graph.masterFxBypass=bypass;
      int guard=(graph.globalFxBypass||bypass)?-1:song.guardBefore();
      if(guard!=graph.guardIndex)graph.setupGuard(song,engine.sr);
      applied=true;
    }else{
      const auto& id=song.lanes[channel].rack->id;
      for(auto& c:graph.channels)if(c->lane.rack->id==id){
        c->lane.fxBypass=bypass;applied=true;break;
      }
    }
    if(applied&&graph.latencyChanged())graph.timing();
  }
  if(!applied)changed(); // A newly created strip is not in the graph yet.
  else{
    song.suite.engineerApproved=false;
    ++projectRevision;dirty=true;
    publishedSource=transportSource();
    repaint();
  }
  refreshPage();
}
void toggleGlobalFx(){
  if(job||recording())return;
  remember();song.globalFxBypass=!song.globalFxBypass;changed();refreshPage();
}
void powerInsert(Insert f){
  if(job)return;
  if(f){const ScopedLock lock(engine.devices.getAudioCallbackLock());f->bypass=!f->bypass;}
  else {remember();song.guard.enabled=!song.guard.enabled;}
  changed();refreshPage();
}
void toggleSuite(bool master){
  if(job)return;
  remember();
  if(master)song.suite.studioOn=!song.suite.studioOn;
  else {
    bool requested=!song.suite.engineerOn;song.engage(requested);
    if(song.suite.engineerOn!=requested){message="Could not restore native processing. Original state retained.";return;}
  }
  sync();changed();refreshPage();
}
void showSuite(bool master,int row){
  int& pos=master?song.suite.studioRow:song.suite.engineerRow;
  if(pos<0){
    remember();pos=row;if(master)song.suite.studioOn=true;else song.engage(true);
    sync();changed();refreshPage();
  }
  openStudio(master);
}
void suiteMenu(bool master){
  int row=master?song.suite.studioRow:song.suite.engineerRow;
  PopupMenu m;m.addItem(1,"Open");m.addItem(2,(master?song.suite.studioOn:song.suite.engineerOn)?"Bypass":"Enable");
  m.addItem(3,"Move up",row>0);m.addItem(4,"Move down",row<(song.guardRow()==9||song.rowIndex(9)>=0?10:9));m.addItem(5,"Remove");
  menu(m,[this,master,row](int n){
    if(!n||job)return;
    if(n==1){openStudio(master);return;}
    if(n==2){toggleSuite(master);return;}
    remember();auto& pos=master?song.suite.studioRow:song.suite.engineerRow;
    pos=n==5?-1:row+(n==3?-1:1);
    if(n==5){if(master)song.suite.studioOn=false;else song.engage(false);}
    sync();changed();refreshPage();
  });
}
void masterSlotMenu(int row){
  int index=song.rowIndex(row);bool guard=row==song.guardRow();
  if(index<0&&!guard){
    PopupMenu m;m.addSectionHeader("Master insert "+String(row+1));m.addItem(1,"Add effect...");
    showPersistentMenu(m,[this,row](int){browseFX(-100-row);});return;
  }
  auto rack=song.masterSpace;
  Insert f=guard?nullptr:rack->slots[index];
  PopupMenu m;m.addSectionHeader(guard?"Imperial Limiter":f->desc.name);
  m.addItem(1,"Open");m.addItem(2,"Replace...");
  m.addItem(3,(guard?song.guard.enabled:!f->bypass)?"Bypass":"Enable");
  m.addItem(4,"Move up",row>0);m.addItem(5,"Move down",row<8);
  m.addItem(6,"Remove");
  menu(m,[this,row,guard,rack,f](int n){
    if(rack!=song.masterSpace)return;
    if(n==1){
      if(guard)CallOutBox::launchAsynchronously(std::make_unique<GuardEditor>(*this),R(1,1).withPosition(getMouseXYRelative()),this);
      else openEditor(f);
    }else if(n==2)browseFX(-100-row);
    else if(n==3){
      powerInsert(f);
    }else if(n>=4&&n<=6)editMaster(row,n==6?-1:row+(n==4?-1:1));
  });
}
