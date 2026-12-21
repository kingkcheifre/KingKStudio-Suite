if(auto phase=SystemStats::getEnvironmentVariable("KKS_STAGE226","");phase.isNotEmpty()){
 if(phase=="A"){
  u.install(false,{});test(u.beat.channels().getNumChildren()==4&&u.page==2,"factory drums");
  u.bw=288;u.windows[3].show();u.windows[0].hide();u.drawPage();
  auto tracks=u.beat.channels().createCopy();u.saveLayout(u.userWorkspace());
  auto saved=u.userWorkspace().loadFileAsString();
  u.applyWorkspace(false);test(u.windows[3].closed&&saved.isNotEmpty()&&saved==u.userWorkspace().loadFileAsString(),"factory retains user layout");
  u.applyWorkspace(true);
  test(u.bw==288&&!u.windows[3].closed&&u.windows[0].closed&&tracks.isEquivalentTo(u.beat.channels()),"active workspace preserves drums and visibility");
  u.startupType=2;u.preferWorkspace=true;test(u.writePreferences(),"preferences saved");
  u.install(false,{},1);test(!u.beat.channels().getNumChildren()&&u.page==2&&u.windows[3].closed&&u.startupType==2,"empty keeps startup preference");
  u.install(false,{},2);test(!u.beat.channels().getNumChildren()&&!u.windows[3].closed&&u.bw==288&&s.clips.empty(),"user layout content independent");
  u.userWorkspace().replaceWithText("<Workspace/>");u.applyWorkspace(true);
  test(u.windows[3].closed&&u.page==2,"invalid layout fallback");
  u.userWorkspace().deleteFile();u.applyWorkspace(true);test(u.windows[3].closed&&u.page==2,"missing layout fallback");
  u.userWorkspace().replaceWithText(saved);
  u.dirty=true;u.replace(false,{},0);
  Timer::callAfterDelay(250,[this,&u,failures,log]{
    auto* prompt=Component::getCurrentlyModalComponent();
    bool ok=prompt&&u.dirty&&!u.beat.channels().getNumChildren();
    log.appendText(String(ok?"PASS ":"FAIL ")+"unsaved confirmation before switching\n");
    if(prompt)prompt->exitModalState(0);
    setApplicationReturnValue(failures+int(!ok));quit();
  });return;
 }
 if(phase=="Restart"){
   test(u.startupType==2&&u.preferWorkspace&&u.bw==288&&!u.windows[3].closed&&!u.beat.channels().getNumChildren(),"startup persisted across process restart");
   u.startupType=0;u.preferWorkspace=false;u.writePreferences();
 }
 if(phase=="B"){
   u.install(false,{});u.pluginsPage=true;u.tree();
   int n=0;StringArray names;
   for(auto& row:u.entries)if(row.native>=0){n++;names.add(u.nativeList[row.native].name);}
   test(n==12,"installed native choices "+names.joinIntoString(","));
   test(u.entries.front().group=="Crown Instruments"&&names[0]=="Crown Guitar"&&names[3]=="KingKGuitar"&&names[7]=="Crown Engineer","category and instrument order");
   for(int master:{0,1}){
     PopupMenu m;u.nativeMenus(m,master);int count=0;bool allowed=true;
     for(PopupMenu::MenuItemIterator it(m,true);it.next();){
       int i=it.getItem().itemID-7000;if(i<0)continue;
       ++count;auto& p=u.nativeList[i];allowed&=!p.instrument&&(master||!p.suite());
     }
     test(allowed&&count==(master?8:6),"text menu "+String(master)+" effects "+String(count));
   }
   u.sortNative=1;auto rows=u.nativeEntries(1,{});test(!rows.empty()&&rows.front().native==6,"sort by name");
   u.sortNative=2;test(u.nativeEntries(1,"KingK Audio").size()==3,"manufacturer search");
   u.search.setText("Crown Master",false);u.tree();test(u.entries.size()>1&&u.entries[1].native==8,"filtered native search");u.search.clear();
   u.chosen=0;test(!u.loadNative(7,-1)&&s.lanes[0].rack->slots.empty(),"master only rejected");
   u.loadNative(10,-1);test(s.lanes[0].rack->slots.size()==1&&s.lanes[0].rack->slots[0]->space,"Crown Reverb load");
   u.closeEditors();u.pluginsPage=false;u.tree();test(!u.entries.empty()&&u.entries[0].factory==kks::patchCount-3,"Packs original view");
 }
 if(phase=="C"){
  u.install(false,{});u.pluginsPage=true;u.tree();u.bw=234;u.scroll=0;
  test(u.previewImages.empty(),"no eager loading");
  test(u.previewArrow(1,25,215)&&u.rowPixels(1)>23&&u.previewImages.size()==1,"lazy preview");
  int h=u.rowPixels(1);test(u.previewArrow(2,25,214+h)&&u.previews.size()==2,"independent previews");
  test(u.browserIndex(214+h)==2&&u.browserIndex(212+h)==1&&u.browserIndex(213+h+u.rowPixels(2))==3,"hit rows");
  u.bw=348;test(u.rowPixels(1)>h&&u.previewArrow(1,25,214)&&u.rowPixels(1)==23&&u.rowPixels(2)>23,"resize and collapse");
  u.showThumbnails=false;u.writePreferences();u.showThumbnails=true;u.readPreferences();
  test(!u.showThumbnails&&u.rowPixels(2)==23,"persistent disable");u.showThumbnails=true;u.writePreferences();
  for(int n=0;n<12;n++)test(u.previewImage(n).isValid(),u.nativeList[n].name);
 }
 if(phase=="D"){
   u.install(false,{});u.chosen=0;u.masterSelected=false;u.pluginsPage=true;u.browser=true;
   u.openView(1);u.windows[1].maximize();u.drawPage();u.search.setText("Crown Reverb",false);u.tree();
   auto mouse=[&](int x,int y,int start){auto t=Time::getCurrentTime();
     return MouseEvent(Desktop::getInstance().getMainMouseSource(),Point<float>(x,y),ModifierKeys(ModifierKeys::leftButtonModifier),
       1,0,0,0,0,&u,&u,t,Point<float>(start,y),t,1,x!=start);};
   u.mouseDown(mouse(75,220,75));test(u.draggingNative==10,"name source");
   u.keyPressed(KeyPress(KeyPress::escapeKey));test(u.draggingNative<0&&!u.dragging&&u.lane().rack->slots.empty(),"cancel drag");
   u.mouseDown(mouse(26,219,26));u.mouseDown(mouse(80,252,80));test(u.draggingNative==10,"thumbnail source");
   auto& body=u.windows[1].body;auto* b=body.findChildWithID("insert:0");
   auto pt=b?u.getLocalPoint(b,b->getLocalBounds().getCentre()):Point<int>();
   test(b&&u.nativeAt(10,pt).valid()&&!u.nativeAt(7,pt).valid(),"visible slot and master-only filter");
   auto strip=u.getLocalPoint(&body,Point<int>(u.strip*2+16,200));
   test(u.nativeAt(10,strip).channel==1,"strip target");
   test(!u.nativeAt(10,{3,12}).valid()&&!u.resolveNative(4,0).valid(),"invalid targets");
   u.mouseDrag(mouse(pt.x,pt.y,80));u.mouseUp(mouse(pt.x,pt.y,80));
   auto old=s.lanes[0].rack;test(old->slots.size()==1&&old->slots.front()->space,"thumbnail to insert");
   u.closeEditors();auto dest=u.resolveNative(11,0,0);
   test(u.resolveNative(11,0).row==1,"first free");
   test(!u.commitNative(11,dest,false)&&s.lanes[0].rack==old,"confirmation required");
   auto bad=kks::SpaceFX::describe(false);bad.name="Missing";bad.pluginFormatName="VST3";bad.fileOrIdentifier=dir.getChildFile("missing.vst3").getFullPathName();bad.uniqueId=1;
   test(!u.installEffect(0,bad,0)&&s.lanes[0].rack==old,"load failure intact");
   u.dropNative(11,dest);auto* prompt=Component::getCurrentlyModalComponent();
   test(prompt&&s.lanes[0].rack==old,"occupied dialog");if(prompt)prompt->exitModalState(0);
   test(u.commitNative(11,dest,true)&&s.lanes[0].rack->slots.size()==1&&s.lanes[0].rack->slots.front()->desc.name=="Crown Delay","replace confirmed");
   u.closeEditors();test(!u.commitNative(11,dest,true),"stale callback");
   auto master=u.resolveNative(10,-1);test(u.commitNative(10,master,false)&&s.rowIndex(master.row)>=0,"master strip");u.closeEditors();
   test(u.resolveNative(8,-1).valid()&&!u.resolveNative(8,1).valid(),"suite restrictions");
 }
 if(phase=="E"){
   auto file=kks::root().getChildFile("Hosted225.kks");
   if(!file.existsAsFile()){test(false,"provide Workflow225 Hosted.kks as Hosted225.kks");}
   else{
     u.install(false,file);
     int strings=0,hosted=0;
     for(auto& l:s.lanes){
       auto& cfg=l.sound;
       if((cfg.id==kks::patchCount-3||cfg.id==kks::patchCount-2)&&cfg.technique==4&&cfg.drop==2&&cfg.performance.values[0]==3)strings++;
       for(auto& fx:l.rack->slots)if(fx->crownStrings()&&fx->plugin&&fx->plugin->getParameters()[0]->getValue()>.999f)hosted++;
     }
     test(strings==2&&hosted==1,"v225 project original native and hosted states "+String(strings)+"/"+String(hosted));
   }
   u.install(false,{});u.rackPick(6,{},{});u.instrumentWindow.hide();u.syncRoll();
   u.toggle(u.writeNotes,true);u.recStart=0;auto ch=u.beat.active();int before=ch.getNumChildren();
   e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOn(1,42,uint8(96)));
   e.handleIncomingMidiMessage(nullptr,MidiMessage::noteOff(1,42));u.drainKeyboard();u.toggle(u.writeNotes,false);
   test(ch.getNumChildren()==before+1&&int(ch.getChild(before)["velocity"])==96,"record incoming MIDI");
   for(int key:{KeyPress::F5Key,KeyPress::F6Key,KeyPress::F7Key,KeyPress::F9Key})
     test(u.keyPressed(KeyPress(key)),"workspace shortcut "+String(key));
 }
 if(phase=="Browser"){
   auto shoot=[&](String name){
     auto im=u.createComponentSnapshot(u.getLocalBounds());
     FileOutputStream out(kks::root().getChildFile(name+".png"));out.setPosition(0);out.truncate();
     test(PNGImageFormat().writeImageToStream(im,out),name);
   };
   auto click=[&](int x,int y){
     auto t=Time::getCurrentTime();Point<float> pos(x,y);
     MouseEvent ev(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::leftButtonModifier),
       1,0,0,0,0,&u,&u,t,pos,t,1,false);
     u.mouseDown(ev);u.mouseUp(ev);
   };
   shoot("Categories");
   test(u.pluginsPage&&u.showThumbnails&&u.previews.isEmpty(),"default native view");
   int found=0;
   for(int i=0;i<int(u.entries.size());++i){
     int n=u.entries[i].native;if(n<0)continue;
     ++found;
     u.scroll=jmin(u.browserEnd(),jmax(0,i-2));
     int y=190+23*(i-u.scroll)+10;
     click(27,y);
     if(y+u.rowPixels(i)>u.getHeight()-79)u.scroll=jmin(i,u.browserEnd());
     test(u.previews.contains(n)&&u.rowPixels(i)>23,u.nativeList[n].name);
     shoot(u.nativeList[n].image);
     click(27,200+23*(i-u.scroll));
     test(u.previews.isEmpty(),"collapse");
   }
   test(found==12,"twelve native rows");
   u.scroll=0;click(24,138);test(!u.pluginsPage,"Packs header");
   click(u.bw-30,138);test(u.pluginsPage,"Plugins header");
 }
 setApplicationReturnValue(failures);quit();return;
}