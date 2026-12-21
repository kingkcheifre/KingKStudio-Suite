#pragma once

// Teaching controls own their state. This component has no DAW, project, plugin,
// MIDI, transport, or audio-device references and never starts a timer.
class StudioLessonModel final : public Component {
public:
  enum Kind { flow, piano, rack, playlist, mixer, inserts, connector, interfacePanel, effect, midi, plugin, workflow };

  StudioLessonModel() {
    addAndMakeVisible(reset);
    reset.onClick=[this]{restore();};
    for(auto* button:{&first,&second}){
      addAndMakeVisible(*button);button->setClickingTogglesState(true);
      button->onStateChange=[this]{repaint();};
    }
    for(auto* slider:{&amount,&alternate}){
      addAndMakeVisible(*slider);slider->setRange(0,100,1);
      slider->setTextBoxStyle(Slider::TextBoxRight,false,42,20);
      slider->setColour(Slider::thumbColourId,gold);
      slider->setColour(Slider::trackColourId,Colour(0xff756044));
      slider->onValueChange=[this,slider]{
        if(mode==piano&&slider==&amount)notes[size_t(selected)].velocity=slider->getValue();
        if(mode==mixer)levels[size_t(selected)]=amount.getValue();
        repaint();
      };
    }
    addAndMakeVisible(third);third.onClick=[this]{if(stage>=2)stage=3;repaint();};
    addAndMakeVisible(choice);
    choice.onChange=[this]{select(choice.getSelectedItemIndex());};
    setTitle("Isolated visual lesson demonstration");
  }

  void configure(int chapter,String title,String visual){
    heading=title;source=visual;mode=flow;
    auto has=[&](const String& text){return title.containsIgnoreCase(text);};
    if(chapter==10&&(has("Crown Engineer")||has("Crown Master")))mode=workflow;
    else if(visual=="@inserts"||(chapter==7&&has("Signal flow")))mode=inserts;
    else if(chapter==2&&(has("XLR")||has("TS and TRS")))mode=connector;
    else if(chapter==1||chapter==2||chapter==3)mode=interfacePanel;
    else if(chapter==5||has("Piano Roll"))mode=piano;
    else if(chapter==4||has("drum pattern"))mode=rack;
    else if(chapter==6||has("arrangement"))mode=playlist;
    else if(chapter==7||has("Balancing"))mode=mixer;
    else if(chapter==8||has("virtual instrument"))mode=midi;
    else if(chapter==9||chapter==10)mode=plugin;
    else if(chapter==11||has("mastering"))mode=effect;
    steps=StringArray::fromTokens(source,"><","");
    steps.trim();steps.removeEmptyStrings();
    if(steps.isEmpty())steps.add(title);
    first.setButtonText("Mute");second.setButtonText("Solo");
    switch(mode){
      case interfacePanel: first.setButtonText("Monitor");second.setButtonText("48V");break;
      case workflow:first.setButtonText("Analyze");second.setButtonText("A / B");break;
      case plugin: case effect: first.setButtonText("Bypass");second.setButtonText("Compare");break;
      case midi: first.setButtonText("Keyswitch");break;
      default: break;
    }
    first.setVisible(mode==interfacePanel||mode==mixer||mode==effect||mode==plugin||mode==midi||mode==workflow);
    second.setVisible(first.isVisible()&&mode!=midi);
    third.setVisible(mode==workflow);
    amount.setVisible(mode==piano||mode==midi||mode==mixer||mode==interfacePanel||mode==effect||mode==plugin);
    alternate.setVisible(mode==mixer||mode==effect||mode==plugin);
    amount.setTitle(amountName());alternate.setTitle(alternateName());
    choice.clear(dontSendNotification);
    if(mode==connector)choice.addItemList(has("XLR")?StringArray{"XLR"}:StringArray{"TS","TRS"},1);
    if(mode==interfacePanel)choice.addItemList({"Mic 1","Instrument 2","Line 3"},1);
    if(mode==effect||mode==plugin)choice.addItemList(processors(),1);
    if(mode==workflow)choice.addItemList({"No reference","Reference mix"},1);
    choice.setVisible(choice.getNumItems()>0);
    restore();resized();
  }

