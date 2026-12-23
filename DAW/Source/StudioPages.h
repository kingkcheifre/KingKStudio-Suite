struct Suggestions final:ListBoxModel {
  Studio& owner;
  ListBox rows{"Channel recommendations",this};
  explicit Suggestions(Studio& u):owner(u){
    rows.setRowHeight(73);rows.setColour(ListBox::backgroundColourId,u.ink);
  }
  int expanded=-1;
  int getNumRows()override{return owner.master()?6:int(owner.draft.lanes.size());}
  void paintListBoxItem(int i,Graphics& g,int w,int h,bool selected)override{
    if(!isPositiveAndBelow(i,getNumRows()))return;
    auto& s=owner;auto& a=s.original;auto& b=s.draft;
    String name,role,why,values;
    auto diff=[&](String label,double x,double y,String unit=""){
      if(x!=y)values+=label+" "+String(x,2)+" > "+String(y,2)+unit+"    ";
    };
    auto eqDiff=[&](auto& f,auto& t){
      for(int j=0;j<3;j++){
        auto& x=f.bands[j];auto& y=t.bands[j];String band=StringArray{"Low","Mid","High"}[j];
        diff(band,x.db,y.db," dB");diff(band,x.hz,y.hz," Hz");diff("Q",x.q,y.q);
      }
    };
    if(s.master()){
      name=s.titles[i];auto& x=a.crown;auto& y=b.crown;
      why=StringArray{"Balance bass, mids and treble","Control peaks independently by band","Adjust the stereo field","Add harmonic detail","Ease competing frequencies","Set level and peak headroom"}[i];
      if(i==0)eqDiff(a.eq,b.eq);
      if(i==1)diff("Glue",a.glue,b.glue);
      if(i==2){diff("Width",a.width,b.width);diff("Air",x.air,y.air);}
      if(i==3)diff("Drive",x.saturation,y.saturation);
      for(int j=0;j<3;j++){
        String band=StringArray{"Low","Mid","High"}[j];
        if(i==1){diff(band,x.squeeze[j],y.squeeze[j]);diff("Threshold",x.timing[j].threshold,y.timing[j].threshold," dB");diff("Ratio",x.timing[j].ratio,y.timing[j].ratio);}
        if(i==2)diff(band,x.image[j],y.image[j]);
        if(i==3)diff(band,x.heat[j],y.heat[j]);
        if(i==4)diff(band,x.duck[j],y.duck[j]);
      }
      if(i==5){diff("Input",a.guard.input,b.guard.input," dB");diff("Ceiling",a.guard.ceiling,b.guard.ceiling," dB");diff("Threshold",a.guard.threshold,b.guard.threshold," dB");}
      role=values.isEmpty()?"No listed changes":"Before > After";
    }else{
      auto& l=b.lanes[i];auto& t=a.lanes[i];name=String(i+1)+"   "+l.name;
      role=i<int(s.p.roles.size())?Roles::names()[s.p.roles[i]]:String("Ready to analyze");
      diff("Level",t.gain,l.gain," dB");diff("Pan",100*t.pan,100*l.pan,"%");eqDiff(t.eq,l.eq);
      diff("Ratio",t.comp.v[Comp::Ratio],l.comp.v[Comp::Ratio]);diff("Room",100*t.crown.room,100*l.crown.room,"%");
      why=l.gain>t.gain?"Bring forward in the mix":l.gain<t.gain?"Make space for other instruments":"Keep the current level";
      if(l.pan!=t.pan)why+=l.pan<0?"   /   Place left":"   /   Place right";
      if(i<int(s.p.notes.size())){
        if(s.p.notes[i].containsIgnoreCase("overlap"))why+="   /   Reduce frequency overlap";
        if(s.p.notes[i].containsIgnoreCase("protected"))why="Protected by your instructions";
      }else why="Analyze the arrangement for recommendations";
      if(expanded!=i)values="Show details  +";
      else if(i<int(s.p.notes.size()))values+=s.p.notes[i];
    }
    g.setColour(Colour(selected?0xff303441:0xff1c212b));g.fillRoundedRectangle(0,1,float(w-3),float(h-4),6);
    g.setColour(s.chosen[i]?s.gold:s.soft);g.drawRoundedRectangle(14,21,21,21,4,1.5f);
    if(s.chosen[i]){g.drawLine(18,31,23,37,2);g.drawLine(23,37,32,26,2);}
    g.setFont(Font(16.f,Font::bold));g.drawFittedText(name,50,6,202,24,Justification::centredLeft,1);
    g.setColour(s.soft);g.setFont(Font(14.f));g.drawText(role,50,31,200,22,Justification::centredLeft);
    g.setColour(KksTheme::workspace(Colours::white));g.drawFittedText(why,260,4,w-275,23,Justification::centredLeft,1);
    g.setColour(s.gold);g.drawFittedText(values,260,26,w-275,h-32,Justification::centredLeft,2);
  }
  void listBoxItemClicked(int i,const MouseEvent& e)override{
    if(!isPositiveAndBelow(i,getNumRows()))return;
    if(e.x<46)owner.chosen[i]=!owner.chosen[i];
    else expanded=expanded==i?-1:i;
    if(owner.master())owner.module=i;
    else{owner.index=i;owner.channel.setSelectedId(i+1,dontSendNotification);}
    owner.refresh();rows.repaint();
  }
};
std::unique_ptr<Suggestions> simple,changes;
TextButton manual{"Play settings"},page,bankButton{"Presets"},mono{"Mono"};
ComboBox bandChoice;
Slider strip[3];
bool liveEdit=false;
int band=0;
void setupViews(){
  addAndMakeVisible(page);page.setBounds(375,14,master()?92:95,28);
  if(master()){
    addAndMakeVisible(manual);manual.setBounds(20,134,98,21);
    changes=std::make_unique<Suggestions>(*this);addChildComponent(changes->rows);
    changes->rows.setBounds(222,102,842,415);changes->rows.setRowHeight(68);changes->rows.updateContent();
    addAndMakeVisible(report);report.setBounds(120,134,87,21);
    report.onClick=[this]{
      bool show=!changes->rows.isVisible();if(bridge)page.onClick();
      changes->rows.setVisible(show);report.setButtonText(show?"Modules":"Changes");
      if(show)changes->rows.toFront(false);
    };
    manual.onClick=[this]{audition();status="Live settings   /   Use A and B for a measured, level-matched comparison.";};
    page.setButtonText("Meter bridge");
    page.onClick=[this]{changes->rows.setVisible(false);report.setButtonText("Changes");meter(!bridge);page.setButtonText(bridge?"Modules":"Meter bridge");};
    addAndMakeVisible(bankButton);bankButton.setBounds(469,14,76,28);bankButton.onClick=[this]{browseMaster();};
    bandChoice.addItemList({"Low band","Mid band","High band"},1);bandChoice.setSelectedId(1,dontSendNotification);
    bandChoice.onChange=[this]{band=bandChoice.getSelectedItemIndex();refresh();};
    addChildComponent(bandChoice);bandChoice.setBounds(230,344,142,29);
    addChildComponent(mono);mono.setBounds(927,344,116,29);mono.onClick=[this]{checkpoint();bands().mono=!bands().mono;refresh();modified();};
    for(auto& k:strip){addChildComponent(k);k.setTextBoxStyle(Slider::TextBoxRight,false,90,24);k.setColour(Slider::trackColourId,gold);}
  }else{
    scope.setBounds(471,14,146,28);intensity.setBounds(710,14,210,28);
    if(insertSlot<0){
      simple=std::make_unique<Suggestions>(*this);addAndMakeVisible(simple->rows);
      simple->rows.setBounds(12,130,1056,386);simple->rows.updateContent();
      page.setButtonText("Advanced");scope.setVisible(false);
      page.onClick=[this]{
        bool show=!simple->rows.isVisible();simple->rows.setVisible(show);scope.setVisible(!show);
        if(show)scope.setSelectedId(1,dontSendNotification);
        page.setButtonText(show?"Advanced":"Simple");refresh();
      };
    }else page.setVisible(false);
  }
}
void extraControls(){
  if(simple){
    bool basic=simple->rows.isVisible();
    for(Component* child:std::initializer_list<Component*>{&role,&phase,&include,&chainButton,&compressorButton})child->setVisible(!basic);
    channel.setVisible(true);protectChannel.setVisible(true);
    channel.setBounds(20,basic?99:157,188,26);
    protectChannel.setBounds(228,96,185,26);
    for(int i=0;i<6;i++){modules[i].setVisible(!basic);if(basic)knobs[i].setVisible(false);}
    if(basic){bypass.setVisible(false);simple->rows.toFront(false);simple->rows.repaint();}
  }
  if(!master())return;
  if(changes&&changes->rows.isVisible()){changes->rows.toFront(false);changes->rows.repaint();}
  auto& c=bands();bandChoice.setVisible(module==1);mono.setVisible(module==2);
  mono.setToggleState(c.mono,dontSendNotification);
  for(auto& k:strip)k.setVisible(false);
  auto line=[&](int i,String name,auto& v,double low,double high,int x,int w){
    auto& k=strip[i];k.onValueChange=nullptr;k.setRange(low,high,high>20?1:.01);
    k.setTextValueSuffix(high>20?String(" Hz"):" "+name);k.setName(name);
    k.setValue(v,dontSendNotification);k.setVisible(true);k.setBounds(x,344,w,29);
    k.onDragStart=[this]{checkpoint();};
    k.onValueChange=[this,&k,&v]{if(!k.isMouseButtonDown())checkpoint();if(module==2)bands().expand();v=k.getValue();modified();};
  };
  for(int i=0;i<6;i++)knobs[i].setBounds(225+i*140,423,130,93);
  if(!module)for(int i=0;i<3;i++){
    int x=230+274*i;
    line(i,"Q",eq().bands[i].q,.15,12,x,260);
    strip[i].setBounds(x,482,260,31);
    for(int j=0;j<2;j++){
      labels[2*i+j]=j?"Gain":"Frequency";
      knobs[2*i+j].setBounds(x+j*131,401,128,79);
    }
  }
  if(module==1){
    line(0,"Lo",c.lo,35,850,392,315);line(1,"Hi",c.hi,900,16000,723,315);
    auto& t=c.timing[band];
    bindKnob(0,"Threshold",t.threshold,-60,0,1," dB");bindKnob(1,"Ratio",t.ratio,1,20,1," : 1");
    bindKnob(2,"Attack",t.attack,.1,200,1," ms");bindKnob(3,"Release",t.release,10,1500,1," ms");
    bindKnob(4,"Band strength",c.squeeze[band],0,100,100,"%");bindKnob(5,"Glue",draft.glue,0,100,100,"%");
  }
  if(module==2){
    for(int i=0;i<3;i++)line(i,"",c.split[i],i==0?35:i==1?410:4100,i==0?400:i==1?4000:18000,227+i*230,225);
    for(int i=0;i<4;i++)bindKnob(i,StringArray{"Bass","Low mid","High mid","Air"}[i]+" width",i==3?c.air:c.image[i],0,200,100,"%");
    bindKnob(4,"Global width",draft.width,0,200,100,"%");
  }
  if(module==3)bindKnob(5,"Saturation",c.saturation,1,16,1," x");
  if(bridge)bridge->toFront(false);
}
void audition(){
  dirty=true;compare(true);
  if(!d.engine.playing)transport[0].onClick();
}
void applyLive(){
  liveEdit=false;
  if(sideB&&comparing)compare(true);

}
