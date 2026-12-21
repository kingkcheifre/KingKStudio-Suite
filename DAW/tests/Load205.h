namespace kks {
inline int load205(bool analyse){
 auto log=root().getChildFile("loads.txt");log.replaceWithText("");
 auto say=[&](String t){log.appendText(t+"\n");};
 Song song;song.bpm=150;song.comp.set(Comp::On,1);song.loop=false;
 const int rate=44100, seconds=analyse?180:24;
 auto audio=std::make_shared<Buffer>(2,rate*seconds);
 for(int i=0;i<audio->getNumSamples();++i){
   float t=float(i%44100)/44100;
   auto x=float(.042*sin(2*MathConstants<double>::pi*110*t)*exp(-8*fmod(t,.2))+.012*sin(2*MathConstants<double>::pi*880*t));
   for(int c=0;c<2;++c)audio->setSample(c,i,x);
 }
 for(int i=0;i<8;++i){
   auto& l=song.lanes.emplace_back();l.name=i<4?"Guitar":i<6?"Vox":i==6?"Drums":"Bass";
   if(i!=6){l.data=audio;l.rate=rate;l.start=i==2||i==3||i==5?16.:0.;l.trim=seconds-l.start;}
   if(i==7)continue;
   auto fx=l.rack->slots.emplace_back(std::make_shared<Slot>());
   fx->desc=description(standard(i<4?"KingKGuitar":i<6?"KingKVox":"KingKDrums"));
   if(!fx->load(rate)){say(fx->error);return 1;}
   if(i==6){
     if(!fx->split())return 2;l.rack->split=true;auto parent=l.rack->id;
     for(int j=1;j<=12;j++){auto& r=song.lanes.emplace_back();r.kind="return";r.parent=parent;r.pair=j;}
   }
 }
 auto hits=[&](MixGraph& g){
  for(int i=0;i<seconds*10;i++)g.channels[6]->hits.push_back({{},double(rate),i*.1,.06,1,0,i%4==2?38:36,110,{}});
 };
 if(analyse){
  auto& drums=song.lanes[6];drums.pattern="kit";drums.trim=seconds;
  ValueTree pat("Pattern"),channels("Channels"),drum("Channel");
  pat.setProperty("id","kit",nullptr);pat.setProperty("steps",16,nullptr);
  drum.setProperty("instrument",drums.rack->id,nullptr);
  for(int i=0;i<16;i++){
    ValueTree note("Note");note.setProperty("beat",i*.25,nullptr);note.setProperty("length",.15,nullptr);
    note.setProperty("pitch",i%4==2?38:36,nullptr);note.setProperty("velocity",110,nullptr);drum.appendChild(note,nullptr);
  }
  channels.appendChild(drum,nullptr);pat.appendChild(channels,nullptr);song.patterns.appendChild(pat,nullptr);
  Production p; p.prompt="Punchy metalcore drums and clear bass";
  struct Heartbeat final:Timer {
    std::unique_ptr<ProductionPass> job;
    File report;
    int ticks=0;double last=Time::getMillisecondCounterHiRes(),gap=0;
    void timerCallback()override{
      auto now=Time::getMillisecondCounterHiRes();gap=jmax(gap,now-last);last=now;
      if(job->isThreadRunning()){
        if(++ticks%100==0)report.appendText(String(job->progress.load(),4)+" gap "+String(gap,1)+"\n");
        return;
      }
      stopTimer();
      int hits=job->graph.channels.size()>6?int(job->graph.channels[6]->hits.size()):0;
      bool ok=job->ready&&hits==1800&&gap<2000;
      report.appendText("MIDI hits "+String(hits)+" UI gap ms "+String(gap,1)+" ticks "+String(ticks)+(ok?" PASS ":" FAIL ")+job->result+"\n");
      auto* app=JUCEApplication::getInstance();app->setApplicationReturnValue(ok?0:3);
      delete this;JUCEApplication::quit();
    }
  };
  for(auto& l:song.lanes)l.rack->prepare(rate);
  auto* heartbeat=new Heartbeat();
  heartbeat->report=log;
  heartbeat->job=std::make_unique<ProductionPass>(song,song,rate,p,true,true);
  heartbeat->startTimer(50);heartbeat->job->startThread(Thread::Priority::low);
  return -1;
 }
 auto e=std::make_unique<Engine>();e->sr=rate;e->monitor=false;e->publish(song);e->graph.prepare(rate);hits(e->graph);e->graph.channels[6]->indexHits();
 Buffer out(2,512);
 auto run=[&](String name,int blocks){
   std::vector<double> times;times.reserve(blocks);int misses=0,quiet=0;double sum=0,energy=0;
   for(int i=0;i<blocks;++i){
     double now=Time::getMillisecondCounterHiRes();
     e->audioDeviceIOCallbackWithContext(nullptr,0,out.getArrayOfWritePointers(),2,512,{});
     double dt=Time::getMillisecondCounterHiRes()-now;sum+=dt;times.push_back(dt);
     misses+=dt>512000./rate;quiet+=out.getMagnitude(0,512)<1e-8;energy+=out.getRMSLevel(0,0,512);
   }
   std::sort(times.begin(),times.end());
   say(name+" mean "+String(sum/blocks,4)+" p99 "+String(times[blocks*99/100],4)+" max "+String(times.back(),4)+" cpu "+String(sum*rate/(5120.*blocks),2)+" missed "+String(misses)+" quiet "+String(quiet)+" rms "+String(energy/blocks,7));
 };
 run("idle",300);e->play(true);run("partial",600);e->seek(17);run("all",460);e->play(false);run("tail",1100);run("paused",400);
 e->seek(17);e->play(true);
 for(auto& lane:song.lanes)for(auto& fx:lane.rack->slots)fx->measure=true;
 run("wake",160);
 for(auto& lane:song.lanes)for(auto& fx:lane.rack->slots)say(fx->desc.name+" measured cpu "+String(fx->cpuShare.load(),2));
 return 0;
}
}
