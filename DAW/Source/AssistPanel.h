// Analysis owns isolated processors. A/B and commit use the live project rack identities.
void auditionMix(const Song& mix,double pos,float trim=0){
  engine.play(false);engine.publish(mix);engine.compareLevel=Decibels::decibelsToGain(trim);engine.seek(pos);engine.play(true);
}
struct Studio final:Component,Timer,FileDragAndDropTarget {
  Desk& d;
  Song original,draft;
  uint64 draftRevision=0;
  int insertSlot=-1;
  bool masterRackInsert=false;
  Song applied(const Song& edit)const{
    if(insertSlot<0)return edit;
    return CrownInsert::renderPlan(d.song,edit,masterRackInsert?-1:index,insertSlot,master(),d.engine.sr);
  }
  void lockInsert(){
    if(insertSlot<0)return;
    channel.setEnabled(false);scope.setEnabled(false);
    if(!master()&&module==5)knobs[3].setEnabled(false);
  }
  Production p;
  Colour gold{0xffefc378},ink{0xff10141b},soft{0xffb2becd},accent;
  #include "StudioWindow.h"
  #include "RealtimeCompare.h"
  #include "ChainPanel.h"
  TextEditor prompt;
  ComboBox genre,channel,role,scope,refs;
  TextButton buttons[11],modules[6];
  ToggleButton include{"Include"},bypass{"Bypass"},phase{"Flip polarity"};
  Slider knobs[6],intensity,target;
  String labels[6],status;
  std::vector<bool> chosen;
  std::unique_ptr<FileChooser> browse;
  int index=0,module=0,node=-1;
  bool ready=false,dirty=false,playing=false,sideB=false,analysed=false;
  double start=0,match=0;
  bool playB=true,approving=false,closing=false;
  TextButton dismiss{"Close"};
  ToggleButton protectChannel{"Protect channel"};
  TextButton acceptAll{"Accept all"},rejectAll{"Reject all"};
  ToggleButton processing{"Processing on"};
  #include "StudioOverview.h"
  void hideDraft(){
    isolated.reset();p.baselineValid=false;
    detachPreview();streams.reset();meter(false);if(master())page.setButtonText("Meter bridge");hideWindow();
  }
  std::unique_ptr<Song> restore;
  TonePlot live;
  R plot{226,155,828,211};
  StringArray titles{"Parametric EQ","Dynamics","Imaging","Exciter","Dynamic EQ","Output"};
  #include "MeterBridge.h"
  #include "MasterLibrary.h"
  #include "StudioPages.h"
  #include "NativeProposals.h"
  ~Studio()override{stopTimer();if(work)work->signalThreadShouldExit();work.reset();shell.reset();if(bridge)d.engine.feed.active=false;}
  Studio(Desk& desk,bool master,int slot=-1,bool masterRack=false):d(desk),original(d.song),draft(original),accent(master?0xff64dbda:0xfff3a86a),masterRackInsert(masterRack){
    draftRevision=d.projectRevision;p.mastering=master;setName(master?"Crown Master":"Crown Engineer");
    chosen.resize(master?6:original.lanes.size(),true);
    start=d.engine.cursor>=original.end()?0:d.engine.cursor.load();playing=d.engine.playing;
    setSize(1080,660);setOpaque(true);
    auto show=[&](Component& c,int x,int y,int w,int h=28){addAndMakeVisible(c);c.setBounds(x,y,w,h);};
    show(genre,226,14,139);genre.addItemList(Goals::styles(),1);genre.setSelectedId(1,dontSendNotification);
    genre.setVisible(false);
    show(prompt,20,58,688,34);prompt.setTextToShowWhenEmpty(master?"Describe the master, e.g. loud and wide, preserve drum transients":"Describe the mix, e.g. metalcore, punchier kick and clear bass",soft);
    prompt.setVisible(false);
    p.refs=d.engineeringReferences;
    show(refs,235,58,480,34);refList();
    show(channel,20,157,188);
    for(int i=0;i<int(draft.lanes.size());i++)channel.addItem(String(i+1)+"   "+draft.lanes[i].name,i+1);
    index=jlimit(0,jmax(0,int(draft.lanes.size())-1),d.chosen);
    insertSlot=slot;
    if(slot>=0){
      auto rack=masterRackInsert?original.masterSpace:original.lanes[index].rack;
      auto* fx=dynamic_cast<CrownInsert*>(rack->slots[slot]->plugin.get());
      fx->settings.project(original,index,master);draft=original;
    }
    channel.setSelectedId(index+1,dontSendNotification);channel.onChange=[this]{index=channel.getSelectedId()-1;refresh();};
    show(protectChannel,20,96,185,26);protectChannel.setVisible(!master);
    show(acceptAll,440,99,110,26);show(rejectAll,554,99,110,26);
    show(processing,670,99,148,26);
    processing.onClick=[this]{
      if(work)return;
      detachPreview();d.toggleSuite(this->master());
      original=d.song;draft=original;observed=d.song;draftRevision=d.projectRevision;
      invalidate();refresh();
    };
    acceptAll.onClick=[this]{std::fill(chosen.begin(),chosen.end(),true);refresh();};
    rejectAll.onClick=[this]{std::fill(chosen.begin(),chosen.end(),false);refresh();};
    protectChannel.onClick=[this]{
      if(this->master()||index<0||index>=int(d.song.lanes.size()))return;
      d.remember();auto id=d.song.lanes[index].rack->id;
      if(protectChannel.getToggleState())d.song.suite.protectedRacks.insert(id);
      else d.song.suite.protectedRacks.erase(id);
      d.changed();status="Channel protection updated. Analyze again.";
    };
    show(role,20,193,188);role.addItemList(Roles::names(),1);role.onChange=[this]{
      checkpoint();bands().role=role.getSelectedId()==1?String():role.getText();dirty=true;status="Role updated. Analyze to recalculate.";};
    show(scope,378,14,159);scope.addItemList({"Full project","Selected channel"},1);scope.setSelectedId(slot>=0?2:1,dontSendNotification);
    for(Component* c:std::initializer_list<Component*>{&role,&channel,&scope})c->setVisible(!master);
    show(phase,19,228,186);phase.setVisible(!master);phase.onClick=[this]{checkpoint();bands().flip=phase.getToggleState();modified();};
    show(intensity,640,14,177);intensity.setRange(1,100,1);intensity.setValue(75);intensity.setTextValueSuffix("%");
    show(dismiss,994,11,74,32);
    dismiss.onClick=[this]{
      if(work){closing=true;work->signalThreadShouldExit();status="Cancelling analysis";return;}
      hideDraft();
    };
    show(target,879,14,110);target.setRange(-24,-7,.5);target.setValue(-14,dontSendNotification);target.setVisible(master);
    target.onValueChange=[this]{p.explicitTarget=true;p.retarget=true;status="Analyze to use the new loudness target.";repaint();};
    for(auto* s:{&intensity,&target}){s->setTextBoxStyle(Slider::TextBoxRight,false,55,23);s->setColour(Slider::trackColourId,accent);}
    StringArray names{"Analyze","A   Original","B   Preview","Apply selected","Apply all","Reject","+","Clear","Stop","Undo","Redo"};
    for(int i=0;i<11;i++){
      auto& b=buttons[i];b.setButtonText(names[i]);b.onClick=[this,i]{action(i);};b.setColour(TextButton::buttonOnColourId,accent.darker(.55f));
      if(i<6)show(b,20+i*146,560,139,34);
    }
    show(buttons[6],720,59,120,32);buttons[6].setButtonText("Browse...");
    show(buttons[7],844,59,96,32);buttons[7].setButtonText("Clear");
    show(buttons[8],896,560,65,34);show(buttons[9],965,560,46,34);show(buttons[10],1014,560,49,34);
    for(int i=0;i<6;i++){
      auto& b=modules[i];show(b,226+i*139,107,133,32);b.setButtonText(titles[i]);b.setColour(TextButton::buttonOnColourId,accent.darker(.6f));
      b.onClick=[this,i]{module=i;refresh();};
      auto& k=knobs[i];show(k,225+i*140,423,130,93);k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);k.setTextBoxStyle(Slider::TextBoxBelow,false,110,21);
      k.setColour(Slider::rotarySliderFillColourId,accent);k.setColour(Slider::thumbColourId,gold);
    }
    show(include,17,459,190);show(bypass,17,485,180,24);
    show(compressorButton,17,513,114);show(chainButton,134,513,76);
    compressorButton.onClick=[this]{editComp();};chainButton.onClick=[this]{presets();};
    include.onClick=[this]{chosen[item()]=include.getToggleState();};
    bypass.onClick=[this]{checkpoint();bool v=bypass.getToggleState();if(!module)eq().bypass=v;else if(module<5)bands().off[module-1]=v;else {draft.guard.enabled=!v;if(!v&&draft.limiterRow<0)draft.limiterRow=draft.guardRow();}modified();};
    if(master)plot.setHeight(154);
    observed=d.song;transportSetup();setupViews();
    if(insertSlot<0){
      addAndMakeVisible(summaryButton);summaryButton.setBounds(875,99,180,26);
      summaryButton.onClick=[this]{overview->setVisible(true);summaryButton.setVisible(false);overview->sync();};
      summaryButton.setVisible(false);
      overview=std::make_unique<Overview>(*this);addAndMakeVisible(*overview);
      overview->setBounds(getLocalBounds());
    }
    if(master){titles.set(5,"Maximizer");modules[5].setButtonText(titles[5]);}
    status="Add a reference if desired, then analyze the arrangement.";refresh();startTimerHz(24);
  }
  bool master()const{return p.mastering;}
  int item()const{return master()?module:index;}
  CrownBands& bands(){return master()?draft.crown:draft.lanes[index].crown;}
  ChannelEQ& eq(){return master()?draft.eq:draft.lanes[index].eq;}
  void refList(){
    refs.clear(dontSendNotification);refs.addItem("Drop reference audio here",1);
    for(auto f:p.refs)refs.addItem(f.getFileName(),refs.getNumItems()+1);
    refs.setSelectedId(refs.getNumItems(),dontSendNotification);refs.onChange=[this]{repaint();};
  }
  bool isInterestedInFileDrag(const StringArray& files)override{return !work&&!files.isEmpty();}
  void filesDropped(const StringArray& files,int,int)override{
    if(work)return;for(auto f:files)if(File(f).existsAsFile())p.refs.addIfNotAlreadyThere(File(f));
    d.engineeringReferences=p.refs;p.references.clear();refList();status="Analyze to include all loaded references.";
  }
  void checkpoint(){if(back.size()>=16)back.erase(back.begin());back.push_back({draft,p.direction,analysed});forward.clear();}
  void modified(){dirty=true;liveEdit=true;status="Edited   /   B previews edits live. Apply checks the output.";repaint();}
  void bindKnob(int i,String label,auto& v,double lo,double hi,double scale=1,String unit={}){
    auto& k=knobs[i];k.onValueChange=nullptr;k.setVisible(true);labels[i]=label;
    k.setRange(lo,hi,hi>1000?1:.01);k.setTextValueSuffix(unit);k.setValue(v*scale,dontSendNotification);
    k.onDragStart=[this]{checkpoint();};
    k.onValueChange=[this,&v,&k,scale]{if(!k.isMouseButtonDown())checkpoint();if(master()&&module==2)bands().expand();v=k.getValue()/scale;modified();};
  }
  void refresh(){
    processing.setToggleState(master()?d.song.suite.studioOn:d.song.suite.engineerOn,dontSendNotification);
    if(!master()&&index>=0&&index<int(d.song.lanes.size()))
      protectChannel.setToggleState(d.song.suite.protectedRacks.count(d.song.lanes[index].rack->id)>0,dontSendNotification);
    for(int i=0;i<6;i++){modules[i].setToggleState(module==i,dontSendNotification);knobs[i].setVisible(false);labels[i].clear();}
    compressorButton.setToggleState(compression().v[Comp::On]!=0,dontSendNotification);
    auto& c=bands();
    if(!master()){role.setSelectedId(jmax(1,Roles::names().indexOf(c.role)+1),dontSendNotification);phase.setToggleState(c.flip,dontSendNotification);}
    include.setButtonText(master()?"Include module":"Include channel");include.setToggleState(chosen[item()],dontSendNotification);
    bypass.setVisible(module!=5||master());
    bypass.setToggleState(!module?eq().bypass:module<5?c.off[module-1]:!draft.guard.enabled,dontSendNotification);
    for(int i=0;i<3;i++){
      String band=i==0?"Low":i==1?"Mid":"High";auto& b=eq().bands[i];
      if(!module){bindKnob(i*2,band+" frequency",b.hz,20,20000,1," Hz");knobs[i*2].setSkewFactorFromMidPoint(1100);bindKnob(i*2+1,band+" gain",b.db,-18,18,1," dB");}
      else if(module<5&&(!master()||module>=3)){
        auto& param=module==1?c.squeeze[i]:module==2?c.image[i]:module==3?c.heat[i]:c.duck[i];
        bindKnob(i*2,band+" "+titles[module],param,0,module==2?200:module==4?9:100,module==4?1:100,module==4?" dB":"%");
        if(!master())bindKnob(i*2+1,band+" EQ  /  Q",b.q,.15,12);
      }
    }
    if(module==5){
      if(master()){
        auto& g=draft.guard;bindKnob(0,"Input",g.input,-18,18,1," dB");bindKnob(1,"Threshold",g.threshold,-24,0,1," dB");
        bindKnob(2,"Ceiling",g.ceiling,-12,0,1," dBTP");bindKnob(3,"Attack",g.attack,.1,4,1," ms");bindKnob(4,"Release",g.release,10,1000,1," ms");
      }else{
        auto& l=draft.lanes[index];bindKnob(0,"Fader",l.gain,-60,12,1," dB");bindKnob(1,"Pan",l.pan,-100,100,100,"%");bindKnob(2,"Compression",l.compression,0,100,100,"%");
        bindKnob(3,"Mix headroom",draft.master,-60,6,1," dB");
        bindKnob(4,"Room reverb",l.crown.room,0,50,100,"%");
      }
    }
    extraControls();knobs[3].setEnabled(true);lockInsert();
    if(overview)overview->sync();
    for(int i=0;i<6;i++)if(module||i%2)knobs[i].setSkewFactor(1);
    repaint();
  }
  // Host plug-ins are created on the message thread. Never prepare/reset a live
  // processor from the analysis worker, including routed instruments and master FX.
  std::unique_ptr<Song> isolated;
  int isolatedRate=0;
  bool isolateSession(int rate){
    if(isolated&&isolatedRate==rate)return true;
    auto copy=std::make_unique<Song>(insertSlot<0?original:d.song);
    auto detach=[&](std::shared_ptr<Rack>& source,bool keyed){
      auto r=std::make_shared<Rack>();r->id=source->id;r->split=source->split;r->rate=rate;
      for(auto& live:source->slots){
        auto fx=std::make_shared<Slot>();fx->desc=live->desc;fx->token=live->token;fx->bypass=live->bypass;
        fx->trimDb=live->trimDb.load();fx->previousTrim=Decibels::decibelsToGain(fx->trimDb.load());
        if(!live->bypass&&live->plugin){
          live->plugin->getStateInformation(fx->state);
          live->parameters(false);fx->controller=live->controller;
          if(CrownInsert::matches(fx->desc)){
            auto unit=std::make_unique<CrownInsert>(fx->desc.name=="Crown Master");
            unit->setStateInformation(fx->state.getData(),int(fx->state.getSize()));
            unit->prepareToPlay(rate,512);fx->plugin=std::move(unit);
          }else if(!fx->load(rate,r->split&&fx->desc.isInstrument,keyed)){
            status="Could not isolate "+fx->desc.name+" for analysis. Live mix retained.";return false;
          }
        }
        r->slots.push_back(fx);
      }
      source=std::move(r);return true;
    };
    for(auto& l:copy->lanes)if(!detach(l.rack,l.keySource.isNotEmpty()))return false;
    if(!detach(copy->masterSpace,false))return false;
    isolated=std::move(copy);isolatedRate=rate;p.baselineValid=false;return true;
  }
  void run(bool propose){
    if(work||d.job||d.recording()||!rebase()){status="Session changed or busy. Reopen after editing.";approving=false;return;}
    auto key=fingerprint();if(key!=processorStamp||isolatedRate!=roundToInt(d.engine.sr)){if(isolated||ready)invalidate();processorStamp=key;}
    if(propose&&approved){
      original=d.song;draft=original;approved=false;analysed=false;invalidate();
    }
    if(propose)playB=true;
    p.refs=d.engineeringReferences;
    p.prompt={};p.style=0;p.only=!master()&&scope.getSelectedId()==2?index:-1;
    p.target=target.getValue();p.intensity=intensity.getValue()*.01;p.revision=false;
    if(propose&&p.refs.isEmpty()&&((p.prompt.containsIgnoreCase("reference")&&p.prompt.containsIgnoreCase("match"))||p.prompt.containsIgnoreCase("replicate this mix"))){
      status="Drop a reference file before matching.";return;
    }
    if(propose&&master()&&!draft.suite.studioOn){status="Enable Crown Master before analysis.";return;}
    liveEdit=false;
    int rate=roundToInt(d.engine.sr);
    if(!isolateSession(rate)){
      if(restore){draft=*restore;restore.reset();refresh();}approving=false;return;
    }
    auto pass=std::make_unique<ProductionPass>(original,propose?original:draft,rate,p,propose,true);
    pass->reuseDraft=ready&&!dirty&&analysed&&insertSlot<0;
    if(streams)pass->renders=streams;else streams=pass->renders;
    for(auto* mix:{&pass->song,&pass->proposed}){
      mix->masterSpace=isolated->masterSpace;
      for(size_t j=0;j<mix->lanes.size();j++)mix->lanes[j].rack=isolated->lanes[j].rack;
    }
    if(!propose&&!master()&&insertSlot<0){
      for(size_t i=0;i<draft.lanes.size();++i){
        if(draft.lanes[i].rack==original.lanes[i].rack)continue;
        auto src=isolated->lanes[i].rack;auto targetRack=std::make_shared<Rack>();
        targetRack->id=src->id;targetRack->rate=src->rate;targetRack->split=src->split;targetRack->slots=src->slots;
        for(size_t j=0;j<targetRack->slots.size();++j){
          auto& requested=draft.lanes[i].rack->slots[j];
          if(requested==original.lanes[i].rack->slots[j])continue;
          auto copy=NativeControl::copy(requested,rate,src->split,draft.lanes[i].keySource.isNotEmpty());
          if(!copy){status="Could not isolate native processing. Original retained.";approving=false;return;}
          targetRack->slots[j]=copy;
        }
        pass->proposed.lanes[i].rack=targetRack;pass->nativeChanged=true;
      }
    }
    if(insertSlot>=0){
      pass->insertStem=masterRackInsert?-1:index;pass->insertSolo=master();
      pass->insertPlan=[base=*isolated,i=masterRackInsert?-1:index,slot=insertSlot,isMaster=master(),sr=double(d.engine.sr)](const Song& edit){
        return CrownInsert::renderPlan(base,edit,i,slot,isMaster,sr);
      };
    }
    status="Reading audio";work=std::move(pass);busy(true);if(!work->startThread(Thread::Priority::low)){work.reset();approving=false;if(restore){draft=*restore;restore.reset();refresh();}busy(false);status="Could not start analysis";}
  }
  void done(ProductionPass& pass){
    bool generated=pass.generate;
    lastMs=Time::getMillisecondCounterHiRes()-pass.began;
    timing="ms total "+String(lastMs,1)+" render "+String(pass.renderMs,1)+" meter "+String(pass.meterMs,1)+" decide "+String(pass.decisionMs,1)+" refs "+String(pass.referenceMs,1)+" hits "+String(pass.renders->hits);
    bool ok=draftRevision==d.projectRevision&&pass.ready&&!pass.threadShouldExit()&&!closing;
    if(ok){
      if(pass.generate){checkpoint();analysed=true;prompt.setTextToShowWhenEmpty("Refine this proposal, e.g. a little less or make the drums punchier",soft);}
      pass.proposed.masterSpace=original.masterSpace;
      for(size_t i=0;i<original.lanes.size();i++)pass.proposed.lanes[i].rack=
        pass.generate?original.lanes[i].rack:draft.lanes[i].rack;
      draft=pass.proposed;p=std::move(pass.plan);if(pass.generate)p.retarget=false;match=pass.match;ready=true;dirty=false;
      if(pass.generate&&!master())proposeNative();
      if(pass.generate)std::fill(chosen.begin(),chosen.end(),true);
      if(master()&&changes&&!changes->rows.isVisible())report.onClick();
      status=p.reason+"    /    A-B trim "+String(match,2)+" dB";
    }else {invalidate();status=draftRevision!=d.projectRevision?"Project edited. Analyze again.":pass.result;}
    work.reset();
    busy(false);
    refresh();
    if(closing){closing=false;approving=false;if(restore){draft=*restore;restore.reset();dirty=true;}hideDraft();return;}
    if(approving){
      approving=false;
      if(ok&&safePreview()){restore.reset();commitDraft();return;}
      if(restore){draft=*restore;restore.reset();refresh();dirty=true;}
      if(ok)status="Check ceiling. Selection reaches "+String(p.output.tp,2)+" dBTP. Reduce gain before approval.";
      return;
    }
    if(ok&&generated&&!nativeProposals.empty()){run(false);return;}
    if(ok){compare(playB);if(!d.engine.playing&&!d.recording())transport[0].onClick();}
  }
  bool safePreview()const{return p.output.tp<0&&(!master()||!draft.guard.enabled||p.output.tp<=draft.guard.ceiling+.01);}
  void listen(bool b){compare(b);}
  struct Revision {Song mix;Direction direction;bool analysed;};
  std::vector<Revision> back,forward;
  void action(int i){
    if(work){if(i==5)work->signalThreadShouldExit();return;}
    if(i==0){run(true);return;}
    if(i==1||i==2){listen(i==2);return;}
    if(i==8){transport[2].onClick();return;}
    if(i>=9){
      auto& from=i==9?back:forward;auto& to=i==9?forward:back;
      if(from.empty())return;
      to.push_back({draft,p.direction,analysed});draft=std::move(from.back().mix);p.direction=from.back().direction;analysed=from.back().analysed;from.pop_back();refresh();modified();return;
    }
    if(i==6){
      browse=std::make_unique<FileChooser>("Reference audio",File(),"*.wav;*.aif;*.aiff;*.ogg;*.mp3;*.flac");
      browse->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectMultipleItems,[s=SafePointer<Studio>(this)](const FileChooser& f){
        StringArray a;for(auto file:f.getResults())a.add(file.getFullPathName());if(s)s->filesDropped(a,0,0);
      });return;
    }
    if(i==7){p.refs.clear();d.engineeringReferences.clear();p.references.clear();refList();status="References removed. Analyze to revise.";return;}
    if(i!=5&&!rebase())return;
    if(i!=5){
      if(i==3){
        if(std::none_of(chosen.begin(),chosen.end(),[](bool x){return x;})){status="Include at least one change first.";return;}
        restore=std::make_unique<Song>(draft);
        if(master()){
          if(!chosen[0])draft.eq=original.eq;
          auto& x=draft.crown;auto& y=original.crown;
          for(int j=0;j<4;j++)if(!chosen[j+1])x.off[j]=y.off[j];
          if(!chosen[1]){x.lo=y.lo;x.hi=y.hi;draft.glue=original.glue;}
          if(!chosen[2]){x.four=y.four;x.air=y.air;x.mono=y.mono;draft.width=original.width;}
          if(!chosen[3])x.saturation=y.saturation;
          for(int j=0;j<3;j++){
            if(!chosen[1])x.timing[j]=y.timing[j];
            if(!chosen[2])x.split[j]=y.split[j];
            if(!chosen[1]){x.squeeze[j]=y.squeeze[j];draft.comp=original.comp;}if(!chosen[2])x.image[j]=y.image[j];if(!chosen[3])x.heat[j]=y.heat[j];if(!chosen[4])x.duck[j]=y.duck[j];
          }
          if(!chosen[5]){draft.guard=original.guard;draft.limiterRow=original.limiterRow;}
        }else for(int j=0;j<int(chosen.size());j++)if(!chosen[j])draft.lanes[j]=original.lanes[j];
      }
      if((insertSlot>=0||master())&&draft.end()<=0){commitDraft();return;}
      if(i==3||dirty||!ready||!safePreview()){approving=true;run(false);return;}
      commitDraft();return;
    }
    closeStudio();
  }
  void commitDraft(){
    if(!rebase())return;
    if(master()&&insertSlot<0&&!d.song.suite.engineerApproved){status="Engineer approval is out of date. Analyze the mix first.";return;}
    bool approvedEngineer=d.song.suite.engineerApproved;
    comparing=false;draft.loop=original.loop=d.song.loop;draft.inPoint=d.song.inPoint;draft.outPoint=d.song.outPoint;
    auto result=applied(draft);
    if(insertSlot<0){
      if(!master()){
        result.captureMix(d.song);captureNative(result);if(result.suite.engineerRow<0)result.suite.engineerRow=0;
      }else if(result.suite.studioRow<0)result.suite.studioRow=result.guardRow()>=0&&result.guardBefore()<0?result.guardRow():10;
    }
    d.remember();d.song=std::move(result);d.sync();d.changed();
    d.song.suite.engineerApproved=master()?approvedEngineer:true;
    d.refreshPage();observed=d.song;draftRevision=d.projectRevision;approved=true;isolated.reset();streams.reset();p.baselineValid=false;d.restoreComparison();status="Applied   /   A original   B applied";
  }
  void closeStudio(){hideDraft();stale=true;}
  bool keyPressed(const KeyPress& k)override{if(k==KeyPress::escapeKey)action(5);return true;}
  void timerCallback()override{
    if(!isVisible())return;
    transportTick();
    if(overview&&overview->isVisible())overview->tick();
    if(work&&!work->isThreadRunning()){done(*work);return;}
    if(!work&&!stale&&draftRevision!=d.projectRevision){
      if(!rebase()){stale=true;detachPreview();status="Channels changed. Reopen this assistant.";}
      else if(comparing)d.restoreComparison();
    }
    if(work)progressTick();
    else if(bridge){if(liveEdit)applyLive();bridge->drain(d.engine);}
    else if(d.engine.playing){
      if(liveEdit)applyLive();
      float data[2048];
      {const ScopedLock lock(d.engine.devices.getAudioCallbackLock());auto& graph=d.engine.graph;
        auto& f=master()||index>=int(graph.channels.size())?graph.outputEQ:graph.channels[index]->filter;
        for(int i=0;i<2048;i++)data[i]=f.history[(f.head+i)%2048];}
      live={};live.add(data,data,2048,d.engine.sr);
    }
    repaint();
  }
  float px(double hz){return plot.getX()+plot.getWidth()*float(std::log10(hz/20.)/3.);}
  float py(double db){return plot.getCentreY()-float(db)*plot.getHeight()/40.f;}
  void mouseDown(const MouseEvent& e)override{
    if(work||!plot.contains(e.getPosition()))return;
    for(int i=0;i<3;i++){auto& b=eq().bands[i];if(e.position.getDistanceFrom(Point<float>(px(b.hz),py(b.db)))<13){
      checkpoint();node=i;module=0;refresh();return;}}
  }
  void mouseDrag(const MouseEvent& e)override{
    if(node<0||work)return;auto& b=eq().bands[node];
    b.hz=TonePlot::hz(jlimit(0.,1.,double(e.x-plot.getX())/plot.getWidth()));b.db=jlimit(-18.,18.,40.*(plot.getCentreY()-e.y)/plot.getHeight());
    refresh();modified();
  }
  void mouseUp(const MouseEvent&)override{node=-1;}
  void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
    if(work||!plot.contains(e.getPosition()))return;
    for(auto& b:eq().bands)if(std::abs(px(b.hz)-e.x)<14){checkpoint();b.q=jlimit(.15,12.,b.q*std::exp(double(wheel.deltaY)));refresh();modified();return;}
  }
  void paint(Graphics& g)override{
    g.fillAll(ink);Suite::Style::finish(g,{0,0,1080,50},KksTheme::workspace(Colour(0xff242935)),5);
    auto text=[&](String s,R r,Colour c,float size=14,bool bold=false){
      g.setColour(c);g.setFont(Font(size,bold?Font::bold:Font::plain));g.drawFittedText(s,r,Justification::centredLeft,1,.82f);
    };
    g.drawImageWithin(crownLogo(),15,7,36,36,RectanglePlacement::centred);
    text("REFERENCE / DROP AUDIO",{20,58,210,32},soft,13,true);
    text(getName(),{58,6,165,38},gold,21,true);text("STRENGTH",{master()?551:624,14,88,28},soft,12,true);
    if(master())text("LUFS",{838,14,46,28},soft,12,true);
    g.setColour(KksTheme::workspace(Colour(0xff1c212b)));g.fillRoundedRectangle(11,105,206,443,8);
    if(simple&&simple->rows.isVisible()){
      text(status,{20,520,1037,27},gold,14);return;
    }
    text(master()?(insertSlot<0?"MASTER   /   STEREO":"MASTER   /   TRACK"):"ENGINEER   /   TRACK",{21,110,188,26},accent,14,true);
    if(!master()&&int(p.roles.size())>index){
      text(Roles::names()[p.roles[index]],{20,134,184,21},gold,15,true);
      g.setColour(soft);g.setFont(Font(14.f));g.drawFittedText(p.notes[index].replace("   /   ","\n"),R(21,258,184,116),Justification::topLeft,7);
    }
    if(master()){
      auto meter=[&](String name,double a,double b,int y){
        text(name,{21,y,84,26},soft,13);text(String(a,1),{104,y,52,26},soft,14);text(String(b,1),{157,y,53,26},accent,14,true);};
      text("METERS          IN            OUT",{21,155,184,25},soft,12,true);
      auto& a=p.input;auto& b=p.output;
      meter("LUFS-I",a.lu,b.lu,185);meter("dBTP",a.tp,b.tp,212);meter("RMS",a.audio.rms(),b.audio.rms(),239);
      meter("LU spread",a.range,b.range,266);meter("Side %",100*a.width,100*b.width,293);
      meter("2s contrast",a.contrast,b.contrast,320);meter("Low %",100*a.audio.share(0),100*b.audio.share(0),347);
    }
    for(int i=0;i<2;i++){
      int y=392+i*24;float db=Decibels::gainToDecibels(i?d.engine.right.load():d.engine.left.load(),-60.f);
      text(i?"R":"L",{22,y-6,16,20},soft,12);
      g.setColour(ink);g.fillRoundedRectangle(40,y,161,8,4);g.setColour(db>-.5?Colours::salmon:accent);g.fillRoundedRectangle(40.f,float(y),161.f*jlimit(0.f,1.f,1+db/60),8.f,4.f);
    }
    text(master()?"Gain reduction   "+String(d.engine.reduction.load(),1)+" dB":"Model   /   "+String(p.trained)+" examples",{21,434,184,22},soft,13);
    g.setColour(KksTheme::workspace(Colour(0xff090e15)));g.fillRoundedRectangle(plot.toFloat(),6);
    for(int hz:{30,60,100,200,500,1000,2000,5000,10000,16000}){
      int x=roundToInt(px(hz));g.setColour(KksTheme::workspace(Colour(0xff222c3a)));g.drawVerticalLine(x,155,plot.getBottom());
      text(hz<1000?String(hz):String(hz/1000)+"k",{x-10,plot.getBottom()-21,39,18},soft,11);
    }
    for(int db=-12;db<=12;db+=6){g.setColour(Colour(db?0xff222c3a:0xff354058));g.drawHorizontalLine(roundToInt(py(db)),226,1054);}
    if(master()&&(module==1||module==2)){
      int count=module==1?3:4;
      Colour colour[]{Colour(0xffdd8866),gold,accent,Colour(0xff9b93f4)};
      float left=226;
      for(int i=0;i<count;i++){
        float right=i==count-1?1054:px(module==1?(i?bands().hi:bands().lo):bands().split[i]);
        g.setColour(colour[i].withAlpha(.08f));g.fillRect(left,183.f,right-left,104.f);
        g.setColour(colour[i]);g.drawVerticalLine(roundToInt(left),183,287);
        String value=module==1?String(roundToInt(100*bands().squeeze[i]))+"%":String(roundToInt(100*(i==3?bands().air:bands().image[i])))+"%";
        text(value,{int(left)+5,185,int(right-left)-5,19},colour[i],12,true);left=right;
      }
    }
    auto curve=[&](const TonePlot& t,Colour color,bool fill){
      if(!t.frames)return;Path path;
      for(int j=0;j<t.count;j++){
        float x=226+828.f*j/(t.count-1),y=plot.getBottom()-24-(plot.getHeight()-48)*float(jlimit(0.,80.,80+t.db(j)))/80;
        if(!j)path.startNewSubPath(x,y);else path.lineTo(x,y);
      }
      g.setColour(color);g.strokePath(path,PathStrokeType(1.45f));
      if(fill){path.lineTo(1054,float(plot.getBottom()-22));path.lineTo(226,float(plot.getBottom()-22));path.closeSubPath();g.setGradientFill(ColourGradient(color.withAlpha(.42f),0,190,color.withAlpha(.02f),0,345,false));g.fillPath(path);}
    };
    curve(p.input.plot,soft.withAlpha(.65f),false);curve(p.output.plot,accent,true);
    int ref=refs.getSelectedId()-2;
    if(ref>=0&&ref<int(p.references.size()))curve(p.references[ref].plot,Colour(0xffca99fd),false);
    if(d.engine.playing&&!work)curve(live,Colours::white.withAlpha(.58f),false);
    StripFilter::Peak peaks[3];for(int i=0;i<3;i++)if(!eq().bands[i].bypass)peaks[i].tune(eq().bands[i],d.engine.sr);
    Path response;
    for(int j=0;j<=828;j+=3){
      double db=0;for(auto& f:peaks)db+=f.gain(6.283185*jmin(d.engine.sr*.475,TonePlot::hz(j/828.))/d.engine.sr);
      if(j==0)response.startNewSubPath(226,py(db));else response.lineTo(float(j+226),py(jlimit(-19.,19.,db)));
    }
    g.setColour(eq().bypass?soft:gold);g.strokePath(response,PathStrokeType(2));
    for(auto& b:eq().bands){auto x=px(b.hz),y=py(b.db);g.setColour(gold.withAlpha(.18f));g.fillEllipse(x-11,y-11,22,22);g.setColour(ink);g.fillEllipse(x-6,y-6,12,12);g.setColour(gold);g.drawEllipse(x-6,y-6,12,12,2);}
    text("INPUT",{240,157,54,22},soft,12,true);text("PREVIEW",{302,157,70,22},accent,12,true);
    text("REFERENCE",{387,157,96,22},Colour(0xffca99fd),12,true);
    text("Drag EQ nodes   /   Wheel Q",{514,157,226,22},soft,12,true);
    if(ready)text("B   "+String(p.output.lu,1)+" LUFS-I    "+String(p.output.tp,2)+" dBTP",{830,157,218,22},accent,13,true);
    text((ref>=0&&ref<int(p.references.size())?"REF   "+p.references[ref].line():"B   "+p.output.line()),{229,plot.getBottom()+2,824,25},accent,14,true);
    if(master()&&!module){
      for(int i=0;i<3;i++){
        int x=230+274*i;
        g.setColour(KksTheme::workspace(Colour(0xff1c212b)));g.fillRoundedRectangle(float(x-3),340.f,266.f,178.f,6.f);
        text(StringArray{"LOW","MID","HIGH"}[i],{x+12,344,160,24},gold,14,true);
        for(int j=0;j<2;j++)text(labels[2*i+j],{x+15+j*131,376,108,22},soft,13,true);
      }
    }else for(int i=0;i<6;i++)text(labels[i],{240+i*140,400,125,22},soft,13,true);
    text(status,{228,520,830,27},gold,14);
    g.setColour(gold.withAlpha(.4f));g.drawRect(getLocalBounds());
  }
};
#include "StudioHost.h"
void engineer(){openStudio(false);}
void masterOptions(File){openStudio(true);}



