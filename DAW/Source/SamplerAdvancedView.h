#pragma once
// Shared native controls for the envelope and miscellaneous sampler pages.
struct AdvancedView final : Component {
  BeatSampleView& v;
  struct Item final : Component {
    String key,label;
    Rectangle<int> box;
    ValueControl knob;
    ToggleButton toggle;
    ComboBox choices;
    int type=0;
    double def=0;
    Item(String k,String title,Rectangle<int> r):key(k),label(title),box(r){}
    void resized()override {
      auto b=getLocalBounds();
      if(type==0){b.removeFromTop(15);knob.setBounds(b);}
      else if(type==1)toggle.setBounds(b);
      else {b.removeFromTop(15);choices.setBounds(b.reduced(1));}
    }
    void paint(Graphics& g)override{
      if(type==1)return;
      g.setColour(KksTheme::workspace(Suite::muted));g.setFont(FontOptions(12.f));
      g.drawText(label,0,0,getWidth(),15,Justification::centred);
    }
  };
  OwnedArray<Item> items;
  TextButton targets[5],assign{"Set root"},reset{"Reset root"},prev{"<"},next{">"};
  ToggleButton mainPitch{"Enable main pitch"},addKey{"Add to key"};
  ValueControl fine;
  ComboBox preset;
  int target=1,built=-1,builtTarget=-1,octave=2;
  bool assigning=false;
  std::vector<std::pair<Rectangle<int>,String>> panels;
  AdvancedView(BeatSampleView& owner):v(owner){
    setOpaque(true);
    for(int i=0;i<5;i++){
      auto& b=targets[i];addAndMakeVisible(b);b.setButtonText(StringArray{"Panning","Volume","Mod X","Mod Y","Pitch"}[i]);
      b.onClick=[this,i]{target=i;rebuild();};
    }
    addAndMakeVisible(preset);
    preset.addItemList({"Default","Pluck","Pad","Gate"},1);
    preset.setSelectedItemIndex(0,dontSendNotification);
    preset.onChange=[this]{int n=preset.getSelectedItemIndex();if(n<0)return;
      v.d.remember();String p=prefix();
      for(auto k:{"Delay","Attack","Hold","Decay","Sustain","Release"}){
        double val=0;
        if(String(k)=="Attack")val=n==2?1.:n==1?.005:0.;
        if(String(k)=="Decay")val=n==1?.25:0.;
        if(String(k)=="Sustain")val=n==1?0.:1.;
        if(String(k)=="Release")val=n==2?1.:n==1?.08:0.;
        v.channel.setProperty(Identifier(p+k),val,nullptr);
      }
      v.channel.setProperty(Identifier(p+"Env"),true,nullptr);
      v.channel.setProperty("sampleEdited",true,nullptr);
      rebuild();v.d.changed();
    };
    for(auto* b:{&assign,&reset,&prev,&next})addAndMakeVisible(b);
    assign.setClickingTogglesState(true);assign.onClick=[this]{assigning=assign.getToggleState();repaint();};
    reset.onClick=[this]{v.d.remember();v.channel.setProperty("root",60,nullptr);v.d.changed();repaint();};
    prev.onClick=[this]{octave=jmax(0,octave-1);repaint();};
    next.onClick=[this]{octave=jmin(5,octave+1);repaint();};
    for(auto* b:{&mainPitch,&addKey})addAndMakeVisible(b);
    mainPitch.onClick=[this]{write("samplerMainPitch",mainPitch.getToggleState(),true);};
    addKey.onClick=[this]{write("samplerAddKey",addKey.getToggleState(),true);};
    addAndMakeVisible(fine);fine.parameter("Fine tune"," ct");
    fine.setSliderStyle(Slider::LinearHorizontal);fine.setTextBoxStyle(Slider::NoTextBox,false,0,0);fine.setRange(-100,100,1);
    fine.onDragStart=[this]{v.d.remember();};
    fine.onValueChange=[this]{write("samplerFine",fine.getValue(),!fine.isMouseButtonDown());};
    fine.onDragEnd=[this]{v.d.changed();};
  }
  String prefix()const{return "samplerMod"+String(target);}
  void write(String key,var value,bool commit){
    if(commit)v.d.remember();
    v.channel.setProperty(Identifier(key),value,nullptr);
    v.channel.setProperty("sampleEdited",true,nullptr);
    if(commit)v.d.changed();repaint();
  }
  void refresh(){
    if(built!=v.page||builtTarget!=target)rebuild();
    mainPitch.setToggleState(bool(v.channel.getProperty("samplerMainPitch",true)),dontSendNotification);
    addKey.setToggleState(bool(v.channel.getProperty("samplerAddKey",false)),dontSendNotification);
    fine.setValue(double(v.channel.getProperty("samplerFine",0)),dontSendNotification);
    resized();repaint();
  }
  void knob(String key,String label,Rectangle<int> r,double lo,double hi,double def,double step=.01){
    auto* a=items.add(new Item(key,label,r));addAndMakeVisible(a);
    a->addAndMakeVisible(a->knob);a->knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    a->knob.setTextBoxStyle(Slider::NoTextBox,false,0,0);a->knob.parameter(label,"");
    a->knob.setRange(lo,hi,step);a->knob.setValue(double(v.channel.getProperty(Identifier(key),def)),dontSendNotification);
    if(key=="sampleCutoff")useFrequencyKnobDrag(a->knob);
    else if(step/(hi-lo)<.025)a->knob.setMouseDragSensitivity(600);
    a->knob.onDragStart=[this]{v.d.remember();};
    a->knob.onValueChange=[this,a]{write(a->key,a->knob.getValue(),!a->knob.isMouseButtonDown());};
    a->knob.onDragEnd=[this]{v.d.changed();};
  }
  void flag(String key,String label,Rectangle<int> r,bool def=false){
    auto* a=items.add(new Item(key,label,r));a->type=1;addAndMakeVisible(a);a->addAndMakeVisible(a->toggle);
    a->toggle.setButtonText(label);a->toggle.setToggleState(bool(v.channel.getProperty(Identifier(key),def)),dontSendNotification);
    a->toggle.onClick=[this,a]{write(a->key,a->toggle.getToggleState(),true);};
  }
  void choice(String key,String label,Rectangle<int> r,StringArray names,int def=0){
    auto* a=items.add(new Item(key,label,r));a->type=2;addAndMakeVisible(a);a->addAndMakeVisible(a->choices);
    a->choices.addItemList(names,1);a->choices.setSelectedItemIndex(jlimit(0,names.size()-1,int(v.channel.getProperty(Identifier(key),def))),dontSendNotification);
    a->choices.onChange=[this,a]{write(a->key,a->choices.getSelectedItemIndex(),true);};
  }
  void rebuild(){
    items.clear();panels.clear();built=v.page;builtTarget=target;
    bool env=v.page==1;
    for(auto& b:targets)b.setVisible(env);
    preset.setVisible(env);
    if(env){
      auto p=prefix();
      panels={{{8,34,430,265},"Envelope"},{{444,34,208,265},"LFO"},{{658,34,174,265},"Filter"}};
      flag(p+"Env","Envelope",{18,41,105,22});flag(p+"Tempo","Tempo",{325,270,105,22});
      const char* keys[]={"Delay","Attack","Hold","Decay","Sustain","Release"};
      for(int i=0;i<6;i++)knob(p+keys[i],keys[i],{15+i*69,164,66,65},0,i==4?1:5,i==4?1:0);
      for(int i=0;i<3;i++)knob(p+StringArray{"AttackCurve","DecayCurve","ReleaseCurve"}[i],"Tension",{35+i*110,232,70,54},-1,1,0);
      choice(p+"Shape","Waveform",{453,42,190,47},{"Sine","Triangle","Square","Saw"});
      knob(p+"LfoDelay","Delay",{449,180,49,65},0,5,0);
      knob(p+"LfoAttack","Attack",{499,180,49,65},0,5,0);
      knob(p+"Amount","Amount",{549,180,49,65},-1,1,0);
      knob(p+"Rate","Speed",{599,180,49,65},.1,20,4);
      flag(p+"LfoTempo","Tempo",{448,267,90,22});flag(p+"Global","Global",{545,267,96,22});
      flag("sampleFilter","Enable",{668,45,120,22});
      knob("sampleCutoff","Mod X",{667,83,74,83},20,20000,12000,1);
      knob("sampleResonance","Mod Y",{744,83,74,83},.5,10,.707);
      choice("sampleFilterType","Filter type",{666,218,157,53},{"Low pass","High pass","Band pass"});
    }else{
      panels={{{8,8,260,100},"Levels adjustment"},{{274,8,172,100},"Polyphony"},
        {{452,8,170,100},"Time"},{{628,8,204,100},"Key tracking"},
        {{8,114,150,183},"Group"},{{164,114,310,183},"Arpeggiator"},{{480,114,352,183},"Echo delay / fat"}};
      const char* level[]={"pan","volume","samplerLevelX","samplerLevelY"};
      for(int i=0;i<4;i++)knob(level[i],StringArray{"Pan","Volume","Mod X","Mod Y"}[i],{12+i*63,31,60,70},i==0?-1:0,i==1?1.5:1,i==1?1:0);
      knob("samplerVoices","Max",{279,30,50,63},0,64,0,1);knob("samplerSlide","Slide",{332,30,54,63},0,2,0);
      flag("samplerPorta","Porta",{279,84,75,20});flag("samplerMono","Mono",{358,84,85,20});
      for(int i=0;i<3;i++)knob(StringArray{"samplerGate","samplerShift","samplerSwing"}[i],StringArray{"Gate","Shift","Swing"}[i],{454+i*55,30,53,63},i==1?-1:0,1,i==0?1:0);
      flag("samplerFullPorta","Full porta",{461,84,145,20});
      for(int i=0;i<3;i++)knob(StringArray{"samplerTrackPan","samplerTrackX","samplerTrackY"}[i],StringArray{"Pan","Mod X","Mod Y"}[i],{631+i*65,29,62,56},-1,1,0);
      knob("samplerMid","Mid",{692,80,74,28},0,127,60,1);
      knob("samplerCut","Cut",{12,141,63,65},0,64,0,1);knob("samplerCutBy","By",{81,141,63,65},0,64,0,1);
      flag("samplerCutSelf","Cut self",{17,258,125,25});
      choice("samplerArp","Direction",{169,140,145,47},{"Off","Up","Down","Up/down","Random"});
      knob("samplerArpTime","Time",{318,137,70,68},.03125,2,.25);
      knob("samplerArpGate","Gate",{390,137,70,68},.01,1,.8);
      knob("samplerArpRange","Range",{168,210,62,69},1,4,1,1);
      knob("samplerArpRepeat","Repeat",{235,210,62,69},1,8,1,1);
      flag("samplerArpSlide","Slide",{304,216,80,24});
      choice("samplerChord","Chord",{302,240,165,48},{"None","Major","Minor","Octave","Fifth"});
      const char* ek[]={"EchoFeed","EchoPan","EchoX","EchoY","EchoPitch","EchoTime"};
      const char* en[]={"Feed","Pan","Mod X","Mod Y","Pitch","Time"};
      for(int i=0;i<6;i++)knob("sampler"+String(ek[i]),en[i],{483+i*57,143,56,69},i==1||i==4?-1:0,i==4?12:i==5?2:1,i==5?.25:0);
      knob("samplerEchoes","Echoes",{486,217,68,65},0,8,0,1);
      flag("samplerPing","Ping pong",{560,224,120,25});flag("samplerFat","Fat mode",{682,224,130,25});
    }
    resized();repaint();
  }
  Rectangle<int> scaled(Rectangle<int> r)const{
    return {roundToInt(r.getX()*getWidth()/840.),roundToInt(r.getY()*getHeight()/420.),
      roundToInt(r.getWidth()*getWidth()/840.),roundToInt(r.getHeight()*getHeight()/420.)};
  }
  void resized()override{
    for(auto* a:items)a->setBounds(scaled(a->box));
    bool env=v.page==1;
    for(int i=0;i<5;i++){targets[i].setBounds(scaled({8+i*100,4,96,26}));targets[i].setToggleState(i==target,dontSendNotification);}
    preset.setBounds(scaled({270,42,150,24}));
    reset.setBounds(scaled({10,310,79,25}));mainPitch.setBounds(scaled({94,310,140,25}));
    addKey.setBounds(scaled({237,310,110,25}));fine.setBounds(scaled({354,310,170,25}));
    assign.setBounds(scaled({532,310,91,25}));prev.setBounds(scaled({628,310,42,25}));next.setBounds(scaled({673,310,42,25}));
    juce::ignoreUnused(env);
  }
  Rectangle<int> keyboard()const{return scaled({10,342,820,70});}
  void paint(Graphics& g)override{
    g.fillAll(KksTheme::workspace(Suite::base));
    for(auto& p:panels){
      auto r=scaled(p.first).toFloat();g.setColour(KksTheme::workspace(Suite::well));g.fillRoundedRectangle(r,5);
      g.setColour(KksTheme::workspace(Suite::steel));g.drawRoundedRectangle(r,5,1);
      g.setColour(v.skin.accent);g.setFont(v.skin.font(14,true));
      if(p.second!="Envelope")g.drawText(p.second,r.getX()+8,r.getY()+2,r.getWidth()-16,18,Justification::centredLeft);
    }
    g.setColour(KksTheme::workspace(Suite::muted));g.setFont(FontOptions(12.f));
    g.drawText("Fine tune",scaled({354,298,90,13}),Justification::centredLeft);
    if(v.page==1){
      SamplerAdvanced s;readSamplerAdvanced(v.channel,s);auto& m=s.mods[target];
      auto r=scaled({18,70,410,88}).toFloat();g.setColour(KksTheme::workspace(Suite::base));g.fillRoundedRectangle(r,3);
      Path p;for(int i=0;i<=100;i++){
        double t=i/100.*jmax(.1,m.delay+m.attack+m.hold+m.decay+m.release);
        double val=m.envelope?m.value(t,jmax(.01,m.delay+m.attack+m.hold+m.decay),t,120):1.;
        float x=r.getX()+i*r.getWidth()/100, y=r.getBottom()-float(jlimit(0.,1.,val))*r.getHeight();
        if(i==0)p.startNewSubPath(x,y);else p.lineTo(x,y);
      }
      g.setColour(v.skin.accent);g.strokePath(p,PathStrokeType(2));
      auto q=scaled({452,72,192,100}).toFloat();g.setColour(KksTheme::workspace(Suite::base));g.fillRoundedRectangle(q,3);
      Path l;auto mod=m;mod.envelope=false;
      for(int i=0;i<=100;i++){
        double t=i*.02,val=mod.value(t,100,t,120)-1;
        float x=q.getX()+i*q.getWidth()/100,y=q.getCentreY()-float(val)*q.getHeight()*.45f;
        if(i==0)l.startNewSubPath(x,y);else l.lineTo(x,y);
      }
      g.setColour(v.skin.accent);g.strokePath(l,PathStrokeType(1.5f));
    }
    auto r=keyboard();int root=int(v.channel.getProperty("root",60));
    int whites=0;for(int k=octave*12;k<octave*12+36;k++)if(!MidiMessage::isMidiNoteBlack(k))++whites;
    float w=float(r.getWidth())/whites;int n=0;
    for(int k=octave*12;k<octave*12+36;k++)if(!MidiMessage::isMidiNoteBlack(k)){
      float x=r.getX()+n++*w;g.setColour(k==root?v.skin.accent:Colour(0xffd6d8e1));g.fillRect(x,float(r.getY()),w-1,float(r.getHeight()));
      if(k%12==0){g.setColour(Colours::black);g.drawText("C"+String(k/12-1),int(x),r.getBottom()-16,int(w),16,Justification::centred);}
    }
    n=0;for(int k=octave*12;k<octave*12+36;k++){
      if(MidiMessage::isMidiNoteBlack(k)){g.setColour(k==root?v.skin.accent:Colour(0xff15161c));g.fillRect(r.getX()+n*w-w*.32f,float(r.getY()),w*.64f,r.getHeight()*.62f);}
      else ++n;
    }
    g.setColour(KksTheme::workspace(Suite::muted));g.drawText("Root: "+MidiMessage::getMidiNoteName(root,true,true,4),scaled({720,310,110,25}),Justification::centred);
  }
  void mouseDown(const MouseEvent& e)override{
    auto r=keyboard();if(!r.contains(e.getPosition()))return;
    int white=0;for(int k=octave*12;k<octave*12+36;k++)if(!MidiMessage::isMidiNoteBlack(k))++white;
    float w=float(r.getWidth())/white;int n=0,key=octave*12;
    for(int k=octave*12;k<octave*12+36;k++){
      if(MidiMessage::isMidiNoteBlack(k)){if(e.y<r.getY()+r.getHeight()*.62f&&std::abs(e.x-(r.getX()+n*w))<w*.32f)key=k;}
      else {if(e.x>=r.getX()+n*w)key=k;++n;}
    }
    if(assigning){v.d.remember();v.channel.setProperty("root",key,nullptr);v.d.changed();repaint();}
    else v.audition(key);
  }
};
AdvancedView advanced{*this};
