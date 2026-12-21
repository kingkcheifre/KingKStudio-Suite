#include "CrownStore.h"
struct CompView:Component,Timer {
  using C=Comp;
  Suite::FxStyle skin{9};
  Image logo;
  Comp current;
  CompStats stats;
  Slider knobs[C::Mode];
  ComboBox mode,bank;
  TextButton switches[5],save{"Save"},undo{"Undo"},redo{"Redo"},suggest{"Listen + suggest"},ab{"A / B"},done{"Close"};
  std::function<void(const Comp&)> apply;
  std::function<Comp()> read;
  std::function<CompStats()> meter;
  std::function<void(bool)> compare;
  std::function<void()> close,transport;
  bool keyPressed(const KeyPress& k)override{if(k==KeyPress::spaceKey&&transport){transport();return true;}if(k==KeyPress::escapeKey&&close){close();return true;}return false;}
  std::vector<Comp> past,future;
  Array<File> files;
  bool dragging=false,updating=false,learning=false,slope=false;
  String message="Drag the threshold node or slope. Scroll the curve to adjust knee.";
  std::array<float,250> trace{};
  int head=0;
  static constexpr int W=970,H=574;
  Rectangle<int> plot{28,92,370,218};
  CompView(Comp init,Image mark):logo(mark),current(init){
    skin.theme(Suite::read("KingKStudio DAW",0));setLookAndFeel(&skin);setSize(W,H);
    auto add=[&](Component& c,int x,int y,int w,int h=29){addAndMakeVisible(c);c.setBounds(x,y,w,h);};
    add(bank,257,14,240);add(save,502,14,57);add(undo,574,14,54);add(redo,633,14,54);
    add(ab,701,14,112);add(done,879,14,72);
    add(mode,29,335,171,31);mode.addItemList(C::styles(),1);
    mode.onChange=[this]{if(!updating){checkpoint();current.set(C::Mode,float(mode.getSelectedItemIndex()));send();}};
    for(int i=0;i<5;i++){
      auto& s=switches[i];int id=i+C::Rms;add(s,210+101*i,335,95,31);
      s.setClickingTogglesState(true);s.onClick=[this,id,&s]{checkpoint();current.v[id]=s.getToggleState();send();};
    }
    add(suggest,732,335,210,31);
    suggest.onClick=[this]{learning=true;message="Play a representative phrase...";};
    for(int i=0;i<C::Mode;i++){
      auto& s=knobs[i];auto p=C::spec[i];int x=i<8?13+i*118:15+(i-8)*117;
      add(s,x,i<8?397:496,112,i<8?74:66);
      s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,100,19);
      s.setRange(p.low,p.high,p.step);if(i==C::Attack||i==C::Release||i==C::Ratio||i==C::High)s.setSkewFactor(.42);
      s.setTextValueSuffix(p.unit);s.setDoubleClickReturnValue(true,p.initial);
      s.onDragStart=[this]{checkpoint();dragging=true;};s.onDragEnd=[this]{dragging=false;};
      s.onValueChange=[this,&s,i]{if(!updating){if(!dragging)checkpoint();current.set(i,float(s.getValue()));send();}};
    }
    reload();bank.onChange=[this]{
      int i=bank.getSelectedId();if(i<=0)return;checkpoint();
      if(i<100)current=C::factory(i-1);
      else if(i-100<files.size()){
        auto x=XmlDocument::parse(files[i-100]);if(!x||!x->hasTagName("CrownPreset")||!x->getChildByName("Compressor")){message="Invalid compressor preset";return;}
        current.read(*x);
      }
      send();
    };
    save.onClick=[this]{CrownStore::ask(this,[s=SafePointer<CompView>(this)](String name){
      if(!s)return;XmlElement x("CrownPreset");s->current.save(x);
      s->message=CrownStore::save("Compressor",name,x)?"User preset saved":"Could not save preset";s->reload();
    });};
    undo.onClick=[this]{step(past,future);};redo.onClick=[this]{step(future,past);};
    ab.setClickingTogglesState(true);ab.onClick=[this]{if(compare)compare(ab.getToggleState());sync();};
    done.onClick=[this]{if(close)close();};
    sync();startTimerHz(30);
  }
  ~CompView()override{stopTimer();setLookAndFeel(nullptr);}
  void reload(){
    bank.clear(dontSendNotification);bank.setTextWhenNothingSelected("Factory / user presets");
    bank.addItemList(C::names(),1);files=CrownStore::files("Compressor");
    if(!files.isEmpty())bank.addSectionHeading("User presets");
    for(int i=0;i<files.size();i++)bank.addItem(files[i].getFileNameWithoutExtension(),100+i);
  }
  void checkpoint(){if(past.size()>=64)past.erase(past.begin());past.push_back(current);future.clear();}
  void step(std::vector<C>& a,std::vector<C>& b){if(a.empty())return;b.push_back(current);current=a.back();a.pop_back();send();}
  void send(){if(apply)apply(current);sync();}
  void sync(){
    updating=true;auto& v=current.v;
    mode.setSelectedId(int(v[C::Mode])+1,dontSendNotification);
    for(int i=0;i<5;i++){
      bool on=v[i+C::Rms]>0;auto& s=switches[i];s.setToggleState(on,dontSendNotification);
      s.setButtonText(i==0?(on?"RMS":"Peak"):i==4?(on?"Enabled":"Bypassed"):C::spec[i+C::Rms].label);
    }
    for(int i=0;i<C::Mode;i++){
      knobs[i].setValue(v[i],dontSendNotification);
      knobs[i].setEnabled((i<C::Low||v[C::Multi])&&(!v[C::Auto]||i>=C::Input));
    }
    ab.setButtonText(ab.getToggleState()?"A   Matched dry":"B   Processed");
    undo.setEnabled(!past.empty());redo.setEnabled(!future.empty());
    updating=false;repaint();
  }
  int themeTick=0,lastTheme=-1;
  void timerCallback()override{
    if(++themeTick>=30){themeTick=0;int t=Suite::read("KingKStudio DAW",0);if(t!=lastTheme){lastTheme=t;skin.theme(t);sendLookAndFeelChange();}}
    if(read&&!dragging){auto now=read();if(now.v!=current.v){current=now;sync();}}
    if(meter)stats=meter();
    if(learning&&stats.rms>-75&&stats.in>-75){checkpoint();current.suggest(stats.rms,stats.crest,stats.edge,stats.crest>14);current.v[C::Auto]=0;
      message="Measured "+String(stats.rms,1)+" dB RMS   /   "+String(stats.crest,1)+" dB crest";learning=false;send();}
    trace[head]=stats.reduction;head=(head+1)%250;repaint();
  }
  void mouseDown(const MouseEvent& e)override{if(plot.contains(e.getPosition())){checkpoint();slope=e.x>410+370*current.v[0]/60;dragging=true;mouseDrag(e);}}
  void mouseUp(const MouseEvent&)override{dragging=false;}
  void mouseDrag(const MouseEvent& e)override{
    if(!dragging)return;float x=jlimit(-60.f,0.f,60.f*(e.x-398)/370),y=60.f*(92-e.y)/218;
    current.v[C::Auto]=0;float t=current.v[0];if(slope)current.set(1,(x-t)/jmax(.1f,y-t));else current.set(0,x);send();
  }
  void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{if(plot.contains(e.getPosition())){checkpoint();current.set(C::Knee,current.v[C::Knee]+6*w.deltaY);send();}}
  void paint(Graphics& g)override{
    auto gold=skin.accent,white=Colour(0xffe5e9ef),cyan=skin.accent.interpolatedWith(Colour(0xff6dcaff),.38f);
    auto label=[&](String s,int x,int y,int w,Colour c,float size=14){g.setColour(c);g.setFont(skin.font(size));g.drawFittedText(s,x,y,w,21,Justification::centred,1);};
    skin.surface(g,getLocalBounds().toFloat());skin.finish(g,{0,0,W,57},skin.panelBody(),6);
    g.drawImageWithin(logo,14,6,45,45,RectanglePlacement::centred);g.setFont(skin.font(18,true));g.setColour(gold);g.drawText("Crown Compressor",62,10,193,36,Justification::centredLeft);
    skin.surface(g,{14,65,942,257},9,true);
    label("TRANSFER     /     dB",26,67,150,gold);label("GAIN REDUCTION",442,67,147,cyan);label(String(stats.reduction,1)+" dB",737,67,75,cyan,17);
    for(int i=0;i<=6;i++){g.setColour(Colour(0xff25303b));g.drawVerticalLine(28+i*370/6,92,310);g.drawHorizontalLine(92+i*218/6,28,398);g.drawHorizontalLine(92+i*218/6,434,817);label(String(-4*i),407,82+i*218/6,26,white,11);}
    g.setColour(Colour(0xff526070));g.drawLine(28,310,398,92);
    auto val=current;if(val.v[C::Auto])val.v[0]=stats.threshold;
    Path curve,wave;for(int i=0;i<=370;i++){float x=-60+60.f*i/370,y=92-218*(x-val.reduction(x))/60;
      if(i)curve.lineTo(28.f+i,y);else curve.startNewSubPath(28.f,y);}
    skin.fillUnder(g,curve,310,{28,92,370,218},.25f);
    g.setColour(gold);g.strokePath(curve,PathStrokeType(2.4f));float t=val.v[0];g.fillEllipse(392+370*t/60,86-218*t/60,12,12);
    for(int i=0;i<250;i++){float x=434+i*1.53f,y=92+9*jmin(24.f,trace[(head+i)%250]);if(i)wave.lineTo(x,y);else wave.startNewSubPath(x,y);}
    g.setColour(cyan);g.strokePath(wave,PathStrokeType(2));wave.lineTo(816,92);wave.lineTo(434,92);wave.closeSubPath();
    g.setGradientFill(ColourGradient(cyan.withAlpha(.34f),0,92,cyan.withAlpha(.03f),0,310,false));g.fillPath(wave);
    for(int i=0;i<2;i++){
      float db=i?stats.out:stats.in;int x=839+55*i;
      label(i?"OUT":"IN",x-12,67,48,white);g.setGradientFill(ColourGradient(gold,0,94,cyan,0,279,false));
      float y=94-185*jlimit(-60.f,0.f,db)/60;g.fillRoundedRectangle(float(x),y,21,279-y,3);
      label(String(db,1),x-14,285,50,white);
    }
    for(int i=0;i<C::Mode;i++)label(C::spec[i].label,knobs[i].getX(),knobs[i].getY()-19,112,knobs[i].isEnabled()?white:white.darker(.6f));
    label(current.v[C::External]&&!stats.keyed?"Sidechain unavailable - select a source":message,600,487,356,gold,13);
    label("Threshold  "+String(t,1)+" dB    /    Crest  "+String(stats.crest,1)+" dB",599,511,354,white);
    label(current.v[C::Multi]?"GR    L "+String(stats.band[0],1)+"     M "+String(stats.band[1],1)+"     H "+String(stats.band[2],1)+" dB":"Stereo linked   /   Full band",599,536,354,cyan);
  }
};
