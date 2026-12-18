struct ProductionPass final:MasterPass {
  Production plan;
  bool generate;
  void observe(int n)override{
    // Bounded synchronous probes across the arrangement for overlap and polarity.
    if(plan.probes.empty())return;
    int stride=probeStride;
    for(size_t i=0;i<plan.probes.size();i++){
      auto& buf=graph.channels[i]->work;
      for(int j=offset;j<n;j+=stride)plan.probes[i].push_back(.5f*(buf.getSample(0,j)+buf.getSample(1,j)));
    }
    offset=(offset-n%stride+stride)%stride;
  }
  int offset=0,probeStride=1;
  
  ProductionPass(const Song& original,const Song& draft,int rate,const Production& p,bool gen)
    :MasterPass(original,rate),plan(p),generate(gen){proposed=draft;}
  ~ProductionPass()override{signalThreadShouldExit();waitForThreadToExit(-1);}
  void run()override{
    result="Cancelled";
    if(graph.missing){result="Relink missing media first";return;}
    plan.references.clear();
    for(auto f:plan.refs){
      std::unique_ptr<AudioFormatReader> r(lib.formats.createReaderFor(f));
      if(!r||r->sampleRate<8000||r->numChannels>2){result="Unsupported reference: "+f.getFileName();return;}
      Loudness m(r->sampleRate);Buffer b(2,8192);
      for(int64 pos=0;pos<r->lengthInSamples;pos+=8192){
        if(threadShouldExit())return;
        int n=int(jmin<int64>(8192,r->lengthInSamples-pos));if(!r->read(&b,0,n,pos,true,true)){result="Reference read failed";return;}
        if(r->numChannels==1)b.copyFrom(1,0,b,0,0,n);m.add(b,n);
      }
      m.finish();if(!std::isfinite(m.integrated)||m.integrated<-70){result="Silent reference: "+f.getFileName();return;}
      plan.references.emplace_back().set(m);
    }
    probeStride=jmax(1,int(song.end()*sr/8192));
    plan.probes.clear();if(generate&&!plan.mastering)plan.probes.resize(song.lanes.size());graph.measure=true;
    Loudness a(sr),b(sr);
    if(!measure(song,a,0))return;
    if(a.integrated<-70||!std::isfinite(a.integrated)){result="No measurable signal";return;}
    plan.input.set(a);
    if(generate&&plan.revision){
      Loudness current(sr);offset=0;for(auto& v:plan.probes)v.clear();
      if(!measure(proposed,current,0))return;
      plan.input.set(current);
    }
    plan.tracks.clear();
    for(size_t i=0;i<song.lanes.size();i++)plan.tracks.push_back(graph.channels[i]->meter);
    graph.measure=false;
    if(generate)plan.suggest(proposed,lib.formats);
    plan.input.set(a);plan.probes.clear();if(!measure(proposed,b,1))return;
    if(b.integrated<-70||!std::isfinite(b.integrated)){result="No preview signal";return;}
    plan.output.set(b);
    // Re-check the actual sum after EQ and panning. Never trim unrelated tracks in selection mode.
    if(generate&&!plan.mastering&&plan.only<0&&b.dbtp()>-2.){
      auto trim=float(-2.1-b.dbtp());
      proposed.master=jmax(-59.f,proposed.master+trim);
      plan.reason+="  /  headroom "+String(trim,1)+" dB";
      Loudness corrected(sr);if(!measure(proposed,corrected,1))return;plan.output.set(corrected);
    }
    match=a.integrated-plan.output.lu;
    ready=true;
  }
};
