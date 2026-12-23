#include "CrownTargetPaint.h"
#include "TiaraMeters.h"
// Reference-relative controls for the nine built-in Royal processors.
struct RoyalReferenceView final : AudioProcessorEditor, private Timer {
  RoyalFX& fx;
  CrownAssetFace skin;
  var layout;
  bool advanced=false;
  ComboBox appearance;
  TextButton back{"Back to faceplate"},save{"Save preset"},power{"Bypass"};
  std::unique_ptr<ButtonParameterAttachment> powerLink;
  Viewport viewport;
  Component content;
  std::vector<std::unique_ptr<Label>> labels;
  std::array<std::unique_ptr<Slider>,201> sliders;
  std::vector<std::unique_ptr<SliderParameterAttachment>> links;
  std::unique_ptr<SliderParameterAttachment> inputLink;
  RangedAudioParameter* inputParameter=nullptr;
  std::array<CrownImageButton,3> inputChannels;
  std::vector<std::unique_ptr<CrownImageButton>> buttons;
  std::vector<var> buttonSpecs;
  Array<File> files;
  int presetId=1;
  float needleReduction=0;

  RangedAudioParameter* parameter(int id)const {
    if(id==200)return fx.mix;
    if(id==201)return fx.bypass;
    if(fx.kind==RoyalFX::imperial&&id==106&&fx.xv(RoyalFX::I::Link)<.5f)
      return fx.extra[int(fx.xv(RoyalFX::I::EditChannel))==2?RoyalFX::I::InputRight:RoyalFX::I::InputLeft];
    if(id>=100&&id-100<fx.extraCount)return fx.extra[id-100];
    return id>=0&&id<fx.count?fx.p[id]:nullptr;
  }
  float value(int id)const {
    auto* p=parameter(id);return p?p->convertFrom0to1(p->getValue()):0;
  }
  void set(int id,float v){
    if(auto* p=parameter(id)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}
  }
  static Rectangle<int> rect(const var& a){
    return {int(a[0]),int(a[1]),int(a[2]),int(a[3])};
  }
  Rectangle<int> box(Rectangle<int> r)const{
    return skin.box(r.getX(),r.getY(),r.getWidth(),r.getHeight(),getLocalBounds());
  }
  String valueText(int id)const{
    auto* p=parameter(id);if(!p)return {};
    float v=value(id);String unit=p->getLabel();
    if(unit.trim()=="Hz"&&v>=1000)return String(v/1000,2)+" kHz";
    return p->getText(p->getValue(),24)+(unit.isEmpty()?"":unit);
  }
  void makeSlider(int id){
    auto* p=parameter(id);if(!p)return;
    auto s=std::make_unique<Slider>();assetDial(*s);
    if(fx.kind==RoyalFX::tiara){
      int band=id>=0&&id<=2?0:id>=6&&id<=8?1:id>=100&&id<=112?(id-100)/5+2:-1;
      s->getProperties().set("tiaraBand",band);
    }
    s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s->setTextBoxStyle(Slider::NoTextBox,false,0,0);
    s->setDoubleClickReturnValue(true,p->convertFrom0to1(p->getDefaultValue()));
    s->setTextValueSuffix(p->getLabel());
    if(p->getLabel().trim()=="Hz")useFrequencyKnobDrag(*s);
    else s->setMouseDragSensitivity(p->getLabel().trim()=="ms"?700:600);
    if(fx.kind==RoyalFX::dynasty&&(id==105||id==106)){
      int other=id==105?106:105;
      auto dragging=std::make_shared<bool>(false);
      auto start=std::make_shared<float>(0.f);
      auto paired=std::make_shared<float>(0.f);
      s->onDragStart=[this,other,dragging,start,paired,id]{
        if(value(107)>.5f){*dragging=true;*start=parameter(id)->getValue();*paired=parameter(other)->getValue();parameter(other)->beginChangeGesture();}
      };
      s->onValueChange=[this,other,dragging,start,paired,id]{
        if(*dragging){auto* p=parameter(other);p->setValueNotifyingHost(jlimit(0.f,1.f,*paired+parameter(id)->getValue()-*start));}
      };
      s->onDragEnd=[this,other,dragging]{if(*dragging){parameter(other)->endChangeGesture();*dragging=false;}};
    }
    s->setTooltip(p->getName(40));addAndMakeVisible(*s);
    if(!(fx.kind==RoyalFX::imperial&&id==106))
      links.push_back(std::make_unique<SliderParameterAttachment>(*p,*s));
    sliders[id]=std::move(s);
  }
  void syncInputLink(){
    if(fx.kind!=RoyalFX::imperial||!sliders[106])return;
    auto* p=parameter(106);
    if(p!=inputParameter&& !sliders[106]->isMouseButtonDown()){
      inputLink.reset();inputParameter=p;
      inputLink=std::make_unique<SliderParameterAttachment>(*p,*sliders[106]);
    }
    int selected=fx.xv(RoyalFX::I::Link)>.5f?1:int(fx.xv(RoyalFX::I::EditChannel))==2?2:0;
    for(int i=0;i<3;++i)inputChannels[i].setSelected(i==selected);
  }
  void selectInputChannel(int channel){
    bool linked=fx.xv(RoyalFX::I::Link)>.5f;
    if(channel==1){
      // The shared trim is a distinct parameter while channels are unlinked.
      if(!linked){
        auto* p=fx.extra[RoyalFX::I::Input];p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value(106)));p->endChangeGesture();
      }
      set(102,1);
    }else{
      if(linked){
        float shared=fx.xv(RoyalFX::I::Input);
        set(108,shared);set(109,shared);
      }
      set(107,float(channel));set(102,0);
    }
    syncInputLink();repaint();
  }
  struct Header final : Component {
    RoyalReferenceView& o;
    explicit Header(RoyalReferenceView& owner):o(owner){}
    void paint(Graphics& g)override{
      auto r=rect(o.layout["header"]);auto src=o.skin.source.getClippedImage(r);
      g.drawImage(src,getLocalBounds().toFloat());
      auto b=getLocalBounds().toFloat();
      if(o.fx.kind==RoyalFX::monarch){
        auto centre=b.reduced(b.getWidth()*.045f,b.getHeight()*.15f).withTrimmedRight(b.getWidth()*.19f);
        g.setColour(Colour(0xff161e22));g.fillRoundedRectangle(centre,3);
        g.setColour(Colour(0xffe8e9e5));g.setFont(Font("Segoe UI",jmax(10.f,b.getHeight()*.24f),Font::plain));
        auto label=centre.toNearestInt().reduced(3,0);
        g.drawFittedText("Preset",label.removeFromTop(label.getHeight()/2),Justification::centredLeft,1);
        g.drawFittedText(o.presetName(),label,Justification::centredLeft,1);
        return;
      }
      auto centre=b.reduced(b.getWidth()*.16f,b.getHeight()*.18f);
      g.setColour(Colour(0xff171918));g.fillRoundedRectangle(centre,3);
      g.setColour(Colour(0xffe8d6bd));
      g.setFont(Font("Segoe UI",jlimit(10.f,22.f,b.getHeight()*.48f),Font::plain));
      g.drawFittedText(o.presetName(),getLocalBounds().reduced(getWidth()/7,1),Justification::centred,1,.7f);
    }
    void mouseDown(const MouseEvent& e)override{
      if(e.x<getWidth()/7)o.stepPreset(-1);
      else if(e.x>getWidth()*6/7)o.stepPreset(1);
      else o.presetMenu();
    }
  } header{*this};
  std::array<CrownImageButton,3> headerButtons;
  std::array<CrownImageButton,5> utility;
  Rectangle<int> buttonRect(const var& c)const{
    if(fx.kind==RoyalFX::dynasty&&int(c["id"])==107)return {790,768,48,39};
    if(fx.kind==RoyalFX::imperial&&int(c["id"])==104)return {462+213*int(c["v"]),505,190,55};
    if(fx.kind==RoyalFX::monarch){
      if(c["k"].toString()=="ks")return {750,54,205,49};
        if(int(c["id"])==105)return {1062,744,407,72};
      if(int(c["id"])==100&&c["k"].toString()=="c")return {515,54,191,49};
    }
    if(fx.kind==RoyalFX::gate&&int(c["id"])==105){
      static constexpr int tops[]={174,235,296,358};
      return {1357,tops[jlimit(0,3,int(c["v"]))],145,49};
    }
    if(fx.kind==RoyalFX::regalia&&int(c["id"])==106){
      static constexpr int edges[]={494,655,784,912,1042};
      int i=jlimit(0,3,int(c["v"]));return {edges[i],469,edges[i+1]-edges[i],38};
    }
    return rect(c["rect"]);
  }
  std::array<Rectangle<int>,5> utilityBounds;
  int utilityCount=0;
  String abState;
  std::vector<String> history;
  int historyPosition=0;
  bool hasPresetHeader()const{return fx.kind!=RoyalFX::majesty&&fx.kind!=RoyalFX::sovereign&&fx.kind!=RoyalFX::dynasty;}
  Rectangle<int> headerRect(int i)const{
    if(fx.kind==RoyalFX::monarch){
      static const Rectangle<int> a[]={{1284,30,62,59},{1363,30,60,59},{1444,26,65,65}};return a[i];
    }
    if(fx.kind==RoyalFX::imperial){
      static const Rectangle<int> a[]={{1265,20,125,54},{1420,14,74,65},{0,0,0,0}};return a[i];
    }
    if(fx.kind==RoyalFX::majesty||fx.kind==RoyalFX::sovereign||fx.kind==RoyalFX::dynasty){
      auto a=fx.kind==RoyalFX::majesty?Rectangle<int>(1280,10,240,65):
             fx.kind==RoyalFX::sovereign?Rectangle<int>(1200,15,310,60):Rectangle<int>(1140,12,370,60);
      return {a.getX()+i*a.getWidth()/3,a.getY(),a.getWidth()/3,a.getHeight()};
    }
    auto a=rect(layout["actions"]);int w=a.getWidth()/3;
    return {a.getX()+i*w,a.getY(),i==2?a.getWidth()-2*w:w,a.getHeight()};
  }
  void toggleAB(){
    auto current=fx.snapshot().toString();
    if(!abState.isEmpty())if(auto xml=XmlDocument::parse(abState))fx.restore(*xml);
    abState=current;refreshButtons();repaint();
  }
  void toggleBypass(){set(201,value(201)>.5f?0.f:1.f);refreshButtons();repaint();}
  void recordHistory(){
    if(fx.kind!=RoyalFX::monarch)return;
    auto s=fx.snapshot().toString();
    if(!history.empty()&&history[historyPosition]==s)return;
    if(!history.empty())history.erase(history.begin()+historyPosition+1,history.end());
    history.push_back(s);if(history.size()>32)history.erase(history.begin());
    historyPosition=int(history.size())-1;
  }
  void moveHistory(int delta){
    recordHistory();int pos=historyPosition+delta;
    if(pos<0||pos>=int(history.size()))return;
    if(auto xml=XmlDocument::parse(history[pos])){fx.restore(*xml);historyPosition=pos;refreshButtons();repaint();}
  }
  void utilityButton(Rectangle<int> r,String title,std::function<void()> action){
    auto& b=utility[utilityCount];utilityBounds[utilityCount++]=r;
    b.configure(skin.source,r,r,title);b.keepOriginal=true;b.setTitle(title);b.action=std::move(action);addAndMakeVisible(b);
  }
  void setSelectorArtwork(CrownImageButton& b,int id){
    Rectangle<int> on,off;
    auto pair=[&](int x,int y,int w,int h,int ox,int oy){
      on={x,y,w,h};off={ox,oy,w,h};
    };
    switch(fx.kind){
      case RoyalFX::tiara:
        if(id==115)pair(27,139,167,40,27,183);break;
      case RoyalFX::sceptre:
        if(id==102)pair(669,380,112,45,431,380);break;
      case RoyalFX::gate:
        if(id==100)pair(41,174,195,42,41,227);
        if(id==105)pair(1357,296,145,49,1357,174);
        if(id==107)pair(1107,532,130,46,1247,532);
        break;
      case RoyalFX::regalia:
        if(id==100)pair(47,228,216,45,47,280);
        if(id==101)pair(1285,290,205,45,1285,230);
        if(id==106)pair(494,469,137,38,631,469);
        break;
      case RoyalFX::monarch:
        if(id==107)pair(409,875,137,52,548,875);break;
      case RoyalFX::majesty:
        if(id==102)pair(267,518,132,43,267,572);break;
      case RoyalFX::sovereign:
        if(id==101)pair(128,568,87,53,41,568);break;
      case RoyalFX::dynasty:
        if(id==100)pair(771,138,137,64,634,138);
        if(id==101)pair(653,575,230,65,423,575);
        break;
      case RoyalFX::imperial:
        if(id==104)pair(675,505,190,55,462,505);break;
      default:break;
    }
    if(!on.isEmpty()){
      b.onArt=on;b.offArt=off;b.useReferenceStates=true;
    }
  }
  void commandMenu(){
    PopupMenu m;m.addItem(1,"Browse presets");m.addItem(2,"Save preset");m.addItem(3,"Advanced settings");
    m.addItem(4,"Delete user preset",presetId>=100);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[w=SafePointer<RoyalReferenceView>(this)](int n){
      if(!w)return;if(n==1)w->presetMenu();else if(n==2)w->savePreset();
      else if(n==3)w->showAdvanced(true);else if(n==4)w->deletePreset();
    });
  }
  struct Scope final : Component {
    RoyalReferenceView& o;int which,drag=-1,selectedBand=0;
    Scope(RoyalReferenceView& owner,int index):o(owner),which(index){}
    ~Scope()override{
      if(drag>=0){o.parameter(bandIds[drag])->endChangeGesture();o.parameter(bandIds[drag]+1)->endChangeGesture();}
    }
    static constexpr int bandIds[5]={0,6,100,105,110};
    static constexpr int enabledIds[5]={10,11,104,109,114};
    void paint(Graphics& g)override{
      auto r=getLocalBounds().toFloat();
      auto sourceRect=rect(o.layout["screen"][which]);
      auto background=o.skin.faceImage.getClippedImage(sourceRect);
      if(background.isValid())g.drawImage(background,r);
      else {g.setColour(Colour(0xff10171b));g.fillRect(r);}
      if(o.fx.kind==RoyalFX::dynasty||o.fx.kind==RoyalFX::monarch||o.fx.kind==RoyalFX::sovereign||
         o.fx.kind==RoyalFX::gate||o.fx.kind==RoyalFX::regalia){
        auto plotArea=r.reduced(jmax(4.f,r.getWidth()*.018f),jmax(5.f,r.getHeight()*.08f));
        g.setGradientFill(ColourGradient(Colour(0xff101c23),0,0,Colour(0xff080f15),0,r.getBottom(),false));
        g.fillRect(plotArea);
      }
      if(o.fx.kind==RoyalFX::monarch){
        Graphics::ScopedSaveState state(g);
        g.addTransform(AffineTransform::translation(-52.f,-150.f)
          .followedBy(AffineTransform::scale(getWidth()/916.f,getHeight()/305.f)));
        auto accent=o.skin.glow();
        int head=o.fx.traceHead.load(std::memory_order_relaxed);
        // The two signal displays flank the original crown and pitch readout.
        for(auto area:{Rectangle<int>(55,270,315,124),Rectangle<int>(710,270,273,124)}){
          g.setColour(accent.withAlpha(.55f));
          for(int x=0;x<area.getWidth();x+=3){
            int i=(head+x*512/area.getWidth())%512;
            float v=std::abs(o.fx.trace[i].load(std::memory_order_relaxed));
            float h=jlimit(0.f,1.f,v)*area.getHeight()*.40f;
            g.drawVerticalLine(area.getX()+x,area.getCentreY()-h,area.getCentreY()+h);
          }
        }
        float pitch=o.fx.detected.load(),target=o.fx.targetHz.load();
        String note="-";
        if(pitch>0){
          static const char* names[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
          int midi=int(std::round(69+12*std::log2(pitch/440.f)));
          note=names[(midi+120)%12];
        }
        g.setColour(Colour(0xffe1ebeb));g.setFont(Font("Segoe UI",92.f,Font::plain));
        g.drawFittedText(note,{450,245,190,123},Justification::centred,1);
        if(pitch>0&&target>0){
          float cents=1200*std::log2(pitch/target);
          float x=525+jlimit(-100.f,100.f,cents)*2.45f;
          g.setColour(accent.withAlpha(.40f));g.fillRoundedRectangle(x-12,410,24,35,3);
          g.setColour(accent);g.drawVerticalLine(int(x),409,446);
        }
        return;
      }
      if(o.fx.kind==RoyalFX::imperial){
        drawImperialGlass(g,getLocalBounds().toFloat(),o.value(201)>.5f?0.f:o.needleReduction);
        return;
      }
      auto plot=o.fx.kind==RoyalFX::tiara?r:r.reduced(jmax(4.f,r.getWidth()*.018f),jmax(5.f,r.getHeight()*.08f));
      if(o.fx.kind==RoyalFX::sovereign){
        plot=Rectangle<float>(r.getWidth()*71/940,r.getHeight()*46/260,
                              r.getWidth()*845/940,r.getHeight()*170/260);
      }
      auto accent=o.skin.glow();
      bool light=o.fx.kind==RoyalFX::regalia&&which==1;
      g.setColour((light?Colour(0xff796a55):Colour(0xff68818b)).withAlpha(.25f));
      for(int i=1;i<10;++i)g.drawVerticalLine(int(plot.getX()+plot.getWidth()*i/10),plot.getY(),plot.getBottom());
      for(int i=1;i<4;++i)g.drawHorizontalLine(int(plot.getY()+plot.getHeight()*i/4),plot.getX(),plot.getRight());
      int head=o.fx.traceHead.load(std::memory_order_relaxed);
      auto spectrum=[&](bool output,Colour colour){
        dsp::FFT fft(9);std::array<float,1024> bins{};
        for(int i=0;i<512;++i)bins[i]=(output?o.fx.traceOut:o.fx.trace)[(head+i)%512].load(std::memory_order_relaxed)
          *(.5f-.5f*std::cos(6.28318530718f*i/511));
        fft.performFrequencyOnlyForwardTransform(bins.data());Path p;
        for(int x=0;x<int(plot.getWidth());++x){
          double hz=20*std::pow(1000.,x/plot.getWidth());
          double bin=jlimit(1.,254.,hz*512/o.fx.sr);
          int k=int(bin);float frac=float(bin-k);
          float magnitude=bins[k]+frac*(bins[k+1]-bins[k]);
          float db=Decibels::gainToDecibels(magnitude/128,-85.f);
          float y=plot.getBottom()-jlimit(0.f,1.f,(db+80)/80)*plot.getHeight();
          if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);
        }
        o.skin.fillUnder(g,p,plot.getBottom(),plot,.22f);
        g.setColour(colour);g.strokePath(p,PathStrokeType(1.4f));
      };
      if(o.fx.kind==RoyalFX::tiara){
        int analyzer=int(o.value(119));
        if(analyzer==1||analyzer==3)spectrum(false,accent.withAlpha(.45f));
        if(analyzer==2||analyzer==3)spectrum(true,accent.withAlpha(.7f));
        Path curve;float centre=plot.getCentreY();
        for(int x=0;x<int(plot.getWidth());++x){
          double hz=20*std::pow(1000.,x/plot.getWidth());
          double db=20*std::log10(jmax(1.e-8,std::abs(o.fx.eqResponse(hz,true))));
          float y=centre-float(jlimit(-12.,12.,db))*plot.getHeight()/24;
          if(!x)curve.startNewSubPath(plot.getX(),y);else curve.lineTo(plot.getX()+x,y);
        }
        Path fill(curve);
        fill.lineTo(plot.getRight(),centre);fill.lineTo(plot.getX(),centre);fill.closeSubPath();
        ColourGradient colour(Colour(0xffc58ae8).withAlpha(.27f),plot.getX(),0,
                              Colour(0xffe77fa9).withAlpha(.27f),plot.getRight(),0,false);
        colour.addColour(.25,Colour(0xff52cadf).withAlpha(.27f));
        colour.addColour(.53,Colour(0xffe6c574).withAlpha(.27f));
        colour.addColour(.77,Colour(0xffe6a65d).withAlpha(.27f));
        g.setGradientFill(colour);g.fillPath(fill);
        colour.multiplyOpacity(3.5f);g.setGradientFill(colour);g.strokePath(curve,PathStrokeType(1.8f));
        if(o.value(4)>.5f||int(o.value(115))==1){
          Path live;
          for(int x=0;x<int(plot.getWidth());++x){
            double hz=20*std::pow(1000.,x/plot.getWidth());
            double db=20*std::log10(jmax(1.e-8,std::abs(o.fx.eqResponse(hz))));
            float y=centre-float(jlimit(-12.,12.,db))*plot.getHeight()/24;
            if(!x)live.startNewSubPath(plot.getX(),y);else live.lineTo(plot.getX()+x,y);
          }
          float dash[]={3.f,3.f};Path dashed;PathStrokeType(1.25f).createDashedStroke(dashed,live,dash,2);
          g.setColour(Colour(0xffe1f0f4).withAlpha(.85f));g.fillPath(dashed);
          g.setFont(Font("Segoe UI",10.f,Font::plain));
          g.drawText("Live",Rectangle<float>(plot.getRight()-43,plot.getY()+3,38,15),Justification::centred);
        }
        static constexpr int gains[]={1,7,101,106,111};
        static constexpr uint32 colours[]={0xffc58ae8,0xff52cadf,0xffe6c574,0xffe6a65d,0xffe77fa9};
        for(int i=0;i<5;++i){
          float x=plot.getX()+float(std::log(o.value(bandIds[i])/20)/std::log(1000.))*plot.getWidth();
          float y=jlimit(plot.getY()+5.f,plot.getBottom()-5.f,centre-o.value(gains[i])*plot.getHeight()/24);
          g.setColour(Colour(colours[i]).withAlpha(o.value(enabledIds[i])>.5f?1.f:.35f));g.fillEllipse(x-5,y-5,10,10);
        }
      }else if(o.fx.kind==RoyalFX::monarch){
        float pitch=o.fx.detected.load(),target=o.fx.targetHz.load();
        Path wave;for(int x=0;x<int(plot.getWidth());++x){
          float sample=o.fx.trace[(head+x*512/jmax(1,int(plot.getWidth())))%512].load();
          float y=plot.getCentreY()+sample*plot.getHeight()*.34f;
          if(!x)wave.startNewSubPath(plot.getX(),y);else wave.lineTo(plot.getX()+x,y);
        }
        g.setColour(accent.withAlpha(.5f));g.strokePath(wave,PathStrokeType(1));
        if(pitch>0&&target>0){
          static const char* notes[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
          int midi=int(std::round(69+12*std::log2(pitch/440)));
          g.setColour(accent);g.setFont(Font("Segoe UI",plot.getHeight()*.29f,Font::bold));
          g.drawText(notes[(midi+120)%12],plot.toNearestInt().removeFromTop(int(plot.getHeight()*.6f)),Justification::centred);
          g.setFont(Font("Segoe UI",15.f,Font::plain));
          g.drawText(String(1200*std::log2(pitch/target),1)+" cents",plot.toNearestInt().removeFromBottom(26),Justification::centred);
        }
      }else if(o.fx.kind==RoyalFX::gate){
        int h=o.fx.gateHead.load(std::memory_order_relaxed);Path signal,gain;
        for(int x=0;x<int(plot.getWidth());++x){
          int i=(h+x*256/jmax(1,int(plot.getWidth())))%256;
          float db=Decibels::gainToDecibels(o.fx.gateLevel[i].load(std::memory_order_relaxed),-60.f);
          float gd=Decibels::gainToDecibels(o.fx.gateActivity[i].load(std::memory_order_relaxed),-60.f);
          float y=plot.getBottom()-jlimit(0.f,1.f,(db+60)/60)*plot.getHeight();
          float gy=plot.getBottom()-jlimit(0.f,1.f,(gd+60)/60)*plot.getHeight();
          if(!x){signal.startNewSubPath(plot.getX(),y);gain.startNewSubPath(plot.getX(),gy);}
          else {signal.lineTo(plot.getX()+x,y);gain.lineTo(plot.getX()+x,gy);}
        }
        o.skin.fillUnder(g,signal,plot.getBottom(),plot,.25f);
        g.setColour(Colour(0xff9da39f).withAlpha(.65f));g.strokePath(signal,PathStrokeType(1.1f));
        g.setColour(accent);g.strokePath(gain,PathStrokeType(1.8f));
      }else if(o.fx.kind==RoyalFX::dynasty){
        Path p;int h=o.fx.dynastyHead.load(std::memory_order_relaxed);
        for(int x=0;x<int(plot.getWidth());++x){
          int i=(h+x*1024/jmax(1,int(plot.getWidth())))%1024;
          float y=plot.getCentreY()-jlimit(0.f,1.f,o.fx.dynastyWave[i].load(std::memory_order_relaxed)*2)*plot.getHeight()*.43f;
          if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);
        }
        Path outline(p);
        for(int x=int(plot.getWidth())-1;x>=0;--x){
          int i=(h+x*1024/jmax(1,int(plot.getWidth())))%1024;
          float y=plot.getCentreY()+jlimit(0.f,1.f,o.fx.dynastyWave[i].load(std::memory_order_relaxed)*2)*plot.getHeight()*.43f;
          p.lineTo(plot.getX()+x,y);
        }
        p.closeSubPath();g.setGradientFill(ColourGradient(accent,0,plot.getY(),Colour(0xffff8375),0,plot.getBottom(),false));
        g.fillPath(p);g.setColour(accent);g.strokePath(outline,PathStrokeType(1.3f));
      }else if(o.fx.kind==RoyalFX::regalia&&which==1){
        auto p=plot;float low=o.value(0),high=o.value(1);
        float x1=p.getX()+float(std::log(low/20)/std::log(1000.))*p.getWidth();
        float x2=p.getX()+float(std::log(high/20)/std::log(1000.))*p.getWidth();
        g.setColour(Colour(0xffa97625));Path curve;
        double sr=o.fx.sr,lo=1-std::exp(-6.28318530718*o.value(0)/sr),hi=1-std::exp(-6.28318530718*o.value(1)/sr);
        double tonal=Decibels::decibelsToGain(o.value(102)),sib=Decibels::decibelsToGain(o.value(103)+o.fx.gainDb.load());
        for(int x=0;x<int(p.getWidth());++x){
          double hz=20*std::pow(1000.,x/p.getWidth());auto z=std::polar(1.,-6.28318530718*hz/sr);
          auto band=hi/(1.-(1.-hi)*z)-lo/(1.-(1.-lo)*z);
          auto response=tonal*(1.-band)+sib*band;
          float db=float(20*std::log10(jmax(1.e-8,std::abs(response))));
          float y=p.getBottom()-jlimit(0.f,1.f,(db+18.f)/24.f)*p.getHeight();
          if(!x)curve.startNewSubPath(p.getX(),y);else curve.lineTo(p.getX()+x,y);
        }
        o.skin.fillUnder(g,curve,p.getBottom(),p,.3f);g.strokePath(curve,PathStrokeType(1.6f));
      }else if(o.fx.kind==RoyalFX::imperial){
        float a=-.77f+1.54f*jlimit(0.f,1.f,1-o.needleReduction/48.f);
        float cx=r.getWidth()*.5f,cy=r.getHeight()*1.45f;
        g.setColour(Colour(0xff392618));g.drawLine(cx,cy,cx+std::sin(a)*r.getWidth()*.48f,
          cy-std::cos(a)*r.getHeight()*1.35f,2);
      }else{
        if(o.fx.kind==RoyalFX::regalia&&int(o.value(101))==0){
          Path p;for(int x=0;x<int(plot.getWidth());++x){int i=(head+x*512/jmax(1,int(plot.getWidth())))%512;
            float y=plot.getCentreY()-jlimit(-1.f,1.f,o.fx.trace[i].load()*2)*plot.getHeight()*.43f;
            if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);}
          o.skin.fillUnder(g,p,plot.getCentreY(),plot,.2f);g.setColour(accent);g.strokePath(p,PathStrokeType(1.5f));
        }else if(o.fx.kind==RoyalFX::regalia){
          spectrum(false,accent.withAlpha(.45f));
          if(int(o.value(101))==2)spectrum(true,accent);
          float x1=plot.getX()+float(std::log(o.value(0)/20)/std::log(1000.))*plot.getWidth();
          float x2=plot.getX()+float(std::log(o.value(1)/20)/std::log(1000.))*plot.getWidth();
          g.setColour(Colour(0xffd5a83b).withAlpha(.17f));g.fillRect(x1,plot.getY(),jmax(0.f,x2-x1),plot.getHeight());
          g.setColour(Colour(0xffba8731));g.drawVerticalLine(int(x1),plot.getY(),plot.getBottom());g.drawVerticalLine(int(x2),plot.getY(),plot.getBottom());
        }else if((o.fx.kind!=RoyalFX::majesty||o.value(103)>.5f)&&
                 (o.fx.kind!=RoyalFX::sovereign||o.value(109)>.5f)){
          spectrum(false,accent.withAlpha(.45f));spectrum(true,accent);
        }
        if(o.fx.kind==RoyalFX::sovereign&&o.value(109)>.5f){
          g.setColour(Colour(0xff9aafbf));
          Path p;for(int x=0;x<int(plot.getWidth());++x){
            double hz=20*std::pow(1000.,x/plot.getWidth());int k=jlimit(1,256,int(hz*512/o.fx.sr));
            float db=Decibels::gainToDecibels(o.fx.noiseFFT.profile[k].load()/128,-85.f);
            float y=plot.getBottom()-jlimit(0.f,1.f,(db+80)/80)*plot.getHeight();
            if(!x)p.startNewSubPath(plot.getX(),y);else p.lineTo(plot.getX()+x,y);}
          g.strokePath(p,PathStrokeType(1.3f));
        }
      }
    }
    void mouseDown(const MouseEvent& e)override{
      if(o.fx.kind!=RoyalFX::tiara)return;
      float hz=float(20*std::pow(1000.,jlimit(0.,1.,double(e.x)/jmax(1,getWidth()))));
      float best=100;
      for(int b=0;b<5;++b){float d=std::abs(std::log(hz/o.value(bandIds[b])));if(d<best){best=d;drag=b;}}
      if(drag>=0){selectedBand=drag;o.parameter(bandIds[drag])->beginChangeGesture();o.parameter(bandIds[drag]+1)->beginChangeGesture();mouseDrag(e);}
    }
    void mouseDrag(const MouseEvent& e)override{
      if(drag<0)return;
      auto setRaw=[&](int id,float v){auto* p=o.parameter(id);p->setValueNotifyingHost(p->convertTo0to1(v));};
      setRaw(bandIds[drag],float(20*std::pow(1000.,jlimit(0.,1.,double(e.x)/jmax(1,getWidth())))));
      setRaw(bandIds[drag]+1,jlimit(-18.f,18.f,12.f-24.f*e.y/jmax(1,getHeight())));
    }
    void mouseUp(const MouseEvent&)override{
      if(drag>=0){o.parameter(bandIds[drag])->endChangeGesture();o.parameter(bandIds[drag]+1)->endChangeGesture();drag=-1;}
    }
    void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w)override{
      if(o.fx.kind!=RoyalFX::tiara)return;
      int b=drag<0?selectedBand:drag,ids[]={2,8,102,107,112};
      o.set(ids[b],jlimit(.2f,12.f,o.value(ids[b])*std::exp(w.deltaY)));
    }
  };
  std::vector<std::unique_ptr<Scope>> scopes;
  explicit RoyalReferenceView(RoyalFX& f)
    :AudioProcessorEditor(f),fx(f),skin(int(f.kind),int(std::array<int,9>{3,4,5,6,7,8,9,11,12}[f.kind])){
    int bytes=0;
    if(auto* data=BinaryData::getNamedResource("CrownRoyalLayouts_json",bytes))
      layout=JSON::parse(String::fromUTF8(data,bytes))[Identifier(String(skin.number))];
    auto faceKey="CrownRoyalFace"+String(skin.number).paddedLeft('0',2)+"_png";
    if(auto* data=BinaryData::getNamedResource(faceKey.toRawUTF8(),bytes))
      skin.faceImage=ImageFileFormat::loadFrom(data,bytes);
    skin.dialSource=skin.faceImage;
    int cleanBytes=0;
    String cleanKey="CrownArtCleanRoyal"+String(skin.number).paddedLeft('0',2)+"_png";
    if(auto* data=BinaryData::getNamedResource(cleanKey.toRawUTF8(),cleanBytes))
      skin.faceImage=ImageFileFormat::loadFrom(data,cleanBytes);
    // Scepter's original source contains intact dial caps. The cleaned
    // faceplate is deliberately free of control strokes.
    if(fx.kind==RoyalFX::sceptre&&skin.source.isValid())skin.dialSource=skin.source;
    skin.configure(fx.getName());setLookAndFeel(&skin);
    for(int i=0;i<fx.count;++i)makeSlider(i);
    for(int i=0;i<fx.extraCount;++i)makeSlider(100+i);
    makeSlider(200);
    if(auto* a=layout["screen"].getArray())for(int i=0;i<a->size();++i){
      auto s=std::make_unique<Scope>(*this,i);addAndMakeVisible(*s);scopes.push_back(std::move(s));
    }
    if(auto* a=layout["controls"].getArray())for(auto& c:*a){
      if(c["k"].toString()=="d"||c["k"].toString()=="l")continue;
      if(fx.kind==RoyalFX::imperial&&int(c["id"])==102)continue;
      auto b=std::make_unique<CrownImageButton>();auto r=buttonRect(c);
      auto on=c.hasProperty("on")?rect(c["on"]):r;
      auto off=c.hasProperty("off")?rect(c["off"]):r;
      b->configure(skin.source,on,off,c["label"].toString());
      if(c["k"].toString()=="v")b->setAlpha(0.f);
      b->useOriginalArt(r,c["k"].toString()=="c"||c["k"].toString()=="ks");
      auto type=c["k"].toString();
      if(type=="n" || (type=="b" && c.hasProperty("v") &&
         (fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::monarch||fx.kind==RoyalFX::sovereign||fx.kind==RoyalFX::dynasty))){
        b->useReferenceStates=false;b->replaceLabel=false;b->originalArt={};
        b->onArt=r;b->offArt=c.hasProperty("off")?rect(c["off"]):r;b->cleanSurface=true;
        if(type=="n")b->offArt={157,622,123,63};
        if(fx.kind==RoyalFX::monarch&&int(c["id"])==107)b->offArt={548,875,137,52};
        b->segmented=fx.kind==RoyalFX::dynasty||fx.kind==RoyalFX::regalia||
          (fx.kind==RoyalFX::monarch&&int(c["id"])==107);
      }
      int bid=int(c["id"]);
      if(fx.kind==RoyalFX::monarch&&bid==105)b->twoWay=true;
      if(fx.kind==RoyalFX::monarch&&bid==101)b->indicator=true;
      if(fx.kind==RoyalFX::regalia&&(bid==104||bid==105)){
        b->soloCircle=true;b->offArt=r;
      }
      if(fx.kind==RoyalFX::dynasty&&bid==100)b->offArt={360,138,137,64};
      if(fx.kind==RoyalFX::dynasty&&bid==101)b->offArt={423,575,230,65};
      if(fx.kind==RoyalFX::dynasty&&(bid==100||bid==101)){
        b->cleanSurface=false;b->useReferenceStates=true;b->replaceLabel=false;
        b->onArt=bid==100?Rectangle<int>(771,138,137,64):Rectangle<int>(656,575,230,65);
      }
      if(fx.kind==RoyalFX::regalia&&bid==100)b->offArt={47,280,216,45};
      if(fx.kind==RoyalFX::regalia&&bid==101)b->offArt={1285,230,205,45};
      if(fx.kind==RoyalFX::regalia&&bid==106)b->offArt={655,469,130,38};
      b->darkCombo=fx.kind==RoyalFX::monarch&&(c["k"].toString()=="c"||c["k"].toString()=="ks");
      if(c["k"].toString()=="b"&&c.hasProperty("v"))setSelectorArtwork(*b,int(c["id"]));
      if(fx.kind==RoyalFX::regalia&&(int(c["id"])==100||int(c["id"])==101))b->hasIcon=true;
      b->light=fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::imperial||fx.kind==RoyalFX::dynasty;
      b->lightSelectedText=fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::dynasty;
      if(fx.kind==RoyalFX::imperial&&c["k"].toString()=="c")b->light=false;
      b->accent=skin.glow();
      if(fx.kind==RoyalFX::dynasty&&bid==201)b->symbol=1;
      if(fx.kind==RoyalFX::dynasty&&bid==107)b->symbol=2;
      if(fx.kind==RoyalFX::imperial&&bid==104)b->metalMode=true;
      b->layeredSurface=true;b->comboSurface=type=="c"||type=="ks";
      b->segmented=fx.kind==RoyalFX::dynasty||fx.kind==RoyalFX::regalia;
      auto spec=c;auto* ptr=b.get();
      b->action=[this,spec,ptr]{
        int id=int(spec["id"]);auto type=spec["k"].toString();
        if(id==201){set(id,value(id)>.5f?0.f:1.f);refreshButtons();repaint();return;}
        if(fx.kind==RoyalFX::sovereign&&id==107){fx.noiseResetRequested.store(true);refreshButtons();return;}
        if(type=="v"){
          auto* alert=new AlertWindow("Parameter value",parameter(id)->getName(40),MessageBoxIconType::NoIcon);
          alert->addTextEditor("value",String(value(id),2),parameter(id)->getLabel());
          alert->addButton("Apply",1,KeyPress(KeyPress::returnKey));alert->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
          alert->enterModalState(true,ModalCallbackFunction::create([w=SafePointer<RoyalReferenceView>(this),alert,id](int result){
            if(w&&result==1){auto* p=w->parameter(id);auto text=alert->getTextEditorContents("value");
              if(text.trim().isNotEmpty())w->set(id,p->getNormalisableRange().snapToLegalValue(text.getFloatValue()));}
          }),true);
        }else if(type=="ks"){
          PopupMenu keys,scales,menu;
          StringArray names{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
          StringArray modes{"Chromatic","Major","Minor","Whole tone"};
          for(int i=0;i<names.size();++i)keys.addItem(i+1,names[i],true,int(value(0))==i);
          for(int i=0;i<modes.size();++i)scales.addItem(i+20,modes[i],true,int(value(1))==i);
          menu.addSubMenu("Key",keys);menu.addSubMenu("Scale",scales);
          menu.showMenuAsync(PopupMenu::Options().withTargetComponent(ptr),[w=SafePointer<RoyalReferenceView>(this)](int n){
            if(!w||!n)return;
            if(n<=12)w->set(0,float(n-1));else if(n>=20&&n<24)w->set(1,float(n-20));
            w->set(102,4095);
            w->refreshButtons();w->repaint();
          });
        }else if(type=="c"){
          PopupMenu menu;if(auto* a=spec["labels"].getArray())
            for(int i=0;i<a->size();++i)menu.addItem(i+1,(*a)[i].toString(),true,int(value(id))==i);
          menu.showMenuAsync(PopupMenu::Options().withTargetComponent(ptr),[w=SafePointer<RoyalReferenceView>(this),id](int n){
            if(w&&n>0)w->set(id,float(n-1));
          });
        }else if(type=="n"){
          int mask=int(value(id))^(1<<int(spec["v"]));if(mask){
            if(fx.kind==RoyalFX::monarch){
              // Custom notes are absolute pitch classes. Permit notes outside
              // the current scale by switching to chromatic editing.
              static constexpr int scales[]={0xfff,0xab5,0x5ad,0x555};
              int scale=scales[int(value(1))],key=int(value(0));
              int effective=0;
              for(int n=0;n<12;++n)if((scale&(1<<((n-key+12)%12)))&&(int(value(id))&(1<<n)))effective|=1<<n;
              mask=effective^(1<<int(spec["v"]));
              if(mask){set(1,0);set(id,float(mask));}
            }else set(id,float(mask));
          }
        }else{
          auto* p=parameter(id);float target=float(spec["v"]);
          if(p&&p->getNumSteps()==2&&target==1)target=value(id)>.5f?0:1;
          if(id==119&&rect(spec["rect"]).getWidth()<60&&fx.kind==RoyalFX::tiara)
            target=value(id)>0?0:2;
          set(id,target);
        }
        refreshButtons();repaint();
      };
      addAndMakeVisible(*b);buttonSpecs.push_back(c);buttons.push_back(std::move(b));
    }
    if(fx.kind==RoyalFX::imperial){
      for(int i=0;i<3;++i){
        auto& b=inputChannels[i];auto r=Rectangle<int>(111+i*76,391,76,40);
        b.configure(skin.source,r,r,StringArray{"Left","Link","Right"}[i]);
        b.useOriginalArt(r);b.originalSelected=i==1;
        b.light=true;b.action=[this,i]{selectInputChannel(i);};addAndMakeVisible(b);
      }
      syncInputLink();
    }
    addAndMakeVisible(header);
    for(int i=0;i<3;++i){
      auto& b=headerButtons[i];addAndMakeVisible(b);b.keepOriginal=true;
      auto piece=headerRect(i);
      b.configure(skin.source,piece,piece,{});b.keepOriginal=true;
      b.setTitle(StringArray{"Save preset","Delete user preset","Advanced settings"}[i]);
    }
    headerButtons[0].action=[this]{savePreset();};
    headerButtons[1].action=[this]{deletePreset();};
    headerButtons[2].action=[this]{showAdvanced(true);};
    if(fx.kind==RoyalFX::monarch){
      headerButtons[1].action=[this]{commandMenu();};
      headerButtons[2].action=[this]{toggleBypass();};
      utilityButton({1048,870,70,62},"Undo",[this]{moveHistory(-1);});
      utilityButton({1141,870,70,62},"Redo",[this]{moveHistory(1);});
      utilityButton({1232,870,65,62},"Help",[this]{commandMenu();});
      utilityButton({1320,870,70,62},"Advanced settings",[this]{showAdvanced(true);});
      utilityButton({1420,870,70,62},"Bypass",[this]{toggleBypass();});
      recordHistory();
    }else if(fx.kind==RoyalFX::regalia){
      utilityButton({29,93,66,55},"Bypass",[this]{toggleBypass();});
      utilityButton({110,99,84,47},"A / B",[this]{toggleAB();});
    }else if(fx.kind==RoyalFX::imperial||fx.kind==RoyalFX::dynasty){
      headerButtons[0].action=[this]{toggleAB();};
      headerButtons[1].action=[this]{if(fx.kind==RoyalFX::dynasty)fx.setCurrentProgram(0);else showAdvanced(true);};
      if(fx.kind==RoyalFX::dynasty)headerButtons[2].action=[this]{showAdvanced(true);};
    }else if(fx.kind==RoyalFX::majesty){
      headerButtons[0].action=[this]{set(103,value(103)>.5f?0.f:1.f);refreshButtons();repaint();};
      headerButtons[1].action=[this]{set(103,value(103)>.5f?0.f:1.f);refreshButtons();repaint();};
      headerButtons[2].action=[this]{showAdvanced(true);};
    }else if(fx.kind==RoyalFX::sovereign){
      headerButtons[0].action=[this]{set(109,value(109)>.5f?0.f:1.f);refreshButtons();repaint();};
      headerButtons[1].action=[this]{fx.noiseResetRequested.store(true);};
      headerButtons[2].action=[this]{showAdvanced(true);};
    }
    if(fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::imperial||fx.kind==RoyalFX::dynasty)
      abState=fx.snapshot().toString();
    addAndMakeVisible(viewport);viewport.setViewedComponent(&content,false);
    addAndMakeVisible(back);back.onClick=[this]{showAdvanced(false);};
    addAndMakeVisible(save);save.onClick=[this]{savePreset();};
    addAndMakeVisible(power);power.setClickingTogglesState(true);
    powerLink=std::make_unique<ButtonParameterAttachment>(*fx.bypass,power);
    addAndMakeVisible(appearance);KksTheme::bind(appearance,Suite::pref(fx.getName()),0,[this]{
      skin.configure(fx.getName());sendLookAndFeelChange();repaint();
    });
    reloadFiles();setResizable(true,true);
    int height=int(layout["h"]);if(height<=0)height=768;
    setResizeLimits(640,roundToInt(640.*height/1536),1100,roundToInt(1100.*height/1536));
    getConstrainer()->setFixedAspectRatio(1536./height);setSize(768,roundToInt(height*.5));
    refreshButtons();startTimerHz(20);
    visualFrames=VBlankAttachment(this,[this](double time){
      if(!isShowing()||time-lastVisualFrame<.0075)return;
      lastVisualFrame=time;
      int head=fx.traceHead.load(std::memory_order_relaxed);
      double dt=lastNeedleTime>0?jlimit(.001,.05,time-lastNeedleTime):1./60.;lastNeedleTime=time;
      float target=value(201)>.5f?0.f:fx.reduction.load(std::memory_order_relaxed);
      float old=needleReduction;
      needleReduction+=(target-needleReduction)*(1.f-std::pow(target>needleReduction?.35f:.75f,float(dt*20)));
      bool needleChanged=std::abs(old-needleReduction)>.001f;
      if(head!=lastTraceFrame||needleChanged){lastTraceFrame=head;for(auto& scope:scopes)scope->repaint();}
      if(needleChanged&&fx.kind==RoyalFX::regalia)repaint();
    });
  }
  ~RoyalReferenceView()override{visualFrames={};stopTimer();setLookAndFeel(nullptr);viewport.setViewedComponent(nullptr,false);}
  void reloadFiles(){files=CrownStore::files(fx.getName());}
  String presetName()const{
    return presetId>=100&&isPositiveAndBelow(presetId-100,files.size())
      ?files[presetId-100].getFileNameWithoutExtension():fx.getProgramName(fx.program);
  }
  void choosePreset(int id){
    if(id>=1&&id<=3){fx.setCurrentProgram(id-1);presetId=id;}
    else if(isPositiveAndBelow(id-100,files.size())){
      if(auto xml=XmlDocument::parse(files[id-100]))if(fx.restore(*xml))presetId=id;
    }
    refreshButtons();repaint();
  }
  void stepPreset(int delta){
    int count=3+files.size(),i=presetId>=100?presetId-100+3:presetId-1;
    i=(i+delta+count)%count;choosePreset(i<3?i+1:100+i-3);
  }
  void presetMenu(){
    PopupMenu menu;
    for(int i=0;i<3;++i)menu.addItem(i+1,fx.getProgramName(i),true,presetId==i+1);
    if(!files.isEmpty())menu.addSectionHeader("User presets");
    for(int i=0;i<files.size();++i)menu.addItem(100+i,files[i].getFileNameWithoutExtension(),true,presetId==100+i);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&header),[w=SafePointer<RoyalReferenceView>(this)](int id){if(w&&id)w->choosePreset(id);});
  }
  void savePreset(){
    CrownStore::ask(this,[w=SafePointer<RoyalReferenceView>(this)](String name){
      if(!w)return;auto xml=w->fx.snapshot();
      if(CrownStore::save(w->fx.getName(),name,xml)){w->reloadFiles();w->repaint();}
    });
  }
  void deletePreset(){
    if(presetId<100||!isPositiveAndBelow(presetId-100,files.size()))return;
    auto file=files[presetId-100];
    AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Delete user preset",
      "Delete "+file.getFileNameWithoutExtension()+"?", "Delete","Cancel",this,
      ModalCallbackFunction::create([w=SafePointer<RoyalReferenceView>(this),file](int result){
        if(w&&result){file.deleteFile();w->presetId=1;w->reloadFiles();w->repaint();}
      }));
  }
  void refreshButtons(){
    for(size_t i=0;i<buttons.size();++i){
      auto& c=buttonSpecs[i];auto& b=*buttons[i];int id=int(c["id"]);float v=value(id);
      b.accent=skin.glow();
      auto type=c["k"].toString();
      if(fx.kind==RoyalFX::dynasty&&id==100){
        static constexpr int inherited[]={1,3,5,6,7};
        int division=int(v)>0?int(v):inherited[jlimit(0,4,int(value(0)))];
        b.setSelected(division==int(c["v"]));
      }
      else if(id==201)b.setSelected(v<.5f);
      else if(type=="ks"){
        StringArray names{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
        StringArray modes{"Chromatic","Major","Minor","Whole tone"};
        b.text=names[jlimit(0,11,int(value(0)))]+ " / "+modes[jlimit(0,3,int(value(1)))];b.repaint();
      }else if(type=="c"){
        auto labels=c["labels"];int n=jlimit(0,jmax(0,labels.size()-1),int(v));
        b.text=labels[n].toString();b.setSelected(false);b.repaint();
      }else if(type=="n"){
        static constexpr int scales[]={0xfff,0xab5,0x5ad,0x555};
        int note=int(c["v"]),scale=scales[int(value(1))],key=int(value(0));
        b.setSelected((int(v)&(1<<note))&&(scale&(1<<((note-key+12)%12))));
      }
      else if(id==119&&rect(c["rect"]).getWidth()<60&&fx.kind==RoyalFX::tiara)b.setSelected(v>0);
      else b.setSelected(int(v)==int(c["v"]));
    }
  }
  void showAdvanced(bool open){
    advanced=open;skin.showArt=!open;
    if(open){
      int width=jmax(300,getWidth()-24),cw=width/4,index=0;
      labels.clear();
      for(int id=0;id<=200;++id)if(sliders[id]){
        auto& s=*sliders[id];content.addAndMakeVisible(s);
        s.getProperties().set("exactArt",false);s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(Slider::TextBoxBelow,false,84,18);
        int x=(index%4)*cw,y=(index/4)*116;
        auto l=std::make_unique<Label>();l->setText(parameter(id)->getName(40),dontSendNotification);
        l->setJustificationType(Justification::centred);content.addAndMakeVisible(*l);l->setBounds(x,y,cw,18);
        labels.push_back(std::move(l));s.setBounds(x+6,y+18,cw-12,94);++index;
      }
      content.setSize(width,((index+3)/4)*116);
    }else{
      for(auto& s:sliders)if(s){addAndMakeVisible(*s);s->setVisible(false);}
      labels.clear();
    }
    resized();repaint();
  }

  void resized() override {
    auto r=getLocalBounds();if(r.isEmpty())return;
    for(auto& s:sliders)if(s)s->setVisible(false);
    for(auto& b:buttons)b->setVisible(false);
    for(auto& b:inputChannels)b.setVisible(false);
    for(auto& s:scopes)s->setVisible(false);
    header.setVisible(!advanced&&hasPresetHeader());
    for(int i=0;i<3;++i)headerButtons[i].setVisible(!advanced&&!headerRect(i).isEmpty());
    for(int i=0;i<utilityCount;++i){utility[i].setVisible(!advanced);utility[i].setBounds(box(utilityBounds[i]));}
    viewport.setVisible(advanced);back.setVisible(advanced);save.setVisible(advanced);
    power.setVisible(advanced);appearance.setVisible(advanced);
    if(advanced){
      back.setBounds(8,8,112,30);save.setBounds(126,8,90,30);power.setBounds(222,8,74,30);
      appearance.setBounds(r.getRight()-144,8,136,30);
      viewport.setBounds(r.withTrimmedTop(46));return;
    }
    header.setBounds(box(rect(layout["header"])));
    for(int i=0;i<3;++i)headerButtons[i].setBounds(box(headerRect(i)));
    for(size_t i=0;i<scopes.size();++i)scopes[i]->setBounds(box(rect(layout["screen"][int(i)]))),scopes[i]->setVisible(true);
    if(auto* controls=layout["controls"].getArray())for(auto& c:*controls){
      int id=int(c["id"]);auto k=c["k"].toString();
      if(id<0||id>200||!sliders[id]||(k!="d"&&k!="l"))continue;
      auto& s=*sliders[id];auto& p=s.getProperties();
      p.set("exactArt",true);p.set("layeredDial",true);p.set("assetLinear",k=="l");
      if(k=="d"){
        int x=int(c["x"]),y=int(c["y"]),rad=int(c["r"]);
        p.set("artX",x);p.set("artY",y);p.set("artR",rad);p.set("artAngle",double(c["angle"]));
        s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        s.setBounds(box({x-rad,y-rad,rad*2,rad*2}));
      }else{
        auto q=rect(c["rect"]);s.setSliderStyle(Slider::LinearHorizontal);
        p.set("trackX",q.getX());p.set("trackY",q.getY());p.set("trackW",q.getWidth());p.set("trackH",q.getHeight());p.set("parameterId",id);
        if(c.hasProperty("thumb")){auto t=rect(c["thumb"]);p.set("thumbX",t.getX());p.set("thumbY",t.getY());p.set("thumbW",t.getWidth());p.set("thumbH",t.getHeight());if(fx.kind==RoyalFX::dynasty||fx.kind==RoyalFX::imperial)q=q.withTop(jmin(q.getY(),t.getY()-3)).withBottom(jmax(q.getBottom(),t.getBottom()+3));} s.setBounds(box(q));
      }
      s.setTextBoxStyle(Slider::NoTextBox,false,0,0);s.setVisible(true);
    }
    for(size_t i=0;i<buttons.size();++i){buttons[i]->setBounds(box(buttonRect(buttonSpecs[i])));buttons[i]->setVisible(true);}
    if(fx.kind==RoyalFX::imperial)for(int i=0;i<3;++i){
      inputChannels[i].setBounds(box({111+i*76,391,76,40}));inputChannels[i].setVisible(true);
    }
  }
  void paint(Graphics& g) override {
    if(advanced){skin.face(g,getLocalBounds().toFloat());return;}
    skin.drawFace(g,getLocalBounds());
    Graphics::ScopedSaveState state(g);
    g.addTransform(AffineTransform::scale(getWidth()/1536.f,getHeight()/float(int(layout["h"]))));
    bool light=fx.kind==RoyalFX::regalia||fx.kind==RoyalFX::imperial;
    if(fx.kind==RoyalFX::regalia){
      g.setColour(Colour(0xff29231d));g.setFont(Font("Segoe UI",23.f,Font::plain));
      for(int x:{230,1318})g.drawText("Volume",Rectangle<int>(x-65,692,130,30),Justification::centred);
    }
    if(fx.kind==RoyalFX::dynasty){
      g.setColour(Colour(0xff343b53));g.setFont(Font("Segoe UI",27.f,Font::plain));
      g.drawText("FADE IN",110,480,140,36,Justification::centred);
      g.drawText("FADE OUT",1275,480,150,36,Justification::centred);
      g.drawText("SMOOTH",110,744,160,34,Justification::centred);
      g.drawText("MIX",1265,744,160,34,Justification::centred);
      g.drawText("BAND",700,768,95,39,Justification::centred);
      for(auto p:{Point<float>(180,380),Point<float>(1350,380),Point<float>(190,647),Point<float>(1345,647)}){
        for(int i=0;i<=10;++i){
          float a=-2.4f+4.8f*i/10.f;
          float s=std::sin(a),c=std::cos(a);
          g.setColour(Colour(0xff505973));
          g.drawLine(p.x+s*96,p.y-c*96,p.x+s*(i%5==0?107:103),p.y-c*(i%5==0?107:103),2.3f);
        }
      }
    }
    if(fx.kind==RoyalFX::imperial){
      for(auto r:{Rectangle<int>(560,649,132,53),Rectangle<int>(1310,649,130,53)}){
        auto b=r.toFloat().reduced(1.f);
        g.setGradientFill(ColourGradient(Colour(0xffe2d7c8),0,b.getY(),Colour(0xffb8aa98),0,b.getBottom(),false));
        g.fillRoundedRectangle(b,7);g.setColour(Colour(0xff8a7964));g.drawRoundedRectangle(b,7,1);
      }
    }
    if(fx.kind==RoyalFX::majesty){
      static constexpr float marks[]={-1,-3,-6,-9,-12,-18,-24};
      float db=fx.outputChannelDb[0].load(std::memory_order_relaxed);
      for(int i=0;i<7;++i){
        auto led=Rectangle<float>(889.f,457.f+i*38.f,38.f,29.f);
        g.setColour(Colour(0xff171315));g.fillRoundedRectangle(led,5);
        g.setColour(db>=marks[i]?Colour(0xffef3434):Colour(0xff292326));
        g.fillRoundedRectangle(led.reduced(2),4);
      }
    }
    g.setColour(light?Colour(0xff30251c):Colour(0xffead9bf));
    g.setFont(Font("Segoe UI",19.f,Font::plain));
    if(auto* vals=layout["values"].getArray())for(auto& v:*vals){
      int id=int(v["id"]);auto r=rect(v["rect"]);
      g.drawFittedText(valueText(id),r.reduced(2,1),Justification::centred,1,.7f);
    }
    auto peak=[](auto& trace){float v=0;for(auto& x:trace)v=jmax(v,std::abs(x.load(std::memory_order_relaxed)));return Decibels::gainToDecibels(v,-100.f);};
    auto needle=[&](Rectangle<int> clip,float cx,float cy,float radius,float db){
      Graphics::ScopedSaveState saved(g);g.reduceClipRegion(clip);
      float a=-.77f+1.54f*jlimit(0.f,1.f,(db+24.f)/27.f);
      g.setColour(Colour(0xff33251d));g.drawLine(cx,cy,cx+std::sin(a)*radius,cy-std::cos(a)*radius,2.3f);
    };
    auto bar=[&](Rectangle<int> r,float db,Rectangle<int> sample,bool horizontal=false){
      float amount=jlimit(0.f,1.f,(db+60.f)/72.f);auto lit=skin.source.getClippedImage(sample);
      g.setColour(Colour(0xff11171c));g.fillRect(r);
      auto b=r.toFloat();
      if(horizontal)b.setWidth(b.getWidth()*amount);
      else {float h=b.getHeight()*amount;b.setY(b.getBottom()-h);b.setHeight(h);}
      if(b.getWidth()>0&&b.getHeight()>0)g.drawImage(lit,b);
    };
    if(fx.kind==RoyalFX::tiara){
      drawTiaraMeters(g,fx);
    }else if(fx.kind==RoyalFX::sceptre){
      auto& meterSource=value(105)>.5f?fx.outputChannelDb:fx.inputChannelDb;
      // The faceplate scale and the moving pointer share the same calibration.
      // The pointer ends at the inner scale edge, below the printed numerals.
      auto scepterNeedle=[&](int cx,float db){
        static constexpr float levels[]={-20,-10,-7,-5,-3,-1,0,1,2,3};
        static constexpr float offsets[]={-123,-89,-62,-35,-5,27,50,74,101,130};
        float dx=offsets[0];
        if(db>=levels[9])dx=offsets[9];
        else for(int i=0;i<9;++i)if(db>=levels[i]&&db<levels[i+1]){
          dx=offsets[i]+(offsets[i+1]-offsets[i])*(db-levels[i])/(levels[i+1]-levels[i]);break;
        }
        Graphics::ScopedSaveState saved(g);g.reduceClipRegion(Rectangle<int>(cx-172,134,344,132));
        float y=183.f+24.f*(dx/126.f)*(dx/126.f)+1.5f;
        g.setColour(Colour(0xff39271b));g.drawLine(float(cx),315.f,cx+dx,y,2.2f);
      };
      scepterNeedle(570,meterSource[0].load());scepterNeedle(970,meterSource[1].load());
      bar({1325,390,29,285},fx.outputChannelDb[0].load(),{1327,597,25,7});bar({1446,390,29,285},fx.outputChannelDb[1].load(),{1448,597,25,7});
    }else if(fx.kind==RoyalFX::majesty){
      needle({1040,466,450,228},1270,755,233,fx.outputChannelDb[0].load());
    }else if(fx.kind==RoyalFX::sovereign){
      bar({1357,198,24,367},peak(fx.trace),{1358,310,21,200});bar({1447,198,24,367},peak(fx.traceOut),{1448,340,21,200});
    }else if(fx.kind==RoyalFX::imperial){
      for(int c=0;c<2;++c){
        float db=fx.outputChannelDb[c].load(std::memory_order_relaxed);
        float amount=jlimit(0.f,1.f,(db+60.f)/60.f);
        Rectangle<float> frame(1097.f,752.f+c*40.f,344.f,35.f);
        g.setColour(Colour(0xff3b3026));g.fillRoundedRectangle(frame,4);
        auto inner=frame.reduced(3);
        for(int i=0;i<17;++i){
          auto seg=Rectangle<float>(inner.getX()+i*inner.getWidth()/17.f,inner.getY(),inner.getWidth()/17.f-2,inner.getHeight());
          bool lit=amount>float(i)/17.f;
          g.setColour(lit?Colour(0xffffc45f):Colour(0xff514438));g.fillRoundedRectangle(seg,1.8f);
          if(lit){g.setColour(Colour(0xffffdf91));g.drawRoundedRectangle(seg.reduced(1),1.3f,1);}
        }
      }

    }
  }
  double lastVisualFrame=0,lastNeedleTime=0;
  int lastTraceFrame=-1;
  VBlankAttachment visualFrames;
  int themeTick=0;String lastTheme;
  void timerCallback() override {
    syncInputLink();
    recordHistory();
    if(fx.kind==RoyalFX::sovereign&&sliders[1]){
      auto& props=sliders[1]->getProperties();
      props.set("liveReduction",fx.reduction.load(std::memory_order_relaxed));
      props.set("liveSpeed",value(2));sliders[1]->repaint();
    }
    if(fx.kind==RoyalFX::monarch){
      headerButtons[2].setSelected(value(201)<.5f);headerButtons[2].dimWhenOff=true;
      utility[4].setSelected(value(201)<.5f);utility[4].dimWhenOff=true;
    }else if(fx.kind==RoyalFX::regalia){
      utility[0].setSelected(value(201)<.5f);utility[0].dimWhenOff=true;
    }else if(fx.kind==RoyalFX::majesty||fx.kind==RoyalFX::sovereign){
      bool on=value(fx.kind==RoyalFX::majesty?103:109)>.5f;
      headerButtons[0].setSelected(on);headerButtons[0].dimWhenOff=true;
    }

    refreshButtons();for(auto& s:scopes)s->repaint();repaint();
    if(++themeTick>=10){themeTick=0;auto file=Suite::pref(fx.getName());
      String key=String(Suite::read("KingKStudio DAW",0))+"/"+String(int(KksTheme::mode(file)))+"/"+String(KksTheme::own(file,0));
      if(key!=lastTheme){lastTheme=key;skin.configure(fx.getName());sendLookAndFeelChange();repaint();}
    }
  }
};
