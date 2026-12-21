struct BeatSampleView final : Component, private Timer {
  Desk& d;ValueTree channel;Lane source;
  Suite::Style& skin;
  int page=0,drag=-1,envHandle=-1;bool editing=false,assign=false;double envSpan=1;
  std::function<void()> refreshChrome;
  double started=0,previewSeconds=0;
  TextButton tabs[3],reverse{"Reverse"},normal{"Normalize"},preview{"Audition"},reset{"Reset"},
    env{"Envelope"},filter{"Filter"},rootMode{"Set root"};
  ComboBox filterType,declick,lfoTarget,stretchMode;
  ValueControl knobs[16];
  const StringArray names{"Start","End","Gain","Pitch","Fade in","Fade out","Stretch",
    "Attack","Decay","Sustain","Release","LFO amount","LFO rate","Cutoff","Resonance","Pan"};
  const StringArray keys{"sampleStart","sampleEnd","volume","samplePitch","sampleFadeIn","sampleFadeOut","sampleStretch",
    "sampleAttack","sampleDecay","sampleSustain","sampleRelease","sampleLfo","sampleRate","sampleCutoff","sampleResonance","pan"};
  const int first[3]={0,7,15},last[3]={7,15,16};
  BeatSampleView(Desk& owner,ValueTree c):d(owner),channel(c),skin(owner.skin){
    source.file=File(c["path"].toString());d.lib.read(source);
    if(source.peaks.empty())source.analyse();
    setSize(660,335);
    for(int i=0;i<16;++i){
      auto& k=knobs[i];addAndMakeVisible(k);k.setSliderStyle(i==6?Slider::LinearHorizontal:Slider::RotaryHorizontalVerticalDrag);
      k.setTextBoxStyle(Slider::TextBoxBelow,false,88,20);
      String unit=i==2?" %":i==3?" st":i==6?" x":i==9||i==11||i==15?" %":i==12||i==13?" Hz":i==14?" Q":" s";
      k.parameter(names[i],unit);k.setTextValueSuffix(unit);
      double low=i==3?-24:i==6?.25:i==12?.1:i==13?20:i==14?.5:i==15?-100:0;
      double high=i<=1?jmax(.01,source.duration()):i==2?200:i==3?24:i==6?4:i==9||i==11?100:i==12?20:i==13?20000:i==14?10:i==15?100:5;
      k.setRange(low,high,i==13?1:.001);if(i==13)k.setSkewFactorFromMidPoint(1000);
      k.onDragStart=[this]{d.remember();editing=true;};
      k.onValueChange=[this,i]{store(i,knobs[i].getValue(),!editing);};
      k.onDragEnd=[this]{editing=false;d.changed();};
    }
    for(auto* b:{&reverse,&normal,&preview,&reset,&env,&filter,&rootMode})addAndMakeVisible(b);
    reverse.onClick=[this]{toggle("sampleReverse");};normal.onClick=[this]{toggle("sampleNormal");};
    env.onClick=[this]{toggle("sampleEnv");};filter.onClick=[this]{toggle("sampleFilter");};
    addAndMakeVisible(declick);declick.addItemList({"Declick: Off","Declick: 2 ms","Declick: 5 ms","Declick: 10 ms"},1);
    declick.onChange=[this]{d.remember();channel.setProperty("sampleEdited",true,nullptr);
      channel.setProperty("sampleDeclick",declick.getSelectedItemIndex(),nullptr);d.changed();};
    addAndMakeVisible(stretchMode);stretchMode.addItemList({"Preserve pitch","Resample"},1);
    stretchMode.onChange=[this]{d.remember();channel.setProperty("sampleEdited",true,nullptr);
      channel.setProperty("sampleRateStretch",stretchMode.getSelectedItemIndex()==1,nullptr);d.changed();};
    addAndMakeVisible(lfoTarget);lfoTarget.addItemList({"LFO: Volume","LFO: Pan"},1);
    lfoTarget.onChange=[this]{d.remember();channel.setProperty("sampleEdited",true,nullptr);
      channel.setProperty("sampleLfoDestination",lfoTarget.getSelectedItemIndex(),nullptr);d.changed();};
    rootMode.setClickingTogglesState(true);rootMode.setButtonText("Assign root");
    preview.onClick=[this]{audition(int(channel.getProperty("root",60)));};
    reset.onClick=[this]{d.remember();for(auto k:keys)if(k!="volume"&&k!="pan")channel.removeProperty(k,nullptr);
      for(auto k:{"sampleEdited","sampleReverse","sampleNormal","sampleEnv","sampleFilter","sampleFilterType","sampleDeclick","sampleLfoDestination","sampleRateStretch"})channel.removeProperty(k,nullptr);
      pull();d.changed();};
    addAndMakeVisible(filterType);filterType.addItemList({"Low pass","High pass","Band pass"},1);
    filterType.onChange=[this]{d.remember();channel.setProperty("sampleEdited",true,nullptr);
      channel.setProperty("sampleFilterType",filterType.getSelectedItemIndex(),nullptr);d.changed();};
    pull();layout();
  }
  void store(int i,double v,bool commit){
    if(commit)d.remember();
    double scale=i==2||i==9||i==11||i==15?.01:1;
    if(i!=2&&i!=15)channel.setProperty("sampleEdited",true,nullptr);
    if(i==14&&!channel.hasProperty("sampleFilterType"))channel.setProperty("sampleFilterType",0,nullptr);
    channel.setProperty(keys[i],v*scale,nullptr);repaint();if(refreshChrome)refreshChrome();if(commit)d.changed();
  }
  void timerCallback()override{if(Time::getMillisecondCounterHiRes()*.001>=started+previewSeconds){started=0;stopTimer();}repaint(wave());}
  void toggle(String k){d.remember();channel.setProperty("sampleEdited",true,nullptr);
    channel.setProperty(k,!bool(channel.getProperty(k,false)),nullptr);pull();d.changed();}
  void pull(){
    for(int i=0;i<16;++i){double def=i==1?source.duration():i==2?1:i==6?1:i==9?1:i==12?4:i==13?12000:i==14?.707:0;
      knobs[i].setValue(double(channel.getProperty(keys[i],def))*(i==2||i==9||i==11||i==15?100:1),dontSendNotification);}
    for(auto p:std::array<std::pair<TextButton*,const char*>,4>{{{&reverse,"sampleReverse"},{&normal,"sampleNormal"},{&env,"sampleEnv"},{&filter,"sampleFilter"}}})
      p.first->setToggleState(bool(channel.getProperty(p.second,false)),dontSendNotification);
    filterType.setSelectedItemIndex(jlimit(0,2,int(channel.getProperty("sampleFilterType",0))),dontSendNotification);
    declick.setSelectedItemIndex(jlimit(0,3,int(channel.getProperty("sampleDeclick",0))),dontSendNotification);
    stretchMode.setSelectedItemIndex(bool(channel.getProperty("sampleRateStretch",false))?1:0,dontSendNotification);
    lfoTarget.setSelectedItemIndex(jlimit(0,1,int(channel.getProperty("sampleLfoDestination",0))),dontSendNotification);
  }
  void audition(int key){
    Lane l=source;applyBeatSample(channel,l);
    l.edit.pitch+=key-int(channel.getProperty("root",60));l.clipGain=Decibels::gainToDecibels(float(channel.getProperty("volume",1.)),-60.f);
    l.pan=float(channel.getProperty("pan",0.));if(l.data){previewSeconds=l.length();started=Time::getMillisecondCounterHiRes()*.001;d.engine.previewClip(l);startTimerHz(25);}
  }
  Rectangle<int> wave()const{return {12,10,getWidth()-24,83};}
  Rectangle<int> graph()const{return {12,34,(getWidth()-36)/2,96};}
  Rectangle<int> keysArea()const{return {12,12,getWidth()-24,100};}
  void layout(){
    int w=getWidth(),h=getHeight();
    for(int i=0;i<16;++i)knobs[i].setVisible(i>=first[page]&&i<last[page]);
    int n=last[page]-first[page],cols=page==2?1:4,rows=(n+cols-1)/cols;
    int top=page==0?103:page==1?141:120,cell=jmax(38,jmin(79,(h-top-44)/jmax(1,rows)));
    for(int j=0;j<n;++j){int i=first[page]+j;
      knobs[i].setBounds(18+(j%cols)*(w-36)/cols,top+(j/cols)*cell+16,(w-36)/cols-4,jmin(60,cell-16));}
    for(auto* b:{&reverse,&normal,&preview,&reset,&env,&filter,&rootMode})b->setVisible(false);
    filterType.setVisible(page==1);declick.setVisible(page==0);lfoTarget.setVisible(page==1);stretchMode.setVisible(page==0);
    if(page==0){reverse.setVisible(true);normal.setVisible(true);
      reverse.setBounds(18,h-42,90,30);normal.setBounds(113,h-42,100,30);declick.setBounds(218,h-42,130,30);
      stretchMode.setBounds(w*3/4,top+cell+17,(w-36)/4-8,25);}
    if(page==1){env.setVisible(true);filter.setVisible(true);env.setBounds(18,h-42,78,30);filter.setBounds(100,h-42,68,30);filterType.setBounds(172,h-42,100,30);lfoTarget.setBounds(276,h-42,105,30);}
    if(page==2){rootMode.setVisible(true);rootMode.setBounds(18,h-42,105,30);}
    preview.setVisible(true);reset.setVisible(true);preview.setBounds(w-208,h-42,92,30);reset.setBounds(w-110,h-42,92,30);repaint();
  }
  void resized()override{layout();}
  void paint(Graphics& g)override{
    g.fillAll(Suite::base);g.setColour(skin.accent);g.setFont(skin.font(17,true));
    auto panel=[&](Rectangle<int> r){g.setColour(Suite::well);g.fillRoundedRectangle(r.toFloat(),6);g.setColour(Suite::steel);g.drawRoundedRectangle(r.toFloat(),6,1);};
    if(page==0){auto r=wave();panel(r);
      g.setColour(skin.accent);auto inner=r.reduced(8,12);int n=int(source.peaks.size());
      for(int x=0;x<inner.getWidth()&&n>0;++x){float p=source.peaks[jmin(n-1,x*n/jmax(1,inner.getWidth()))]*inner.getHeight()*.48f;
        g.drawVerticalLine(inner.getX()+x,inner.getCentreY()-p,inner.getCentreY()+p);}
      double dur=jmax(.001,source.duration());
      for(int i:{0,1}){double v=knobs[i].getValue();if(i==1&&v<=0)v=dur;
        float x=inner.getX()+float(jlimit(0.,1.,v/dur))*inner.getWidth();
        g.setColour(skin.accent);g.drawVerticalLine(int(x),r.getY()+3,r.getBottom()-3);g.fillRect(x-3.f,float(r.getY()+3),6.f,8.f);}
      if(started>0&&previewSeconds>0){double t=Time::getMillisecondCounterHiRes()*.001-started;
        if(t<previewSeconds){g.setColour(Colours::white);g.drawVerticalLine(inner.getX()+int(inner.getWidth()*t/previewSeconds),r.getY(),r.getBottom());}}
    }else if(page==1){auto r=graph();panel(r);Path p;auto f=r.reduced(16,14).toFloat();
      float x=f.getX(),y=f.getBottom(),w=f.getWidth(),h=f.getHeight();
      float su=float(knobs[9].getValue()/100);
      float span=float(jmax(.5,knobs[7].getValue()+knobs[8].getValue()+knobs[10].getValue()+.4));
      float ax=x+w*(knobs[7].getValue()/span),dx=ax+w*(knobs[8].getValue()/span),rx=x+w*(1-knobs[10].getValue()/span);
      p.startNewSubPath(x,y);p.lineTo(ax,y-h);p.lineTo(dx,y-h*su);p.lineTo(rx,y-h*su);p.lineTo(f.getRight(),y);
      g.setColour(skin.accent);g.strokePath(p,PathStrokeType(2));for(auto pt:{Point<float>(ax,y-h),Point<float>(dx,y-h*su),Point<float>(rx,y-h*su)})g.fillEllipse(pt.x-4,pt.y-4,8,8);
      auto lf=Rectangle<float>(getWidth()/2.f+8,48,getWidth()/2.f-24,78);panel(lf.toNearestInt());
      g.setColour(Suite::muted);g.drawText("ADSR",12,12,100,20,Justification::centredLeft);
      g.drawText("LFO",getWidth()/2+8,28,100,18,Justification::centredLeft);
      x=lf.getX()+5;y=lf.getBottom();w=lf.getWidth()-10;h=lf.getHeight();
      Path lfo;float amount=float(knobs[11].getValue()/100),rate=float(knobs[12].getValue());
      for(int i=0;i<int(w);++i){float xx=x+i,yy=y-h*.5f-h*.35f*amount*std::sin(float(i/w*rate*6.2831853));
        if(!i)lfo.startNewSubPath(xx,yy);else lfo.lineTo(xx,yy);}
      g.setColour(skin.accent.withAlpha(.55f));g.strokePath(lfo,PathStrokeType(1.f));
    }else{auto r=keysArea();panel(r);int white=0;for(int k=48;k<=84;++k)if(!MidiMessage::isMidiNoteBlack(k))++white;
      float kw=float(r.getWidth())/white;int j=0,root=int(channel.getProperty("root",60));
      for(int k=48;k<=84;++k)if(!MidiMessage::isMidiNoteBlack(k)){auto b=Rectangle<float>(r.getX()+j++*kw,r.getY(),kw-1,r.getHeight());
        g.setColour(k==root?skin.accent:Colour(0xffd6d8e1));g.fillRect(b);}
      j=0;for(int k=48;k<=84;++k){if(MidiMessage::isMidiNoteBlack(k)){
        g.setColour(k==root?skin.accent:Colour(0xff15161c));g.fillRect(r.getX()+j*kw-kw*.3f,float(r.getY()),kw*.6f,r.getHeight()*.6f);
      }else ++j;}
    }
    int top=page==0?103:page==1?141:120,cols=page==2?1:4,cell=jmax(38,jmin(79,(getHeight()-top-44)/jmax(1,(last[page]-first[page]+cols-1)/cols)));
    g.setFont(skin.font(14));g.setColour(Suite::white);
    for(int j=0;j<last[page]-first[page];++j)g.drawText(names[first[page]+j],18+(j%cols)*(getWidth()-36)/cols,top+(j/cols)*cell,(getWidth()-36)/cols-4,18,Justification::centred);
    if(page==0)g.drawText("Stretch mode",getWidth()*3/4,top+cell,(getWidth()-36)/4-8,18,Justification::centred);
  }
  void mouseDown(const MouseEvent& e)override{
    auto p=e.getPosition();
    if(page==0&&wave().contains(p)){double t=source.duration()*jlimit(0.,1.,double(p.x-wave().getX())/wave().getWidth());
      drag=std::abs(t-knobs[0].getValue())<std::abs(t-knobs[1].getValue())?0:1;d.remember();editing=true;mouseDrag(e);}
    else if(page==1&&graph().contains(p)){
      auto f=graph().reduced(16,14).toFloat();envSpan=jmax(.5,knobs[7].getValue()+knobs[8].getValue()+knobs[10].getValue()+.4);
      float ax=f.getX()+f.getWidth()*knobs[7].getValue()/envSpan,dx=ax+f.getWidth()*knobs[8].getValue()/envSpan,rx=f.getRight()-f.getWidth()*knobs[10].getValue()/envSpan;
      float dist=std::abs(p.x-ax);envHandle=7;if(std::abs(p.x-dx)<dist){dist=std::abs(p.x-dx);envHandle=8;}if(std::abs(p.x-rx)<dist)envHandle=10;
      if(std::abs(p.y-(f.getBottom()-f.getHeight()*knobs[9].getValue()/100))<12&&p.x>dx&&p.x<rx)envHandle=9;
      d.remember();editing=true;mouseDrag(e);
    }
    else if(page==2&&keysArea().contains(p)){auto r=keysArea();int whites=0;
      for(int k=48;k<=84;++k)if(!MidiMessage::isMidiNoteBlack(k))++whites;
      float kw=float(r.getWidth())/whites;int j=0,key=48;
      for(int k=48;k<=84;++k)if(!MidiMessage::isMidiNoteBlack(k)){if(p.x>=r.getX()+j*kw)key=k;++j;}
      j=0;if(p.y<r.getY()+r.getHeight()*.6f)for(int k=48;k<=84;++k){
        if(MidiMessage::isMidiNoteBlack(k)){if(std::abs(p.x-(r.getX()+j*kw))<kw*.3f)key=k;}else ++j;}
      if(rootMode.getToggleState()){d.remember();channel.setProperty("root",key,nullptr);d.changed();repaint();}else audition(key);}
  }
  void mouseDrag(const MouseEvent& e)override{
    if(envHandle>=0){auto f=graph().reduced(16,14).toFloat();double t=jlimit(0.,1.,double(e.x-f.getX())/f.getWidth());
      if(envHandle==7)knobs[7].setValue(jlimit(0.,5.,t*envSpan),sendNotificationSync);
      if(envHandle==8)knobs[8].setValue(jlimit(0.,5.,t*envSpan-knobs[7].getValue()),sendNotificationSync);
      if(envHandle==10)knobs[10].setValue(jlimit(0.,5.,(1-t)*envSpan),sendNotificationSync);
      if(envHandle==9)knobs[9].setValue(100*jlimit(0.,1.,double(f.getBottom()-e.y)/f.getHeight()),sendNotificationSync);return;}
    if(drag<0)return;double t=source.duration()*jlimit(0.,1.,double(e.x-wave().getX())/wave().getWidth());
    if(drag==0)t=jmin(t,jmax(0.,knobs[1].getValue()-.001));else t=jmax(t,knobs[0].getValue()+.001);
    knobs[drag].setValue(t,sendNotificationSync);
  }
  void mouseUp(const MouseEvent&)override{if(drag>=0||envHandle>=0){drag=envHandle=-1;editing=false;d.changed();}}
};
struct SampleShell final : Component {
  Desk& d;ValueTree channel;PluginChrome chrome;BeatSampleView view;
  std::unique_ptr<FileChooser> chooser;
  XmlElement spare{"SampleSettings"};
  XmlElement snapshot()const{
    XmlElement x("SampleSettings");
    for(auto k:view.keys)if(channel.hasProperty(k))x.setAttribute(k,channel[k].toString());
    for(auto k:{"sampleEdited","sampleReverse","sampleNormal","sampleEnv","sampleFilter","sampleFilterType","sampleDeclick","sampleLfoDestination","sampleRateStretch","samplePitchRange","root"})
      if(channel.hasProperty(k))x.setAttribute(k,channel[k].toString());
    return x;
  }
  void restore(const XmlElement& x){
    if(!x.hasTagName("SampleSettings"))return;
    d.remember();
    for(auto k:view.keys)channel.removeProperty(k,nullptr);
    for(auto k:{"sampleEdited","sampleReverse","sampleNormal","sampleEnv","sampleFilter","sampleFilterType","sampleDeclick","sampleLfoDestination","sampleRateStretch","samplePitchRange","root"})
      channel.removeProperty(k,nullptr);
    for(int i=0;i<x.getNumAttributes();++i){
      auto k=x.getAttributeName(i);bool allowed=view.keys.contains(k);
      for(auto a:{"sampleEdited","sampleReverse","sampleNormal","sampleEnv","sampleFilter","sampleFilterType","sampleDeclick","sampleLfoDestination","sampleRateStretch","samplePitchRange","root"})allowed|=k==a;
      if(allowed){
        auto value=x.getStringAttribute(k);
        bool flag=k=="sampleEdited"||k=="sampleReverse"||k=="sampleNormal"||k=="sampleEnv"||k=="sampleFilter"||k=="sampleRateStretch";
        channel.setProperty(Identifier(k),flag?var(value=="1"||value=="true"):var(value.getDoubleValue()),nullptr);
      }
    }
    view.pull();chrome.refresh();view.repaint();d.changed();
  }
  void stateFile(bool save){
    auto dir=sub("Sample states");dir.createDirectory();
    chooser=std::make_unique<FileChooser>(save?"Save sample settings":"Load sample settings",dir,"*.kkstate");
    chooser->launchAsync((save?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,
      [s=SafePointer<SampleShell>(this),save](const FileChooser& c){
        if(!s)return;auto f=c.getResult();if(f==File())return;
        if(save)s->snapshot().writeTo(f.withFileExtension("kkstate"));
        else if(auto x=XmlDocument::parse(f))s->restore(*x);
      });
  }
  SampleShell(Desk& owner,ValueTree c):d(owner),channel(c),view(owner,c){
    addAndMakeVisible(chrome);addAndMakeVisible(view);
    chrome.bind(c["name"].toString());
    view.refreshChrome=[this]{chrome.refresh();};
    chrome.pageChanged=[this](int page){view.page=page;view.layout();view.repaint();};
    chrome.layoutChanged=[this]{resized();};
    chrome.read=[this](PluginChrome::Field f)->double{
      switch(f){case PluginChrome::Enabled:return !bool(channel.getProperty("mute",false));
        case PluginChrome::Pan:return double(channel.getProperty("pan",0.));
        case PluginChrome::Volume:return double(channel.getProperty("volume",1.));
        case PluginChrome::Pitch:return double(channel.getProperty("samplePitch",0.));
        case PluginChrome::Range:return double(channel.getProperty("samplePitchRange",24));
        case PluginChrome::Route:return d.beat.displayAssignment(channel);}
      return 0.;
    };
    chrome.write=[this](PluginChrome::Field f,double v){
      if(f==PluginChrome::Route){d.setAssignment(channel,d.channelAt(jlimit(0,512,int(v))));return;}
      d.remember();
      const char* key=f==PluginChrome::Enabled?"mute":f==PluginChrome::Pan?"pan":f==PluginChrome::Volume?"volume":f==PluginChrome::Pitch?"samplePitch":"samplePitchRange";
      channel.setProperty(key,f==PluginChrome::Enabled?var(!bool(v)):var(v),nullptr);
      if(f==PluginChrome::Pitch)channel.setProperty("sampleEdited",true,nullptr);
      if(f==PluginChrome::Range){double pitch=double(channel.getProperty("samplePitch",0.));channel.setProperty("samplePitch",jlimit(-v,v,pitch),nullptr);}
      view.pull();d.changed();
    };
    chrome.action=[this](int n){if(n==1)d.openView(3);else if(n==2||n==3)d.channelAction(channel,n==2?9:2);
      else if(n==11||n==19)stateFile(false);else if(n==12||n==18)stateFile(true);
      else if(n==17)d.rackMenu();else if(n==20)d.routeToFreeStrip(channel);};
    chrome.refresh();
  }
  void resized()override{
    int h=PluginChrome::height+(chrome.expanded?PluginChrome::detailHeight:0);
    chrome.setBounds(0,0,getWidth(),h);
    view.setVisible(!chrome.expanded);
    view.setBounds(0,h,getWidth(),jmax(0,getHeight()-h));
  }
};
struct SampleWindow final : DocumentWindow {
  SampleWindow(Desk& d,ValueTree c):DocumentWindow("KingKStudio / Sample settings",Suite::base,closeButton){
    setLookAndFeel(&d.skin);setUsingNativeTitleBar(false);setTitleBarHeight(0);
    setResizable(true,false);setResizeLimits(560,390,1100,800);
    auto* shell=new SampleShell(d,c);
    shell->chrome.onMinimize=[this]{setMinimised(true);};
    shell->chrome.onClose=[this]{closeButtonPressed();};
    setContentOwned(shell,true);centreWithSize(660,425);setVisible(true);
  }
  BeatSampleView* view(){auto* s=dynamic_cast<SampleShell*>(getContentComponent());return s?&s->view:nullptr;}
  void closeButtonPressed()override{setVisible(false);}
};
std::unique_ptr<SampleWindow> sampleWindow;
void showBeatSample(ValueTree c){
  sampleWindow.reset();sampleWindow=std::make_unique<SampleWindow>(*this,c);
}
