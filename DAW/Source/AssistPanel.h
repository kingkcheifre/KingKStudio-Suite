// Temporary songs share the loaded instruments. The worker only renders while the engine is suspended.
void auditionMix(const Song& mix,double pos,float trim=0){
  engine.play(false);engine.publish(mix);engine.compareLevel=Decibels::decibelsToGain(trim);engine.seek(pos);engine.play(true);
}
struct Studio final:Component,Timer,FileDragAndDropTarget {
  Desk& d;
  Song original,draft;
  Production p;
  Colour gold{0xffefc378},ink{0xff10141b},soft{0xffb2becd},accent;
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
  bool playB=true,approving=false;
  std::unique_ptr<Song> restore;
  TonePlot live;
  R plot{226,155,828,211};
  StringArray titles{"Parametric EQ","Dynamics","Imaging","Exciter","Dynamic EQ","Output"};
  Studio(Desk& desk,bool master):d(desk),original(d.song),draft(original),accent(master?0xff64dbda:0xfff3a86a){
    p.mastering=master;setName(master?"Crown Master":"Crown Engineer");
    chosen.resize(master?6:original.lanes.size(),true);
    start=d.engine.cursor>=original.end()?0:d.engine.cursor.load();playing=d.engine.playing;
    setSize(1080,612);setOpaque(true);
    auto show=[&](Component& c,int x,int y,int w,int h=28){addAndMakeVisible(c);c.setBounds(x,y,w,h);};
    show(genre,226,14,139);genre.addItemList(Goals::styles(),1);genre.setSelectedId(1,dontSendNotification);
    show(prompt,20,58,688,34);prompt.setTextToShowWhenEmpty(master?"Describe the master, e.g. loud and wide, preserve drum transients":"Describe the mix, e.g. metalcore, punchier kick and clear bass",soft);
    prompt.setFont(Font(16.f));prompt.onReturnKey=[this]{run(true);};
    show(refs,719,58,262,34);refList();
    show(channel,20,157,188);
    for(int i=0;i<int(draft.lanes.size());i++)channel.addItem(String(i+1)+"   "+draft.lanes[i].name,i+1);
    index=jlimit(0,jmax(0,int(draft.lanes.size())-1),d.chosen);
    channel.setSelectedId(index+1,dontSendNotification);channel.onChange=[this]{index=channel.getSelectedId()-1;refresh();};
    show(role,20,193,188);role.addItemList(Roles::names(),1);role.onChange=[this]{
      checkpoint();bands().role=role.getSelectedId()==1?String():role.getText();status="Role updated. Analyze to recalculate.";};
    show(scope,378,14,159);scope.addItemList({"Full project","Selected channel"},1);scope.setSelectedId(1,dontSendNotification);
    for(Component* c:std::initializer_list<Component*>{&role,&channel,&scope})c->setVisible(!master);
    show(phase,19,228,186);phase.setVisible(!master);phase.onClick=[this]{checkpoint();bands().flip=phase.getToggleState();modified();};
    show(intensity,640,14,177);intensity.setRange(1,100,1);intensity.setValue(75);intensity.setTextValueSuffix("%");
    show(target,885,14,170);target.setRange(-24,-7,.5);target.setValue(-14);target.setVisible(master);
    for(auto* s:{&intensity,&target}){s->setTextBoxStyle(Slider::TextBoxRight,false,55,23);s->setColour(Slider::trackColourId,accent);}
    StringArray names{"Analyze","A   Original","B   Preview","Apply selected","Apply all","Reject","+","Clear","Stop","Undo","Redo"};
    for(int i=0;i<11;i++){
      auto& b=buttons[i];b.setButtonText(names[i]);b.onClick=[this,i]{action(i);};b.setColour(TextButton::buttonOnColourId,accent.darker(.55f));
      if(i<6)show(b,20+i*146,560,139,34);
    }
    show(buttons[6],987,59,30,32);show(buttons[7],1020,59,45,32);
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
    bypass.onClick=[this]{checkpoint();bool v=bypass.getToggleState();if(!module)eq().bypass=v;else if(module<5)bands().off[module-1]=v;else draft.guard.enabled=!v;modified();};
    status="Describe your goal or drop reference audio, then analyze the arrangement.";refresh();startTimerHz(24);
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
  bool isInterestedInFileDrag(const StringArray& files)override{return !d.job&&!files.isEmpty();}
  void filesDropped(const StringArray& files,int,int)override{
    if(d.job)return;for(auto f:files)if(File(f).existsAsFile())p.refs.addIfNotAlreadyThere(File(f));
    p.references.clear();refList();status="Analyze to include all loaded references.";
  }
  void checkpoint(){if(back.size()>=16)back.erase(back.begin());back.push_back(draft);forward.clear();}
  void modified(){dirty=true;status="Edited   /   B measures the revised preview before playback.";repaint();}
  void bindKnob(int i,String label,auto& v,double lo,double hi,double scale=1,String unit={}){
    auto& k=knobs[i];k.onValueChange=nullptr;k.setVisible(true);labels[i]=label;
    k.setRange(lo,hi,hi>1000?1:.01);k.setTextValueSuffix(unit);k.setValue(v*scale,dontSendNotification);
    k.onDragStart=[this]{checkpoint();};
    k.onValueChange=[this,&v,&k,scale]{if(!k.isMouseButtonDown())checkpoint();v=k.getValue()/scale;modified();};
  }
  void refresh(){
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
      else if(module<5){
        auto& param=module==1?c.squeeze[i]:module==2?c.image[i]:module==3?c.heat[i]:c.duck[i];
        bindKnob(i*2,band+" "+titles[module],param,0,module==2?200:module==4?9:100,module==4?1:100,module==4?" dB":"%");
        bindKnob(i*2+1,band+" EQ  /  Q",b.q,.15,12);
      }
    }
    if(module==5){
      if(master()){
        auto& g=draft.guard;bindKnob(0,"Input",g.input,-18,18,1," dB");bindKnob(1,"Threshold",g.threshold,-24,0,1," dB");
        bindKnob(2,"Ceiling",g.ceiling,-12,0,1," dBTP");bindKnob(3,"Attack",g.attack,.1,4,1," ms");bindKnob(4,"Release",g.release,10,1000,1," ms");bindKnob(5,"Glue",draft.glue,0,100,100,"%");
      }else{
        auto& l=draft.lanes[index];bindKnob(0,"Fader",l.gain,-60,12,1," dB");bindKnob(1,"Pan",l.pan,-100,100,100,"%");bindKnob(2,"Compression",l.compression,0,100,100,"%");
        bindKnob(3,"Mix headroom",draft.master,-60,6,1," dB");
      }
    }
    for(int i=0;i<6;i++)if(module||i%2)knobs[i].setSkewFactor(1);
    repaint();
  }
  void run(bool propose){
    if(d.job)return;
    if(propose)playB=true;
    p.prompt=prompt.getText();p.style=genre.getSelectedItemIndex();p.only=!master()&&scope.getSelectedId()==2?index:-1;
    p.target=target.getValue();p.intensity=intensity.getValue()*.01;p.revision=analysed;
    d.engine.play(false);d.engine.compareLevel=1;d.engine.suspend();
    auto pass=std::make_unique<ProductionPass>(original,draft,roundToInt(d.engine.sr),p,propose);
    status="Reading audio";d.job=std::move(pass);for(auto* c:getChildren())c->setEnabled(c==&buttons[5]);d.job->startThread();
  }
  void done(ProductionPass& pass){
    bool ok=pass.ready;
    if(ok){
      if(pass.generate){checkpoint();analysed=true;}
      draft=pass.proposed;p=pass.plan;match=pass.match;ready=true;dirty=false;
      status=p.reason+"    /    A-B trim "+String(match,2)+" dB";
    }else status=pass.result;
    d.job.reset();d.engine.graph.prepare(d.engine.sr);d.engine.graph.reset=true;d.engine.resume();
    for(auto* c:getChildren())c->setEnabled(true);
    refresh();
    if(approving){
      approving=false;
      if(ok&&p.output.tp<0){restore.reset();commitDraft();return;}
      if(restore){draft=*restore;restore.reset();refresh();dirty=true;}
      if(ok)status="Selection reaches "+String(p.output.tp,2)+" dBTP. Reduce gain before approval.";
      return;
    }
    if(ok)listen(playB);
  }
  void listen(bool b){
    sideB=b;d.auditionMix(b?draft:original,start,float(jmin(0.,b?match:-match)));
    buttons[1].setToggleState(!b,dontSendNotification);buttons[2].setToggleState(b,dontSendNotification);
  }
  std::vector<Song> back,forward;
  void action(int i){
    if(d.job){if(i==5)d.job->signalThreadShouldExit();return;}
    if(i==0){run(true);return;}
    if(i==1||i==2){playB=i==2;if(dirty||!ready)run(false);else listen(i==2);return;}
    if(i==8){d.engine.play(false);return;}
    if(i>=9){
      auto& from=i==9?back:forward;auto& to=i==9?forward:back;
      if(from.empty())return;
      to.push_back(draft);draft=std::move(from.back());from.pop_back();refresh();modified();return;
    }
    if(i==6){
      browse=std::make_unique<FileChooser>("Reference audio",File(),"*.wav;*.aif;*.aiff;*.ogg;*.mp3;*.flac");
      browse->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectMultipleItems,[s=SafePointer<Studio>(this)](const FileChooser& f){
        StringArray a;for(auto file:f.getResults())a.add(file.getFullPathName());if(s)s->filesDropped(a,0,0);
      });return;
    }
    if(i==7){p.refs.clear();p.references.clear();refList();status="References removed. Analyze to revise.";return;}
    d.engine.play(false);d.engine.compareLevel=1;
    if(i!=5){
      if(i==3){
        if(std::none_of(chosen.begin(),chosen.end(),[](bool x){return x;})){status="Include at least one change first.";return;}
        restore=std::make_unique<Song>(draft);
        if(master()){
          if(!chosen[0])draft.eq=original.eq;
          auto& x=draft.crown;auto& y=original.crown;
          for(int j=0;j<4;j++)if(!chosen[j+1])x.off[j]=y.off[j];
          for(int j=0;j<3;j++){
            if(!chosen[1]){x.squeeze[j]=y.squeeze[j];draft.comp=original.comp;}if(!chosen[2])x.image[j]=y.image[j];if(!chosen[3])x.heat[j]=y.heat[j];if(!chosen[4])x.duck[j]=y.duck[j];
          }
          if(!chosen[5]){draft.guard=original.guard;draft.glue=original.glue;draft.width=original.width;}
        }else for(int j=0;j<int(chosen.size());j++)if(!chosen[j])draft.lanes[j]=original.lanes[j];
      }
      if(i==3||dirty||!ready||p.output.tp>=0){approving=true;run(false);return;}
      commitDraft();return;
    }
    d.publish();closeStudio();
  }
  void commitDraft(){
    d.remember();d.song=draft;d.sync();d.changed();d.refreshPage();closeStudio();
  }
  void closeStudio(){
    d.engine.seek(start);if(playing)d.engine.play(true);
    stopTimer();exitModalState(0);setVisible(false);
    MessageManager::callAsync([s=SafePointer<Studio>(this)]{if(s&&!s->isVisible()&&s->d.studio.get()==s.getComponent())s->d.studio.reset();});
  }
  bool keyPressed(const KeyPress& k)override{if(k==KeyPress::escapeKey)action(5);return true;}
  void timerCallback()override{
    if(!isVisible())return;
    if(d.job)status="Measuring audio    "+String(roundToInt(d.job->progress.load()*100))+"%    /    Reject cancels analysis";
    else if(d.engine.playing){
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
    if(d.job||!plot.contains(e.getPosition()))return;
    for(int i=0;i<3;i++){auto& b=eq().bands[i];if(e.position.getDistanceFrom(Point<float>(px(b.hz),py(b.db)))<13){
      checkpoint();node=i;module=0;refresh();return;}}
  }
  void mouseDrag(const MouseEvent& e)override{
    if(node<0||d.job)return;auto& b=eq().bands[node];
    b.hz=TonePlot::hz(jlimit(0.,1.,double(e.x-plot.getX())/plot.getWidth()));b.db=jlimit(-18.,18.,40.*(plot.getCentreY()-e.y)/plot.getHeight());
    b.bypass=false;eq().bypass=false;refresh();modified();
  }
  void mouseUp(const MouseEvent&)override{node=-1;}
  void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
    if(d.job||!plot.contains(e.getPosition()))return;
    for(auto& b:eq().bands)if(std::abs(px(b.hz)-e.x)<14){checkpoint();b.q=jlimit(.15,12.,b.q*std::exp(double(wheel.deltaY)));refresh();modified();return;}
  }
  void paint(Graphics& g)override{
    g.fillAll(ink);Suite::Style::finish(g,{0,0,1080,50},Colour(0xff242935),5);
    auto text=[&](String s,R r,Colour c,float size=14,bool bold=false){
      g.setColour(c);g.setFont(Font(size,bold?Font::bold:Font::plain));g.drawFittedText(s,r,Justification::centredLeft,1,.82f);
    };
    g.drawImageWithin(crownLogo(),15,7,36,36,RectanglePlacement::centred);
    text(getName(),{58,6,165,38},gold,21,true);text("STRENGTH",{551,14,88,28},soft,12,true);
    if(master())text("LUFS",{838,14,46,28},soft,12,true);
    g.setColour(Colour(0xff1c212b));g.fillRoundedRectangle(11,105,206,443,8);
    text(master()?"MASTER   /   STEREO":"ENGINEER   /   TRACK",{21,110,188,26},accent,14,true);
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
    g.setColour(Colour(0xff090e15));g.fillRoundedRectangle(plot.toFloat(),6);
    for(int hz:{30,60,100,200,500,1000,2000,5000,10000,16000}){
      int x=roundToInt(px(hz));g.setColour(Colour(0xff222c3a));g.drawVerticalLine(x,155,366);
      text(hz<1000?String(hz):String(hz/1000)+"k",{x-10,345,39,18},soft,11);
    }
    for(int db=-12;db<=12;db+=6){g.setColour(Colour(db?0xff222c3a:0xff354058));g.drawHorizontalLine(roundToInt(py(db)),226,1054);}
    auto curve=[&](const TonePlot& t,Colour color,bool fill){
      if(!t.frames)return;Path path;
      for(int j=0;j<t.count;j++){
        float x=226+828.f*j/(t.count-1),y=342-2.15f*float(jlimit(0.,80.,80+t.db(j)));
        if(!j)path.startNewSubPath(x,y);else path.lineTo(x,y);
      }
      g.setColour(color);g.strokePath(path,PathStrokeType(1.45f));
      if(fill){path.lineTo(1054,346);path.lineTo(226,346);path.closeSubPath();g.setGradientFill(ColourGradient(color.withAlpha(.42f),0,190,color.withAlpha(.02f),0,345,false));g.fillPath(path);}
    };
    curve(p.input.plot,soft.withAlpha(.65f),false);curve(p.output.plot,accent,true);
    int ref=refs.getSelectedId()-2;
    if(ref>=0&&ref<int(p.references.size()))curve(p.references[ref].plot,Colour(0xffca99fd),false);
    if(d.engine.playing&&!d.job)curve(live,Colours::white.withAlpha(.58f),false);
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
    text((ref>=0&&ref<int(p.references.size())?"REF   "+p.references[ref].line():"B   "+p.output.line()),{229,368,824,25},accent,14,true);
    for(int i=0;i<6;i++)text(labels[i],{240+i*140,400,125,22},soft,13,true);
    text(status,{228,520,830,27},gold,14);
    g.setColour(gold.withAlpha(.4f));g.drawRect(getLocalBounds());
  }
};
std::unique_ptr<Studio> studio;
void masterFinished(MasterPass& pass){if(studio)studio->done(static_cast<ProductionPass&>(pass));}
void openStudio(bool master){
  if(job||recording()||song.end()<=0||(!master&&song.lanes.empty())){message="Add music and stop recording before analysis";return;}
  if(patternMode)setMode(false);
  silenceNow();closeEditors();studio=std::make_unique<Studio>(*this,master);
  addAndMakeVisible(*studio);studio->setTransform(RectanglePlacement(RectanglePlacement::centred|RectanglePlacement::onlyReduceInSize).getTransformToFit(studio->getLocalBounds().toFloat(),getLocalBounds().reduced(4).toFloat()));
  studio->toFront(true);studio->enterModalState(true);
}
void engineer(){openStudio(false);}
void masterOptions(File){openStudio(true);}
