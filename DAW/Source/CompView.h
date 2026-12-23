#include "CrownStore.h"
#include "CrownCompSkin.h"
#include "CompSwitchPaint.h"
struct CompView:Component,Timer {
  using C=Comp;
  CrownCompSkin skin;
  Image logo;
  Comp current;
  CompStats stats;
  Slider knobs[C::Mode];
  ComboBox mode,bank,appearance;
  TextButton switches[5],save{"Save"},undo{"Undo"},redo{"Redo"},suggest{"Listen + suggest"},ab{"A / B"},done{"Close"};
  TextButton advancedButton{"Advanced"};
  bool advanced=false,meterOn=true;std::function<bool()> powered;
  struct CircuitSelector : Component {
    CrownCompSkin& skin;int selected=-1;std::function<void(int)> changed;
    explicit CircuitSelector(CrownCompSkin& s):skin(s){setWantsKeyboardFocus(true);setTitle("Circuit selector");}
    void select(int n){n=jlimit(0,2,n);if(n!=selected){selected=n;repaint();if(changed)changed(n);}}
    void mouseDown(const MouseEvent& e)override{if(!e.mods.isLeftButtonDown())return;grabKeyboardFocus();select(selected<0?0:(selected+1)%3);}
    bool keyPressed(const KeyPress& k)override{if(k==KeyPress::rightKey||k==KeyPress::downKey){select((selected+1)%3);return true;}
      if(k==KeyPress::leftKey||k==KeyPress::upKey){select((selected+2)%3);return true;}return false;}
    void paint(Graphics& g)override{
      paintCrownCircuitSwitch(g,selected);
      static const char* names[]={"Optical","Tube","FET"};
      for(int i=0;i<3;++i){int y=13+i*17;
        g.setColour(i==selected?Colour(0xffffb74e):skin.quiet().withAlpha(.65f));g.fillEllipse(65.f,float(y+5),7,7);
        g.setColour(skin.switchImage.isValid()?Colour(0xff4a3022):skin.ink());
        g.setFont(Font("Segoe UI",11.f,Font::bold));g.drawText(names[i],77,y,jmax(1,getWidth()-77),17,Justification::centredLeft);
      }
    }
  } circuit{skin};
  std::function<void(const Comp&)> apply;
  std::function<void(int,bool)> gesture;int gestureId=-1;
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
  float needleReduction=0;
  double visualTime=0;
  VBlankAttachment visualFrames;
  static constexpr int W=972,H=324;
  Rectangle<int> plot{24,100,304,138};
  CompView(Comp init,Image mark):logo(mark),current(init){
    skin.configure("Crown Compressor");setLookAndFeel(&skin);setSize(W,H);
    addAndMakeVisible(appearance);appearance.setBounds(187,66,145,23);
    KksTheme::bind(appearance,Suite::pref("Crown Compressor"),0,[this]{
      skin.configure("Crown Compressor");layoutFace();sendLookAndFeelChange();repaint();});
    auto add=[&](Component& c,int x,int y,int w,int h=29){addAndMakeVisible(c);c.setBounds(x,y,w,h);};
    add(bank,257,14,240);add(save,502,14,57);add(undo,574,14,54);add(redo,633,14,54);
    add(ab,701,14,112);add(done,879,14,72);
    add(mode,29,335,171,31);mode.addItemList(C::styles(),1);mode.addItem("Tube",5);
    mode.onChange=[this]{if(!updating){checkpoint();current.set(C::Tube,mode.getSelectedId()==5?1:0);if(mode.getSelectedId()!=5)current.set(C::Mode,float(mode.getSelectedItemIndex()));send();}};
    addAndMakeVisible(circuit);
    circuit.changed=[this](int i){checkpoint();current.set(C::Tube,i==1?1.f:0.f);if(i!=1)current.set(C::Mode,i==0?1.f:2.f);send();};
    addAndMakeVisible(advancedButton);
    advancedButton.getProperties().set("compAdvanced",true);
    advancedButton.onClick=[this]{setAdvanced(!advanced);};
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
      s.setMouseDragSensitivity(i==C::Attack||i==C::Release?700:600);
      s.setTextValueSuffix(p.unit);s.setDoubleClickReturnValue(true,p.initial);
      s.onDragStart=[this,i]{checkpoint();dragging=true;gestureId=i;if(gesture)gesture(i,true);};
      s.onDragEnd=[this,i]{if(gesture)gesture(i,false);gestureId=-1;dragging=false;};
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
    layoutFace();sync();startTimerHz(30);
    visualFrames=VBlankAttachment(this,[this](double time){
      if(!isShowing()||time-visualTime<.0075)return;
      double dt=visualTime>0?jlimit(.001,.05,time-visualTime):1./60.;visualTime=time;
      if(meter)stats=meter();
      meterOn=current.v[C::On]>0&&(!powered||powered());
      float target=meterOn?std::abs(stats.reduction):0.f;
      float old=needleReduction;
      needleReduction+=(target-needleReduction)*(1.f-std::pow(target>needleReduction?.35f:.72f,float(dt*30)));
      if(std::abs(old-needleReduction)>.001f)repaint();
    });
  }
  ~CompView()override{visualFrames={};if(gestureId>=0&&gesture)gesture(gestureId,false);stopTimer();setLookAndFeel(nullptr);}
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
    mode.setSelectedId(v[C::Tube]>0?5:int(v[C::Mode])+1,dontSendNotification);
    circuit.selected=v[C::Tube]>0?1:int(v[C::Mode])==1?0:int(v[C::Mode])==2?2:-1;circuit.repaint();
    for(int i=0;i<5;i++){
      bool on=v[i+C::Rms]>0;auto& s=switches[i];s.setToggleState(on,dontSendNotification);
      s.setButtonText(i==0?(on?"RMS":"Peak"):i==4?(on?"Enabled":"Bypassed"):C::spec[i+C::Rms].label);
    }
    for(int i=0;i<C::Mode;i++){
      if(!knobs[i].isMouseButtonDown())knobs[i].setValue(v[i],dontSendNotification);
      if(!knobs[i].isMouseButtonDown())knobs[i].setEnabled((i<C::Low||v[C::Multi])&&(!v[C::Auto]||i>=C::Input));
    }
    ab.setButtonText(ab.getToggleState()?"A   Matched dry":"B   Processed");
    undo.setEnabled(!past.empty());redo.setEnabled(!future.empty());
    updating=false;repaint();
  }
  int themeTick=0;String lastTheme;
