struct Overview final:Component,FileDragAndDropTarget {
  Studio& s;
  Colour panel{0xff20252e}, edge{0xff343b47}, white{0xffedf0f5};
  Colour colors[4]{Colour(0xffefc378),Colour(0xffb99aef),Colour(0xff79b9ef),Colour(0xff71c7a7)};
  struct Category final:TextButton {
    Overview* owner=nullptr;int id=0;
    void paintButton(Graphics& g,bool over,bool down)override{
      auto r=getLocalBounds().toFloat().reduced(1);
      g.setColour(getToggleState()?owner->colors[id].withAlpha(.20f):Colour(over||down?0xff303846:0xff242a34));
      g.fillRoundedRectangle(r,9);
      g.setColour(getToggleState()?owner->colors[id]:Colour(0xff353c48));g.drawRoundedRectangle(r,9,1);
      owner->icon(g,id,getWidth()*.5f,17,owner->colors[id]);
      g.setColour(Colour(0xffedf0f5));g.setFont(Font(16.f,Font::bold));
      g.drawText(getButtonText(),0,31,getWidth(),23,Justification::centred);
    }
  } categories[4];
  TextButton browse{"Browse"},advanced{"Advanced"},learn{"Learn more"},analyze{"Analyze"},a{"A  Original"},b{"B  Preview"},apply{"Apply selected"},reject{"Reject all"},play{"Play"},pause{"Pause"},stop{"Stop"},loop{"Loop"};
  Slider strength;
  Label clock;
  int filter=-1,expanded=-1;
  std::vector<int> visible;
  struct Cards final:Component {
    Overview& o;
    explicit Cards(Overview& v):o(v){}
    int rowHeight(int i)const{return o.expanded==i?132:78;}
    void paint(Graphics& g)override{
      int y=0;
      for(int i:o.visible){
        int h=rowHeight(i);o.card(g,i,y,h,getWidth());y+=h;
      }
    }
    void mouseDown(const MouseEvent& e)override{
      int y=0;
      for(int i:o.visible){
        int h=rowHeight(i);
        if(e.y>=y&&e.y<y+h){
          if(e.x>getWidth()-80&&e.x<getWidth()-38){safelyToggle(i);}
          else {o.expanded=o.expanded==i?-1:i;o.resizeCards();}
          return;
        }
        y+=h;
      }
    }
    void safelyToggle(int i){if(i>=0&&i<int(o.s.chosen.size())){o.s.chosen[i]=!o.s.chosen[i];o.repaint();repaint();}}
  } cards{*this};
  Viewport view;
  explicit Overview(Studio& ui):s(ui){
    setOpaque(true);
    auto add=[this](Component& c,int x,int y,int w,int h){addAndMakeVisible(c);c.setBounds(x,y,w,h);};
    add(browse,922,65,128,34);browse.onClick=[this]{s.action(6);};
    add(advanced,900,13,150,30);
    advanced.onClick=[this]{
      setVisible(false);s.summaryButton.setVisible(true);s.summaryButton.toFront(false);
      if(!s.master()&&s.simple&&s.simple->rows.isVisible())s.page.onClick();
      s.refresh();
    };
    StringArray names{"Balance","Clarity","Stereo","Dynamics"};
    for(int i=0;i<4;i++){
      auto& c=categories[i];add(c,20+i*260,125,250,58);
      c.owner=this;c.id=i;c.setVisible(!s.master());c.setButtonText(names[i]);c.setColour(TextButton::buttonOnColourId,colors[i].darker(.65f));
      c.onClick=[this,i]{filter=filter==i?-1:i;sync();};
    }
    add(view,20,224,1040,286);view.setViewedComponent(&cards,false);view.setScrollBarsShown(true,false);
    add(strength,176,533,420,27);strength.setSliderStyle(Slider::LinearHorizontal);
    strength.setRange(1,100,1);strength.setTextBoxStyle(Slider::TextBoxRight,false,58,24);
    strength.setTextValueSuffix("%");strength.setColour(Slider::trackColourId,s.gold);
    strength.setValue(s.intensity.getValue(),dontSendNotification);
    strength.onValueChange=[this]{s.intensity.setValue(strength.getValue());};
    add(play,20,575,66,30);add(pause,90,575,66,30);add(stop,160,575,66,30);add(loop,230,575,66,30);
    for(int i=0;i<4;i++){auto* button= i==0?&play:i==1?&pause:i==2?&stop:&loop;button->onClick=[this,i]{s.transport[i].onClick();tick();};}
    add(clock,308,575,146,30);clock.setColour(Label::textColourId,s.soft);
    add(a,466,575,134,30);add(b,605,575,134,30);
    a.onClick=[this]{s.action(1);sync();};b.onClick=[this]{s.action(2);sync();};
    add(learn,20,617,125,30);learn.setButtonText("Learn more");learn.onClick=[this]{s.d.showStudioGuide(true);if(s.d.learningGuide)s.d.learningGuide->openLesson(s.master()?"Crown Master":"Crown Engineer");};
    add(reject,650,617,118,30);reject.onClick=[this]{std::fill(s.chosen.begin(),s.chosen.end(),false);s.action(1);s.refresh();};
    add(analyze,774,617,125,30);analyze.onClick=[this]{s.action(0);};
    add(apply,905,617,145,30);apply.onClick=[this]{s.action(3);};
    apply.setColour(TextButton::buttonColourId,s.gold.darker(.35f));
    learn.setColour(TextButton::textColourOffId,s.gold);
    sync();
  }
  void label(Graphics& g,String t,Rectangle<int> r,Colour c,float size=15,bool bold=false){
    g.setColour(c);g.setFont(Font(size,bold?Font::bold:Font::plain));
    g.drawFittedText(t,r,Justification::centredLeft,1,.85f);
  }
  void box(Graphics& g,Rectangle<int> r,Colour c){g.setColour(c);g.fillRoundedRectangle(r.toFloat(),10);}
  void icon(Graphics& g,int kind,float x,float y,Colour c){
    g.setColour(c);
    if(kind==0){for(int j=0;j<3;j++){float yy=y-7+j*7;g.drawLine(x-10,yy,x+10,yy,1.7f);g.fillEllipse(x-5+(j%2)*8,yy-3,6,6);}}
    else if(kind==1){for(int j=0;j<5;j++){float h=5+10*std::sin((j+1)*.52f);g.drawLine(x-9+j*4,y-h/2,x-9+j*4,y+h/2,2);}}
    else if(kind==2){g.drawArrow(Line<float>(x+9,y-5,x-9,y-5),2,6,5);g.drawArrow(Line<float>(x-9,y+5,x+9,y+5),2,6,5);}
    else {g.drawRoundedRectangle(x-10,y-9,20,18,4,1.6f);Path p;p.startNewSubPath(x-7,y+2);p.lineTo(x-3,y+2);p.lineTo(x,y-5);p.lineTo(x+4,y+5);p.lineTo(x+7,y-1);g.strokePath(p,PathStrokeType(1.7f));}
  }
  void channelIcon(Graphics& g,int i,float x,float y,Colour c){
    int role=i<int(s.p.roles.size())?s.p.roles[i]:0;
    g.setColour(c);
    if(role==1||role==3){g.drawEllipse(x-10,y-10,20,20,1.8f);g.drawEllipse(x-3,y-3,6,6,1.5f);}
    else if(role==4){g.drawEllipse(x-10,y-1,13,13,1.8f);g.drawLine(x,y+1,x+9,y-10,2);g.drawEllipse(x+7,y-13,5,5,1.5f);}
    else if(role==5){g.drawRoundedRectangle(x-4,y-11,8,14,4,1.8f);g.drawLine(x-8,y-1,x-8,y+4,1.5f);g.drawLine(x+8,y-1,x+8,y+4,1.5f);g.drawLine(x-8,y+4,x+8,y+4,1.5f);g.drawLine(x,y+4,x,y+10,1.5f);}
    else icon(g,1,x,y,c);
  }  int category(int i)const{
    if(i>=int(s.original.lanes.size())||i>=int(s.draft.lanes.size()))return 0;
    auto& x=s.original.lanes[i];auto& y=s.draft.lanes[i];
    if(std::abs(x.pan-y.pan)>.001)return 2;
    if(x.comp.v[Comp::Ratio]!=y.comp.v[Comp::Ratio])return 3;
    for(int j=0;j<3;j++)if(x.eq.bands[j].db!=y.eq.bands[j].db||x.eq.bands[j].hz!=y.eq.bands[j].hz)return 1;
    return 0;
  }  void resizeCards(){
    int h=0;for(int i:visible)h+=cards.rowHeight(i);
    cards.setSize(jmax(100,view.getWidth()-16),jmax(1,h));cards.repaint();
  }
  void sync(){
    visible.clear();
    if(!s.master()&&s.ready){
      for(int i=0;i<int(s.p.tracks.size())&&i<int(s.draft.lanes.size());i++){
        if(s.p.tracks[i].rms()<=-70||s.draft.lanes[i].kind=="bus")continue;
        if(filter>=0&&category(i)!=filter)continue;
        visible.push_back(i);
      }
    }
    resizeCards();
    for(int i=0;i<4;i++)categories[i].setToggleState(filter==i,dontSendNotification);
    strength.setValue(s.intensity.getValue(),dontSendNotification);
    a.setToggleState(!s.sideB,dontSendNotification);b.setToggleState(s.sideB,dontSendNotification);
    browse.setButtonText(s.p.refs.isEmpty()?"Browse":"Change");
    bool busy=s.work!=nullptr;
    analyze.setButtonText(busy?"Cancel":"Analyze");
    analyze.onClick=[this]{s.action(s.work?5:0);};
    apply.setEnabled(s.ready&&!busy);reject.setEnabled(s.ready&&!busy);
    a.setEnabled(!busy);b.setEnabled(!busy);browse.setEnabled(!busy);advanced.setEnabled(!busy);
    if(isVisible())toFront(false);
    tick();repaint();
  }
  void tick(){
    clock.setText(Studio::clockTime(s.d.engine.cursor.load())+" / "+Studio::clockTime(s.d.song.end()),dontSendNotification);
    loop.setToggleState(s.d.song.loop,dontSendNotification);play.setToggleState(s.d.engine.playing,dontSendNotification);
  }
  void card(Graphics& g,int i,int y,int h,int w){
    auto& x=s.original.lanes[i];auto& z=s.draft.lanes[i];int k=category(i);auto c=colors[k];
    box(g,{0,y+3,w-4,h-6},panel);box(g,{12,y+14,48,48},edge);channelIcon(g,i,36,y+38,c);
    String why=k==2?"Adjust stereo placement":k==3?"Refine the dynamics":k==1?"Shape sound clarity":
      z.gain>x.gain?"Bring this channel forward":z.gain<x.gain?"Make room in the mix":"Keep the current level";
    String tag=StringArray{"Volume","Sound clarity","Stereo placement","Dynamics"}[k];
    if(k!=0&&std::abs(z.gain-x.gain)>.01)tag+="  ·  Volume";
    label(g,x.name,{74,y+8,w/2,25},white,19,true);
    label(g,why,{74,y+32,w/2,20},s.soft,15);
    label(g,tag,{74,y+52,w/2,19},c,14);
    float left=float(w-270),top=float(y+22);
    if(k!=1){
      double before=k==0?x.gain:k==2?100*x.pan:x.comp.v[Comp::Ratio];
      double after=k==0?z.gain:k==2?100*z.pan:z.comp.v[Comp::Ratio];
      double lo=k==0?-60.:k==2?-100.:1.,hi=k==0?12.:k==2?100.:20.;
      auto pos=[&](double v){return left+110.f*float(jlimit(0.,1.,(v-lo)/(hi-lo)));};
      g.setColour(edge);g.fillRoundedRectangle(left,top+14,110,5,2);
      g.setColour(s.soft);g.fillEllipse(pos(before)-3,top+13,7,7);
      g.setColour(c);g.fillEllipse(pos(after)-4,top+12,9,9);
    }else{
      auto response=[&](const ChannelEQ& eq,Colour col){
        Path path;double rate=s.d.engine.sr;
        for(int j=0;j<=30;j++){
          double hz=TonePlot::hz(j/30.),db=0;
          if(!eq.bypass)for(auto band:eq.bands)if(!band.bypass){
            StripFilter::Peak p;p.tune(band,rate);db+=p.gain(6.283185*hz/rate);
          }
          float xx=left+j*110.f/30,yy=top+18-float(jlimit(-8.,8.,db))*1.6f;
          if(j==0)path.startNewSubPath(xx,yy);else path.lineTo(xx,yy);
        }
        g.setColour(col);g.strokePath(path,PathStrokeType(1.8f));
      };
      response(x.eq,s.soft);response(z.eq,c);
    }    g.setColour(s.chosen[i]?s.gold:s.soft);g.drawRoundedRectangle(float(w-94),float(y+27),19,19,3,1.5f);
    if(s.chosen[i]){g.drawLine(w-90,y+36,w-85,y+41,2);g.drawLine(w-85,y+41,w-78,y+31,2);}
    label(g,expanded==i?"^":"v",{w-33,y+22,23,28},s.soft,18);
    if(expanded==i){
      String detail="Level "+String(x.gain,1)+" > "+String(z.gain,1)+" dB     Pan "+String(100*x.pan,0)+" > "+String(100*z.pan,0)+"%";
      label(g,detail,{74,y+80,w-90,22},s.gold,14);
      if(i<int(s.p.notes.size()))label(g,s.p.notes[i],{74,y+104,w-90,20},s.soft,13);
    }
  }
  bool isInterestedInFileDrag(const StringArray& f)override{return s.isInterestedInFileDrag(f);}
  void filesDropped(const StringArray& f,int x,int y)override{s.filesDropped(f,x,y);sync();}
  void mouseDown(const MouseEvent& e)override{
    if(!s.master()||s.work||e.x<608||e.y<151||e.y>=503)return;
    int col=(e.x-608)/226,row=(e.y-151)/176;
    if(col<0||col>1||row<0||row>1)return;
    int slot=row*2+col;
    advanced.onClick();s.module=slot<2?5:slot==2?1:2;s.refresh();
  }
  void paint(Graphics& g)override{
    g.fillAll(s.ink);
    g.drawImageWithin(crownLogo(),18,10,36,36,RectanglePlacement::centred);
    label(g,s.getName(),{64,5,400,29},s.gold,24,true);
    label(g,s.master()?"The finishing touches.":"Balance. Clarity. Separation.",{65,34,460,22},s.soft,15);
    box(g,{20,59,1040,52},panel);
    icon(g,1,43,84,s.gold);
    label(g,"Reference mix",{64,62,300,23},white,17,true);
    label(g,s.p.refs.isEmpty()?"Drag and drop reference audio here":s.p.refs[0].getFileName(),{64,84,800,21},s.soft,14);
    if(!s.master()){

      label(g,"Mix recommendations",{20,190,400,29},white,21,true);
      label(g,s.ready?String(visible.size())+" active channels":"Analyze to see active channels",{450,190,520,28},s.soft,15);
      if(!s.ready)label(g,"Analyze the arrangement to review proposed changes.",{35,246,850,30},s.soft,18);
    }else{
      bool approved=s.d.song.suite.engineerApproved;
      label(g,approved?"Engineer adjustments approved":"Engineer approval required",{22,120,600,24},approved?colors[3]:s.gold,16);
      box(g,{20,151,575,353},panel);
      label(g,"Overall tonal balance",{36,162,350,26},white,19,true);
      g.setColour(s.soft);g.fillEllipse(390,171,7,7);
      label(g,"Original",{401,164,77,22},s.soft,13);
      g.setColour(s.gold);g.fillEllipse(482,171,7,7);
      label(g,"Preview",{493,164,82,22},s.gold,13);
      Rectangle<float> r(39,203,536,257);
      g.setColour(edge);for(int j=0;j<=5;j++)g.drawHorizontalLine(int(r.getY()+j*r.getHeight()/5),r.getX(),r.getRight());
      for(int j=0;j<=6;j++)g.drawVerticalLine(int(r.getX()+j*r.getWidth()/6),r.getY(),r.getBottom());
      if(s.ready){
        auto curve=[&](const TonePlot& p,Colour c){Path line;bool first=true;
          for(int j=0;j<TonePlot::count;j++){
            float xx=r.getX()+r.getWidth()*j/(TonePlot::count-1);
            float yy=r.getBottom()-r.getHeight()*float(jlimit(0.,1.,(p.db(j)+90)/90));
            if(first){line.startNewSubPath(xx,yy);first=false;}else line.lineTo(xx,yy);
          }g.setColour(c);g.strokePath(line,PathStrokeType(2));};
        curve(s.p.input.plot,s.soft);curve(s.p.output.plot,s.gold);
      }
      label(g,"20 Hz                 100                 1k                 10k             20k",{39,469,530,21},s.soft,12);
      StringArray titles{"Final loudness","Peak control","Dynamics","Stereo balance"};
      StringArray descriptions{"Integrated listening level","True peak headroom","Preserve musical movement","Width and focus"};
      for(int j=0;j<4;j++){
        int x=608+(j%2)*226,y=151+(j/2)*176;
        box(g,{x,y,216,166},panel);icon(g,j,x+23,y+24,colors[j]);
        label(g,titles[j],{x+13,y+44,193,28},white,17,true);
        label(g,descriptions[j],{x+13,y+76,193,25},s.soft,13);
        String value="Awaiting analysis";
        if(s.ready){
          if(j==0)value=String(s.p.input.lu,1)+" > "+String(s.p.output.lu,1)+" LUFS";
          if(j==1)value=String(s.p.input.tp,1)+" > "+String(s.p.output.tp,1)+" dBTP";
          if(j==2)value=String(s.p.input.range,1)+" > "+String(s.p.output.range,1)+" LU";
          if(j==3)value=String(s.p.input.width,2)+" > "+String(s.p.output.width,2);
        }
        label(g,value,{x+13,y+105,193,27},colors[j],14,true);
        g.setColour(edge);g.fillRoundedRectangle(float(x+13),float(y+142),190,5,2);
        if(s.ready){
          double amount=j==0?(s.p.output.lu+30)/24.:j==1?(s.p.output.tp+12)/12.:
            j==2?s.p.output.range/20.:s.p.output.width;
          g.setColour(colors[j]);g.fillRoundedRectangle(float(x+13),float(y+142),190*float(jlimit(0.,1.,amount)),5,2);
        }
      }
      if(!s.ready)label(g,"Analyze to compare the stereo mix.",{80,295,450,30},s.soft,17);
    }
    label(g,"Strength",{20,531,150,28},s.soft,15);
    label(g,s.status,{610,530,445,29},s.soft,13);
  }
};
TextButton summaryButton{"Overview"};
std::unique_ptr<Overview> overview;

void enableOverview(){if(overview){overview->setEnabled(true);overview->sync();}}






