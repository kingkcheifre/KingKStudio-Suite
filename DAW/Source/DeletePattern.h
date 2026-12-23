// Picker rows keep the same menu IDs, including keyboard selection.
struct PatternRow final : PopupMenu::CustomComponent {
  String title;bool active;
  std::shared_ptr<bool> secondary;
  PatternRow(String name,bool chosen,std::shared_ptr<bool> right)
    :CustomComponent(true),title(name),active(chosen),secondary(right){}
  void getIdealSize(int& w,int& h)override{w=jlimit(198,500,42+title.length()*9);h=27;}
  void paint(Graphics& g)override{
    auto& lf=getLookAndFeel();
    lf.drawPopupMenuItem(g,getLocalBounds(),false,true,isItemHighlighted(),active,false,title,{},nullptr,nullptr);
  }
  void mouseDown(const MouseEvent& e)override{*secondary=e.mods.isPopupMenu();}
};
bool canDeletePattern(ValueTree p){
  return p.isValid()&&p.getParent()==song.patterns&&p["id"].toString().isNotEmpty()&&
    !engine.playing&&!recording()&&!job&&!settings&&!(writer&&writer->isVisible())&&!roll.drag&&!beat.drag;
}
bool patternUsed(String id)const{
  for(auto& c:song.clips)if(c.pattern==id)return true;
  for(auto& l:song.lanes)if(l.pattern==id)return true;
  return false;
}
String deleteWarning(String id)const{
  String s="Are you sure you want to delete this pattern?\nThis action cannot be undone.";
  if(patternUsed(id))s+="\n\nAll instances of this pattern will be removed from the arrangement.";
  return s;
}
void finishDeletion(ValueTree p,bool confirmed){
  if(!confirmed||!canDeletePattern(p))return;
  auto id=p["id"].toString();
  bool current=beat.pattern==p;
  if(current){releaseKeys();roll.group.clear();roll.focus={};beat.group.clear();beat.focus={};}
  auto unlink=[&](Lane& l){
    if(l.pattern!=id)return;
    l.pattern.clear();
    if(!l.data&&l.file==File()){l.trim=l.start=0;l.printed.reset();}
  };
  // Strip deleted identities from arrangement snapshots as well as the live
  // project so unrelated Mixer and Playlist undo remains available.
  auto remove=[&](Song& s){
    auto source=s.patterns.getChildWithProperty("id",id);
    int index=s.patterns.indexOf(source);
    if(index>=0)s.patterns.removeChild(index,nullptr);
    std::erase_if(s.clips,[&](auto& c){return c.pattern==id;});
    for(auto& l:s.lanes)unlink(l);
    if(!s.patterns.getNumChildren()){
      ValueTree empty("Pattern");empty.setProperty("id",Uuid().toString(),nullptr);
      empty.setProperty("name","Pattern 1",nullptr);empty.setProperty("steps",16,nullptr);
      empty.appendChild(ValueTree("Channels"),nullptr);s.patterns.appendChild(empty,nullptr);
    }
    if(s.active==id||!s.patterns.getChildWithProperty("id",s.active).isValid())
      s.active=s.patterns.getChild(jlimit(0,s.patterns.getNumChildren()-1,index))["id"].toString();
  };
  remove(song);for(auto& state:past)remove(state);for(auto& state:future)remove(state);
  for(auto& l:cpAudio)unlink(l);
  std::erase_if(cpPatterns,[&](auto& c){return c.pattern==id;});
  if(placement.pattern==id)placement={};
  bank.undo.clearUndoHistory();
  selectedClip=dragClip=-1;picks.clear();
  if(current){
    blankAnchor=-1;auditionSteps=0;beat.choose(song.patterns.getChildWithProperty("id",song.active));bound=chosen;
    if(patternMode){engine.seek(0);returnPoint=0;paused=started=false;}
  }
  changed();
  songCursor=jmin(songCursor,song.end());
  if(!patternMode&&engine.cursor.load()>song.end())seekPosition(song.end());
  syncPosition();refreshPage();
}
void renameActivePattern(){
  auto p=beat.pattern;if(!p.isValid())return;
  auto* w=new AlertWindow("Rename pattern","",MessageBoxIconType::NoIcon);
  w->addTextEditor("name",p["name"].toString(),"Pattern name");
  w->addButton("Rename",1);w->addButton("Cancel",0);
  w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<Desk>(this),w,p](int ok) mutable {
    if(!s||!ok||p.getParent()!=s->song.patterns)return;
    auto name=w->getTextEditorContents("name").trim();if(name.isEmpty())return;
    s->remember();p.setProperty("name",name,nullptr);s->changed();s->refreshPage();
  }),true);
}
void patternContext(ValueTree p){
  if(!p.isValid())return;
  PopupMenu actions;actions.addItem(1,"Delete Pattern",canDeletePattern(p));
  menu(actions,[this,p](int){
    if(!canDeletePattern(p))return;
    auto options=MessageBoxOptions().withTitle("Delete Pattern?").withMessage(deleteWarning(p["id"].toString()))
      .withButton("Delete Pattern").withButton("Cancel").withAssociatedComponent(this);
    AlertWindow::showAsync(options,[w=SafePointer<Desk>(this),p](int result){
      if(w)w->finishDeletion(p,result==1);
    });
  });
}
void patternItems(PopupMenu& m,int base){
  auto right=std::make_shared<bool>(false);
  std::vector<ValueTree> rows;
  for(auto p:song.patterns){
    auto name=p["name"].toString();
    m.addCustomItem(base+int(rows.size()),std::make_unique<PatternRow>(name,p==beat.pattern,right),nullptr,name);
    rows.push_back(p);
  }
  PopupMenu automation;
  if(!collectProjectAudio().empty())m.addItem(30000,"Project Audio",true,projectAudioMode);
  for(int i=0;i<int(song.envelopes.size());++i)
    automation.addItem(40000+i,song.envelopes[i].name.isNotEmpty()?song.envelopes[i].name:"Automation "+String(i+1));
  if(!song.envelopes.empty())m.addSubMenu("Automation",automation);
  menu(m,[this,base,right,rows](int n){
    if(n>=40000){
      int i=n-40000;if(!isPositiveAndBelow(i,int(song.envelopes.size())))return;
      automationSource=i;audioSource.clear();selectedClip=-1;setTool(0);openView(0);return;
    }
    if(n==30000){showProjectAudio();return;}
    if(n>=base){
      if(!isPositiveAndBelow(n-base,int(rows.size())))return;
      auto p=rows[n-base];if(p.getParent()!=song.patterns)return;
      if(*right)patternContext(p);else activatePattern(p);
      return;
    }
    remember();
    ValueTree p;
    if(n==1)p=bank.addPattern("Pattern "+String(song.patterns.getNumChildren()+1));
    else{
      p=beat.pattern.createCopy();p.setProperty("id",Uuid().toString(),nullptr);
      p.setProperty("name",p["name"].toString()+" copy",nullptr);song.patterns.addChild(p,-1,nullptr);
    }
    activatePattern(p);changed();if(base==2)openView(2);
  });
}
