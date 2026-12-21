if(SystemStats::getEnvironmentVariable("KKS_STEMS_222","")=="1"||SystemStats::getEnvironmentVariable("KKS_CURRENT223","")=="1"){
 const bool latest=SystemStats::getEnvironmentVariable("KKS_CURRENT223","")=="1";
 auto now=[](){return Time::getMillisecondCounterHiRes();};
 auto print=[&](String t){log.appendText(t+"\n");};
 auto xml=parseXML(kks::root().getChildFile("devices.xml"));
 double rate=xml->getDoubleAttribute("audioDeviceRate");int frames=xml->getIntAttribute("audioDeviceBufferSize");
 e.sr=rate;print("load "+String(rate)+" "+String(frames));auto start=now();
 auto file=kks::root().getChildFile(latest?"current.kks":"affected.kks");
 u.install(false,file);
 int media=0,missing=0,slots=0;
 for(auto& l:s.lanes){if(l.data)++media;else if(l.file!=File())++missing;
 for(auto& f:l.rack->slots){slots++;if(!f->plugin){print("missing "+f->desc.name);++missing;}}}
 for(auto& f:s.masterSpace->slots){slots++;if(!f->plugin)++missing;}
 print("loaded ms "+String(now()-start,1)+" lanes "+String(int(s.lanes.size()))+" audio "+String(media)+" slots "+String(slots)+" missing "+String(missing)+" graphMissing "+String(e.graph.missing)+" end "+String(s.end()));
 int amps=0,nova=0;
 for(auto& lane:s.lanes)for(auto& fx:lane.rack->slots){amps+=fx->desc.name=="KingKGuitar";nova+=fx->desc.name=="TDR Nova";}
 print("KKG "+String(amps)+" Nova "+String(nova)+" stems "+String(int(e.graph.stems.size()))+" sleep "+String(e.graph.canSleep?1:0));
 if(u.session!=file||missing||e.graph.missing||slots!=53||amps!=25||nova!=9||media!=30||rate!=44100||frames!=1024){setApplicationReturnValue(3);quit();return;}
 AudioBuffer<float> buf(2,frames);

 int totalLate=0,blocks=0;
 auto run=[&](String name,int n,bool compare,bool audible){
   AudioProcessLoadMeasurer load;load.reset(rate,frames);
   double total=0,worst=0,energy=0,reference=0,dot=0;
   int invalid=0,silent=0;
   float peak=0;
   FileInputStream input(kks::root().getChildFile(name+".pcm"));
   AudioBuffer<float> ref(2,frames);
   for(int i=0;i<n;i++){
     auto t=now();
     {const ScopedLock lock(e.devices.getAudioCallbackLock());
      e.audioDeviceIOCallbackWithContext(nullptr,0,buf.getArrayOfWritePointers(),2,frames,{});}
     double dt=now()-t;
     if(dt>frames*1000/rate)print("late at "+String(e.cursor.load(),4)+" ms "+String(dt,3));
     total+=dt;worst=jmax(worst,dt);load.registerRenderTime(dt,frames);
     peak=jmax(peak,buf.getMagnitude(0,frames));silent+=buf.getMagnitude(0,frames)==0;
     for(int c=0;c<2;c++){
       if(compare&&input.read(ref.getWritePointer(c),frames*4)!=frames*4)++invalid;
       for(int j=0;j<frames;j++){
         double v=buf.getSample(c,j);invalid+=!std::isfinite(v);energy+=v*v;
         if(compare){double r=ref.getSample(c,j);reference+=r*r;dot+=r*v;}
       }
     }
   }
   if(!audible&&peak>0){
     print("tail "+String(int(e.graph.spaceTail))+" quiet "+String(e.quietSamples));
     for(auto& c:e.graph.channels)if(c->hasTail||c->work.getMagnitude(0,512)>1.e-9f){
       String fx;for(auto& f:c->lane.rack->slots)fx+=f->desc.name+" ";
       print("residue "+fx+String(c->work.getMagnitude(0,512),10));
     }
   }
   blocks+=n;totalLate+=load.getXRunCount();
   double similarity=dot/std::sqrt(jmax(1.e-30,reference*energy));
   print(name+" blocks "+String(n)+" DSP "+String(total*rate/(10.*frames*n),2)+" worstMs "+String(worst,3)+" late "+String(load.getXRunCount())+" peak "+String(peak,6)+" silent "+String(silent)+(compare&&reference>0?" corr "+String(similarity,5)+" relative RMS "+String(std::sqrt(energy/reference),4):String{}));
   test(!invalid&&(audible?peak>.001f:peak<1.e-6f)&&(!compare||!audible||(similarity>.99&&std::abs(energy/reference-1.)<.02)),name+" audio");
 };
 run("idle",240,true,false);
 bool cold=true;for(auto& l:s.lanes)for(auto& f:l.rack->slots)if(f->sleepEligible&&f->hasSignal)cold=false;
 test(cold,"silent amps");
 run("rest",100,false,false);
 test(e.quietSamples>=5*rate,"real idle sleep");
 if(latest){
   test(u.loadPaints>0,"actual loading frames "+String(u.loadPaints));
   u.run();run("current opening",200,false,true);
   e.seek(45.);run("current 45",230,false,true);
   e.seek(110.);run("current 110",180,false,true);
   e.seek(30.);run("current sustained",1500,false,true);
   u.run();run("current decay",820,false,true);run("current post",64,false,false);
   test(totalLate==0,"current deadline misses "+String(totalLate)+" / "+String(blocks));
   setApplicationReturnValue(failures);quit();return;
 }
 auto original=e.publishedGraph;
 u.run();run("start",200,true,true);
 e.seek(45.);run("fortyfive",230,true,true);
 e.seek(110.);run("middle",180,true,true);
 u.run();run("tail",520,true,true);
 run("settled",160,false,false);
 test(!e.playing&&e.quietSamples>=rate*5&&e.publishedGraph==original,"stop and settle");
 u.run();e.seek(30.);run("sustained",1500,false,true);
 test(std::abs(e.cursor.load()-30.-1500*frames/rate)<.0001,"sustained position");
 u.pauseNow();double hold=e.cursor;run("pause tail",60,false,true);
 test(std::abs(e.cursor.load()-hold)<.00001,"pause holds");
 u.run();run("resume",110,false,true);
 int ix=-1;
 for(int i=0;i<int(s.lanes.size());i++){auto& l=s.lanes[i];if(l.data&&l.rack->slots.empty()&&l.length()>5){ix=i;break;}}
 if(ix>=0){
   u.chosen=ix;double cut=s.lanes[ix].start+2;
   e.seek(cut-1.);
   std::atomic<int> done{0};
   double maximum=0;int zeros=0;
   AudioProcessLoadMeasurer load;load.reset(rate,frames);
   auto* before=e.graph.channels[0].get();auto size=s.lanes.size();
   std::thread audio([&]{
     for(int i=0;i<120;i++){
       double t=now();
       {const ScopedLock lock(e.devices.getAudioCallbackLock());
       e.audioDeviceIOCallbackWithContext(nullptr,0,buf.getArrayOfWritePointers(),2,frames,{});}
       double ms=now()-t;maximum=jmax(maximum,ms);load.registerRenderTime(ms,frames);
       if(!std::isfinite(buf.getMagnitude(0,frames))||buf.getMagnitude(0,frames)==0)++zeros;
       ++done;Thread::sleep(jmax(1,int(frames*1000/rate-ms)));
     }
   });
   while(done<15)Thread::sleep(1);
   double t=now();u.splitAt(cut);double elapsed=now()-t;audio.join();
   totalLate+=load.getXRunCount();blocks+=done.load();
   print("cut ms "+String(elapsed,2)+" callback max "+String(maximum,2)+" late "+String(load.getXRunCount())+" empty "+String(zeros));
   test(!zeros&&s.lanes.size()==size+1&&before==e.graph.channels[0].get()&&e.cursor>cut&&std::abs(s.lanes.back().start-cut)<1.e-6,"live cut continuity");
 }else test(false,"no real cut source");
 u.stopButton();run("stop decay",820,false,true);
 run("post",64,false,false);
 AudioBuffer<float> in(2,frames);in.clear();for(int j=0;j<frames;j++)in.setSample(0,j,.1f*std::sin(j*.08f));
 e.monitorStrip=-1;e.monitor=true;
 double t=now();e.audioDeviceIOCallbackWithContext(in.getArrayOfReadPointers(),2,buf.getArrayOfWritePointers(),2,frames,{});
 totalLate+=now()-t>frames*1000./rate;blocks++;e.monitor=false;
 test(buf.getMagnitude(0,frames)>.01f,"monitor signal");
 test(totalLate==0,"deadline misses "+String(totalLate)+" / "+String(blocks));
 setApplicationReturnValue(failures);quit();return;
}