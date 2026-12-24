struct ProductionWorkerServer final : private Timer {
  File folder;
  std::unique_ptr<Export> job;
  explicit ProductionWorkerServer(File f):folder(f){}
  static std::unique_ptr<ProductionWorkerServer>& instance(){
    static std::unique_ptr<ProductionWorkerServer> server;return server;
  }
  void fail(String error){
    JUCEApplicationBase::getInstance()->setApplicationReturnValue(1);
    folder.getChildFile("Result.txt").replaceWithText(error);
    MessageManager::callAsync([]{instance().reset();JUCEApplicationBase::getInstance()->quit();});
  }
  void start(){
    folder.getChildFile("Progress.txt").replaceWithText("0");
#if JUCE_WINDOWS
    if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&
       SystemStats::getEnvironmentVariable("KKS_RENDER_TEST_CRASH","")=="1")
      RaiseException(EXCEPTION_ACCESS_VIOLATION,EXCEPTION_NONCONTINUABLE,0,nullptr);
#endif
    auto xml=parseXML(folder.getChildFile("Job.xml"));
    auto approved=parseXML(folder.getChildFile("Approved.xml"));
    if(!xml||!xml->hasTagName("RenderJob")||!approved){fail("Invalid render manifest.");return;}
    ProductionPlan plan;plan.enabled=true;
    plan.realtime=xml->getBoolAttribute("realtime");plan.dither=xml->getBoolAttribute("dither");
    plan.flac=xml->getBoolAttribute("flac");plan.mono=xml->getBoolAttribute("mono");
    plan.ceiling=xml->getBoolAttribute("ceiling");plan.autoTail=xml->getBoolAttribute("autoTail");
    plan.incomplete=xml->getBoolAttribute("incomplete");plan.master=xml->getBoolAttribute("master",true);
    plan.inserts=xml->getBoolAttribute("inserts",true);plan.sends=xml->getBoolAttribute("sends",true);
    plan.buses=xml->getBoolAttribute("buses",true);plan.faders=xml->getBoolAttribute("faders",true);
    plan.monitor=xml->getBoolAttribute("monitor");
    plan.zip=xml->getBoolAttribute("zip");plan.subfolders=xml->getBoolAttribute("subfolders");
    plan.normalization=xml->getIntAttribute("normal");plan.targetPeak=float(xml->getDoubleAttribute("peak",-1));
    plan.targetLufs=float(xml->getDoubleAttribute("lufs",-14));plan.ceilingDb=float(xml->getDoubleAttribute("ceilingDb",-1));
    plan.clickLevel=float(xml->getDoubleAttribute("click",1));
    for(auto* e:xml->getChildWithTagNameIterator("Source")){
      ProductionPlan::Source s{e->getIntAttribute("channel"),e->getStringAttribute("name"),{}};
      s.dry=e->getBoolAttribute("dry");
      s.folder=e->getStringAttribute("folder");
      for(auto* c:e->getChildWithTagNameIterator("Channel"))s.channels.push_back(c->getIntAttribute("id"));
      plan.sources.push_back(std::move(s));
    }
    File project(xml->getStringAttribute("project"));
    Song song;Library lib;
    if(!lib.load(project,song)){fail("Cannot load render snapshot.");return;}
    std::map<String,String> allowed;
    for(auto* p:approved->getChildWithTagNameIterator("Plugin"))allowed[p->getStringAttribute("token")]=p->getStringAttribute("path");
    String error;
    auto load=[&](const std::shared_ptr<Rack>& rack,bool keyed){
      for(auto& f:rack->slots){
        if(f->plugin)continue;
        auto it=allowed.find(f->token);
        if(it==allowed.end()||it->second!=f->desc.fileOrIdentifier){
          if(!f->bypass&&!plan.incomplete)error="Plugin was not approved: "+f->desc.name;
          continue;
        }
        if(CrownInsert::matches(f->desc)){
          auto p=std::make_unique<CrownInsert>(f->desc.name=="Crown Master");
          if(f->state.getSize())p->setStateInformation(f->state.getData(),int(f->state.getSize()));
          p->prepareToPlay(xml->getIntAttribute("rate"),512);f->plugin=std::move(p);
        }else if(!f->load(xml->getIntAttribute("rate"),rack->split,keyed)&&!f->bypass&&!plan.incomplete)
          error="Plugin initialization failed: "+f->desc.name+" / "+f->error;
      }
    };
    load(song.masterSpace,false);for(auto& l:song.lanes)load(l.rack,l.keySource.isNotEmpty());
    if(error.isNotEmpty()){fail(error);return;}
    job=std::make_unique<Export>(song,File(xml->getStringAttribute("destination")),false,
      xml->getIntAttribute("rate"),xml->getIntAttribute("bits"),xml->getDoubleAttribute("tail"),false,&plan,true);
    if(plan.monitor&&!job->monitorRing.open(folder.getFileName(),false)){fail("Cannot connect to render monitoring.");return;}
    job->filename=xml->getStringAttribute("name");job->begin=xml->getDoubleAttribute("begin");
    job->finish=xml->getDoubleAttribute("end");
    if(!job->startThread()){fail("Cannot start isolated render.");return;}
    startTimer(100);
  }
  void timerCallback()override{
    if(!job)return;
    folder.getChildFile("Progress.txt").replaceWithText(String(job->progress.load(),6));
    if(folder.getChildFile("Cancel").existsAsFile())job->signalThreadShouldExit();
    if(job->isThreadRunning())return;
    stopTimer();bool ok=job->progress.load()>=1;
    if(!ok)JUCEApplicationBase::getInstance()->setApplicationReturnValue(1);
    auto result=job->result;
    folder.getChildFile("Peak.txt").replaceWithText(String(job->peak,9));job.reset();
    folder.getChildFile("Result.txt").replaceWithText(result);
    MessageManager::callAsync([]{instance().reset();JUCEApplicationBase::getInstance()->quit();});
  }
  static bool launch(File folder){
    auto base=File::getSpecialLocation(File::tempDirectory);
    if(folder.getParentDirectory()!=base||!folder.getFileName().startsWith("KingKRender-")||
       !folder.getChildFile("Job.xml").existsAsFile())return false;
    instance()=std::make_unique<ProductionWorkerServer>(folder);instance()->start();return true;
  }
};
