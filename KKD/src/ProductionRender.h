// Offline verification using existing factory MIDI performances and the real engine.
static void selectRenderProfile(Engine& p,int profile,bool legacy) {
  p.selectMix(profile);
  if(legacy) {
    p.productionRevision=false;
    if(p.nativeKit && profile==0) {
      for(int i=0;i<20;++i){p.mix[i].p[Comp]=0;p.mix[i].p[Punch]=0;p.mix[i].p[Drive]=0;}
      p.mix[22].p[Gain]+=3.f;
    }
    if(p.nativeKit && profile>0) {
      for(int i=0;i<20;++i){p.mix[i].p[Low]/=.65f;p.mix[i].p[Air]/=.55f;}
      p.mix[22].p[Gain]+=3.f;
      p.inputs[15].mute=inputMixes[profile].trigger<=-60;
    }
  }
}
static int renderVelocityProbes(Engine& p,const File& output,bool legacy) {
  auto onlyProfile=SystemStats::getEnvironmentVariable("KKD_ONLY_PROFILE","");
  for(int profile=0;profile<8;++profile) {
    if(onlyProfile.isNotEmpty() && profile!=onlyProfile.getIntValue())continue;
    selectRenderProfile(p,profile,legacy);p.reset();
    auto file=output.getChildFile(mixReadyNames[profile].replaceCharacter(' ','_')+"_Velocity_Probe.wav");
    if(file.existsAsFile())return 10;
    auto stream=file.createOutputStream();
    if(!stream)return 11;
    WavAudioFormat wav;
    auto* raw=wav.createWriterFor(stream.get(),48000,2,24,{},0);
    if(!raw)return 12;
    stream.release();std::unique_ptr<AudioFormatWriter> writer(raw);
    constexpr int spacing=19200;
    std::vector<std::pair<int,int>> hits;
    for(int note:{36,35,38})for(int vel:{25,65,100,125,125})
      hits.emplace_back(note,vel);
    int length=int(hits.size())*spacing;
    for(int pos=0;pos<length;pos+=512) {
      int n=jmin(512,length-pos);Buf audio(2,n);MidiBuffer midi;
      for(int j=0;j<int(hits.size());++j) {
        int at=j*spacing;
        if(at>=pos&&at<pos+n)midi.addEvent(MidiMessage::noteOn(10,hits[j].first,(uint8)hits[j].second),at-pos);
      }
      p.processBlock(audio,midi);
      if(!writer->writeFromAudioSampleBuffer(audio,0,n))return 13;
    }
  }
  return 0;
}
static int renderProduction(Engine& p, const File& midiRoot, const File& output) {
  if (!p.nativeKit || p.lib->full.takes != 302 || !output.createDirectory().wasOk())
    return 1;
  p.prepareToPlay(48000, 512);
  p.outputs(false);
  p.human = 0;
  p.autoDoubleKick = false;
  bool legacy=SystemStats::getEnvironmentVariable("KKD_LEGACY_RENDER","")=="1";
  if(SystemStats::getEnvironmentVariable("KKD_PROBE_RENDER","")=="1")
    return renderVelocityProbes(p,output,legacy);
  const double rate = 48000;
  const std::array<String, 4> files {"001.mid", "012.mid", "025.mid", "090.mid"};
  auto only=SystemStats::getEnvironmentVariable("KKD_ONLY_MIDI","");
  auto onlyProfile=SystemStats::getEnvironmentVariable("KKD_ONLY_PROFILE","");
  for (int profile = 0; profile < 8; ++profile) {
    if(onlyProfile.isNotEmpty() && profile!=onlyProfile.getIntValue())continue;
    for (const auto& name : files) {
      if(only.isNotEmpty() && name!=only)continue;
      auto input = midiRoot.getChildFile(name).createInputStream();
      MidiFile midiFile;
      if (!input || !midiFile.readFrom(*input)) return 2;
      midiFile.convertTimestampTicksToSeconds();
      std::vector<std::pair<int, MidiMessage>> events;
      double duration = 0;
      for (int t = 0; t < midiFile.getNumTracks(); ++t)
        for (auto* e : *midiFile.getTrack(t)) {
          const auto& m = e->message;
          if (!m.isNoteOn() && !m.isNoteOff() && !m.isController()) continue;
          int at = int(std::round(m.getTimeStamp() * rate));
          if (at < 0 || at > int(rate * 45)) return 3;
          events.emplace_back(at, m);
          duration = jmax(duration, m.getTimeStamp());
        }
      std::stable_sort(events.begin(), events.end(), [](auto& a, auto& b){return a.first < b.first;});
      selectRenderProfile(p,profile,legacy);
      p.reset();
      const auto outFile = output.getChildFile(mixReadyNames[profile].replaceCharacter(' ', '_')
                           + "_" + name.dropLastCharacters(4) + ".wav");
      if (outFile.existsAsFile()) return 4;
      auto stream = outFile.createOutputStream();
      if (!stream) return 5;
      WavAudioFormat wav;
      auto* raw = wav.createWriterFor(stream.get(), rate, 2, 24, {}, 0);
      if (!raw) return 6;
      stream.release();
      std::unique_ptr<AudioFormatWriter> writer(raw);
      double sum = 0;
      float peak = 0;
      int total = int(std::ceil((duration + 2.5) * rate));
      size_t next = 0;
      for (int pos = 0; pos < total; pos += 512) {
        int n = jmin(512, total - pos);
        Buf audio(2, n);
        MidiBuffer block;
        while (next < events.size() && events[next].first < pos + n) {
          block.addEvent(events[next].second, events[next].first - pos);
          ++next;
        }
        p.processBlock(audio, block);
        for (int c=0;c<2;++c) for (int k=0;k<n;++k) {
          float x=audio.getSample(c,k);
          if (!std::isfinite(x)) return 7;
          peak=jmax(peak,std::abs(x)); sum+=double(x)*x;
        }
        if (!writer->writeFromAudioSampleBuffer(audio,0,n)) return 8;
      }
      printf("%s peak=%.6f rms=%.6f samples=%d\n",outFile.getFileName().toRawUTF8(),
             peak,std::sqrt(sum/(2*total)),total);
      fflush(stdout);
    }
  }
  return 0;
}
