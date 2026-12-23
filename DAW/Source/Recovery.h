// Called on the message thread. Only immutable XML reaches the disk worker.
struct RecoveryWrite final:Thread{
  File target;
  std::unique_ptr<XmlElement> state;
  bool ok=false;
  RecoveryWrite(File f,std::unique_ptr<XmlElement> data):Thread("Project recovery"),target(f),state(std::move(data)){}
  ~RecoveryWrite()override{waitForThreadToExit(-1);}
  void run()override{
    if(target.getParentDirectory().createDirectory().failed())return;
    if(target.existsAsFile()){
      auto previous=parseXML(target);
      if(!previous||!previous->hasTagName("KINGK_SESSION")||
         previous->getStringAttribute("recoveryOf")!=state->getStringAttribute("recoveryOf"))return;
      if(previous->isEquivalentTo(state.get(),false)){ok=true;return;}
    }
    TemporaryFile file(target);
    if(!state->writeTo(file.getFile())||!parseXML(file.getFile()))return;
    ok=file.overwriteTargetFileWithTemporary();
  }
};
std::unique_ptr<RecoveryWrite> recovery;
String unsavedId=Uuid().toString();
uint32 autosaved=Time::getMillisecondCounter();
static int readInterval(){
 auto f=root().getChildFile("autosave-minutes.txt");
 if(!f.existsAsFile())return 5;
 int n=f.loadFileAsString().getIntValue();
 return n==0||n==1||n==2||n==5||n==10||n==15||n==30?n:5;
}
int autosaveMinutes=readInterval();
File recoveryTarget(){
 if(session==File())return sub("Recovery").getChildFile("AUTOSV_Untitled-"+unsavedId+".kks");
 if(session.getFileName().startsWithIgnoreCase("AUTOSV_"))
   return sub("Recovery").getChildFile("AUTOSV_Recovered-"+unsavedId+".kks");
 return session.getSiblingFile("AUTOSV_"+session.getFileName());
}
void recoveryTick(){
 if(recovery&&!recovery->isThreadRunning()){
   if(!recovery->ok)message="Recovery save failed. Check folder access or a conflicting AUTOSV file.";
   recovery.reset();
 }
 auto now=Time::getMillisecondCounter();
 if(recovery||!autosaveMinutes||!dirty||job||recording()||settings||engine.playing||engine.monitor||
    now-autosaved<uint32(60000*autosaveMinutes)||Desktop::getInstance().getMainMouseSource().isDragging())return;
 autosaved=now;
 auto target=recoveryTarget();
 captureBrowserState();
 auto doc=lib.snapshot(song,target);
 doc->setAttribute("recoveryOf",session==File()?unsavedId:session.getFullPathName());
 recovery=std::make_unique<RecoveryWrite>(target,std::move(doc));
 if(!recovery->startThread(Thread::Priority::low)){message="Could not start recovery save";recovery.reset();}
}
