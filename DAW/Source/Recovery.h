// Recovery snapshots are separate from the primary project.
struct RecoveryWrite final:Thread{
  File target;
  std::unique_ptr<XmlElement> state;
  bool ok=false;
  RecoveryWrite(File f,std::unique_ptr<XmlElement> data):Thread("Project recovery"),target(f),state(std::move(data)){}
  ~RecoveryWrite()override{waitForThreadToExit(-1);}
  void run()override{
    if(target.getParentDirectory().createDirectory().failed()||target.exists())return;
    TemporaryFile file(target);
    if(!state->writeTo(file.getFile()))return;
    auto check=parseXML(file.getFile());
    if(!check||!check->hasTagName("KINGK_SESSION")||!check->isEquivalentTo(state.get(),false))return;
    ok=file.overwriteTargetFileWithTemporary();
  }
};
std::unique_ptr<RecoveryWrite> recovery;
String unsavedId=Uuid().toString(), recoveryRun=Uuid().toString();
uint32 autosaved=Time::getMillisecondCounter();
static int readInterval(){
  auto f=root().getChildFile("autosave-minutes.txt");
  if(!f.existsAsFile())return 5;
  int n=f.loadFileAsString().getIntValue();
 return n>=0&&n<=1440?n:5;
}
int autosaveMinutes=readInterval();
int recoveryRetention=10;
bool recoveryStarted=false;
String previousRecoveryRun;
File recoveryFolder()const{
  auto path=root().getChildFile("recovery-location.txt").loadFileAsString().trim();
  return File::isAbsolutePath(path)?File(path):sub("Recovery");
}
File recoveryMarker()const{return root().getChildFile("recovery-active.xml");}
void startRecovery(){
  if(recoveryStarted||!hardware||suiteProbe)return;
  recoveryStarted=true;
  auto marker=recoveryMarker();
  if(auto x=parseXML(marker))previousRecoveryRun=x->getStringAttribute("run");
  XmlElement x("RecoveryActive");x.setAttribute("run",recoveryRun);
  marker.getParentDirectory().createDirectory();x.writeTo(marker);
  recoveryRetention=jlimit(1,100,root().getChildFile("recovery-retention.txt").loadFileAsString().getIntValue());
  if(recoveryRetention==1&&!root().getChildFile("recovery-retention.txt").existsAsFile())recoveryRetention=10;
 if(previousRecoveryRun.isNotEmpty()&&!recoveryFiles(previousRecoveryRun).isEmpty())
   MessageManager::callAsync([p=SafePointer<Desk>(this)]{if(p) p->showRecovery(p->previousRecoveryRun);});
}
void stopRecovery(){
  if(recovery){recovery->waitForThreadToExit(-1);recovery.reset();}
  if(!recoveryStarted)return;
  if(auto x=parseXML(recoveryMarker()))if(x->getStringAttribute("run")==recoveryRun)recoveryMarker().deleteFile();
}
File recoveryTarget(){
  auto name=Export::safeName(song.title);
  return recoveryFolder().getChildFile("AUTOSV_"+name+"-"+unsavedId+"-"+String(Time::currentTimeMillis())+".kks");
}
Array<File> recoveryFiles(String run={})const{
  Array<File> files;
  for(auto f:recoveryFolder().findChildFiles(File::findFiles,false,"AUTOSV_*.kks")){
    auto x=parseXML(f);
    auto dismissed=StringArray::fromLines(root().getChildFile("recovery-dismissed.txt").loadFileAsString());
    if(!dismissed.contains(f.getFullPathName())&&x&&x->hasTagName("KINGK_SESSION")&&x->getStringAttribute("recoverySession").isNotEmpty()&&
       (run.isEmpty()||x->getStringAttribute("recoveryRun")==run))files.add(f);
  }
  std::sort(files.begin(),files.end(),[](const File& a,const File& b){return a.getLastModificationTime()>b.getLastModificationTime();});
  return files;
}
void pruneRecovery(){
  std::map<String,int> count;
  for(auto f:recoveryFiles()){
    auto x=parseXML(f);if(!x)continue;
    auto id=x->getStringAttribute("recoverySession");
    if(id.isNotEmpty()&&++count[id]>recoveryRetention)f.deleteFile();
  }
}
void recoverFile(File file){
  auto perform=[p=SafePointer<Desk>(this),file]{
    if(!p)return;
    p->install(false,file);
    if(p->session==file){p->session=File();p->dirty=true;p->message="Recovered project. Save to a new location.";}
  };
  if(!dirty){perform();return;}
  AlertWindow::showAsync(MessageBoxOptions().withTitle("Recover project")
    .withMessage("Replace the current unsaved arrangement?").withButton("Recover").withButton("Cancel"),
    [perform](int n){if(n==1)perform();});
}
void showRecovery(String run={}){
  auto files=recoveryFiles(run);
  PopupMenu m;
  if(files.isEmpty())m.addItem(1,"No recovery snapshots",false);
  for(int i=0;i<files.size();++i){
    auto x=parseXML(files[i]);String title=x?x->getStringAttribute("title","Untitled"):"Untitled";
    PopupMenu sub;sub.addItem(10+i*3,"Recover");sub.addItem(11+i*3,"Inspect");sub.addItem(12+i*3,"Dismiss");
    m.addSubMenu(title+"  /  "+files[i].getLastModificationTime().formatted("%Y-%m-%d %H:%M:%S"),sub);
  }
  m.addSeparator();m.addItem(2,"Backup settings");
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[p=SafePointer<Desk>(this),files](int n){
    if(!p)return;if(n==2){p->backupSettings();return;}
    if(n<10)return;int i=(n-10)/3,action=(n-10)%3;if(!isPositiveAndBelow(i,files.size()))return;
    if(action==0)p->recoverFile(files[i]);
    if(action==1){
      Song s;if(p->lib.load(files[i],s))p->showDependencies(s);
      else p->message="Recovery snapshot could not be read.";
    }
    if(action==2){
      // Dismissal hides the snapshot from this run without deleting project data.
      auto f=root().getChildFile("recovery-dismissed.txt");f.appendText(files[i].getFullPathName()+"\n");
    }
  });
}
void backupSettings(){
  auto* w=new AlertWindow("Backup settings","Snapshots never replace the primary project.",MessageBoxIconType::NoIcon);
  w->addTextEditor("minutes",String(autosaveMinutes),"Interval in minutes (0 disables)");
  w->addTextEditor("retention",String(recoveryRetention),"Snapshots per project (1–100)");
  w->addTextEditor("folder",recoveryFolder().getFullPathName(),"Recovery folder");
  w->addButton("Save",1);w->addButton("Cancel",0);
  w->enterModalState(true,ModalCallbackFunction::create([p=SafePointer<Desk>(this),w](int n){
    if(!p||!n)return;
    int mins=w->getTextEditorContents("minutes").getIntValue();
    auto folder=w->getTextEditorContents("folder").trim();
    if(mins<0||mins>1440||!File::isAbsolutePath(folder)||File(folder).createDirectory().failed()){
      p->message="Invalid backup interval or folder.";return;
    }
    p->autosaveMinutes=mins;p->recoveryRetention=jlimit(1,100,w->getTextEditorContents("retention").getIntValue());
    auto prefs=root();prefs.createDirectory();
    prefs.getChildFile("autosave-minutes.txt").replaceWithText(String(mins));
    prefs.getChildFile("recovery-retention.txt").replaceWithText(String(p->recoveryRetention));
    prefs.getChildFile("recovery-location.txt").replaceWithText(folder);
    p->autosaved=Time::getMillisecondCounter();
  }),true);
}
void recoveryTick(){
 startRecovery();
 if(recovery&&!recovery->isThreadRunning()){
   if(!recovery->ok)message="Recovery save failed. Check folder access and free space.";
   else pruneRecovery();
   recovery.reset();
 }
 auto now=Time::getMillisecondCounter();
 if(recovery||!autosaveMinutes||!dirty||job||recording()||settings||engine.playing||engine.monitor||
    now-autosaved<uint32(60000*autosaveMinutes)||Desktop::getInstance().getMainMouseSource().isDragging())return;
 autosaved=now;auto target=recoveryTarget();captureBrowserState();
 auto doc=lib.snapshot(song,target);
 doc->setAttribute("recoveryOf",session==File()?unsavedId:session.getFullPathName());
 doc->setAttribute("recoverySession",unsavedId);doc->setAttribute("recoveryRun",recoveryRun);
 recovery=std::make_unique<RecoveryWrite>(target,std::move(doc));
 if(!recovery->startThread(Thread::Priority::low)){message="Could not start recovery save";recovery.reset();}
}
