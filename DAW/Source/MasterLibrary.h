struct Voice {const char *name,*detail;double bass,mid,top,amount,width,heat,drive;};
static constexpr Voice voices[]={
  {"CD Master","Balanced presence and restrained peaks",0.5,-0.4,0.8,35,108,10,2},
  {"Commercial Master","Forward midrange and dense impact",0.8,0.6,1,58,113,19,4},
  {"Clean & Clear","Reduce low mids and open the top",-0.3,-1.1,1.4,22,105,2,1},
  {"Warm & Analog","Rounded highs and rich harmonics",1,0.5,-1,30,102,39,1},
  {"Punchy & Loud","Slow attack for rhythmic impact",1.3,-0.6,1,56,106,20,4},
  {"Wide & Spacious","Wide upper bands with a focused bottom",0,-0.5,1.2,18,138,7,1},
  {"Transparent Master","Subtle air and minimal compression",0,0,0.2,9,100,0,0.3},
  {"Radio Ready","Controlled bass and clear vocal presence",-0.6,1,0.7,65,103,15,3},
  {"Streaming Master","Moderate density with peak margin",0.3,-0.3,0.5,26,106,6,1.4},
  {"Dynamic & Natural","Leave attack and decay intact",0.2,-0.1,0,6,102,1,0},
  {"Tighten Low End","Narrow and control sub-bass",-1.6,-0.5,0.2,42,100,5,1},
  {"Rock","Kick weight and broad guitars",1,-0.3,1,37,116,20,2.3},
  {"Hard Rock","Firm low mids with extra bite",1.1,0.3,0.8,46,119,28,3},
  {"Metalcore","Tight kick and wide, defined guitars",0.5,-1.5,1,51,125,22,3.4},
  {"Deathcore","Dense low end with focused attack",1.2,-1.7,0.5,63,115,29,3.7},
  {"Hardcore","Direct midrange and gritty punch",0.4,1.3,-0.4,49,104,35,3},
  {"Hip-Hop","Full bass and clear vocal centre",1.8,0.4,0.6,33,110,16,2},
  {"Trap","Mono subs and airy hats",2,-0.9,1.6,40,123,9,2.5},
  {"R&B / Soul","Velvet mids with gently rounded peaks",1.1,0.5,0.2,25,112,17,1.6},
  {"Jazz","Preserve natural ensemble dynamics",0.4,0.2,-0.2,11,101,4,0.2},
  {"Acoustic","String detail and a light touch",-0.3,0.4,0.8,15,107,3,0.6},
  {"Funk","Open attacks with articulate bass",1.2,-0.2,1.2,29,109,14,1.7},
  {"Pop","Glossy top with vocal focus",0.9,0.4,1.5,47,117,12,2.7},
  {"Country","Warmth and gentle string presence",0.4,0.6,0.5,23,105,11,1.2},
  {"Electronic","Solid subs and expansive highs",1.6,-1,1.4,50,132,13,3},
  {"Classical","Minimal tonal coloration and preserved headroom",0,0,0.1,3,100,0,-0.5}
};
void factoryVoice(int n,int only=-1){
  checkpoint();auto v=voices[n];auto& c=draft.crown;
  auto use=[&](int i){return only<0||only==i;};
  if(use(0)){draft.eq={};draft.eq.bands[0].db=v.bass;draft.eq.bands[1].db=v.mid;draft.eq.bands[2].db=v.top;}
  if(use(1)){
    draft.comp={};draft.glue=0;c.lo=v.bass>1?135:220;c.hi=v.top>1?4200:3000;
    for(int i=0;i<3;i++){
      c.squeeze[i]=float(v.amount*(i==0?.011:i==1?.009:.007));
      c.timing[i]={float(-19-i*3),float(2+v.amount*.035),float((n==4||n==21?48:28)-i*7),float(180-v.amount-i*18)};
    }
  }
  if(use(2)){
    draft.width=1;c.expand();c.mono=false;c.image[0]=v.bass>1||n==10?0.f:.85f;
    if(n==25||n==6)c.image[0]=1;
    c.split[0]=n==10?180.f:110.f;c.split[1]=1500;c.split[2]=7500;
    c.image[1]=float(1+(v.width-100)*.003);c.image[2]=float(v.width*.01);c.air=float(1+(v.width-100)*.008);
  }
  if(use(3)){c.saturation=float(3+v.heat*.1);for(int j=0;j<3;j++)c.heat[j]=float(v.heat*(j==1?.01:.004));}
  if(use(4)){c.duck[0]=float(v.amount*.012);c.duck[1]=float(jmax(0.,-v.mid*.5));c.duck[2]=float(v.amount*.016);}
  if(use(5)){
    auto& g=draft.guard;g.input=float(v.drive);g.attack=.8f;g.release=float(190-v.amount*1.5);
    g.threshold=g.ceiling=n==8?-1.5f:-1.f;
  }
  for(int j=0;j<4;j++)if(use(j+1))c.off[j]=false;
  modified();refresh();status=String(v.name)+"   /   "+v.detail;audition();
}
struct LibraryPanel:Component,ListBoxModel {
  Studio& ui;
  struct Item {String name;int id;File file;};
  std::vector<Item> items;
  ListBox list{"Mastering presets",this};
  TextButton actions[7];
  ToggleButton single{"Current module only"};
  String description{"Select a sound to audition immediately"};
  File folder=CrownStore::folder("Master"),selected;
  StringArray expanded{"General Purpose Mastering"};
  LibraryPanel(Studio& owner):ui(owner){
    setSize(730,404);addAndMakeVisible(list);list.setBounds(14,46,514,295);list.setRowHeight(26);
    list.setColour(ListBox::backgroundColourId,ui.ink);addAndMakeVisible(single);single.setBounds(330,9,200,30);
    for(int i=0;i<7;i++){
      auto& b=actions[i];addAndMakeVisible(b);b.setBounds(543,46+42*i,171,32);
      b.setButtonText(StringArray{"Save as","New folder","Rename","Update","Delete","Stop","Close"}[i]);
      b.onClick=[this,i]{command(i);};
    }
    rebuild();
  }
  void paint(Graphics& g)override{
    g.fillAll(KksTheme::workspace(Colour(0xff1c212b)));g.setColour(ui.gold);g.drawRect(getLocalBounds());g.setFont(Font(17.f,Font::bold));
    g.drawText("CROWN   /   MASTERING PRESETS",16,9,306,29,Justification::centredLeft);
    g.setFont(Font(15.f));g.drawFittedText(description,16,348,699,48,Justification::centredLeft,2);
  }
  void rebuild(){
    items.clear();
    for(int j=0;j<2;j++){
      String name=j?"Genre-Specific Mastering":"General Purpose Mastering";
      items.push_back({name,-1,{}});
      if(expanded.contains(name))for(int i=j?11:0;i<(j?26:11);i++)items.push_back({voices[i].name,i,{}});
    }
    auto base=CrownStore::folder("Master");
    auto group=[&](File dir,String name){
      items.push_back({name,-2,dir});
      if(expanded.contains(name)){
        auto files=dir.findChildFiles(File::findFiles,false,"*.kcp");files.sort();
        for(auto f:files)items.push_back({f.getFileNameWithoutExtension(),-3,f});
      }
    };
    group(base,"User Presets");
    auto folders=base.findChildFiles(File::findDirectories,false);folders.sort();
    for(auto dir:folders)if(!dir.isSymbolicLink())group(dir,"User / "+dir.getFileName());
    list.updateContent();list.repaint();repaint();
    for(int i=2;i<=4;i++)actions[i].setEnabled(selected.existsAsFile());
  }
  int getNumRows()override{return int(items.size());}
  void paintListBoxItem(int i,Graphics& g,int w,int h,bool active)override{
    if(i>=getNumRows())return;auto row=items[i];bool group=row.id==-1||row.id==-2;
    if(active)g.fillAll(Colour(0xff53442e));g.setColour(group?ui.gold:Colours::white);
    g.drawText((group?(expanded.contains(row.name)?"-    ":"+   "):"       ")+row.name,9,0,w-12,h,Justification::centredLeft);
  }
  void listBoxItemClicked(int i,const MouseEvent&)override{choose(i);}
  void returnKeyPressed(int i)override{choose(i);}
  void choose(int i){
    if(i<0||i>=getNumRows())return;auto row=items[i];selected=File();
    if(row.id>=0){ui.factoryVoice(row.id,single.getToggleState()?ui.module:-1);description=ui.status;}
    else if(row.id==-3){
      selected=row.file;folder=selected.getParentDirectory();
      if(ui.recallChain(selected)){ui.audition();description="User chain   /   "+row.name;}
      else description=ui.status;
    }else{
      if(expanded.contains(row.name))expanded.removeString(row.name);else expanded.add(row.name);
      if(row.id==-2){folder=row.file;description="Save destination   /   "+row.name;}
    }
    rebuild();
  }
  void command(int i){
    if(i==6){exitModalState(0);setVisible(false);return;}
    if(i==5){ui.action(8);return;}
    if(i==3){description=ui.storeChain("",selected)?"Preset updated":"Could not update";repaint();return;}
    if(i==4){
      AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Delete preset?",selected.getFileName(),"Delete","Cancel",this,
        ModalCallbackFunction::create([s=SafePointer<LibraryPanel>(this),file=selected](int ok){
          if(ok&&s){s->description=file.deleteFile()?"Preset deleted":"Could not delete";s->rebuild();}
        }));return;
    }
    CrownStore::ask(this,[s=SafePointer<LibraryPanel>(this),i](String name){
      name=File::createLegalFileName(name.trim()).substring(0,80);
      if(!s||name.isEmpty()||name=="."||name=="..")return;
      auto base=CrownStore::folder("Master");bool ok=false;
      if(i==1){auto dest=base.getChildFile(name);if(!dest.exists()&&dest.createDirectory().wasOk()){s->folder=dest;ok=true;}}
      else if(s->folder.createDirectory().wasOk()){
        auto dest=s->folder.getChildFile(name+".kcp");
        if(!dest.exists())ok=i==2?s->selected.moveFileTo(dest):s->ui.storeChain("",dest);
        if(ok)s->selected=dest;
      }
      if(ok)s->expanded.addIfNotAlreadyThere(s->folder==base?"User Presets":"User / "+s->folder.getFileName());
      s->description=ok?"Saved in "+s->folder.getFileName():"Name in use or folder unavailable";s->rebuild();
    });
  }
};
std::unique_ptr<LibraryPanel> libraryPanel;
void browseMaster(){
  libraryPanel=std::make_unique<LibraryPanel>(*this);addAndMakeVisible(*libraryPanel);
  libraryPanel->centreWithSize(730,404);libraryPanel->enterModalState(true);
}
