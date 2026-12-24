// Project diagnostics and portable media collection. All originals remain untouched.
void showDependencies(const Song& target){
  auto report=DependencyReport::inspect(target,[this](auto& d){return blocked(d);});
  auto* w=new AlertWindow("Project dependencies",report.failed()?"Resolve the errors before normal export.":"Dependency check complete.",MessageBoxIconType::NoIcon);
  w->addTextEditor("report",report.text(),"Report");
  if(auto* e=w->getTextEditor("report")){e->setMultiLine(true);e->setReadOnly(true);e->setScrollbarsShown(true);}
  w->addButton("Locate media",1);w->addButton("Retry plugins",2);w->addButton("Close",0);
  w->enterModalState(true,ModalCallbackFunction::create([p=SafePointer<Desk>(this)](int action){
    if(!p)return;
    if(action==1)p->locateProjectMedia();
    if(action==2){
      p->engine.suspend();
      for(auto& l:p->song.lanes)p->activate(l);
      Lane master;master.rack=p->song.masterSpace;p->activate(master);
      p->engine.resume();p->sync();p->showDependencies(p->song);
    }
  }),true);
}
void locateProjectMedia(){
  chooser=std::make_unique<FileChooser>("Search for missing media",sub("Projects"));
  chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,
    [p=SafePointer<Desk>(this)](const FileChooser& c){
      if(!p||!c.getResult().isDirectory())return;
      auto report=DependencyReport::inspect(p->song);
      std::map<String,std::vector<File>> files;
      for(auto f:c.getResult().findChildFiles(File::findFiles,true))
        if(f.hasFileExtension("wav;aif;aiff;flac;mp3;ogg;sf2;txt;kkmap"))
          files[f.getFileName().toLowerCase()].push_back(f);
      std::map<String,File> matches;
      for(auto& item:report.items)if(item.file!=File()&&!item.file.exists()&&
          item.file.hasFileExtension("wav;aif;aiff;flac;mp3;ogg;sf2;txt;kkmap")){
        auto it=files.find(item.file.getFileName().toLowerCase());
        if(it!=files.end()&&it->second.size()==1)matches[item.file.getFullPathName()]=it->second[0];
      }
      if(matches.empty()){p->message="No unique matching files found.";return;}
      String summary;
      for(auto& [old,f]:matches)summary<<old<<"\n  -> "<<f.getFullPathName()<<"\n";
      auto* w=new AlertWindow("Relink matching media",summary,MessageBoxIconType::NoIcon);
      w->addButton("Relink",1);w->addButton("Cancel",0);
      w->enterModalState(true,ModalCallbackFunction::create([p,matches](int ok){
        if(!p||!ok)return;
        p->remember();p->engine.suspend();int count=0;
        auto lookup=[&](String path){auto it=matches.find(path);return it==matches.end()?File():it->second;};
        for(auto& l:p->song.lanes){
          if(auto f=lookup(l.file.getFullPathName());f!=File()){
            Lane decoded;decoded.file=f;
            if(p->lib.read(decoded)){l.file=f;l.data=decoded.data;l.rate=decoded.rate;l.peaks=std::move(decoded.peaks);l.sourcePeak=decoded.sourcePeak;++count;}
          }
          if(auto f=lookup(l.printPath.getFullPathName());f!=File()){
            Lane decoded;decoded.file=f;if(p->lib.read(decoded)){l.printPath=f;l.printed=decoded.data;l.printRate=decoded.rate;++count;}
          }
          if(auto f=lookup(l.sound.sfPath);f!=File()){
            auto bank=Sound::openBank(f.getFullPathName());
            if(bank){l.sound.sfPath=f.getFullPathName();l.sound.external=bank;++count;}
          }
          if(auto f=lookup(l.sound.mapPath);f!=File()){
            auto bank=std::make_shared<StringBank>(false,f);
            if(!bank->missing&&!bank->regions.empty()){l.sound.mapPath=f.getFullPathName();l.sound.custom=bank;++count;}
          }
        }
        for(auto pat:p->song.patterns)for(auto ch:pat.getChildWithName("Channels"))
          for(auto key:{"path","layer"})if(auto f=lookup(ch[key].toString());f!=File()){
            ch.setProperty(key,f.getFullPathName(),nullptr);++count;
          }
        p->engine.resume();p->changed();p->sync();p->message=String(count)+" media references relinked.";
      }),true);
    });
}
static uint64 mediaHash(const File& f){
  FileInputStream in(f);uint64 h=1469598103934665603ull;char b[65536];
  while(in.openedOk()&&!in.isExhausted()){int n=in.read(b,sizeof b);if(n<=0)break;
    for(int i=0;i<n;++i){h^=uint8(b[i]);h*=1099511628211ull;}}
  return h;
}
static bool sameMedia(const File& a,const File& b){
  if(a.getSize()!=b.getSize())return false;
  FileInputStream x(a),y(b);if(!x.openedOk()||!y.openedOk())return false;
  char u[65536],v[65536];
  for(;;){int n=x.read(u,sizeof u),m=y.read(v,sizeof v);
    if(n!=m||std::memcmp(u,v,size_t(n))!=0)return false;if(n<=0)return true;}
}
void collectProject(){
  chooser=std::make_unique<FileChooser>("Save project with media in",sub("Projects"));
  chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,
    [p=SafePointer<Desk>(this)](const FileChooser& c){
      if(!p||!c.getResult().isDirectory())return;
      auto folder=c.getResult().getNonexistentChildFile(Export::safeName(p->song.title)+" Media","");
      if(folder.createDirectory().failed()){p->message="Cannot create collection folder.";return;}
      auto media=folder.getChildFile("Audio");if(media.createDirectory().failed()){p->message="Cannot create audio folder.";return;}
      Song copy=p->song;copy.patterns=p->song.patterns.createCopy();
      std::map<String,std::vector<File>> copied;String report;bool failed=false;
      auto collect=[&](File f)->File{
        if(f==File())return {};
        if(!f.existsAsFile()){report<<"Missing  "<<f.getFullPathName()<<"\n";failed=true;return f;}
        auto install=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory();
        if(f.isAChildOf(install)||f.getFullPathName().containsIgnoreCase("\\VST3\\")){
          report<<"External licensed content  "<<f.getFullPathName()<<"\n";return f;
        }
        auto key=String::toHexString(int64(mediaHash(f)))+"-"+String(f.getSize());
        for(auto& existing:copied[key])if(sameMedia(f,existing))return existing;
        auto dest=media.getNonexistentChildFile(Export::safeName(f.getFileNameWithoutExtension()),f.getFileExtension());
        if(!f.copyFileTo(dest)||!sameMedia(f,dest)){failed=true;report<<"Copy failed  "<<f.getFullPathName()<<"\n";return f;}
        copied[key].push_back(dest);return dest;
      };
      for(auto& l:copy.lanes){
        if(l.file!=File())l.file=collect(l.file);
        if(l.printPath!=File())l.printPath=collect(l.printPath);
        if(l.sound.sfPath.isNotEmpty())report<<"External SoundFont  "<<l.sound.sfPath<<"\n";
        if(l.sound.mapPath.isNotEmpty())report<<"External sample map  "<<l.sound.mapPath<<"\n";
        for(auto& fx:l.rack->slots)report<<"Plugin  "<<fx->desc.name<<"  "<<fx->desc.fileOrIdentifier<<"\n";
      }
      for(auto pat:copy.patterns)for(auto ch:pat.getChildWithName("Channels"))
        for(auto key:{"path","layer"}){auto path=ch[key].toString();
          if(File::isAbsolutePath(path))ch.setProperty(key,collect(File(path)).getFullPathName(),nullptr);}
      auto project=folder.getChildFile(Export::safeName(copy.title)+".kks");
      p->engine.suspend();bool saved=!failed&&p->lib.save(copy,project);p->engine.resume();
      if(saved){
        auto dependencies=DependencyReport::inspect(copy);
        folder.getChildFile("Dependencies.txt").replaceWithText(report+"\n"+dependencies.text());
        p->message="Collected project  /  "+project.getFullPathName();
      }else p->message="Collection incomplete. Original project kept. See "+folder.getFullPathName();
    });
}
