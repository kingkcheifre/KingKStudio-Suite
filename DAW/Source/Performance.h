// High string first. Offsets are semitones relative to the selected base tuning.
struct Performance {
  std::array<int,13> values{0,0,0,0,0,0,0,0,50,50,0,0,0};
  enum { palm=8,attack,timeJitter,velocityJitter,lowCut };
  static constexpr int limits[]={12,12,12,12,12,12,12,12,100,100,30,32,120};
  int pitch(int i,int count,int drop,bool bass)const{
    constexpr int guitar[]={64,59,55,50,45,40,35,30};
    return (bass?(count==6?48:43)-5*i:guitar[i])+values[i]-(i==count-1?drop:0);
  }
  void save(XmlElement& x)const{
    for(int i=0;i<13;i++)x.setAttribute("perf"+String(i),values[i]);
  }
  void read(const XmlElement& x){
    *this=Performance{};
    for(int i=0;i<13;i++)values[i]=jlimit(i<8?-12:0,limits[i],x.getIntAttribute("perf"+String(i),values[i]));
  }
  void preset(int n){
    constexpr int styles[][5]={{78,80,4,6,65},{93,91,3,4,52},{88,95,2,5,75},{70,100,5,8,45},{62,78,1,3,60},{30,32,11,13,35}};
    std::copy_n(styles[n],5,values.begin()+8);
  }
  void edit(int count,std::function<void(Performance)> apply)const{
    auto* w=new AlertWindow("Crown  /  Performance","Tuning offsets from base, highest string first (±12 semitones). Choose a performance to load its controls.",MessageBoxIconType::NoIcon);
    w->addComboBox("t",{"Current / custom","Standard offsets","Half step down","Whole step down","Drop lowest","Drop lowest + whole step down"},"Tuning");
    StringArray pitches;
    for(int i=0;i<count;i++)pitches.add(String(values[i]));
    w->addTextEditor("offset",pitches.joinIntoString(" "),"String offsets");
    w->addComboBox("p",{"Current / custom","Metalcore","Deathcore","Djent","Argent metal","Technical metal","Natural clean"},"Performance");
    const char* labels[]={"Palm mute %","Attack %","Timing ms","Velocity variation","Low cut Hz (0 = off)"};
    for(int i=8;i<13;i++)w->addTextEditor(String(i),String(values[i]),labels[i-8]);
    auto* t=w->getComboBoxComponent("t");
    auto* p=w->getComboBoxComponent("p");
    t->onChange=[w,t,count,original=pitches]{
      int n=t->getSelectedItemIndex();auto a=original;
      if(n>0)for(int i=0;i<count;i++)a.set(i,String(-(n==2?1:n==3||n==5?2:0)-(n>=4&&i==count-1?2:0)));
      w->getTextEditor("offset")->setText(a.joinIntoString(" "));
    };
    p->onChange=[w,p,original=*this]{
      auto x=original;int n=p->getSelectedItemIndex();if(n>0)x.preset(n-1);
      for(int i=8;i<13;i++)w->getTextEditor(String(i))->setText(String(x.values[i]));
    };
    w->addButton("Apply",1);w->addButton("Cancel",0);
    w->enterModalState(true,ModalCallbackFunction::create([x=*this,w,count,apply](int ok)mutable{
      if(!ok)return;
      auto a=StringArray::fromTokens(w->getTextEditorContents("offset")," ,;","");a.removeEmptyStrings();
      if(a.size()!=count){AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Tuning","Enter one offset per string.");return;}
      for(int i=0;i<13;i++)if(i<count||i>=8)x.values[i]=jlimit(i<8?-12:0,limits[i],(i<8?a[i]:w->getTextEditorContents(String(i))).getIntValue());
      apply(x);
    }),true);
  }
};