  void resized() override {
    auto bar=getLocalBounds().removeFromBottom(33).reduced(7,2);
    reset.setBounds(bar.removeFromRight(65));bar.removeFromRight(5);
    if(third.isVisible())third.setBounds(bar.removeFromRight(70).reduced(2,0));
    if(second.isVisible())second.setBounds(bar.removeFromRight(63).reduced(2,0));
    if(first.isVisible())first.setBounds(bar.removeFromRight(70).reduced(2,0));
    if(choice.isVisible())choice.setBounds(bar.removeFromLeft(jmin(106,bar.getWidth()/2)).reduced(2,0));
    if(alternate.isVisible())alternate.setBounds(bar.removeFromRight(bar.getWidth()/2).reduced(3,0));
    if(amount.isVisible())amount.setBounds(bar.reduced(3,0));
  }

  void paint(Graphics& g) override {
    auto frame=getLocalBounds().toFloat().reduced(.5f);
    g.setColour(panel);g.fillRoundedRectangle(frame,9);
    g.setColour(border);g.drawRoundedRectangle(frame,9,1);
    auto top=area();top.setY(7);top.setHeight(20);
    text(g,caption(),top,13,gold);
    switch(mode){
      case piano: drawPiano(g);break;
      case rack: drawRack(g);break;
      case playlist: drawPlaylist(g);break;
      case mixer: drawMixer(g);break;
      case inserts: drawInserts(g);break;
      case connector: drawConnector(g);break;
      case interfacePanel: drawInterface(g);break;
      case effect: drawEffect(g);break;
      case plugin: drawPlugin(g);break;
      case midi: drawMidi(g);break;
      case workflow:drawWorkflow(g);break;
      case flow: drawFlow(g);break;
    }
  }

  void mouseDown(const MouseEvent& e) override {begin(e.getPosition());}
  void mouseDrag(const MouseEvent& e) override {move(e.getPosition());}
  void mouseUp(const MouseEvent&) override {drag=-1;}
  void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& wheel) override {
    if(mode==playlist){page=jlimit(0,2,page+(wheel.deltaY<0?1:-1));repaint();}
  }

  bool verify(){
    auto bounds=getBounds();setSize(620,220);
    bool ok=true;
    auto a=area();
    switch(mode){
      case rack:{auto p=Point<int>{a.getX()+58+12*a.getWidth()/19,a.getY()+26};
        auto before=drums;begin(p);ok=drums!=before;break;}
      case piano:{auto n=noteBox(notes[0]);begin(n.getCentre());amount.setValue(92,sendNotificationSync);
        ok=notes[0].velocity==92;begin({n.getRight()-2,n.getCentreY()});
        move({n.getRight()+35,n.getCentreY()});ok=ok&&notes[0].width>3;break;}
      case playlist:{auto n=clipBox(0);begin(n.getCentre());move(n.getCentre()+Point<int>{35,0});
        ok=clips[0].x!=1;begin(clipBox(0).getCentre().withX(clipBox(0).getRight()-2));
        move({clipBox(0).getRight()+30,clipBox(0).getCentreY()});ok=ok&&clips[0].width>4;
        begin({a.getRight()-10,a.getY()+4});ok=ok&&page==1;break;}
      case mixer:begin({a.getX()+a.getWidth()/6,a.getY()+65});ok=levels[0]!=70;
        first.setToggleState(true,sendNotificationSync);second.setToggleState(true,sendNotificationSync);
        ok=ok&&first.getToggleState()&&second.getToggleState();break;
      case inserts:begin({a.getX()+a.getWidth()/2,a.getY()+a.getHeight()/2});ok=selected==1;
        begin({a.getRight()-15,a.getBottom()-10});ok=ok&&order[1]==2;break;
      case connector:begin(contact(1).getCentre());ok=selected==1;break;
      case interfacePanel:first.setToggleState(true,sendNotificationSync);second.setToggleState(true,sendNotificationSync);
        choice.setSelectedId(2,sendNotificationSync);amount.setValue(90,sendNotificationSync);
        ok=first.getToggleState()&&second.getToggleState()&&selected==1&&amount.getValue()==90;break;
      case midi:begin({a.getX()+a.getWidth()/2,a.getBottom()-8});first.setToggleState(true,sendNotificationSync);
        ok=selected>0&&first.getToggleState();break;
      case plugin: case effect: begin({a.getX()+a.getWidth()/2,a.getY()+14});
        ok=amount.getValue()!=70;first.setToggleState(true,sendNotificationSync);ok=ok&&first.getToggleState();break;
      case workflow:first.onClick();second.onClick();third.onClick();ok=stage==3;break;
      case flow:begin({a.getRight()-5,a.getCentreY()});ok=selected==steps.size()-1;break;
    }
    reset.onClick();
    ok=ok&&selected==0&&page==0&&!first.getToggleState()&&!second.getToggleState();
    setBounds(bounds);return ok;
  }