#if defined(KKS_COMP_SKIN_PROOF)
  bool proofDone=false;
  void runSkinProof(){
    auto path=SystemStats::getEnvironmentVariable("KKS_COMP_PROOF_DIR","");
    if(proofDone||SystemStats::getEnvironmentVariable("KKS_PREVIEW","")!="1"||!File::isAbsolutePath(path))return;
    proofDone=true;File dir(path);dir.createDirectory();
    auto shot=[&](String name){
      auto image=createComponentSnapshot(getLocalBounds());
      FileOutputStream out(dir.getChildFile(name+".png"));out.setPosition(0);out.truncate();
      PNGImageFormat().writeImageToStream(image,out);
    };
    auto saved=current;auto& s=knobs[C::Threshold];
    stats={};shot("01-Silent");
    auto now=Time::getCurrentTime();Point<float> pos(s.getWidth()*.5f,42);
    auto source=Desktop::getInstance().getMainMouseSource();
    auto mods=ModifierKeys(ModifierKeys::leftButtonModifier);
    auto event=[&](Point<float> p,bool moved){
      return MouseEvent(source,p,mods,1,0,0,0,0,&s,&s,now,pos,now,1,moved);
    };
    s.mouseDown(event(pos,false));s.mouseDrag(event(pos.translated(0,-8),true));s.mouseUp(event(pos.translated(0,-8),true));
    float changed=current.v[C::Threshold];
    CompDSP dsp;Buffer audio(2,512);int sample=0;
    for(int block=0;block<40;++block){
      for(int i=0;i<512;++i,++sample){
        float x=.72f*std::sin(6.2831853f*440*sample/48000.f);
        audio.setSample(0,i,x);audio.setSample(1,i,x);
      }
      dsp.process(audio,nullptr,512,48000,current,block==0);
    }
    stats=dsp.stats;shot("02-Dragged-Processing");
    advancedButton.onClick();bool opened=advanced;shot("03-Advanced");
    advancedButton.onClick();bool closed=!advanced;
    Point<float> choice(100,39);
    MouseEvent selectMode(source,choice,mods,1,0,0,0,0,&circuit,&circuit,now,choice,now,1,false);
    circuit.mouseDown(selectMode);
    int selectedMode=int(current.v[C::Mode]);
    dir.getChildFile("Evidence.txt").replaceWithText(
      "Automated JUCE mouse events: threshold "+String(saved.v[C::Threshold],2)+" -> "+String(changed,2)+
      " dB; measured DSP gain reduction "+String(stats.reduction,2)+" dB. Synthetic 440 Hz stereo signal, 48 kHz.\n"+
      "Advanced opened and closed: "+String(int(opened&&closed))+"; circuit selection index: "+String(selectedMode)+".\n");
    current=saved;send();
  }
