// Included inside Export. All sources are captured during the same graph pass.
void runProduction() {
  if((graph.missing&&!plan.incomplete)||song.end()<=0){result="Missing media or no playable project.";return;}
  for(auto& c:graph.channels)for(auto& f:c->lane.rack->slots)
    if(!f->plugin&&!f->bypass&&!plan.incomplete){result="Unavailable plugin: "+c->lane.name+" / "+f->desc.name;return;}
  if(graph.masterSpace)for(auto& f:graph.masterSpace->lane.rack->slots)
    if(!f->plugin&&!f->bypass&&!plan.incomplete){result="Unavailable master plugin: "+f->desc.name;return;}
  if(plan.sources.empty()||plan.sources.size()>128){result="Select between 1 and 128 outputs.";return;}
  int64 first=std::llround(graph.tempo.realAt(begin)*sr);
  int64 end=std::llround(graph.tempo.realAt(finish>0?finish:song.end())*sr);
  int64 length=end-first+std::llround(tail*sr);
  if(first<0||end<=first||length<=0){result="Invalid export range.";return;}
  if(dir.exists()||dir.createDirectory().failed()){result="Choose a new writable output folder.";return;}
  double needed=double(length)*2*(4+bits/8)*plan.sources.size()+16.e6;
  if(needed>double(dir.getBytesFreeOnVolume())){result="Insufficient disk space.";return;}
  if(double(length)*2*4>4.1e9){result="Render exceeds the temporary WAV capacity.";return;}
  struct Output {
    File dest;
    std::unique_ptr<TemporaryFile> stage,finalFile;
    std::unique_ptr<AudioFormatWriter> writer;
    std::vector<std::unique_ptr<MixGraph::PathDelay>> delays;
    std::vector<int> channels;
    std::unique_ptr<Loudness> meter;
    int source=-1;
    bool dry=false;
  };
  std::vector<std::unique_ptr<Output>> outputs;
  StringArray names;
  for(auto& s:plan.sources)if(s.dry)graph.captureDry=true;
  if(graph.captureDry)for(auto& c:graph.channels)c->dry.setSize(2,512);
  for(auto& source:plan.sources){
    if(source.channel>=int(song.lanes.size())||source.channel < -3){result="Invalid source.";return;}
    auto out=std::make_unique<Output>();out->source=source.channel;out->dry=source.dry;
    auto name=safeName(source.name);
    if(name.isEmpty()||names.contains(name,true)){result="Empty or duplicate output name: "+name;return;}
    names.add(name);
    auto folder=plan.subfolders&&source.folder.isNotEmpty()?dir.getChildFile(safeName(source.folder)):dir;
    if(folder.createDirectory().failed()){result="Cannot create output folder.";return;}
    out->dest=folder.getChildFile(name+(plan.flac?".flac":".wav"));
    if(out->dest.exists()){result="Output already exists: "+out->dest.getFullPathName();return;}
    out->stage=std::make_unique<TemporaryFile>(".wav");
    out->finalFile=std::make_unique<TemporaryFile>(out->dest);
    auto stream=out->stage->getFile().createOutputStream();
    if(!stream||stream->failedToOpen()){result="Cannot create temporary audio.";return;}
    out->writer.reset(WavAudioFormat().createWriterFor(stream.get(),sr,2,32,{},0));
    if(!out->writer){result="Cannot create temporary WAV.";return;}
    stream.release();out->meter=std::make_unique<Loudness>(sr);
    if(source.channel>=0){
      out->channels=source.channels.empty()?std::vector<int>{source.channel}:source.channels;
      for(int channel:out->channels){
        if(!isPositiveAndBelow(channel,int(song.lanes.size()))){result="Invalid channel.";return;}
        auto delay=std::make_unique<MixGraph::PathDelay>();
        auto& ch=*graph.channels[channel];
        int latency=ch.time.total;
        if(source.dry){
          latency=ch.time.arrival+(ch.routedPitch?ch.routedPitch->delay:0);
          if(!ch.drumBus)for(auto& f:ch.lane.rack->slots)if(f->desc.isInstrument&&!f->bypass&&f->plugin)latency+=f->latency();
        }
        delay->setup(jmax(0,graph.pdc-graph.masterDelay-latency));
        out->delays.push_back(std::move(delay));
      }
    }
    outputs.push_back(std::move(out));
  }
  int totalDelay=graph.pdc;
  int64 last=end+std::llround(tail*sr)+totalDelay;
  Buffer mix(2,512),block(2,512),monitor(2,512);
  int64 lastSignal=-1;
  auto start=Time::getMillisecondCounterHiRes();
  bool premaster=!plan.master;
  for(auto& s:plan.sources)if(s.channel==-2)premaster=true;
  for(int64 i=0;i<last;){
    if(threadShouldExit()){result="Cancelled. No incomplete files were published.";return;}
    int n=int(jmin<int64>(512,last-i));
    if(i<end)n=int(jmin<int64>(n,end-i));
    n=graph.tempo.quantum(double(i)/sr,sr,n);
    graph.releaseAtEnd=i==end;
    graph.render(mix,double(i)/sr,sr,graph.tempo.bpmAt(double(i)/sr),n,i<end,-1,
                 nullptr,nullptr,false,-1,-1,nullptr,nullptr,-1,-1,nullptr,false,premaster);
    if(!premaster)mix.applyGain(Decibels::decibelsToGain(song.master,-60.f));
    if(plan.monitor){
      int skip=int(jlimit<int64>(0,n,first+totalDelay-i));
      int take=int(jlimit<int64>(0,n-skip,first+length+totalDelay-i-skip));
      if(take){
        for(int c=0;c<2;++c)monitor.copyFrom(c,0,mix,c,skip,take);
        if(plan.sources.size()==1&&plan.sources[0].channel==-3)
          for(int j=0;j<take;++j)for(int c=0;c<2;++c)
            monitor.setSample(c,j,Engine::tick(graph.tempo.nominalAt(double(i+skip+j-totalDelay)/sr),
              song.bpm*song.denominator/4,song.numerator)*plan.clickLevel);
        auto since=Time::getMillisecondCounterHiRes();
        while(!monitorRing.writeBlock(monitor,take)){
          if(threadShouldExit()){result="Cancelled.";return;}
          if(Time::getMillisecondCounterHiRes()-since>5000){result="Audio monitor stopped responding.";return;}
          Thread::sleep(1);
        }
      }
    }
    for(auto& ptr:outputs){
      auto& out=*ptr;block.clear();
      int delay=totalDelay;
      if(out.source>=0){
        delay=graph.pdc-graph.masterDelay;
        for(size_t j=0;j<out.channels.size();++j)
          out.delays[j]->feed(out.dry?graph.channels[out.channels[j]]->dry:
                              graph.channels[out.channels[j]]->work,block,n,i==0);
      }else if(out.source==-3){
        delay=0;
        if(i<end)for(int j=0;j<n;++j){
          double t=graph.tempo.nominalAt(double(i+j)/sr);
          float v=Engine::tick(t,song.bpm*song.denominator/4,song.numerator)*plan.clickLevel;
          block.setSample(0,j,v);block.setSample(1,j,v);
        }
      }else for(int c=0;c<2;c++)block.copyFrom(c,0,mix,c,0,n);
      int skip=int(jlimit<int64>(0,n,first+delay-i));
      int take=int(jlimit<int64>(0,n-skip,first+length+delay-(i+skip)));
      if(take){
        Buffer slice(2,take);
        for(int c=0;c<2;c++)slice.copyFrom(c,0,block,c,skip,take);
        if(plan.autoTail)for(int j=0;j<take;j++)
          if(jmax(std::abs(slice.getSample(0,j)),std::abs(slice.getSample(1,j)))>3.1623e-5f)
            lastSignal=jmax(lastSignal,i+skip+j-first-delay);
        if(!out.writer->writeFromAudioSampleBuffer(slice,0,take)){result="Temporary audio write failed.";return;}
        out.meter->add(slice,take);
      }
    }
    i+=n;
    progress=float(.75*double(i)/last);
    if(plan.realtime){
      double wait=double(i)*1000./sr-(Time::getMillisecondCounterHiRes()-start)-(plan.monitor?150.:0.);
      if(wait>1)Thread::sleep(int(jmin(50.,wait)));
    }
  }
  if(plan.autoTail)length=jmin(length,jmax(end-first,lastSignal+1+int64(sr/2)));
  double linked=0;
  for(auto& out:outputs){out->writer.reset();out->meter->finish();linked=jmax(linked,out->meter->peak);}
  double gain=1.;
  if(plan.normalization==1&&linked>0)gain=Decibels::decibelsToGain(plan.targetPeak)/linked;
  if(plan.normalization==2){
    double loud=-120;for(auto& out:outputs)loud=jmax(loud,out->meter->integrated);
    if(loud>-100)gain=Decibels::decibelsToGain(float(plan.targetLufs-loud));
  }
  if(plan.ceiling&&linked>0)gain=jmin(gain,double(Decibels::decibelsToGain(plan.ceilingDb))/linked);
  String report;
  Random dither;
  for(size_t k=0;k<outputs.size();++k){
    auto& out=*outputs[k];
    std::unique_ptr<AudioFormatReader> reader(WavAudioFormat().createReaderFor(out.stage->getFile().createInputStream().release(),true));
    if(!reader||reader->lengthInSamples<length){result="Temporary audio validation failed.";return;}
    auto stream=out.finalFile->getFile().createOutputStream();
    if(!stream||stream->failedToOpen()){result="Cannot write final audio.";return;}
    int outChannels=plan.mono?1:2;
    std::unique_ptr<AudioFormatWriter> writer(plan.flac?
      FlacAudioFormat().createWriterFor(stream.get(),sr,outChannels,bits,{},5):
      WavAudioFormat().createWriterFor(stream.get(),sr,outChannels,bits,{},0));
    if(!writer){result="Format or bit depth unsupported.";return;}
    stream.release();
    Loudness measured(sr);
    std::vector<int64> clipPositions;
    bool clipping=false;
    for(int64 pos=0;pos<length;pos+=512){
      if(threadShouldExit()){result="Cancelled. No incomplete files were published.";return;}
      int n=int(jmin<int64>(512,length-pos));block.clear();
      if(!reader->read(&block,0,n,pos,true,true)){result="Temporary audio read failed.";return;}
      block.applyGain(float(gain));
      if(plan.mono)for(int j=0;j<n;j++){
        float v=.5f*(block.getSample(0,j)+block.getSample(1,j));
        block.setSample(0,j,v);block.setSample(1,j,v);
      }
      for(int j=0;j<n;j++){
        bool now=jmax(std::abs(block.getSample(0,j)),std::abs(block.getSample(1,j)))>=1.f;
        if(now&&!clipping&&clipPositions.size()<8)clipPositions.push_back(pos+j);
        clipping=now;
      }
      if(plan.dither&&bits<32){
        float scale=std::ldexp(1.f,1-bits);
        for(int c=0;c<2;c++)for(int j=0;j<n;j++)
          block.addSample(c,j,(dither.nextFloat()-dither.nextFloat())*scale);
      }
      measured.add(block,n);
      if(!writer->writeFromAudioSampleBuffer(block,0,n)){result="Final audio write failed.";return;}
      progress=float(.75+.24*(k+double(pos+n)/length)/outputs.size());
    }
    writer.reset();measured.finish();
    peak=jmax(peak,float(measured.spectrum.peak));
    report<<out.dest.getFileName()<<"  "<<String(measured.integrated,1)<<" LUFS-I  "
          <<String(measured.dbtp(),2)<<" dBTP";
    double momentary=-120;for(double b:measured.blocks)momentary=jmax(momentary,Loudness::units(b));
    report<<"\n  M "<<String(momentary,1)<<"  S max "<<String(measured.shortMax,1)
          <<" LUFS  /  LRA "<<String(measured.spread,1)<<" LU  /  sample peak "
          <<String(MixReading::db(measured.spectrum.peak),2)<<" dBFS";
    if(!clipPositions.empty()&&bits<32){
      report<<"  CLIPPING at";for(auto p:clipPositions)report<<" "<<String(double(p)/sr,3)<<"s";
    }
    report<<"\n";
  }
  int completed=0;
  for(auto& out:outputs){
    if(out->dest.exists()||!out->finalFile->overwriteTargetFileWithTemporary()){
      result="Could not publish output. "+String(completed)+" files completed.\n"+report;return;
    }
    ++completed;
  }
  if(plan.zip){
    auto dest=dir.getChildFile(filename+".zip");
    if(dest.exists()){result="ZIP filename conflict. Audio files were kept.";return;}
    TemporaryFile tmp(dest);
    ZipFile::Builder zip;
    for(auto& out:outputs)zip.addFile(out->dest,6,out->dest.getRelativePathFrom(dir));
    auto stream=tmp.getFile().createOutputStream();
    if(!stream||stream->failedToOpen()||!zip.writeToStream(*stream,nullptr)){
      result="ZIP creation failed. Audio files were kept.";return;
    }
    stream.reset();
    if(!tmp.overwriteTargetFileWithTemporary()){result="Cannot finalize ZIP. Audio files were kept.";return;}
  }
  progress=1;result=String(plan.incomplete?"Incomplete export authorized. ":"")+"Exported "+String(completed)+" files\n"+report+dir.getFullPathName();
}