private:
  const Colour gold{0xffdca75d}, panel{0xff1d1e28}, border{0xff454653},
    dark{0xff15161e}, ink{0xffeae7ef}, muted{0xffb7b3c0}, note{0xff92bd94};
  struct Note {int x,lane,width;double velocity;};
  struct Clip {int x,lane,width;};
  std::array<Note,3> notes{};
  std::array<Clip,3> clips{};
  std::array<std::array<bool,16>,3> drums{};
  std::array<double,3> levels{};
  std::array<int,3> order{};
  TextButton reset{"Reset"},first,second,third{"Approve"};
  ComboBox choice;
  Slider amount,alternate;
  String heading,source;
  StringArray steps;
  Kind mode=flow;
  int selected=0,page=0,drag=-1,grab=0,originalLength=0,stage=0;
  bool resizeItem=false;
  Rectangle<int> area()const{return getLocalBounds().reduced(12,0).withTrimmedTop(30).withTrimmedBottom(41);}
  String amountName()const{
    if(mode==piano||mode==midi)return "Velocity";
    if(mode==mixer)return "Fader";
    if(mode==interfacePanel)return "Gain";
    return choice.getText()=="Compressor"?"Threshold":"Amount";
  }
  String alternateName()const{return mode==mixer?"Pan":"Tone";}
  String caption()const{
    switch(mode){
      case rack:return "BEAT RACK  /  PATTERN 1";
      case piano:return "PIANO ROLL  /  VELOCITY "+String(int(notes[size_t(selected)].velocity));
      case playlist:return "PLAYLIST  /  BAR "+String(1+page*4)+"   <   >";
      case mixer:return "MIXER  /  GAIN "+String(int(amount.getValue()))+"%  /  PAN "+String(int(alternate.getValue())-50);
      case inserts:return "MIXER  /  VOCAL INSERTS";
      case interfacePanel:return "AUDIO SETUP  /  INPUT GAIN "+String(int(amount.getValue()))+"%";
      case midi:return "MIDI  /  VELOCITY "+String(int(amount.getValue()));
      case effect: case plugin:return heading.toUpperCase()+"  /  "+amountName()+" "+String(int(amount.getValue()))+"%";
      default:return heading.toUpperCase();
    }
  }
  StringArray processors()const{
    if(mode==effect)return {"EQ","Compressor","Gate","De-esser","Reverb","Delay"};
    if(source=="@KKG"||source=="@KKB")return {"Amp","Cabinet","Drive","EQ"};
    if(source=="@KKD")return {"Kit","Mixer","Velocity","Room"};
    if(source=="@KKV")return {"EQ","Compressor","De-esser","Reverb"};
    if(source=="@Engineer")return {"Balance","EQ","Dynamics"};
    if(source=="@Master")return {"EQ","Dynamics","Imaging","Maximizer"};
    if(source=="@Compressor")return {"Compressor"};
    if(source=="@Reverb")return {"Reverb"};
    if(source=="@Delay")return {"Delay"};
    return {"Tuning","Articulation","Velocity"};
  }
  void restore(){
    selected=0;page=0;drag=-1;stage=0;
    notes={{{2,2,3,75},{7,4,3,60},{12,1,2,89}}};
    clips={{{1,0,4},{6,1,6},{10,2,5}}};
    drums={};for(int i:{0,8,10})drums[0][size_t(i)]=true;
    for(int i:{4,12})drums[1][size_t(i)]=true;
    for(int i=0;i<16;i+=2)drums[2][size_t(i)]=true;
    levels={70,62,76};order={0,1,2};
    first.setToggleState(false,dontSendNotification);second.setToggleState(false,dontSendNotification);
    choice.setSelectedId(choice.getNumItems()?1:0,dontSendNotification);
    first.onClick=nullptr;second.onClick=nullptr;
    if(mode==workflow){first.onClick=[this]{stage=1;repaint();};second.onClick=[this]{if(stage>=1)stage=stage==2?1:2;repaint();};choice.onChange=[this]{stage=0;repaint();};}
    amount.setValue(mode==piano?75:70,dontSendNotification);alternate.setValue(50,dontSendNotification);
    repaint();
  }
  void select(int value){if(value<0)return;selected=value;amount.setTitle(amountName());repaint();}
  void text(Graphics& g,String s,Rectangle<int> r,float size,Colour c,
            Justification align=Justification::centredLeft)const{
    g.setColour(c);g.setFont(FontOptions("Segoe UI",size,Font::plain));
    g.drawFittedText(s,r,align,2,1.f);
  }
  void box(Graphics& g,Rectangle<int> r,Colour fill,Colour edge)const{
    g.setColour(fill);g.fillRoundedRectangle(r.toFloat(),4);
    g.setColour(edge);g.drawRoundedRectangle(r.toFloat().reduced(.5f),4,1);
  }
  Rectangle<int> grid(int offset)const{return area().withTrimmedLeft(offset).withTrimmedTop(20);}
  Rectangle<int> noteBox(const Note& n)const {
    auto a=grid(42).withTrimmedBottom(22);
    return {a.getX()+n.x*a.getWidth()/16,a.getY()+n.lane*a.getHeight()/8,
      jmax(4,n.width*a.getWidth()/16-2),jmax(5,a.getHeight()/8-2)};
  }
  Rectangle<int> clipBox(int i)const{
    auto a=grid(61);const auto& c=clips[size_t(i)];
    return {a.getX()+(c.x-page*8)*a.getWidth()/16,a.getY()+c.lane*a.getHeight()/3+2,
      c.width*a.getWidth()/16-2,a.getHeight()/3-4};
  }
  void ruler(Graphics& g,Rectangle<int> a,int bars)const{
    g.setColour(dark);g.fillRect(a);
    for(int i=0;i<4;++i)text(g,String(bars+i),{a.getX()+i*a.getWidth()/4+4,a.getY(),45,a.getHeight()},12,muted);
  }
  bool isBlack(int pitch)const {int p=pitch%12;return p==1||p==3||p==6||p==8||p==10;}
  void drawPiano(Graphics& g)const{
    auto a=grid(42).withTrimmedBottom(22);
    ruler(g,{a.getX(),a.getY()-20,a.getWidth(),20},1);
    for(int row=0;row<8;++row){
      int y=a.getY()+row*a.getHeight()/8,h=a.getY()+(row+1)*a.getHeight()/8-y;
      bool black=isBlack(67-row);
      g.setColour(black?Colour(0xff101117):Colour(0xffc9ced8));g.fillRect(a.getX()-42,y,black?28:41,h-1);
      if(!black)text(g,StringArray{"C","C#","D","D#","E","F","F#","G"}[7-row],{a.getX()-39,y,35,h},11,dark);
      g.setColour(black?dark:Colour(0xff292d39));g.fillRect(a.getX(),y,a.getWidth(),h-1);
    }
    for(int i=0;i<16;++i){g.setColour(i%4==0?border:border.withAlpha(.45f));
      g.drawVerticalLine(a.getX()+i*a.getWidth()/16,float(a.getY()),float(a.getBottom()));}
    for(int i=0;i<int(notes.size());++i){
      auto n=noteBox(notes[size_t(i)]);auto c=i==selected?gold:note;
      box(g,n,c.withAlpha(.78f),c);
      int height=jmax(2,int(notes[size_t(i)].velocity*.19));
      g.setColour(c);g.fillRect(n.getX(),a.getBottom()+21-height,4,height);
    }
  }
  void drawRack(Graphics& g)const{
    auto a=area();int step=(a.getWidth()-57)/16,h=(a.getHeight()-18)/3;
    for(int i=0;i<4;++i)text(g,String(i+1),{a.getX()+57+i*step*4,a.getY(),40,17},12,gold);
    for(int r=0;r<3;++r){
      int y=a.getY()+18+r*h;
      text(g,StringArray{"Kick","Snare","Hi-hat"}[r],{a.getX(),y,54,h},13,ink);
      for(int i=0;i<16;++i)box(g,{a.getX()+57+i*step,y+2,step-2,h-5},
        drums[size_t(r)][size_t(i)]?gold:i/4%2?Colour(0xff635052):Colour(0xff444959),dark);
    }
  }
  void drawPlaylist(Graphics& g)const{
    auto a=grid(61);
    ruler(g,{a.getX(),a.getY()-20,a.getWidth()-53,20},page*4+1);
    text(g,"<    >", {a.getRight()-51,a.getY()-20,50,20},15,gold,Justification::centred);
    Graphics::ScopedSaveState save(g);g.reduceClipRegion(area().withTrimmedTop(20));
    for(int r=0;r<3;++r){
      int y=a.getY()+r*a.getHeight()/3;
      g.setColour(r%2?panel:dark);g.fillRect(a.getX(),y,a.getWidth(),a.getHeight()/3-1);
      text(g,StringArray{"Intro","Verse","Chorus"}[r],{a.getX()-60,y,58,a.getHeight()/3},13,ink);
    }
    for(int i=0;i<16;++i){g.setColour(border);g.drawVerticalLine(a.getX()+i*a.getWidth()/16,float(a.getY()),float(a.getBottom()));}
    g.reduceClipRegion(a);
    for(int i=0;i<3;++i){
      auto n=clipBox(i);auto c=i==1?Colour(0xff81abc3):note;
      box(g,n,c.withAlpha(.28f),i==selected?gold:c);
      text(g,i==1?"Audio":"Pattern "+String(i==0?1:2),n.reduced(5,0),12,ink);
    }
  }
  void drawMixer(Graphics& g)const{
    auto a=area();int w=a.getWidth()/3;
    for(int i=0;i<3;++i){
      Rectangle<int> r(a.getX()+i*w,a.getY(),w-5,a.getHeight());
      box(g,r,dark,i==selected?gold:border);
      text(g,StringArray{"DRUMS","BASS","VOCALS"}[i],r.removeFromTop(21),13,ink,Justification::centred);
      int x=r.getCentreX(), y=r.getBottom()-8, height=jmax(6,r.getHeight()-15);
      g.setColour(border);g.fillRoundedRectangle(float(x-11),float(y-height),5,float(height),2);
      int fader=y-roundToInt(height*levels[size_t(i)]/100);
      box(g,{x-22,fader-5,27,11},muted,gold);
      bool silent=(first.getToggleState()&&i==selected)||(second.getToggleState()&&i!=selected);
      int meter=silent?0:roundToInt(height*levels[size_t(i)]*.008);
      g.setColour(Colour(0xff80bc80));g.fillRect(x+8,y-meter,7,meter);
      if(i==selected){
        int pan=x+roundToInt((alternate.getValue()-50)*.45);
        g.setColour(gold);g.fillEllipse(float(pan-3),float(y+2),6,6);
      }
    }
  }
  void drawInserts(Graphics& g)const{
    auto a=area();int w=a.getWidth()/3;
    for(int i=0;i<3;++i){
      auto n=Rectangle<int>(a.getX()+i*w,a.getY()+20,w-15,a.getHeight()/2);
      auto tint=std::array<Colour,3>{Colour(0xff9471b0),Colour(0xff76a2b9),gold}[size_t(order[size_t(i)])];
      box(g,n,tint.withAlpha(.3f),selected==i?gold:tint);
      text(g,String(i+1)+"  "+StringArray{"EQ","Compressor","Reverb"}[order[size_t(i)]],n.reduced(4),14,ink,Justification::centred);
      if(i<2)text(g,String::charToString(0x2192),{n.getRight(),n.getY(),15,n.getHeight()},15,gold);
    }
    text(g,"Select a slot. Click left or right below to change the processing order.",
         {a.getX(),a.getBottom()-44,a.getWidth(),25},13,muted);
    text(g,"< Move earlier", {a.getX(),a.getBottom()-20,a.getWidth()/2,20},13,gold);
    text(g,"Move later >", {a.getCentreX(),a.getBottom()-20,a.getWidth()/2,20},13,gold,Justification::centredRight);
  }
  Rectangle<int> contact(int i)const{
    auto a=area();int cx=a.getCentreX(), cy=a.getY()+a.getHeight()/3;
    if(heading.containsIgnoreCase("XLR"))return {cx+(i==0?-31:i==1?10:-10),cy+(i==2?14:-14),20,20};
    return {cx-67+i*49,cy-11,42,23};
  }
  void drawConnector(Graphics& g)const{
    auto a=area();bool xlr=heading.containsIgnoreCase("XLR");
    int cx=a.getCentreX(),cy=a.getY()+a.getHeight()/3;
    g.setColour(border);
    if(xlr){g.fillEllipse(float(cx-51),float(cy-36),102,86);g.setColour(dark);g.fillEllipse(float(cx-44),float(cy-30),88,73);}
    else {box(g,{cx-117,cy-16,190,32},border,muted);box(g,{cx-135,cy-24,51,48},dark,border);}
    int count=xlr||choice.getSelectedId()==2?3:2;
    for(int i=0;i<count;++i){
      auto p=contact(i);g.setColour(i==selected?gold:muted);
      if(xlr)g.fillEllipse(p.toFloat());else g.fillRoundedRectangle(p.toFloat(),4);
      text(g,String(i+1),p,12,dark,Justification::centred);
    }
    auto info=xlr?StringArray{"Pin 1  /  Shield","Pin 2  /  Hot (+)","Pin 3  /  Cold (-)"}:
      count==2?StringArray{"Tip  /  Signal","Sleeve  /  Return"}:StringArray{"Tip  /  Hot or left","Ring  /  Cold or right","Sleeve  /  Return"};
    text(g,info[jlimit(0,count-1,selected)],{a.getX(),a.getBottom()-32,a.getWidth(),29},15,ink,Justification::centred);
  }
  void drawInterface(Graphics& g)const{
    auto a=area();int cx=a.getCentreX(),cy=a.getCentreY()-8;
    g.setColour(border);g.fillEllipse(float(cx-35),float(cy-35),70,70);
    g.setColour(dark);g.fillEllipse(float(cx-30),float(cy-30),60,60);
    float angle=float(amount.getValue()*.047-2.35);
    g.setColour(gold);g.drawLine(float(cx),float(cy),cx+24.f*std::sin(angle),cy-24.f*std::cos(angle),3);
    text(g,"INPUT  /  "+choice.getText(),{a.getX(),cy+40,a.getWidth(),20},13,ink,Justification::centred);
    text(g,first.getToggleState()?"MONITOR ON":"MONITOR OFF",{a.getX(),cy-16,a.getWidth()/3,30},13,muted);
    text(g,second.getToggleState()?"48V ON":"48V OFF",{a.getRight()-76,cy-16,74,30},13,second.getToggleState()?gold:muted);
  }
  void drawPlugin(Graphics& g)const{
    auto a=area();
    if(source=="@KKG"||source=="@KKB"||source=="@KKD"||source=="@KKV"||source=="@Guitar"){
      auto device=a.withTrimmedTop(6).withTrimmedBottom(19);
      auto accent=source=="@KKB"?Colour(0xff75ba94):source=="@KKV"?Colour(0xffaa8bc0):gold;
      box(g,device,dark,accent);
      text(g,choice.getText().toUpperCase(),device.removeFromTop(23).reduced(9,0),12,accent);
      if(source=="@KKD"){
        int cx=device.getCentreX(),cy=device.getCentreY();
        for(int i=0;i<5;++i){
          float x=float(cx-96+i*48),y=cy+(i%2?8.f:-17.f);
          float radius=i==2?23.f:16.f;
          g.setColour((i%2?accent:muted).withAlpha(.24f));g.fillEllipse(x-radius,y-radius,2*radius,2*radius);
          g.setColour(i%2?accent:muted);g.drawEllipse(x-radius,y-radius,2*radius,2*radius,1.4f);
          if(!first.getToggleState()&&int(amount.getValue()/20)==i)g.fillEllipse(x-4,y-4,8,8);
        }
      }else if(source=="@Guitar"){
        int cx=device.getCentreX(),cy=device.getCentreY();
        g.setColour(accent.withAlpha(.52f));g.fillEllipse(float(cx-119),float(cy-23),72,46);
        g.setColour(border);g.fillRoundedRectangle(float(cx-73),float(cy-9),182,18,3);
        for(int fret=0;fret<10;++fret)g.drawVerticalLine(cx-70+fret*17,cy-9.f,cy+9.f);
        g.setColour(accent);
        for(int str=0;str<6;++str)g.drawLine(cx-95.f,cy-6.f+str*2.4f,cx+107.f,cy-6.f+str*2.4f,.8f);
        if(!first.getToggleState())g.fillEllipse(cx-70.f+float(amount.getValue())*1.5f,cy-3.f,6,6);
      }else{
        auto positions=std::array<float,2>{float(amount.getValue()),float(alternate.getValue())};
        for(int i=0;i<2;++i){
          float x=device.getX()+device.getWidth()*(i+1)/3.f,y=float(device.getCentreY());
          g.setColour(border);g.fillEllipse(x-18,y-18,36,36);
          float angle=positions[size_t(i)]*.047f-2.35f;
          g.setColour(accent);g.drawLine(x,y,x+14*std::sin(angle),y-14*std::cos(angle),2);
          text(g,i==0?"Amount":"Tone",{int(x)-43,int(y)+19,86,18},12,ink,Justification::centred);
        }
      }
      text(g,first.getToggleState()?"BYPASSED":second.getToggleState()?"COMPARE SETTINGS":"VISUAL SIMULATION",
           {a.getX(),a.getBottom()-17,a.getWidth(),17},12,muted);
      return;
    }
    drawEffect(g);
  }
  void drawEffect(Graphics& g)const{
    auto a=area();int type=choice.getSelectedItemIndex();
    auto name=choice.getText();bool compress=name=="Compressor"||name=="Dynamics"||name=="Maximizer"||name=="Gate";
    bool echo=name=="Delay"||name=="Reverb"||name=="Room";
    auto graph=a.withTrimmedTop(16).withTrimmedBottom(17);
    for(int i=0;i<5;++i){g.setColour(border);g.drawHorizontalLine(graph.getY()+i*graph.getHeight()/5,float(graph.getX()),float(graph.getRight()));}
    Path curve;
    for(int i=0;i<=100;++i){
      float t=i*.01f,d=float(amount.getValue()/100),tone=float(alternate.getValue()/100);
      float y=.5f;
      if(compress)y=1.f-(t<1-d?t:(1-d)+(t-1+d)*( .12f+tone*.7f));
      else if(echo)y=.53f-d*std::exp(-t*(2+5*tone))*std::sin(t*(name=="Delay"?46:97));
      else y=.55f-d*.39f*std::exp(-((t-tone)*(t-tone))*float(9+type*3));
      if(first.getToggleState())y=compress?1-t:.55f;
      float x=graph.getX()+t*graph.getWidth(),p=graph.getY()+y*graph.getHeight();
      if(i==0)curve.startNewSubPath(x,p);else curve.lineTo(x,p);
    }
    g.setColour(second.getToggleState()?note:gold);g.strokePath(curve,PathStrokeType(2));
    text(g,name+"  /  "+(first.getToggleState()?"BYPASS":second.getToggleState()?"COMPARE":"SIMULATED RESPONSE"),
         {a.getX(),a.getBottom()-18,a.getWidth(),17},12,muted);
  }
  void drawWorkflow(Graphics& g)const{
    auto a=area();StringArray labels={"Reference","Analyze","A / B","Approve"};int w=a.getWidth()/4;
    for(int i=0;i<4;i++){
      Rectangle<int> r(a.getX()+i*w+4,a.getY()+14,w-8,a.getHeight()-32);
      bool active=stage>=i&&stage>0;
      box(g,r,active?gold.withAlpha(.18f):dark,active?gold:border);
      text(g,labels[i],r.reduced(5),15,active?gold:ink,Justification::centred);
    }
    text(g,stage==3?"Approved changes":"Use the controls below to explore the workflow.",
      {a.getX(),a.getBottom()-17,a.getWidth(),17},12,muted,Justification::centred);
  }
  void drawMidi(Graphics& g)const{
    auto a=area().withTrimmedTop(13);int w=a.getWidth()/8;
    for(int i=0;i<8;++i)box(g,{a.getX()+i*w,a.getY(),w-2,a.getHeight()-4},selected==i?gold:Colour(0xffc9ced8),dark);
    for(int i:{1,2,4,5,6})box(g,{a.getX()+i*w-w/4,a.getY(),w/2,a.getHeight()*5/9},dark,border);
    text(g,first.getToggleState()?"KEYSWITCH / ARTICULATION":"NOTE / VELOCITY",{a.getX(),a.getBottom()-23,a.getWidth(),19},12,dark,Justification::centred);
  }
  void drawFlow(Graphics& g)const{
    auto a=area();int count=steps.size(), w=a.getWidth()/jmax(1,count);
    for(int i=0;i<count;++i){
      auto r=Rectangle<int>(a.getX()+i*w+4,a.getY()+13,w-8,a.getHeight()-27);
      int x=r.getCentreX(),y=r.getY()+20;
      g.setColour(i==selected?gold:muted);g.drawEllipse(float(x-10),float(y-10),20,20,1.5f);
      text(g,String(i+1),{x-10,y-10,20,20},12,i==selected?gold:muted,Justification::centred);
      if(i+1<count){g.setColour(border);g.drawLine(float(x+16),float(y),float(x+w-16),float(y),1.4f);}
      text(g,steps[i],r.withTrimmedTop(34),15,i==selected?gold:ink,Justification::centred);
    }
  }
  void begin(Point<int> p){
    auto a=area();if(!a.contains(p))return;
    int span=jmax(1,a.getWidth());
    switch(mode){
      case rack:{
        int w=(span-57)/16,h=(a.getHeight()-18)/3;
        if(w>0&&h>0&&p.x>=a.getX()+57&&p.y>=a.getY()+18){
          int c=(p.x-a.getX()-57)/w,r=(p.y-a.getY()-18)/h;
          if(isPositiveAndBelow(c,16)&&isPositiveAndBelow(r,3))drums[size_t(r)][size_t(c)]=!drums[size_t(r)][size_t(c)];
        }break;}
      case piano:
        for(int i=0;i<3;++i)if(noteBox(notes[size_t(i)]).contains(p)){
          selected=i;drag=i;auto r=noteBox(notes[size_t(i)]);
          resizeItem=p.x>=r.getRight()-8;grab=p.x;originalLength=notes[size_t(i)].width;
          amount.setValue(notes[size_t(i)].velocity,dontSendNotification);break;
        }
        if(drag<0&&grid(42).contains(p)){
          auto r=grid(42).withTrimmedBottom(22);
          if(r.contains(p)){selected=(selected+1)%3;auto& n=notes[size_t(selected)];
            n.x=jlimit(0,15-n.width,(p.x-r.getX())*16/r.getWidth());
            n.lane=jlimit(0,7,(p.y-r.getY())*8/r.getHeight());amount.setValue(n.velocity,dontSendNotification);}
        }
        break;
      case playlist:
        if(p.y<a.getY()+20&&p.x>a.getRight()-55){page=jlimit(0,2,page+(p.x>a.getRight()-27?1:-1));break;}
        if(!grid(61).contains(p))break;
        for(int i=0;i<3;++i)if(clipBox(i).contains(p)){
          selected=i;drag=i;resizeItem=p.x>=clipBox(i).getRight()-8;
          grab=resizeItem?p.x:p.x-clipBox(i).getX();originalLength=clips[size_t(i)].width;break;
        }
        break;
      case mixer:selected=jlimit(0,2,(p.x-a.getX())*3/span);
        drag=selected;move(p);break;
      case inserts:
        if(p.y<a.getBottom()-44)selected=jlimit(0,2,(p.x-a.getX())*3/span);
        else if(p.y>=a.getBottom()-20){
          int next=jlimit(0,2,selected+(p.x<a.getCentreX()?-1:1));
          std::swap(order[size_t(selected)],order[size_t(next)]);selected=next;
        }
        break;
      case connector:
        for(int i=0;i<(heading.containsIgnoreCase("XLR")||choice.getSelectedId()==2?3:2);++i)
          if(contact(i).contains(p))selected=i;
        break;
      case interfacePanel:case effect:case plugin:drag=0;move(p);break;
      case midi:selected=jlimit(0,7,(p.x-a.getX())*8/span);break;
      case flow:selected=jlimit(0,steps.size()-1,(p.x-a.getX())*steps.size()/span);break;
    }
    repaint();
  }
  void move(Point<int> p){
    if(drag<0)return;
    auto a=area();
    if(mode==piano&&resizeItem){
      auto& n=notes[size_t(drag)];n.width=jlimit(1,16-n.x,originalLength+roundToInt((p.x-grab)*16.f/grid(42).getWidth()));
    }else if(mode==playlist){
      auto r=grid(61);auto& c=clips[size_t(drag)];
      if(resizeItem)c.width=jlimit(1,32-c.x,originalLength+roundToInt((p.x-grab)*16.f/r.getWidth()));
      else {c.x=jlimit(0,32-c.width,page*8+roundToInt((p.x-grab-r.getX())*16.f/r.getWidth()));
        c.lane=jlimit(0,2,(p.y-r.getY())*3/r.getHeight());}
    }else if(mode==mixer||mode==interfacePanel||mode==effect||mode==plugin){
      amount.setValue(jlimit(0,100,100-(p.y-a.getY())*100/jmax(1,a.getHeight())),sendNotificationSync);
      if(mode==effect||mode==plugin)alternate.setValue(jlimit(0,100,(p.x-a.getX())*100/jmax(1,a.getWidth())),sendNotificationSync);
    }
    repaint();
  }
};

