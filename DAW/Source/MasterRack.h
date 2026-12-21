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
  auto next=std::make_shared<Rack>();next->id=old->id;next->rate=engine.sr;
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
  SafePointer<Desk> owner;
  ValueControl controls[5]; Label names[5],meter;
  TextButton reset{"Reset"},enabled;
  using Member=float GuardSettings::*;
  static constexpr Member fields[]={&GuardSettings::input,&GuardSettings::threshold,&GuardSettings::ceiling,&GuardSettings::attack,&GuardSettings::release};
  void pull(){
    for(int i=0;i<5;i++)controls[i].setValue(owner->song.guard.*fields[i],dontSendNotification);
    enabled.setButtonText(owner->song.guard.enabled?"Limiter ON":"Limiter bypass");
  }
  void timerCallback()override{
    if(owner)meter.setText("4x   /   GR  "+String(owner->engine.reduction.load(),1)+" dB",dontSendNotification);
  }
  GuardEditor(Desk& d):owner(&d){
    setSize(314,248);addAndMakeVisible(reset);addAndMakeVisible(enabled);addAndMakeVisible(meter);
    enabled.setBounds(6,4,190,28);reset.setBounds(202,4,106,28);meter.setBounds(6,216,300,26);
    reset.onClick=[this]{if(owner){owner->remember();owner->song.guard={};owner->song.guard.enabled=true;owner->changed();pull();}};
    enabled.onClick=[this]{if(owner){owner->remember();auto& v=owner->song.guard.enabled;v=!v;owner->changed();owner->refreshPage();pull();}};
    double low[]{-18,-24,-12,.1,10},high[]{18,0,0,4,1000};
    for(int i=0;i<5;i++){
      String title=StringArray{"Input","Threshold","Ceiling","Attack","Release"}[i];
      auto& s=controls[i];addAndMakeVisible(s);addAndMakeVisible(names[i]);
      names[i].setText(title,dontSendNotification);names[i].setBounds(4,38+i*35,88,30);
      s.setBounds(92,38+i*35,218,30);s.setRange(low[i],high[i],.1);
      s.setTextBoxStyle(Slider::TextBoxRight,false,72,24);
      s.parameter(title,i<3?" dB":" ms");s.setTextValueSuffix(s.unit);
      s.setDoubleClickReturnValue(true,GuardSettings{}.*fields[i]);
      s.onDragStart=[this]{if(owner)owner->remember();};
      s.onValueChange=[this,i]{if(owner){
        if(!controls[i].isMouseButtonDown())owner->remember();
        owner->song.guard.*fields[i]=float(controls[i].getValue());owner->changed();
      }};
    }
    pull();timerCallback();startTimerHz(12);
  }
};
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
  if(index<0&&!guard){browseFX(-100-row);return;}
  auto rack=song.masterSpace;
  Insert f=guard?nullptr:rack->slots[index];
  PopupMenu m;m.addSectionHeader(guard?"Master limiter":f->desc.name);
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