#endif
  void timerCallback()override{
    if(++themeTick>=30){themeTick=0;auto file=Suite::pref("Crown Compressor");
      String key=String(Suite::read("KingKStudio DAW",0))+"/"+String(int(KksTheme::mode(file)))+"/"+String(KksTheme::own(file,0));
      if(key!=lastTheme){lastTheme=key;skin.configure("Crown Compressor");layoutFace();sendLookAndFeelChange();}}
    if(read&&!dragging){auto now=read();if(now.v!=current.v){current=now;sync();}}
    if(meter)stats=meter();
    meterOn=current.v[C::On]>0&&(!powered||powered());

#if defined(KKS_COMP_SKIN_PROOF)
    runSkinProof();
#endif
    if(learning&&stats.rms>-75&&stats.in>-75){checkpoint();current.suggest(stats.rms,stats.crest,stats.edge,stats.crest>14);current.v[C::Auto]=0;
      message="Measured "+String(stats.rms,1)+" dB RMS   /   "+String(stats.crest,1)+" dB crest";learning=false;send();}
    trace[head]=stats.reduction;head=(head+1)%250;repaint();
  }

  void setAdvanced(bool open){
    advanced=open;advancedButton.setButtonText(open?"Back to faceplate":"Advanced");
    layoutFace();repaint();
  }
  void layoutFace(){
    constexpr int ids[]={C::Threshold,C::Ratio,C::Attack,C::Release,C::Knee,C::Makeup,C::Mix};
    constexpr int xs[]={165,379,581,784,986,1182,1408};
    constexpr int extra[]={C::Input,C::Low,C::High,C::Bass,C::Body,C::Air};
    for(int i=0;i<C::Mode;++i){
      knobs[i].getProperties().set("compFace",true);
      knobs[i].setVisible(false);
    }
    mode.setVisible(advanced);circuit.setVisible(!advanced);
    for(auto* c:std::array<Component*,7>{&bank,&save,&undo,&redo,&ab,&appearance,&suggest})
      c->setVisible(advanced);
    for(auto& s:switches)s.setVisible(advanced);
    done.setVisible(advanced && bool(close));
    if(!advanced){
      advancedButton.setBounds(716,108,149,18);
      circuit.setBounds(712,36,164,73);
      for(int i=0;i<7;++i){
        auto& s=knobs[ids[i]];s.setBounds(roundToInt(xs[i]*972./1536)-49,152,98,164);
        s.setTextBoxStyle(Slider::TextBoxBelow,false,78,18);s.setVisible(true);
      }
      plot={};return;
    }
    advancedButton.setBounds(806,8,152,26);
    bank.setBounds(12,8,190,26);save.setBounds(208,8,55,26);
    undo.setBounds(269,8,55,26);redo.setBounds(330,8,55,26);
    ab.setBounds(391,8,65,26);appearance.setBounds(462,8,150,26);
    done.setBounds(735,8,64,26);
    for(int i=0;i<5;++i)switches[i].setBounds(12+94*i,45,88,27);
    suggest.setBounds(490,45,120,27);mode.setBounds(624,45,160,27);
    for(int i=0;i<6;++i){
      auto& s=knobs[extra[i]];s.setBounds(10+i*99,110,96,127);
      s.setTextBoxStyle(Slider::TextBoxBelow,false,78,18);s.setVisible(true);
    }
    plot={622,110,332,164};
  }
  void mouseDown(const MouseEvent& e)override{
    if(plot.contains(e.getPosition())){
      checkpoint();slope=e.mods.isShiftDown();dragging=true;gestureId=slope?C::Ratio:C::Threshold;if(gesture)gesture(gestureId,true);mouseDrag(e);
    }
  }
  void mouseUp(const MouseEvent&)override{if(dragging&&gestureId>=0&&gesture)gesture(gestureId,false);gestureId=-1;dragging=false;}
  void mouseDrag(const MouseEvent& e)override{
    if(!dragging)return;
    float x=jlimit(-60.f,0.f,60.f*(e.x-plot.getX())/plot.getWidth());
    float y=60.f*(plot.getBottom()-e.y)/plot.getHeight()-60.f;
    current.v[C::Auto]=0;float t=current.v[0];
    if(slope)current.set(1,(x-t)/jmax(.1f,y-t));else current.set(0,x);send();
  }
  void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{
    if(plot.contains(e.getPosition())){checkpoint();current.set(C::Knee,current.v[C::Knee]+6*w.deltaY);send();}
  }
  void drawTransfer(Graphics& g){
    auto p=plot.toFloat();g.setColour(Colour(0xff29211c));g.fillRoundedRectangle(p,4);
    g.setColour(Colour(0xff594338));
    for(int i=1;i<6;++i){
      g.drawVerticalLine(plot.getX()+i*plot.getWidth()/6,plot.getY(),plot.getBottom());
      g.drawHorizontalLine(plot.getY()+i*plot.getHeight()/6,plot.getX(),plot.getRight());
    }
    auto val=current;if(val.v[C::Auto])val.v[0]=stats.threshold;
    Path curve;for(int i=0;i<=200;++i){
      float x=-60+60.f*i/200,y=p.getBottom()-(x-val.reduction(x)+60)*p.getHeight()/60;
      if(i)curve.lineTo(p.getX()+p.getWidth()*i/200,y);else curve.startNewSubPath(p.getX(),y);
    }
    g.setColour(skin.glow());g.strokePath(curve,PathStrokeType(1.7f));
  }
  void drawScales(Graphics& g){
    constexpr int ids[]={C::Threshold,C::Ratio,C::Attack,C::Release,C::Knee,C::Makeup,C::Mix};
    const double marks[][5]={{-60,-45,-30,-15,0},{1,2,4,10,30},{.05,1,10,50,200},
      {10,50,200,1000,2000},{0,6,12,18,24},{-18,-12,0,12,24},{0,25,50,75,100}};
    for(int j=0;j<7;++j){
      auto& slider=knobs[ids[j]];auto r=slider.getBounds();
      float cx=r.getCentreX(),cy=200;
      auto rotary=slider.getRotaryParameters();
      auto point=[&](float a,float radius){return Point<float>(cx+std::sin(a)*radius,cy-std::cos(a)*radius);};
      auto ink=skin.faceImage.isValid()?Colour(0xff4b3022):skin.ink();
      g.setColour(ink.withAlpha(.65f));
      for(int n=0;n<=20;++n){
        float a=rotary.startAngleRadians+(rotary.endAngleRadians-rotary.startAngleRadians)*n/20.f;
        g.drawLine(Line<float>(point(a,44),point(a,n%5==0?49:46)),.8f);
      }
      for(int n=0;n<5;++n){
        float t=float(slider.valueToProportionOfLength(marks[j][n]));
        float a=rotary.startAngleRadians+t*(rotary.endAngleRadians-rotary.startAngleRadians);
        g.setColour(ink);g.drawLine(Line<float>(point(a,44),point(a,50)),1.2f);
      }
      Rectangle<int> used[5];int count=0;
      for(int n:{0,4,2,1,3}){
        float t=float(slider.valueToProportionOfLength(marks[j][n]));
        float a=rotary.startAngleRadians+t*(rotary.endAngleRadians-rotary.startAngleRadians);
        auto p=point(a,60);
        auto box=Rectangle<float>(p.x-15,p.y-6,30,12).toNearestInt();
        bool overlaps=false;for(int i=0;i<count;++i)overlaps|=used[i].intersects(box);
        if(overlaps)continue;
        used[count++]=box;
        String label=marks[j][n]<1 && marks[j][n]>0?String(marks[j][n],2):String(int(marks[j][n]));
        g.setColour(ink);g.setFont(Font("Segoe UI",10.f,Font::bold));
        g.drawFittedText(label,box,Justification::centred,1,.8f);
      }
    }
  }
  void paint(Graphics& g)override{
    constexpr float scale=972.f/1536.f;
    if(advanced){
      if(skin.original&&skin.metalImage.isValid())g.drawImage(skin.metalImage,Rectangle<float>(0,0,W,H));
      else skin.face(g,getLocalBounds().toFloat());
      skin.label(g,"DETECTION / PROCESSING",12,75,390,20,13,true);
      skin.label(g,"TRANSFER / dB",622,83,330,22,13,true);
      constexpr int extra[]={C::Input,C::Low,C::High,C::Bass,C::Body,C::Air};
      for(int id:extra){auto r=knobs[id].getBounds();skin.label(g,C::spec[id].label,r.getX(),r.getY()-17,r.getWidth(),17,12);}
      drawTransfer(g);
      if(current.v[C::External]&&!stats.keyed)skin.label(g,"Sidechain unavailable",12,264,230,22,12,true);
      return;
    }
    if(skin.faceImage.isValid()){
      g.drawImage(skin.baseImage.isValid()?skin.baseImage:skin.faceImage,Rectangle<float>(0,0,W,H));
      if(meterOn&&skin.baseImage.isValid()){
        Graphics::ScopedSaveState lit(g);
        for(auto r:{Rectangle<int>(530,35,475,151),Rectangle<int>(59,77,72,100),Rectangle<int>(1410,77,70,100)}){
          auto dest=r.toFloat()*scale;g.drawImage(skin.faceImage.getClippedImage(r),dest);
        }
      }
      if(!skin.original){
        g.setColour(skin.glow().withAlpha(.10f));g.fillRect(getLocalBounds());
      }
      if(!meterOn){
        g.setColour(Colours::black.withAlpha(.64f));
        g.fillRoundedRectangle(Rectangle<float>(530*scale,31*scale,475*scale,150*scale),10*scale);
      }
      // Meter lettering is independent of the cleaned faceplate artwork.
      g.setColour(Colour(0xff512b18).withAlpha(meterOn?1.f:.5f));
      g.setFont(Font("Segoe UI",18.f*scale,Font::bold));
      g.drawText("GAIN REDUCTION",Rectangle<float>(680*scale,150*scale,170*scale,26*scale),Justification::centred);
      float db=jlimit(0.f,20.f,needleReduction);
      constexpr float ticks[]={843,805,770,736,695,660,616,570};
      constexpr float values[]={0,1,2,3,5,7,10,20};
      int k=0;while(k<6&&db>values[k+1])++k;
      float u=(db-values[k])/(values[k+1]-values[k]);
      float tip=ticks[k]+u*(ticks[k+1]-ticks[k]);
      float ty=94.f+35.f*std::pow((843.f-tip)/273.f,2.f);
      g.setColour(Colour(0xff3b2116));g.drawLine(755*scale,184*scale,tip*scale,ty*scale,1.7f);
      g.setColour(Colour(0xff4a3022));g.setFont(Font("Segoe UI",13.f,Font::bold));
      g.drawText("MODE",716,14,152,22,Justification::centred);
    }else{
      skin.face(g,getLocalBounds().toFloat());
      skin.brandMark(g,16,12,29,31,"Crown Compressor","VOCAL / ANALOG");
      skin.vu(g,{306,8,358,120},-std::abs(stats.reduction));
      skin.label(g,"MODE",716,14,152,22,13);
      constexpr int ids[]={C::Threshold,C::Ratio,C::Attack,C::Release,C::Knee,C::Makeup,C::Mix};
      for(int id:ids){auto r=knobs[id].getBounds();skin.label(g,C::spec[id].label,r.getX()-8,257,r.getWidth()+16,24,14);}
    }
    drawScales(g);
  }
};
