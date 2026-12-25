static int checkProductionLive(Engine& p,const File& midiFile) {
  auto input=midiFile.createInputStream();MidiFile file;
  if(!input||!file.readFrom(*input))return 20;
  file.convertTimestampTicksToSeconds();
  struct Event {double seconds;MidiMessage message;};
  std::vector<Event> events;
  for(int t=0;t<file.getNumTracks();++t)for(auto* e:*file.getTrack(t))
    if(e->message.isNoteOn()||e->message.isNoteOff()||e->message.isController())
      events.push_back({e->message.getTimeStamp(),e->message});
  if(events.empty())return 21;
  std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.seconds<b.seconds;});
  struct Probe : AudioIODeviceCallback {
    Engine& p;const std::vector<Event>& events;
    MidiBuffer midi;
    double rate=48000,position=0,totalMs=0,maxMs=0,totalBudget=0;
    size_t next=0;int blocks=0;float peak=0;
    Probe(Engine& e,const std::vector<Event>& v):p(e),events(v){midi.ensureSize(4096);}
    void audioDeviceAboutToStart(AudioIODevice* d) override {
      rate=d->getCurrentSampleRate();p.prepareToPlay(rate,d->getCurrentBufferSizeSamples());
    }
    void audioDeviceStopped() override {p.releaseResources();}
    void audioDeviceIOCallbackWithContext(const float* const*,int,float* const* out,int channels,int n,
        const AudioIODeviceCallbackContext&) override {
      for(int c=0;c<channels;++c)if(out[c])std::fill_n(out[c],n,0.f);
      if(channels<2||!out[0]||!out[1])return;
      double start=Time::getMillisecondCounterHiRes();
      float* stereo[]={out[0],out[1]};Buf audio(stereo,2,n);midi.clear();
      while(next<events.size()) {
        int at=int(std::round(events[next].seconds*rate-position));
        if(at>=n)break;
        if(at>=0)midi.addEvent(events[next].message,at);
        ++next;
      }
      p.processBlock(audio,midi);audio.applyGain(.1f);
      peak=jmax(peak,audio.getMagnitude(0,n),audio.getMagnitude(1,n));
      double elapsed=Time::getMillisecondCounterHiRes()-start;
      totalMs+=elapsed;maxMs=jmax(maxMs,elapsed);totalBudget+=1000*n/rate;
      position+=n;++blocks;
    }
  } probe(p,events);
  p.selectMix(7);p.outputs(false);p.play=false;
  AudioDeviceManager manager;
  auto error=manager.initialise(0,2,nullptr,true);
  if(error.isNotEmpty()||!manager.getCurrentAudioDevice()) {
    printf("Device unavailable: %s\n",error.toRawUTF8());return 22;
  }
  auto name=manager.getCurrentAudioDevice()->getName();
  manager.addAudioCallback(&probe);Thread::sleep(5000);manager.removeAudioCallback(&probe);
  printf("Device=%s rate=%.0f blocks=%d peak=%.6f callback_load=%.3f%% max_callback_ms=%.3f\n",
         name.toRawUTF8(),probe.rate,probe.blocks,probe.peak,
         probe.totalBudget>0?100*probe.totalMs/probe.totalBudget:0,probe.maxMs);
  manager.closeAudioDevice();
  return probe.blocks>0&&probe.peak>0?0:23;
}
