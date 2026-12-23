#pragma once
#include "Suite.h"
namespace kks {
// Track the pointer in screen space. Component-relative drag events can be
// queued before a move and delivered after the component has moved.
struct WindowTitleDrag final : private Timer {
  Component::SafePointer<Component> target, parent;
  Point<int> offset;
  Point<int> inParent(Component* p, Point<int> screen) const {
    return p ? p->getLocalPoint(nullptr, screen) : screen;
  }
  void begin(Component* component, const MouseEvent& e) {
    end();
    if (!component || !e.mods.isLeftButtonDown()) return;
    target=component; parent=component->getParentComponent();
    offset=inParent(parent.getComponent(),e.getScreenPosition())-component->getPosition();
    // JUCE's peer owns mouse capture. Poll only during a drag so movement
    // remains tracked over native editor surfaces between mouse messages.
    startTimerHz(120);
  }
  void update() {
    auto* c=target.getComponent();
    auto* p=parent.getComponent();
    if (!c || c->getParentComponent()!=p ||
        !ComponentPeer::getCurrentModifiersRealtime().isLeftButtonDown()) {
      end(); return;
    }
    auto pos=inParent(p,Desktop::getMousePosition())-offset;
    if (p) {
      pos.x=jlimit(0,jmax(0,p->getWidth()-c->getWidth()),pos.x);
      pos.y=jlimit(0,jmax(0,p->getHeight()-c->getHeight()),pos.y);
    }
    if (pos!=c->getPosition()) c->setTopLeftPosition(pos);
  }
  void end() {
    stopTimer(); target=nullptr; parent=nullptr;
  }
  void timerCallback() override { update(); }
  ~WindowTitleDrag() override { end(); }
};
// Shared compact host strip. Channel values are supplied by the owning rack;
// the strip never inserts a second gain or pan stage.
struct PluginChrome final : Component, KeyListener, private Timer {
  enum Field { Enabled, Pan, Volume, Pitch, Range, Route };
  enum Glyph { Disclosure, Settings, Priority, Previous, Next, Interface, Envelope, Misc };
  struct Icon final : Button {
    Glyph glyph; Suite::Style& skin;
    Icon(Glyph g,Suite::Style& s):Button(""),glyph(g),skin(s){setWantsKeyboardFocus(true);}
    void paintButton(Graphics& g,bool hot,bool down)override{
      auto r=getLocalBounds().toFloat().reduced(1);
      if(hot||down||getToggleState())Suite::Style::finish(g,r,KksTheme::workspace(Suite::steel),4,down);
      auto c=r.getCentre();float x=c.x,y=c.y;Path p;
      g.setColour(!isEnabled()?KksTheme::workspace(Suite::muted).darker():getToggleState()?skin.accent:KksTheme::workspace(Suite::white));
      auto line=[&](float a,float b,float d,float e){p.startNewSubPath(x+a,y+b);p.lineTo(x+d,y+e);};
      switch(glyph){
        case Disclosure: {float d=getToggleState()?-1.f:1.f;line(-5,-2*d,0,3*d);line(0,3*d,5,-2*d);break;}
        case Previous: line(3,-5,-3,0);line(-3,0,3,5);break;
        case Next: line(-3,-5,3,0);line(3,0,-3,5);break;
        case Priority: for(int i=0;i<3;++i)for(int j=0;j<3;++j)g.fillRect(x-5+i*4,y-5+j*4,2.5f,2.5f);break;
        case Interface: for(int i=0;i<5;++i){float h=2+((i*3)%5);line(-6+i*3,-h,-6+i*3,h);}break;
        case Envelope: line(-6,5,-2,-5);line(-2,-5,5,3);for(auto pt:{Point<float>(x-6,y+5),Point<float>(x-2,y-5),Point<float>(x+5,y+3)})g.fillEllipse(pt.x-2,pt.y-2,4,4);break;
        case Settings: case Misc: g.drawEllipse(x-5,y-5,10,10,1.5f);g.drawEllipse(x-2,y-2,4,4,1.2f);
          for(int i=0;i<8;++i){float a=i*MathConstants<float>::pi/4;line(5*std::cos(a),5*std::sin(a),7*std::cos(a),7*std::sin(a));}break;
      }
      g.strokePath(p,PathStrokeType(1.5f,PathStrokeType::curved,PathStrokeType::rounded));
    }
  };
  static constexpr int titleHeight=27, height=76, detailHeight=232;
  Suite::Style skin;
  Icon disclosure{Disclosure,skin},settings{Settings,skin},priority{Priority,skin},prev{Previous,skin},next{Next,skin},
       iface{Interface,skin},env{Envelope,skin},misc{Misc,skin};
  TextButton enabled{"On"},tabs[3];
  TextButton minimize{"−"},close{"×"};
  Slider pan,volume,pitch;
  ComboBox range;
  TextEditor route;
  struct DetailPanel final : Component {
    PluginChrome& owner;
    explicit DetailPanel(PluginChrome& o):owner(o){}
    void paint(Graphics& g) override {owner.paintDetails(g);}
  } detail{*this};
  std::array<TextButton,8> options;
  TextEditor offset;
  String name,preset;
  AudioPluginInstance* plugin=nullptr;
  std::function<double(Field)> read;
  std::function<void(Field,double)> write;
  std::function<void(int)> pageChanged;
  std::function<void()> layoutChanged,extraMenu,changed;
  std::function<void(int)> action;
  std::function<void(float)> scaleEditor;
  std::function<void()> onMinimize,onClose;
  PluginDescription description;
  std::function<bool(const KeyPress&)> hostKey;
  std::function<bool(Field)> supports;
  bool expanded=true,settingsOpen=false,sample=false,clipContext=false,updating=false,pluginFirst=true,keepFocus=false,notify=true,notesOff=true,autosave=true,autoClose=false;
  int visibleHeight() const {return expanded ? height : titleHeight;}
  void showSettings(int page){
    tab=page;settingsOpen=true;syncLayout();
  }
  void hideSettings(){settingsOpen=false;syncLayout();}
  int componentHeight(int available) const {return settingsOpen?available:visibleHeight();}
  int tab=0,manualLatency=0;
  File optionsFile;
  PluginChrome(){
    for(int i=0;i<3;++i)tabs[i].setButtonText(StringArray{"Settings","Processing","Troubleshooting"}[i]);
    setInterceptsMouseClicks(true,true);skin.theme(Suite::read("KingKStudio DAW",0));setLookAndFeel(&skin);
    for(auto* b:{&disclosure,&settings,&priority,&prev,&next,&iface,&env,&misc})addAndMakeVisible(b);
    disclosure.setTooltip("Expand or collapse wrapper controls");settings.setTooltip("Plugin options");priority.setTooltip("Plugin receives keyboard commands first");
    prev.setTooltip("Previous preset");next.setTooltip("Next preset");iface.setTooltip("Plugin interface");
    env.setTooltip("Envelope / modulation");misc.setTooltip("Miscellaneous channel settings");
    priority.setClickingTogglesState(true);disclosure.setClickingTogglesState(true);
    disclosure.setToggleState(expanded,dontSendNotification);
    disclosure.onClick=[this]{expanded=!expanded;syncLayout();};
    settings.onClick=[this]{openMenu();};
    priority.onClick=[this]{pluginFirst=priority.getToggleState();saveOptions();};
    prev.onClick=[this]{step(-1);};next.onClick=[this]{step(1);};
    iface.onClick=[this]{if(settingsOpen)hideSettings();if(sample&&pageChanged)pageChanged(0);};
    env.onClick=[this]{if(sample&&pageChanged){if(settingsOpen)hideSettings();pageChanged(1);}else showSettings(0);};
    misc.onClick=[this]{if(sample&&pageChanged){if(settingsOpen)hideSettings();pageChanged(2);}else showSettings(1);};
    addAndMakeVisible(enabled);enabled.setClickingTogglesState(true);
    addChildComponent(minimize);addChildComponent(close);
    minimize.onClick=[this]{if(onMinimize)onMinimize();};close.onClick=[this]{if(onClose)onClose();};
    enabled.onClick=[this]{put(Enabled,enabled.getToggleState()?1:0);};
    int i=0;for(auto* s:{&pan,&volume,&pitch}){
      Field f=Field(Pan+i);addAndMakeVisible(s);s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      s->setTextBoxStyle(Slider::NoTextBox,false,0,0);
      s->setRange(f==Pan?-1:f==Volume?0:-48,f==Pan?1:f==Volume?1.5:48,.001);
      s->setTooltip(f==Pan?"Channel pan":f==Volume?"Channel volume":"Channel pitch (semitones)");
      s->onValueChange=[this,s,f]{if(!updating)put(f,s->getValue());};++i;
    }
    addAndMakeVisible(range);range.addItemList({"2","12","24","48"},1);
    range.setTooltip("Pitch bend range");range.onChange=[this]{if(!updating)put(Range,range.getText().getDoubleValue());};
    addAndMakeVisible(route);route.setInputRestrictions(3,"0123456789");route.setTooltip("Mixer destination, 0 = Master");
    route.onReturnKey=[this]{put(Route,route.getText().getIntValue());route.giveAwayKeyboardFocus();};
    route.onEscapeKey=[this]{refresh();route.giveAwayKeyboardFocus();};
    addChildComponent(detail);
    for(int j=0;j<3;++j){detail.addAndMakeVisible(tabs[j]);tabs[j].setClickingTogglesState(true);
      tabs[j].onClick=[this,j]{tab=j;layoutDetail();};}
    for(int j=0;j<int(options.size());++j){detail.addChildComponent(options[j]);}
    detail.addAndMakeVisible(offset);offset.setInputRestrictions(7,"-0123456789");offset.onReturnKey=[this]{
      manualLatency=jlimit(-384000,384000,offset.getText().getIntValue());saveOptions();if(changed)changed();};
  }
  ~PluginChrome() override { stopTimer();setLookAndFeel(nullptr); }
  int lastTheme=-1;
  void timerCallback()override{
    int theme=Suite::read("KingKStudio DAW",0);
    if(theme!=lastTheme){lastTheme=theme;skin.theme(theme);sendLookAndFeelChange();repaint();}
    if(isShowing())refresh();
  }
  WindowTitleDrag windowDrag;
  void mouseDown(const MouseEvent& e)override{
    if(e.mods.isPopupMenu()&&e.y<27&&plugin&&plugin->getNumPrograms()>0){
      PopupMenu m;for(int i=0;i<plugin->getNumPrograms();++i)m.addItem(i+1,plugin->getProgramName(i),true,i==plugin->getCurrentProgram());
      m.addSeparator();m.addItem(100,"Browse presets...");m.addItem(101,"Save preset...");
      m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[s=SafePointer<PluginChrome>(this)](int n){
        if(!s||!n)return;
        if(n>=100){if(s->action)s->action(n==100?11:12);}
        else if(s->plugin&&n<=s->plugin->getNumPrograms()){s->plugin->setCurrentProgram(n-1);if(s->changed)s->changed();s->refresh();}
      });
    }else if(auto* parent=onClose?getTopLevelComponent():getParentComponent();parent&&e.y<27&&e.mods.isLeftButtonDown())windowDrag.begin(parent,e);
  }
  void mouseDrag(const MouseEvent&)override{ windowDrag.update(); }
  void mouseUp(const MouseEvent&)override{ windowDrag.end(); }
  bool keyPressed(const KeyPress& key,Component*) override {
    return !pluginFirst&&hostKey&&hostKey(key);
  }
  bool keyStateChanged(bool,Component*) override { return false; }
  void bind(String n,AudioPluginInstance* p=nullptr){
    name=n;plugin=p;sample=p==nullptr;
    optionsFile=Suite::pref("Plugin wrapper").getParentDirectory().getChildFile(String(n.hashCode64())+".xml");
    loadOptions();refresh();repaint();startTimerHz(5);
  }
  void loadOptions(){
    if(auto x=XmlDocument::parse(optionsFile)){
      pluginFirst=x->getBoolAttribute("pluginFirst",true);keepFocus=x->getBoolAttribute("keepFocus");
      notify=x->getBoolAttribute("notify",true);notesOff=x->getBoolAttribute("notesOff",true);
      autoClose=x->getBoolAttribute("autoClose");
      autosave=x->getBoolAttribute("autosave",true);manualLatency=x->getIntAttribute("latency");
    }
    priority.setToggleState(pluginFirst,dontSendNotification);
  }
  void saveOptions(bool force=false){
    if(!autosave&&!force)return;
    optionsFile.getParentDirectory().createDirectory();XmlElement x("Wrapper");
    x.setAttribute("pluginFirst",pluginFirst);x.setAttribute("keepFocus",keepFocus);x.setAttribute("notify",notify);
    x.setAttribute("notesOff",notesOff);x.setAttribute("autoClose",autoClose);x.setAttribute("autosave",autosave);x.setAttribute("latency",manualLatency);x.writeTo(optionsFile);
  }
  void put(Field f,double v){if(write)write(f,v);refresh();}
  void refresh(){
    ScopedValueSetter<bool> guard(updating,true);
    auto get=[this](Field f,double d){return read?read(f):d;};
    enabled.setToggleState(get(Enabled,1)>.5,dontSendNotification);
    pan.setValue(get(Pan,0),dontSendNotification);volume.setValue(get(Volume,1),dontSendNotification);
    pitch.setValue(get(Pitch,0),dontSendNotification);
    range.setText(String(int(get(Range,2))),dontSendNotification);
    if(!route.hasKeyboardFocus(true))route.setText(String(int(get(Route,0))),dontSendNotification);
    auto can=[this](Field f){return bool(write)&&(!supports||supports(f));};
    enabled.setEnabled(can(Enabled));pan.setEnabled(can(Pan));volume.setEnabled(can(Volume));
    pitch.setEnabled(can(Pitch));range.setEnabled(can(Range));route.setEnabled(can(Route));
    int current=plugin?plugin->getCurrentProgram():-1;
    preset=plugin&&isPositiveAndBelow(current,plugin->getNumPrograms())?plugin->getProgramName(current):String();
    prev.setEnabled(plugin&&plugin->getNumPrograms()>1);next.setEnabled(prev.isEnabled());repaint();
  }
  void step(int delta){
    if(!plugin||plugin->getNumPrograms()<2)return;
    int n=plugin->getNumPrograms();plugin->setCurrentProgram((plugin->getCurrentProgram()+delta+n)%n);
    if(changed)changed();refresh();
  }
  void openMenu(){
    PopupMenu m,pre;
    m.addItem(22,"Wrapper settings",true,settingsOpen);m.addSeparator();
    if(!clipContext&&(sample|| (plugin&&plugin->acceptsMidi())))m.addItem(1,"Piano Roll",bool(action));
    m.addItem(2,sample?"Replace sample...":"Replace plugin...",bool(action));m.addItem(3,"Delete",bool(action));
    m.addSeparator();
    pre.addItem(11,"Browse presets...",bool(action));pre.addItem(12,"Save preset as...",bool(action));
    pre.addItem(13,"Randomize parameters",plugin!=nullptr);
    pre.addItem(14,"Store spare state",plugin!=nullptr);pre.addItem(15,"Restore spare state",spare.getSize()>0&&plugin);
    pre.addItem(16,"Display preset name",true,showPreset);
    m.addSubMenu("Presets",pre);m.addItem(17,"Plugin browser",bool(action));
    m.addItem(18,"Save channel state...",bool(action));m.addItem(19,"Browse channel states...",bool(action));
    m.addItem(20,"Route to a free Mixer track",bool(action));if(extraMenu){m.addSeparator();m.addItem(21,"More plugin commands");}
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&settings),[s=SafePointer<PluginChrome>(this)](int id){
      if(!s||!id)return;
      if(id==22){if(s->settingsOpen)s->hideSettings();else s->showSettings(0);}
      else if(id==13&&s->plugin){auto& rng=Random::getSystemRandom();for(auto* p:s->plugin->getParameters())if(p->isAutomatable()&&!p->isMetaParameter()){
        p->beginChangeGesture();float v=.25f+.5f*rng.nextFloat();if(s->notify)p->setValueNotifyingHost(v);else p->setValue(v);p->endChangeGesture();}if(s->changed)s->changed();}
      else if(id==14&&s->plugin)s->plugin->getStateInformation(s->spare);
      else if(id==15&&s->plugin&&s->spare.getSize()){s->plugin->setStateInformation(s->spare.getData(),int(s->spare.getSize()));if(s->changed)s->changed();}
      else if(id==16)s->showPreset=!s->showPreset;
      else if(id==21&&s->extraMenu)s->extraMenu();
      else if(s->action)s->action(id);
      s->refresh();
    });
  }
  MemoryBlock spare;bool showPreset=true;
  void syncLayout(){disclosure.setToggleState(expanded,dontSendNotification);resized();if(layoutChanged)layoutChanged();repaint();}
  void layoutDetail(){
    detail.setVisible(settingsOpen);
    detail.setBounds(0,visibleHeight(),getWidth(),jmax(0,getHeight()-visibleHeight()));
    for(int i=0;i<3;++i){tabs[i].setBounds(8+i*112,5,108,25);tabs[i].setToggleState(i==tab,dontSendNotification);}
    for(auto& b:options)b.setVisible(false);
    offset.setVisible(tab==0||tab==1);offset.setBounds(180,tab==1?76:106,90,25);offset.setText(String(manualLatency),dontSendNotification);
    auto toggle=[this](int i,String label,bool value,std::function<void()> cb){
      auto& b=options[i];b.setVisible(true);b.setBounds(8+(i%3)*132,38+(i/3)*32,126,27);
      b.setButtonText(label);b.setClickingTogglesState(true);b.setToggleState(value,dontSendNotification);b.onClick=cb;
    };
    if(tab==0){
      toggle(0,"Autosave",autosave,[this]{autosave=options[0].getToggleState();saveOptions(true);});
      toggle(1,"Auto-close views",autoClose,[this]{autoClose=options[1].getToggleState();saveOptions();});
      toggle(2,"Notify changes",notify,[this]{notify=options[2].getToggleState();saveOptions();});
      for(int i=3;i<6;++i)options[i].setClickingTogglesState(false);
      options[3].setVisible(true);options[3].setBounds(8,143,126,27);options[3].setButtonText("Save options");options[3].onClick=[this]{saveOptions(true);};
      options[4].setVisible(true);options[4].setBounds(140,143,126,27);options[4].setButtonText("Delete options");options[4].onClick=[this]{optionsFile.deleteFile();pluginFirst=autosave=notify=notesOff=true;keepFocus=autoClose=false;manualLatency=0;priority.setToggleState(true,dontSendNotification);layoutDetail();if(changed)changed();};
      options[5].setVisible(true);options[5].setBounds(272,143,126,27);options[5].setButtonText("Reset options");options[5].onClick=options[4].onClick;
      if(plugin){
        for(int i=6;i<8;++i){options[i].setVisible(true);options[i].setClickingTogglesState(false);
          options[i].setBounds(8+(i-6)*132,183,126,27);options[i].setButtonText(i==6?"Load preset":"Save preset");
          options[i].onClick=[this,i]{if(action)action(i==6?11:12);};}
      }
    }else if(tab==1){
      if(plugin){toggle(3,"Keep focus",keepFocus,[this]{keepFocus=options[3].getToggleState();saveOptions();});options[3].setBounds(8,145,126,27);}
      if(plugin&&scaleEditor)for(int i=0;i<3;++i){
        options[i].setVisible(true);options[i].setClickingTogglesState(false);
        options[i].setBounds(8+i*132,38,126,27);options[i].setButtonText(String(75+i*25)+"% editor size");
        options[i].onClick=[this,i]{if(scaleEditor)scaleEditor(.75f+.25f*i);};
      }
    }
  }
  void resized()override{
    int w=getWidth(),right=w-86;
    minimize.setVisible(bool(onMinimize));close.setVisible(bool(onClose));
    minimize.setBounds(w-53,2,24,23);close.setBounds(w-27,2,24,23);
    disclosure.setBounds(3,2,24,23);settings.setBounds(28,2,24,23);
    priority.setBounds(jmax(55,right-86),2,24,23);prev.setBounds(right-58,2,25,23);next.setBounds(right-32,2,25,23);
    iface.setBounds(4,32,29,32);env.setBounds(35,32,29,32);misc.setBounds(66,32,29,32);
    int x=jmax(101,w-240);enabled.setBounds(x,34,30,25);
    pan.setBounds(x+32,30,36,34);volume.setBounds(x+69,30,36,34);pitch.setBounds(x+106,30,36,34);
    range.setBounds(x+143,34,43,25);route.setBounds(x+188,34,jmax(35,w-x-192),25);
    for(auto* c:std::array<Component*,10>{&priority,&prev,&next,&iface,&env,&misc,&enabled,&pan,&volume,&pitch})c->setVisible(expanded);
    range.setVisible(expanded);route.setVisible(expanded);
    layoutDetail();
  }
  void paint(Graphics& g)override{
    Suite::Style::finish(g,getLocalBounds().withHeight(expanded?height:titleHeight).toFloat(),KksTheme::workspace(Colour(0xff292d36)),4);
    g.setFont(skin.font(14,true));g.setColour(KksTheme::workspace(Suite::white));
    String t=name;if(showPreset&&preset.isNotEmpty())t+="  /  "+preset;
    g.drawFittedText(t,58,1,jmax(0,(expanded?priority.getX():getWidth()-55)-62),25,Justification::centredLeft,1,.7f);
    g.setFont(skin.font(10));g.setColour(KksTheme::workspace(Suite::muted));
    int x=jmax(101,getWidth()-240);
    if(expanded)for(auto [s,dx]:std::array<std::pair<const char*,int>,6>{{{"On",0},{"Pan",32},{"Vol",69},{"Pitch",106},{"Range",143},{"Track",188}}})
      g.drawText(s,x+dx,63,36,12,Justification::centred);
  }
  void paintDetails(Graphics& g){
      auto r=detail.getLocalBounds();g.setColour(KksTheme::workspace(Suite::base));g.fillRect(r);
      g.setFont(skin.font(13));g.setColour(KksTheme::workspace(Suite::white));
      int w=detail.getWidth();
      if(tab==0){g.drawText("Info  /  "+name+"   "+description.pluginFormatName+"   "+description.category,8,64,w-16,20,Justification::centredLeft);
        if(plugin)g.drawText("Latency: "+String(plugin->getLatencySamples())+" samples  /  "+String(plugin->getTotalNumInputChannels())+" in, "+String(plugin->getTotalNumOutputChannels())+" out",8,84,w-16,20,Justification::centredLeft);
        g.drawText("Latency offset",8,106,130,25,Justification::centredLeft);
      }else if(tab==1){g.drawText("Latency offset (samples)",8,76,168,25,Justification::centredLeft);
        if(plugin)g.drawText("Tail: "+String(plugin->getTailLengthSeconds(),2)+" s   /   "+String(plugin->getTotalNumInputChannels())+" inputs, "+String(plugin->getTotalNumOutputChannels())+" outputs",8,108,w-16,24,Justification::centredLeft);
      }else g.drawText("Host: 64-bit  /  Native and VST3 editors run in-process.  32-bit bridging unavailable.",8,40,w-16,25,Justification::centredLeft);
  }
};
}
