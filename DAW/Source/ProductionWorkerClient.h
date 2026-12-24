// The worker owns all render processors. A native plugin fault cannot take down the UI.
File workerFolder;
MonitorRing monitorRing;
bool useWorker=false, workerInstance=false;
void prepareWorker(){
  auto base=File::getSpecialLocation(File::tempDirectory);
  workerFolder=base.getChildFile("KingKRender-"+Uuid().toString());
  if(workerFolder.createDirectory().failed()){preparationError="Cannot create render workspace.";return;}
  if(plan.monitor&&!monitorRing.open(workerFolder.getFileName(),true)){preparationError="Cannot open the render monitor.";return;}
  auto project=workerFolder.getChildFile("Session.kks");
  for(size_t i=0;i<song.lanes.size();++i){
    auto& lane=song.lanes[i];
    if(lane.data&&lane.file==File()){
      auto file=workerFolder.getChildFile("Source-"+String(int(i))+".wav");
      auto stream=file.createOutputStream();
      if(!stream||stream->failedToOpen()){preparationError="Cannot stage in-memory audio.";return;}
      std::unique_ptr<AudioFormatWriter> w(WavAudioFormat().createWriterFor(stream.get(),lane.rate,lane.data->getNumChannels(),32,{},0));
      if(!w){preparationError="Cannot stage in-memory audio.";return;}
      stream.release();
      if(!w->writeFromAudioSampleBuffer(*lane.data,0,lane.data->getNumSamples())){preparationError="Cannot stage in-memory audio.";return;}
      w.reset();lane.file=file;
    }
  }
  auto snapshot=lib.snapshot(song,project);
  if(!snapshot->writeTo(project)){preparationError="Cannot save render snapshot.";return;}
  XmlElement approved("Approved");
  auto save=[&](const std::shared_ptr<Rack>& rack){
    for(auto& f:rack->slots)if(f->plugin){
      auto* e=approved.createNewChildElement("Plugin");e->setAttribute("token",f->token);
      e->setAttribute("path",f->desc.fileOrIdentifier);
    }
  };
  save(song.masterSpace);for(auto& l:song.lanes)save(l.rack);
  if(!approved.writeTo(workerFolder.getChildFile("Approved.xml")))preparationError="Cannot save plugin approvals.";
}
void runWorker(){
  auto manifest=workerFolder.getChildFile("Job.xml");
  XmlElement x("RenderJob");
  x.setAttribute("project",workerFolder.getChildFile("Session.kks").getFullPathName());
  x.setAttribute("destination",dir.getFullPathName());x.setAttribute("name",filename);
  x.setAttribute("rate",sr);x.setAttribute("bits",bits);x.setAttribute("begin",begin);
  x.setAttribute("end",finish);x.setAttribute("tail",tail);
  x.setAttribute("realtime",plan.realtime);x.setAttribute("dither",plan.dither);x.setAttribute("flac",plan.flac);
  x.setAttribute("mono",plan.mono);x.setAttribute("ceiling",plan.ceiling);x.setAttribute("autoTail",plan.autoTail);
  x.setAttribute("incomplete",plan.incomplete);x.setAttribute("master",plan.master);
  x.setAttribute("inserts",plan.inserts);x.setAttribute("sends",plan.sends);
  x.setAttribute("monitor",plan.monitor);
  x.setAttribute("zip",plan.zip);x.setAttribute("subfolders",plan.subfolders);
  x.setAttribute("buses",plan.buses);x.setAttribute("faders",plan.faders);
  x.setAttribute("normal",plan.normalization);x.setAttribute("peak",plan.targetPeak);
  x.setAttribute("lufs",plan.targetLufs);x.setAttribute("ceilingDb",plan.ceilingDb);x.setAttribute("click",plan.clickLevel);
  for(auto& s:plan.sources){
    auto* e=x.createNewChildElement("Source");e->setAttribute("channel",s.channel);e->setAttribute("name",s.name);e->setAttribute("dry",s.dry);e->setAttribute("folder",s.folder);
    for(int id:s.channels)e->createNewChildElement("Channel")->setAttribute("id",id);
  }
  if(!x.writeTo(manifest)){result="Cannot write render job.";return;}
  ChildProcess child;
  auto exe=File::getSpecialLocation(File::currentExecutableFile);
  if(!child.start(StringArray{exe.getFullPathName(),"--production-worker",workerFolder.getFullPathName()},0)){
    result="Cannot start isolated render process.";return;
  }
  auto status=workerFolder.getChildFile("Progress.txt"),cancel=workerFolder.getChildFile("Cancel");
  auto last=Time::getMillisecondCounterHiRes();Time stamp;
  while(!child.waitForProcessToFinish(100)){
    if(status.existsAsFile()){
      auto now=status.getLastModificationTime();
      if(now!=stamp){stamp=now;last=Time::getMillisecondCounterHiRes();
        progress=jlimit(0.f,1.f,status.loadFileAsString().getFloatValue());}
    }
    if(threadShouldExit()){
      cancel.replaceWithText("cancel");
      if(!child.waitForProcessToFinish(3000)){child.kill();child.waitForProcessToFinish(2000);}
      result="Cancelled. Incomplete outputs were not published.";return;
    }
    if(Time::getMillisecondCounterHiRes()-last>120000){
      child.kill();child.waitForProcessToFinish(2000);result="Render process stopped responding. Check plugin compatibility.";return;
    }
  }
  auto resultFile=workerFolder.getChildFile("Result.txt");
  if(!resultFile.existsAsFile()){result="Render process crashed or failed to initialize. Project state was kept.";return;}
  result=resultFile.loadFileAsString();
  peak=folderPeak();
  if(child.getExitCode()==0)progress=1;
}
float folderPeak()const{return workerFolder.getChildFile("Peak.txt").loadFileAsString().getFloatValue();}
