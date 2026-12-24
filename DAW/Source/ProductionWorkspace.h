// Included inside Desk. Source selection and processing are saved with each job.
struct RenderOptions final : Component, ListBoxModel {
  Desk& desk;
  Song source;
  ComboBox scope,range,format,rate,depth,normal,mode,tail,presets;
  ToggleButton inserts{"Mixer inserts"},sends{"Send effects"},buses{"Bus processing"},
    master{"Master processing"},faders{"Volume and pan"},dither{"Dither"},
    mono{"Mono output"},ceiling{"True-peak ceiling"},listen{"Monitor real-time mix"},wetDry{"Wet and dry versions"};
  TextEditor filename,destination,from,to,tailSeconds,target,ceilingValue;
  TextButton browse{"Browse"},all{"Select all"},none{"Deselect all"},go{"Export now"},
    cancel{"Close"},queue{"Add to queue"},manage{"Presets"},jobs{"Queue"},naming{"Naming"},previewButton{"Preview"};
  String prefix;
  bool includeProject=false,numberNames=false,subfolders=false,zip=false;
  ListBox list{"Sources",this};
  Label status;
  std::vector<ProductionPlan::Source> entries;
  std::vector<bool> checked,available;
  String issue;
  std::unique_ptr<FileChooser> picker;
  int editing=-1;
  const int rates[6]={44100,48000,88200,96000,176400,192000};
  RenderOptions(Desk& d,const Song* selection=nullptr,bool clickOnly=false):desk(d),source(selection?*selection:d.song){
    setSize(900,710);
    scope.addItemList({"Full mix","Mixer multitracks","Playlist tracks","Selected mixer channels",
      "Selected playlist tracks","Group and bus stems","FX and auxiliary returns",
      "Mastering premaster","Export Click Track as Audio Sample","Instrumental"},1);
    range.addItemList({"Entire song","Timeline selection","Loop region","Custom range"},1);
    format.addItemList({"WAV","FLAC"},1);
    for(auto r:rates)rate.addItem(String(r)+" Hz",rate.getNumItems()+1);
    depth.addItemList({"16-bit PCM","24-bit PCM","32-bit float"},1);
    normal.addItemList({"Off","Linked peak","Linked loudness"},1);
    mode.addItemList({"Offline","Real-time"},1);
    tail.addItemList({"None","Automatic (up to 10 s)","Custom"},1);
    presets.addItemList({"Standard Stereo Mix","High-Resolution Mix","Mastering Premaster",
      "Mixing Engineer Multitracks","Wet and Dry Multitracks","Group and Bus Stems",
      "Instrumental","Click Track","Real-Time Mix"},1);
    loadPresets();
    for(Component* c:std::initializer_list<Component*>{&scope,&range,&format,&rate,&depth,&normal,
      &mode,&tail,&presets,&inserts,&sends,&buses,&master,&faders,&dither,&mono,&ceiling,&listen,&wetDry,
      &filename,&destination,&from,&to,&tailSeconds,&target,&ceilingValue,&browse,&all,&none,
      &go,&cancel,&queue,&manage,&jobs,&naming,&previewButton,&list,&status})addAndMakeVisible(c);
    scope.setSelectedId(clickOnly?9:1);range.setSelectedId(selection?2:1);
    format.setSelectedId(1);rate.setSelectedId(2);depth.setSelectedId(2);
    normal.setSelectedId(1);mode.setSelectedId(1);tail.setSelectedId(1);presets.setSelectedId(1);
    for(auto* b:{&inserts,&sends,&buses,&master,&faders})b->setToggleState(true,dontSendNotification);
    filename.setText("Studio Mix",false);
    destination.setText(sub("Exports").getFullPathName(),false);
    from.setText(String(selection?source.inPoint:0.,6),false);
    to.setText(String(selection?source.outPoint:source.end(),6),false);
    tailSeconds.setText("3",false);target.setText("-14",false);ceilingValue.setText("-1",false);
    for(auto* c:{&scope,&range,&format,&rate,&depth,&normal,&mode,&tail})
      c->onChange=[this]{changed();};
    scope.onChange=[this]{rebuild();changed();};
    presets.onChange=[this]{applyPreset();};
    for(auto* e:{&filename,&destination,&from,&to,&tailSeconds,&target,&ceilingValue})
      e->onTextChange=[this]{changed();};
    for(auto* b:{&inserts,&sends,&buses,&master,&faders,&dither,&mono,&ceiling,&listen,&wetDry})
      b->onClick=[this]{changed();};
    all.onClick=[this]{for(size_t i=0;i<checked.size();++i)checked[i]=available[i];refreshList();changed();};
    none.onClick=[this]{std::fill(checked.begin(),checked.end(),false);refreshList();changed();};
    browse.onClick=[this]{
      picker=std::make_unique<FileChooser>("Export destination",File(destination.getText()));
      picker->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,
        [p=SafePointer<RenderOptions>(this)](const FileChooser& c){
          if(p&&c.getResult().isDirectory())p->destination.setText(c.getResult().getFullPathName());
        });
    };
    go.onClick=[this]{submit();};
    queue.onClick=[this]{if(auto j=settings()){
      if(isPositiveAndBelow(editing,int(desk.productionQueue.size()))){desk.productionQueue[editing]=*j;editing=-1;queue.setButtonText("Add to queue");}
      else desk.productionQueue.push_back(*j);changed();}};
    jobs.onClick=[this]{queueMenu();};manage.onClick=[this]{presetMenu();};
    naming.onClick=[this]{namingOptions();};
    previewButton.onClick=[this]{
      if(auto j=settings()){
        String text;
        for(auto& s:j->plan.sources)text<<(j->plan.subfolders&&s.folder.isNotEmpty()?s.folder+"/":String())<<
          s.name<<(j->plan.flac?".flac":".wav")<<"\n";
        if(j->plan.zip)text<<"\nZIP archive included";
        AlertWindow::showAsync(MessageBoxOptions().withTitle("Output filenames").withMessage(text).withButton("Close"),nullptr);
      }
    };
    cancel.onClick=[this]{exitDialog();};
    rebuild();changed();
  }
  void submit(){if(auto j=settings()){
      if(isPositiveAndBelow(editing,int(desk.productionQueue.size())))desk.productionQueue.erase(desk.productionQueue.begin()+editing);
      desk.productionQueue.push_back(*j);exitDialog();desk.runProductionQueue();}}
  void exitDialog(){if(auto* d=findParentComponentOfClass<DialogWindow>())d->exitModalState(0);}
  String rowName(int row)const{
    auto it=source.playlist.find(row);
    return it!=source.playlist.end()&&it->second.name.isNotEmpty()?it->second.name:"Playlist "+String(row+1);
  }
  void rebuild(){
    entries.clear();checked.clear();available.clear();issue.clear();
    auto add=[&](int id,String name,std::vector<int> channels={},bool valid=true,bool selected=true){
      entries.push_back({id,name,std::move(channels)});available.push_back(valid);checked.push_back(valid&&selected);
    };
    int s=scope.getSelectedId();
    if(s==1||s==8||s==9)add(s==1?-1:s==8?-2:-3,s==1?"Stereo mix":s==8?"Mastering premaster":"Click track");
    else if(s==2||s==4||s==6||s==7||s==10){
      for(int i=0;i<int(source.lanes.size());++i){
        auto& l=source.lanes[i];
        if(l.kind=="strip"||l.hiddenInstrument&&l.rack->slots.empty())continue;
        if(s==6&&l.kind!="bus")continue;
        if(s==7&&l.kind!="return")continue;
        bool selected=s==4?i==desk.chosen:s!=10;
        add(i,l.name,{},true,selected);
      }
      if(s==10)issue="Select vocal channels to exclude from the mix.";
    }else if(s==3||s==5){
      std::map<int,std::set<int>> rows;
      std::map<int,std::set<int>> owners;
      std::set<int> invalid;
      for(int i=0;i<int(source.lanes.size());++i){
        auto& l=source.lanes[i];
        if(l.playlistRow>=0&&(l.data||l.printed||l.pattern.isNotEmpty())){
          rows[l.playlistRow].insert(i);owners[i].insert(l.playlistRow);
        }
      }
      for(auto& clip:source.clips){
        auto pat=source.patterns.getChildWithProperty("id",clip.pattern);
        for(auto ch:pat.getChildWithName("Channels")){
          if(bool(ch["mute"])||isLayer(ch))continue;
          String dest=clip.output.isNotEmpty()?clip.output:ch["instrument"].toString();
          int ix=-1;
          for(int i=0;i<int(source.lanes.size());++i)if(source.lanes[i].rack->id==dest){ix=i;break;}
          if(ix<0||ch["path"].toString().isNotEmpty()){invalid.insert(clip.track);continue;}
          rows[clip.track].insert(ix);owners[ix].insert(clip.track);
        }
      }
      for(auto& [row,channels]:rows){
        bool valid=!invalid.count(row);
        for(int c:channels)if(owners[c].size()!=1)valid=false;
        bool selected=s==3;
        if(s==5)for(auto& p:desk.picks)selected|=p.row==row;
        add(*channels.begin(),rowName(row),{channels.begin(),channels.end()},valid,selected);
      }
      if(!invalid.empty())issue="Some playlist rows share a sound source or use direct sample patterns and cannot be separated at the mixer tap.";
      for(bool valid:available)if(!valid)issue="Some rows share a mixer source and cannot be separated without changing the performance.";
    }
    list.updateContent();list.repaint();
  }
  int getNumRows()override{return int(entries.size());}
  void paintListBoxItem(int row,Graphics& g,int w,int h,bool selected)override{
    if(!isPositiveAndBelow(row,int(entries.size())))return;
    if(selected){g.setColour(ink.withAlpha(.08f));g.fillAll();}
    g.setColour(available[row]?ink:dim);
    g.drawRect(8,7,15,15,1);
    if(checked[row]){g.setColour(desk.skin.accent);g.fillRect(11,10,9,9);}
    g.setColour(available[row]?ink:dim);
    g.drawFittedText(entries[row].name+(available[row]?"":"  (shared source)"),31,0,w-35,h,Justification::centredLeft,1);
  }
  void listBoxItemClicked(int row,const MouseEvent&)override{
    if(isPositiveAndBelow(row,int(checked.size()))&&available[row]){
      checked[row]=!checked[row];list.repaint();changed();
    }
  }
  void refreshList(){list.repaint();}
  void paint(Graphics& g)override{
    Suite::Style::finish(g,getLocalBounds().toFloat(),panel,6);
    g.setColour(ink);
    auto label=[&](String text,Component& c){g.drawText(text,c.getX(),c.getY()-19,c.getWidth(),18,Justification::centredLeft);};
    label("Export preset",presets);label("Source and scope",scope);label("Timeline range",range);
    label("Format",format);label("Sample rate",rate);label("Bit depth",depth);
    label("Rendering",mode);label("Effect tail",tail);label("Normalization",normal);
    label("Target (dB / LUFS)",target);label("Ceiling (dBTP)",ceilingValue);
    label("Start (seconds)",from);label("End (seconds)",to);label("Tail seconds",tailSeconds);
    label("Filename",filename);label("Destination parent folder",destination);
  }
  void resized()override{
    int margin=18,gap=14,mid=getWidth()/2, left=mid-margin-gap/2, right=mid+gap/2;
    auto place=[](Component& c,int x,int y,int w,int h=27){c.setBounds(x,y,w,h);};
    place(presets,margin,30,left-105);place(manage,margin+left-98,30,98);
    place(scope,margin,91,left);place(range,margin,152,left);
    int half=(left-8)/2;
    place(from,margin,213,half);place(to,margin+half+8,213,half);
    place(list,margin,256,left,jmax(75,getHeight()-380));
    int by=getHeight()-113;
    place(all,margin,by,half);place(none,margin+half+8,by,half);
    int rw=getWidth()-margin-right, a=(rw-12)/3;
    place(format,right,30,a);place(rate,right+a+6,30,a);place(depth,right+2*a+12,30,rw-2*a-12);
    place(mode,right,91,half);place(tail,right+half+8,91,rw-half-8);
    place(listen,right,146,half);
    place(tailSeconds,right+half+8,146,rw-half-8);
    place(normal,right,202,half);place(target,right+half+8,202,rw-half-8);
    int y=242;
    for(auto* b:{&inserts,&sends,&buses,&master,&faders,&dither,&mono,&ceiling}){
      int i=int(std::find(std::begin(flags),std::end(flags),b)-std::begin(flags));
      place(*b,right+(i%2)*(half+8),y+(i/2)*29,half,26);
    }
    place(ceilingValue,right+half+8,373,rw-half-8);
    place(wetDry,right,405,rw);
    place(filename,right,465,rw);place(destination,right,521,rw-85);place(browse,right+rw-78,521,78);
    place(status,margin,getHeight()-79,getWidth()-2*margin,32);
    int bottom=getHeight()-39;
    place(jobs,margin,bottom,70,30);place(queue,margin+76,bottom,110,30);
    place(naming,margin+192,bottom,76,30);place(previewButton,margin+274,bottom,76,30);
    place(cancel,getWidth()-260,bottom,105,30);place(go,getWidth()-145,bottom,127,30);
  }
  ToggleButton* flags[8]={&inserts,&sends,&buses,&master,&faders,&dither,&mono,&ceiling};
  void changed(){
    if(format.getSelectedId()==2){depth.setItemEnabled(3,false);if(depth.getSelectedId()==3)depth.setSelectedId(2,dontSendNotification);}
    else depth.setItemEnabled(3,true);
    dither.setEnabled(depth.getSelectedId()!=3);
    bool custom=range.getSelectedId()==4;
    from.setEnabled(custom);to.setEnabled(custom);
    tailSeconds.setEnabled(tail.getSelectedId()==3);
    listen.setEnabled(mode.getSelectedId()==2);
    int s=scope.getSelectedId();wetDry.setEnabled(s>=2&&s<=7);
    target.setEnabled(normal.getSelectedId()!=1);ceilingValue.setEnabled(ceiling.getToggleState());
    double a=0,b=source.end();
    if(range.getSelectedId()==2||range.getSelectedId()==3){a=source.inPoint;b=source.outPoint;}
    if(custom){a=from.getText().getDoubleValue();b=to.getText().getDoubleValue();}
    int count=0;String preview;
    for(size_t i=0;i<checked.size();++i)if(checked[i]){++count;if(preview.isEmpty())preview=entries[i].name;}
    String error;
    if(!count)error="Select at least one source.";
    else if(scope.getSelectedId()==10&&count==0)error="Select vocal channels to exclude.";
    else if(b<=a||a<0||b>source.end()+1.e-6)error="Choose a valid timeline range.";
    else if(Export::safeName(filename.getText()).isEmpty())error="Enter a valid filename.";
    else if(!File::isAbsolutePath(destination.getText()))error="Choose an absolute destination folder.";
    else if(listen.isEnabled()&&listen.getToggleState()&&
      (!desk.engine.devices.getCurrentAudioDevice()||std::abs(desk.engine.sr-rates[jmax(0,rate.getSelectedId()-1)])>1))
      error="Monitoring requires an active device at the export sample rate.";
    else if(tail.getSelectedId()==3&&(tailSeconds.getText().getDoubleValue()<0||tailSeconds.getText().getDoubleValue()>120))error="Tail must be 0–120 seconds.";
    if(scope.getSelectedId()==10&&count==0)error="Select vocal channels to exclude.";
    status.setText(error.isNotEmpty()?error:String(count)+" selected  /  "+
      String(count*(wetDry.isEnabled()&&wetDry.getToggleState()?2:1))+" output files  /  "+preview+
      "  /  "+String(b-a,2)+" s"+(issue.isNotEmpty()?"  /  "+issue:""),dontSendNotification);
    go.setEnabled(error.isEmpty());queue.setEnabled(error.isEmpty());repaint();
  }
  std::optional<ProductionJobSettings> settings(){
    changed();if(!go.isEnabled())return {};
    ProductionJobSettings j;j.source=source;j.parent=File(destination.getText());
    j.scope=scope.getSelectedId();j.range=range.getSelectedId();j.tailMode=tail.getSelectedId();j.checked=checked;
    j.name=Export::safeName(filename.getText());j.rate=rates[jmax(0,rate.getSelectedId()-1)];
    j.bits=depth.getSelectedId()==1?16:depth.getSelectedId()==2?24:32;
    auto& p=j.plan;p.enabled=true;p.flac=format.getSelectedId()==2;p.realtime=mode.getSelectedId()==2;
    p.inserts=inserts.getToggleState();p.sends=sends.getToggleState();p.buses=buses.getToggleState();
    p.master=master.getToggleState();p.faders=faders.getToggleState();p.dither=dither.getToggleState()&&j.bits<32;
    p.mono=mono.getToggleState();p.ceiling=ceiling.getToggleState();p.normalization=normal.getSelectedId()-1;
    p.monitor=listen.isEnabled()&&listen.getToggleState();
    p.wetDry=wetDry.isEnabled()&&wetDry.getToggleState();
    p.prefix=prefix;p.includeProject=includeProject;p.numberNames=numberNames;p.subfolders=subfolders;p.zip=zip;
    p.targetPeak=float(jlimit(-24.,0.,target.getText().getDoubleValue()));
    p.targetLufs=float(jlimit(-36.,-5.,target.getText().getDoubleValue()));
    p.ceilingDb=float(jlimit(-12.,0.,ceilingValue.getText().getDoubleValue()));p.clickLevel=desk.engine.clickLevel.load();
    j.begin=range.getSelectedId()==1?0:range.getSelectedId()==4?from.getText().getDoubleValue():source.inPoint;
    j.end=range.getSelectedId()==1?source.end():range.getSelectedId()==4?to.getText().getDoubleValue():source.outPoint;
    p.autoTail=tail.getSelectedId()==2;
    j.tail=tail.getSelectedId()==1?0:tail.getSelectedId()==2?10:tailSeconds.getText().getDoubleValue();
    auto makeName=[&](String name,int i){
      String n=prefix.isNotEmpty()?prefix+" - ":String();
      if(includeProject)n+=source.title+" - ";
      if(numberNames)n+=String(i+1).paddedLeft('0',2)+" ";
      return Export::safeName(n+name);
    };
    if(scope.getSelectedId()==10){
      for(size_t i=0;i<checked.size();++i)if(checked[i])j.source.lanes[entries[i].channel].mute=true;
      p.sources.push_back({-1,makeName(j.name,0),{},false,"Mixes"});
    }else for(size_t i=0;i<checked.size();++i)if(checked[i]){
      auto s=entries[i];auto scopeId=scope.getSelectedId();
      s.folder=scopeId==6?"Buses":scopeId==7?"FX Returns":scopeId==9?"Click":
               scopeId==2||scopeId==3||scopeId==4||scopeId==5?"Multitracks":"Mixes";
      s.name=makeName(checked.size()==1?j.name:j.name+" - "+s.name,int(i));
      if(p.wetDry){auto dry=s;dry.dry=true;dry.name+=" - Dry";s.name+=" - Wet";p.sources.push_back(std::move(dry));}
      p.sources.push_back(std::move(s));
    }
    return j;
  }
  void namingOptions(){
    struct Naming final:Component{
      SafePointer<RenderOptions> owner;
      TextEditor prefix;
      ToggleButton project{"Include project name"},numbers{"Include source number"},
        folders{"Organize into subfolders"},zip{"Also create ZIP archive"};
      TextButton save{"Apply"},close{"Cancel"};
      Label label;
      explicit Naming(RenderOptions& p):owner(&p){
        label.setText("Filename prefix",dontSendNotification);addAndMakeVisible(label);
        prefix.setText(p.prefix);project.setToggleState(p.includeProject,dontSendNotification);
        numbers.setToggleState(p.numberNames,dontSendNotification);folders.setToggleState(p.subfolders,dontSendNotification);
        zip.setToggleState(p.zip,dontSendNotification);
        for(Component* c:std::initializer_list<Component*>{&prefix,&project,&numbers,&folders,&zip,&save,&close})addAndMakeVisible(c);
        save.onClick=[this]{if(owner){owner->prefix=prefix.getText().trim();owner->includeProject=project.getToggleState();
          owner->numberNames=numbers.getToggleState();owner->subfolders=folders.getToggleState();owner->zip=zip.getToggleState();owner->changed();}
          if(auto* d=findParentComponentOfClass<DialogWindow>())d->exitModalState(0);};
        close.onClick=[this]{if(auto* d=findParentComponentOfClass<DialogWindow>())d->exitModalState(0);};
        setSize(340,245);
      }
      void resized()override{
        label.setBounds(14,8,300,20);prefix.setBounds(14,29,310,26);
        Component* toggles[]={&project,&numbers,&folders,&zip};
        for(int i=0;i<4;i++)toggles[i]->setBounds(14,61+i*27,300,25);
        close.setBounds(143,205,85,28);save.setBounds(235,205,89,28);
      }
    };
    DialogWindow::LaunchOptions o;o.dialogTitle="File naming";o.dialogBackgroundColour=panel;
    o.content.setOwned(new Naming(*this));o.componentToCentreAround=this;o.launchAsync();
  }
  void applyPreset(){
    int id=presets.getSelectedId();
    if(custom.count(id)){
      if(auto x=parseXML(custom[id])){
        ComboBox* boxes[]={&scope,&range,&format,&rate,&depth,&normal,&mode,&tail};
        for(int i=0;i<8;++i)boxes[i]->setSelectedId(x->getIntAttribute("c"+String(i),1),dontSendNotification);
        for(int i=0;i<8;++i)flags[i]->setToggleState(x->getBoolAttribute("b"+String(i),i<5),dontSendNotification);
        target.setText(x->getStringAttribute("target","-14"),false);
        ceilingValue.setText(x->getStringAttribute("ceiling","-1"),false);
        tailSeconds.setText(x->getStringAttribute("tail","3"),false);
        wetDry.setToggleState(x->getBoolAttribute("wetDry",false),dontSendNotification);
        listen.setToggleState(x->getBoolAttribute("monitor",false),dontSendNotification);
        prefix=x->getStringAttribute("prefix");includeProject=x->getBoolAttribute("project",false);
        numberNames=x->getBoolAttribute("numbers",false);subfolders=x->getBoolAttribute("folders",false);
        zip=x->getBoolAttribute("zip",false);
        rebuild();changed();
      }return;
    }
    if(id<1||id>9)return;
    // Scope IDs are mix=1, mixer=2, playlist=3, selected mixer=4, selected playlist=5,
    // buses=6, returns=7, premaster=8, click=9, instrumental=10.
    scope.setSelectedId(id==3?8:id==4||id==5?2:id==6?6:id==7?10:id==8?9:1,dontSendNotification);
    rate.setSelectedId(id==2?4:2,dontSendNotification);depth.setSelectedId(id==2?3:2,dontSendNotification);
    format.setSelectedId(1,dontSendNotification);mode.setSelectedId(id==9?2:1,dontSendNotification);
    normal.setSelectedId(1,dontSendNotification);tail.setSelectedId(1,dontSendNotification);
    listen.setToggleState(false,dontSendNotification);
    wetDry.setToggleState(id==5,dontSendNotification);
    master.setToggleState(id!=3,dontSendNotification);
    for(auto* b:{&inserts,&sends,&buses,&faders})b->setToggleState(true,dontSendNotification);
    rebuild();changed();
  }
  void loadPresets(){
    auto dir=sub("Export Presets");dir.createDirectory();
    int id=20;
    for(auto f:dir.findChildFiles(File::findFiles,false,"*.xml"))
      if(auto x=parseXML(f)){presets.addItem(x->getStringAttribute("name",f.getFileNameWithoutExtension()),id);custom[id++]=f;}
  }
  std::map<int,File> custom;
  void presetMenu(){
    PopupMenu m;m.addItem(1,"Save current settings");m.addItem(2,"Rename selected",custom.count(presets.getSelectedId())>0);
    m.addItem(3,"Update selected",custom.count(presets.getSelectedId())>0);
    m.addItem(4,"Delete selected",custom.count(presets.getSelectedId())>0);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&manage),[p=SafePointer<RenderOptions>(this)](int n){
      if(!p||!n)return;
      if(n==3){p->savePreset(p->custom[p->presets.getSelectedId()],{});return;}
      if(n==4){auto f=p->custom[p->presets.getSelectedId()];f.deleteFile();p->reloadPresets();return;}
      auto* w=new AlertWindow("Export preset","Enter a preset name.",MessageBoxIconType::NoIcon);
      w->addTextEditor("name",n==2?p->presets.getText():String(),"Name");w->addButton("Save",1);w->addButton("Cancel",0);
      w->enterModalState(true,ModalCallbackFunction::create([p,w,n](int ok){
        if(!p||!ok)return;
        auto name=Export::safeName(w->getTextEditorContents("name"));
        if(name.isEmpty())return;
        auto f=sub("Export Presets").getChildFile(name+".xml");
        if(f.existsAsFile())return;
        auto old=n==2?p->custom[p->presets.getSelectedId()]:File();
        if(n==2&&old.existsAsFile()){if(old.moveFileTo(f)){auto x=parseXML(f);if(x){x->setAttribute("name",name);x->writeTo(f);}}}
        else p->savePreset(f,name);
        p->reloadPresets();
      }),true);
    });
  }
  void savePreset(File f,String name){
    if(f==File())return;
    XmlElement x("ExportPreset");x.setAttribute("name",name.isEmpty()?f.getFileNameWithoutExtension():name);
    for(auto* c:{&scope,&range,&format,&rate,&depth,&normal,&mode,&tail})x.setAttribute("c"+String(c==&scope?0:c==&range?1:c==&format?2:c==&rate?3:c==&depth?4:c==&normal?5:c==&mode?6:7),c->getSelectedId());
    for(int i=0;i<8;++i)x.setAttribute("b"+String(i),flags[i]->getToggleState());
    x.setAttribute("target",target.getText());x.setAttribute("ceiling",ceilingValue.getText());x.setAttribute("tail",tailSeconds.getText());
    x.setAttribute("wetDry",wetDry.getToggleState());x.setAttribute("monitor",listen.getToggleState());
    x.setAttribute("prefix",prefix);x.setAttribute("project",includeProject);x.setAttribute("numbers",numberNames);
    x.setAttribute("folders",subfolders);x.setAttribute("zip",zip);
    x.writeTo(f);
  }
  void reloadPresets(){
    presets.clear(dontSendNotification);
    presets.addItemList({"Standard Stereo Mix","High-Resolution Mix","Mastering Premaster",
      "Mixing Engineer Multitracks","Wet and Dry Multitracks","Group and Bus Stems",
      "Instrumental","Click Track","Real-Time Mix"},1);
    custom.clear();loadPresets();presets.setSelectedId(1,dontSendNotification);
  }
  void queueMenu(){
    PopupMenu m;
    for(int i=0;i<int(desk.productionQueue.size());++i){
      PopupMenu item;item.addItem(100+i*4,"Edit");item.addItem(101+i*4,"Move up",i>0);
      item.addItem(102+i*4,"Move down",i+1<int(desk.productionQueue.size()));item.addItem(103+i*4,"Remove");
      m.addSubMenu(desk.productionQueue[i].name,item,true);
    }
    m.addSeparator();m.addItem(1,"Run queued jobs",!desk.productionQueue.empty());
    m.addItem(4,"Clear queue",!desk.productionQueue.empty());
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&jobs),[p=SafePointer<RenderOptions>(this)](int n){
      if(!p)return;auto& q=p->desk.productionQueue;
      if(n==1){p->exitDialog();p->desk.runProductionQueue();}
      else if(n==4)q.clear();
      else if(n>=100){
        int i=(n-100)/4,action=(n-100)%4;
        if(!isPositiveAndBelow(i,int(q.size())))return;
        if(action==1&&i>0)std::swap(q[i],q[i-1]);
        else if(action==2&&i+1<int(q.size()))std::swap(q[i],q[i+1]);
        else if(action==3){q.erase(q.begin()+i);p->editing=-1;p->queue.setButtonText("Add to queue");}
        else if(action==0)p->restoreJob(q[i],i);
      }
    });
  }
  void restoreJob(const ProductionJobSettings& j,int index){
    editing=index;source=j.source;filename.setText(j.name,false);destination.setText(j.parent.getFullPathName(),false);
    scope.setSelectedId(j.scope,dontSendNotification);range.setSelectedId(j.range,dontSendNotification);
    format.setSelectedId(j.plan.flac?2:1,dontSendNotification);
    rate.setSelectedId(int(std::find(std::begin(rates),std::end(rates),j.rate)-std::begin(rates))+1,dontSendNotification);
    depth.setSelectedId(j.bits==16?1:j.bits==24?2:3,dontSendNotification);
    normal.setSelectedId(j.plan.normalization+1,dontSendNotification);mode.setSelectedId(j.plan.realtime?2:1,dontSendNotification);
    tail.setSelectedId(j.tailMode,dontSendNotification);
    listen.setToggleState(j.plan.monitor,dontSendNotification);
    wetDry.setToggleState(j.plan.wetDry,dontSendNotification);
    prefix=j.plan.prefix;includeProject=j.plan.includeProject;numberNames=j.plan.numberNames;
    subfolders=j.plan.subfolders;zip=j.plan.zip;
    bool values[]={j.plan.inserts,j.plan.sends,j.plan.buses,j.plan.master,j.plan.faders,j.plan.dither,j.plan.mono,j.plan.ceiling};
    for(int i=0;i<8;i++)flags[i]->setToggleState(values[i],dontSendNotification);
    target.setText(String(j.plan.normalization==1?j.plan.targetPeak:j.plan.targetLufs),false);
    ceilingValue.setText(String(j.plan.ceilingDb),false);tailSeconds.setText(String(j.tail),false);
    from.setText(String(j.begin,6),false);to.setText(String(j.end,6),false);
    rebuild();if(checked.size()==j.checked.size())checked=j.checked;
    queue.setButtonText("Update job");refreshList();changed();
  }
};
