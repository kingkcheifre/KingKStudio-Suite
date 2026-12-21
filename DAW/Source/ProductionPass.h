struct ProductionPass final:MasterPass {
  Production plan;
  std::atomic<int> phase{0};
  double began=Time::getMillisecondCounterHiRes(),referenceMs=0,decisionMs=0;
  bool reuseDraft=false;
  int passes=0;
  void stage(int id,float from,float span){
    phase=id;progressStart=from;progressSpan=span;progress=from;++passes;
  }
  int windowOffset=0;
  std::vector<Buffer> windows;
  void restartProbes(){
    offset=windowOffset=0;
    for(auto& v:plan.probes)v.clear();
    plan.spectra.assign(plan.probes.size(),{});
    windows.resize(plan.probes.size());
    for(auto& w:windows)w.setSize(2,2048);
  }
  bool generate,deferred;
  void observe(int n)override{
    // Bounded synchronous probes across the arrangement for overlap and polarity.
    if(plan.probes.empty())return;
    int stride=probeStride;
    for(size_t i=0;i<plan.probes.size();i++){
      auto* stem=graph.offline?&graph.offline->output[i]:nullptr;
      if(stem&&stem->reuseStats){
        if(!graph.offline->offset){
          graph.channels[i]->meter=stem->reading;
          plan.probes[i]=stem->probes;plan.spectra[i]=stem->spectrum;
        }
        continue;
      }
      auto& buf=graph.channels[i]->work;
      // Sample windows throughout the arrangement without retaining the song.
      if(windowOffset<2048){
        int count=jmin(n,2048-windowOffset);
        for(int c=0;c<2;c++)windows[i].copyFrom(c,windowOffset,buf,c,0,count);
        if(windowOffset+count==2048)plan.spectra[i].add(windows[i].getReadPointer(0),windows[i].getReadPointer(1),2048,sr);
      }
      for(int j=offset;j<n;j+=stride)plan.probes[i].push_back(.5f*(buf.getSample(0,j)+buf.getSample(1,j)));
      if(stem&&(stem->capture||stem->read)&&graph.offline->offset+n==graph.offline->length){
        stem->reading=graph.channels[i]->meter;stem->probes=plan.probes[i];stem->spectrum=plan.spectra[i];stem->measuredFrames=graph.offline->length;
      }
    }
    windowOffset=(windowOffset+n)%8192;
    offset=(offset-n%stride+stride)%stride;
  }
  int offset=0,probeStride=1;
  
  ProductionPass(const Song& original,const Song& draft,int rate,const Production& p,bool gen,bool background=false)
    :MasterPass(original,rate,background),plan(p),generate(gen),deferred(background){
      proposed=draft;renders=std::make_shared<AnalysisAudio>();cacheStereo=p.mastering;
      if(deferred)song.patterns=original.patterns.createCopy();
    }
  ~ProductionPass()override{signalThreadShouldExit();waitForThreadToExit(-1);}
  #include "AnalysisSections.h"
  void run()override{
    ScopedNoDenormals noDenormals;
    result="Cancelled";
    if(deferred){
      if(threadShouldExit())return;
      graph.build(song,lib);
      if(threadShouldExit())return;
      for(auto& c:graph.channels)for(auto& fx:c->lane.rack->slots)
        if(fx->plugin)fx->plugin->setNonRealtime(true);
      if(graph.masterSpace)for(auto& fx:graph.masterSpace->lane.rack->slots)
        if(fx->plugin)fx->plugin->setNonRealtime(true);
      graph.prepare(sr);
    }
    if(graph.missing){result="Relink missing media first";return;}
    phase=1;auto stampStart=Time::getMillisecondCounterHiRes();
    plan.references.clear();
    std::erase_if(plan.cache,[&](const auto& entry){return !plan.refs.contains(entry.path);});
    for(auto f:plan.refs){
      int64 size=f.getSize(),stamp=f.getLastModificationTime().toMilliseconds();
      auto cached=std::find_if(plan.cache.begin(),plan.cache.end(),[&](const auto& entry){return entry.path==f;});
      if(cached!=plan.cache.end()){
        if(size==cached->size&&stamp==cached->time&&f.existsAsFile()){plan.references.push_back(cached->stats);continue;}
        plan.cache.erase(cached);
      }
      std::unique_ptr<AudioFormatReader> r(lib.formats.createReaderFor(f));
      if(!r||r->sampleRate<8000||r->numChannels>2){result="Unsupported reference: "+f.getFileName();return;}
      Loudness m(r->sampleRate);Buffer b(2,8192);
      for(int64 pos=0;pos<r->lengthInSamples;pos+=8192){
        if(threadShouldExit())return;
        progress=.12f*(plan.references.size()+double(pos)/jmax<int64>(1,r->lengthInSamples))/plan.refs.size();
        int n=int(jmin<int64>(8192,r->lengthInSamples-pos));if(!r->read(&b,0,n,pos,true,true)){result="Reference read failed";return;}
        if(r->numChannels==1)b.copyFrom(1,0,b,0,0,n);m.add(b,n);
      }
      m.finish();if(!std::isfinite(m.integrated)||m.integrated<-70){result="Silent reference: "+f.getFileName();return;}
      plan.references.emplace_back().set(m);plan.cache.push_back({f,size,stamp,plan.references.back()});
    }
    referenceMs=Time::getMillisecondCounterHiRes()-stampStart;
    phase=2;progress=.12f;
    selectSections();if(threadShouldExit())return;
    double probeFrames=song.end()*sr;
    if(!renders->spans.empty()){
      probeFrames=0;for(auto span:renders->spans)probeFrames+=span.frames+span.warm;
    }
    probeStride=jmax(1,int(std::ceil(probeFrames/8192)));
    reuseDraft=reuseDraft&&generate&&plan.revision&&plan.baselineValid&&plan.output.lu>-70;
    graph.measure=generate&&!plan.mastering&&!reuseDraft;
    if(!reuseDraft){plan.probes.clear();if(graph.measure)plan.probes.resize(song.lanes.size());restartProbes();}
    Loudness a(sr),b(sr);
    stage(2,.17f,generate&&plan.revision?.12f:.30f);
    if(!plan.baselineValid||(generate&&!plan.mastering&&!plan.revision)){
      if(!measure(song,a,0))return;
      if(a.integrated<-70||!std::isfinite(a.integrated)){result="No measurable signal";return;}
      plan.baseline.set(a);plan.baselineValid=true;
    }
    plan.input=plan.baseline;
    if(reuseDraft)plan.input=plan.output;
    else if(generate&&plan.revision){
      Loudness current(sr);restartProbes();
      stage(2,.29f,.18f);
      if(!measure(proposed,current,0))return;
      plan.input.set(current);
    }
    if(graph.measure){
      plan.tracks.clear();
      for(size_t i=0;i<song.lanes.size();i++)plan.tracks.push_back(graph.channels[i]->meter);
    }
    graph.measure=false;
    if(threadShouldExit())return;
    phase=3;auto decisionStart=Time::getMillisecondCounterHiRes();
    if(generate){
      plan.suggest(proposed,lib.formats);
      if(!plan.mastering)for(size_t i=0;i<song.lanes.size();++i)
        if(song.suite.protectedRacks.count(song.lanes[i].rack->id)){
          proposed.lanes[i]=song.lanes[i];
          if(i<plan.notes.size())plan.notes[i]="Protected / original channel retained";
        }
      if(!plan.mastering&&plan.direction.protect)for(size_t i=0;i<plan.roles.size();i++)
        if(plan.direction.keep(plan.roles[i])){
          proposed.lanes[i]=song.lanes[i];plan.notes[i]="Protected   /   Original mix retained";
        }
    }
    decisionMs=Time::getMillisecondCounterHiRes()-decisionStart;
    if(threadShouldExit())return;
    stage(4,.47f,.4f);
    plan.input=plan.baseline;
    graph.measure=deferred&&!plan.mastering&&!insertPlan;
    if(graph.measure){plan.probes.resize(song.lanes.size());restartProbes();}
    if(!measure(proposed,b,1))return;
    if(graph.measure){
      plan.tracks.clear();for(size_t i=0;i<song.lanes.size();i++)plan.tracks.push_back(graph.channels[i]->meter);
      graph.measure=false;
    }
    if(b.integrated<-70||!std::isfinite(b.integrated)){result="No preview signal";return;}
    plan.output.set(b);
    // Re-check the actual sum after EQ and panning. Never trim unrelated tracks in selection mode.
    if(generate&&!plan.mastering&&plan.only<0&&(b.dbtp()>-2.||(plan.direction.hold&&b.integrated>plan.previousLU))){
      auto trim=float(jmin(b.dbtp()>-2.?-2.1-b.dbtp():0.,plan.direction.hold?plan.previousLU-b.integrated:0.));
      proposed.master=jmax(-59.f,proposed.master+trim);
      plan.reason+="  /  headroom "+String(trim,1)+" dB";
      stage(5,.87f,.13f);checkOutput=true;
      Loudness corrected(sr);if(!measure(proposed,corrected,1))return;plan.output.set(corrected);
    }
    if(generate&&plan.mastering&&proposed.guard.enabled){
      auto& guard=proposed.guard;
      double correction=plan.direction.relativeAmount?0.:jlimit(-3.,2.,plan.aim-b.integrated)*plan.intensity;
      if(b.dbtp()>guard.ceiling)correction=jmin(correction,double(guard.ceiling)-b.dbtp()-.25);
      double next=jlimit(-18.,plan.boostLimit,guard.input+correction);
      if(std::abs(next-guard.input)>.35||b.dbtp()>guard.ceiling){
        guard.input=float(next);
        if(b.dbtp()>guard.ceiling)guard.threshold=jmax(-24.f,guard.threshold-float(b.dbtp()-guard.ceiling+.25));
        stage(5,.87f,.13f);checkOutput=true;
        Loudness corrected(sr);if(!measure(proposed,corrected,1))return;plan.output.set(corrected);
      }
      if(plan.output.tp>guard.ceiling+.01){result="Peak ceiling exceeded. Reduce input or adjust the ceiling.";return;}
      if(plan.aim-plan.output.lu>1)plan.reason+=" / dynamics protected";
    }
    if(!std::isfinite(plan.output.lu)||plan.output.lu<-70){result="No measurable preview";return;}
    if(generate&&plan.direction.delta){
      auto& move=*plan.direction.delta;
      plan.direction.delta=std::make_shared<ProposalDelta>(move.before,proposed,plan.mastering);
    }
    if(!renders->spans.empty()&&!plan.reason.startsWith("Sampled"))plan.reason="Sampled levels / "+plan.reason;
    match=plan.baseline.lu-plan.output.lu;
    if(threadShouldExit())return;
    result="Analysis complete";progress=1;ready=true;
  }
};
