#pragma once
#include "Graph.h"
#include <bitset>
#include "Recorder.h"
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define Rectangle Win32GdiRectangle
#include <windows.h>
#undef Rectangle
#undef MessageBox
#undef near
#undef far
#endif
namespace kks {
#include "MonitorRing.h"
struct Engine final : MidiInputCallback, AudioIODeviceCallback, RecordingState {
  AudioDeviceManager devices;
  std::atomic<bool> outputReceived{false};
  TimeSliceThread disk{"KingK disk writer"};
  Library samples;
  std::atomic<int> armed{-1},monitorStrip{-1};
  std::atomic<bool> suspended{false};
  std::atomic<MonitorRing*> exportMonitor{nullptr};
  void setExportMonitor(MonitorRing* p){
    const ScopedLock guard(devices.getAudioCallbackLock());exportMonitor.store(p);
  }
  std::unique_ptr<StemWorkers> stemWorkers;
  MixGraph graph;
  uint64 publishedGraph=0; // Message-thread publications, including temporary auditions.
  struct MeterFeed {
    struct Sample {float a,b,l,r,gr;};
    static constexpr unsigned size=65536;
    std::unique_ptr<Sample[]> data{new Sample[size]};
    std::atomic<unsigned> read{0},write{0};
    std::atomic<bool> active{false};
    void push(Sample x){
      auto i=write.load(std::memory_order_relaxed);
      if(i-read.load(std::memory_order_acquire)>=size)return;
      data[i%size]=x;write.store(i+1,std::memory_order_release);
    }
  } feed;
  ImperialMaster guardFX;
  GuardSettings guardConfig;
  std::atomic<float> reduction{0};
  Buffer sum{2, 512};
  void suspend() {
    const ScopedLock guard(devices.getAudioCallbackLock());
    suspended = true;
  }
  void resume() { suspended = false; }
  std::unique_ptr<Capture> rec;
  double loopIn = 0, end = 0, sr = 48000, bpm = 110, position = 0;
  std::atomic<float> clickLevel{1.f};
  std::atomic<bool> auditionEditor{false};
  int quietSamples=0;
  bool running = false, click = false, loop = false;
  float comparisonLast[2]{},comparisonFrom[2]{};
  int smoothLeft=0,smoothLength=1;
  void smoothComparison(bool starting=false){
    if(!running&&!starting)return;
    smoothLeft=smoothLength=jmax(1,roundToInt(sr*.003));
    for(int c=0;c<2;c++)comparisonFrom[c]=comparisonLast[c];
  }
  std::atomic<float> compareLevel{1.f};
  float master = 1;
  int numerator = 4, denominator = 4;
  int input = 0, mode = 0;
  std::atomic<double> cursor{0}, countLeft{0},effectiveTempo{110};
  std::atomic<bool> tempoAutomated{false};
  std::atomic<bool> playing{false}, monitor{false}, interrupted{false};
  std::atomic<float> inPeak{0}, left{0}, right{0};
  std::atomic<int> drops{0};
  std::atomic<int> midiTarget{-1};
  struct Incoming {
    int key, vel;
    double time;
  };
  std::array<Incoming, 512> inputEvents{};
  int inputCount = 0;
  uint8 liveVel[128]{};
  int panicStrip = -1;
  int lead = 0, totalLead = 0;
  std::vector<LayerPart> layerParts;
  Lane sampleTarget;
  int sampleStrip = -1;
  std::bitset<128> liveHeld;
  bool pedalling = false;
  // Written under the MIDI callback lock. Keep independent sources for coincident pitches.
  struct Lights {
    std::array<uint16_t,128> held{};
    std::bitset<128> on;
    bool sustain=false;
    void note(int k,bool down){
      if(down){if(held[k]<65535)++held[k];on.set(k);}
      else if(held[k]&&!--held[k]&&!sustain)on.reset(k);
    }
    void pedal(bool down){
      sustain=down;
      if(!down)for(int k=0;k<128;++k)if(!held[k])on.reset(k);
    }
  };
  std::array<Lights,17> lights{};
  // Coalesce high-rate controller input until the next GUI tick.
  std::array<int,2048> ccPending{};
  std::bitset<2048> ccChanged,ccPressed;
  void handleIncomingMidiMessage(MidiInput *, const MidiMessage &msg) override {
    if (!msg.isNoteOnOrOff() && !msg.isController() && !msg.isPitchWheel())
      return;
    const ScopedLock lock(devices.getAudioCallbackLock());
    int ix = midiTarget;
    if (suspended)
      return;
    if (msg.isNoteOnOrOff()) {
      int key = msg.getNoteNumber();
      int vel = msg.isNoteOn() ? msg.getVelocity() : 0;
      lights[msg.getChannel()].note(key,vel!=0);
      if (inputCount < 512)
        inputEvents[inputCount++] = {key, vel, Time::getMillisecondCounterHiRes()};
      if (sampleTarget.data) {
        pianoKey(key, vel != 0, sampleTarget, -1, vel,true);
        return;
      }
      liveHeld.set(key, vel > 0);
      liveVel[key] = uint8(vel);
    }
    if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
      silenceKeys();
      inputEvents[inputCount++] = {-1, 0, 0};
      return;
    }
    if(msg.isController()&&msg.getControllerNumber()<120){
      int key=(msg.getChannel()-1)*128+msg.getControllerNumber();
      ccPending[key]=msg.getControllerValue();
      ccChanged.set(key);
      if(msg.getControllerValue()>=64)ccPressed.set(key);
    }
    if (msg.isControllerOfType(64)) {
      pedalling = msg.getControllerValue() >= 64;
      lights[msg.getChannel()].pedal(pedalling);lights[0].pedal(pedalling);
      if (!pedalling)
        for (auto &v : voices)
          if (v.sustained)
            v.active = v.sustained = false;
    }
    if (ix == -1)
      return;
    if (live != ix) {
      pending.clear();
      live = ix;
    }
    auto copy = msg;
    copy.setChannel(1);
    pending.addEvent(copy, 0);
    tail = int(sr * 5);
  }
  Engine() {
    disk.startThread();
    devices.addMidiInputDeviceCallback({}, this);
  }
  ~Engine() override {
    devices.removeMidiInputDeviceCallback({}, this);
    devices.removeAudioCallback(this);
    rec.reset();
    disk.stopThread(5000);
  }
  struct Voice {
    Audio sample;
    double pos = 0, speed = 1;
    bool active = false;
    float gain = 1;
    bool sustained = false;
  };
  std::array<Voice, 128> voices;
  Buffer sampleBus{2, 512};
  MidiBuffer pending;
  int live = -1, tail = 0;
  void pianoKey(int note, bool down, const Lane &sample, int target, int velocity = 108,bool incoming=false) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if(!incoming)lights[0].note(note,down);
    auto &v = voices[note];
    liveHeld.set(note, down);
    liveVel[note] = uint8(velocity);
    if (!down && pedalling && v.active) {
      v.sustained = true;
      return;
    }
    v.active = false;
    if (down && sample.data) {
      v = {sample.data, 0, sample.rate / sr * std::exp2((note - 60) / 12.), true, float(velocity) / 108};
      return;
    }
    if (target == -1)
      return;
    if (target != live) {
      pending.clear();
      live = target;
    }
    pending.addEvent(
        down ? MidiMessage::noteOn(1, note, uint8(velocity)) : MidiMessage::noteOff(1, note), 0);
    tail = int(sr * 4);
  }
  void silenceKeys() {
    const ScopedLock guard(devices.getAudioCallbackLock());
    liveHeld.reset();
    lights={};pedalling = false;
    inputCount = 0;
    if (isPositiveAndBelow(live, int(graph.channels.size())) && graph.channels[live]->player)
      graph.channels[live]->player->panic();
    for (auto &v : voices)
      v.active = false;
    pending.clear();
    if(live==-2){
      for(auto& part:layerParts){
        part.voices={};
        if(!part.sample&&isPositiveAndBelow(part.target,int(graph.channels.size()))){
          auto& ch=*graph.channels[part.target];
          ch.releaseLayer=true;
          if(ch.player)ch.player->panic();
        }
      }
      live=-1;tail=512;
    }
    if (live >= 0) {
      panicStrip = live;
      pending.addEvent(MidiMessage::allNotesOff(1), 0);
      pending.addEvent(MidiMessage::allSoundOff(1), 0);
      tail = 512;
    }
  }
  Lane clipPreview;
  Buffer previewBuffer{2, 512};
  std::atomic<double> previewSeconds{-1};
  void previewClip(const Lane &src) {
    Lane temp = src;
    temp.rack.reset();
    temp.peaks.clear();
    const ScopedLock guard(devices.getAudioCallbackLock());
    audition.reset();
    clipPreview = std::move(temp);
    previewSeconds = 0;
  }
  Audio audition;
  std::atomic<float> auditionGain{.35f};
  double auditionAt = 0, ratio = 1;
  void hear(Lane t) {
    const ScopedLock lock(devices.getAudioCallbackLock());
    previewSeconds = -1;
    audition = t.data;
    auditionAt = 0;
    ratio = t.rate / sr;
  }
  // A plain cut adds one source, never a new destination. Prepare its buffers
  // off-lock and retain the running graph, voices, effect tails and MIDI schedule.
  bool appendSlice(const Song& song,int source){
    const int index=int(song.lanes.size())-1;
    const int count=int(graph.channels.size());
    if(!isPositiveAndBelow(source,index)||count!=index+int(!song.clips.empty()))return false;
    const auto& l=song.lanes.back();
    auto& original=*graph.channels[source];
    if(l.bus!=original.lane.bus||l.send!=original.lane.send||!l.data||original.lane.data!=l.data||original.lane.rack!=song.lanes[source].rack||
       l.pattern.isNotEmpty()||l.sound.valid()||l.printed||l.kind!="audio"||
       l.rack->split||!l.rack->slots.empty()||l.keySource.isNotEmpty()||
       l.parent.isNotEmpty()||original.key>=0||original.parent>=0||
       !original.curves.empty()||original.time.arrival!=0||original.time.own!=0)return false;
    auto extra=std::make_unique<MixGraph::Channel>();
    extra->lane=l;extra->lane.peaks.clear();extra->work.setSize(2,512);extra->midi.ensureSize(65536);
    extra->audible=original.audible;extra->bus=original.bus;extra->send=original.send;
    extra->room.prepare(sr,l.crown.room);
    auto& t=extra->time;t.arrivals.setSize(2,512);t.key.setSize(2,512);
    t.phase.setup(l.alignSamples);t.master.setup(graph.pdc-graph.masterDelay);
    if(extra->bus>=0)t.direct.setup(graph.channels[extra->bus]->time.arrival);
    if(extra->send>=0)t.send.setup(graph.channels[extra->send]->time.arrival);
    // The optional shared pattern return always follows the last user lane.
    std::vector<std::unique_ptr<MixGraph::Channel>> next(count+1);
    auto order=graph.order;
    for(int& i:order)if(i==index)++i;
    order.insert(order.begin(),index);
    next[index]=std::move(extra);
    const ScopedLock lock(devices.getAudioCallbackLock());
    original.lane.trim=song.lanes[source].trim;
    original.lane.fadeTrail=song.lanes[source].fadeTrail;
    original.lane.cutTail=song.lanes[source].cutTail;
    for(int i=0;i<count;i++)next[i+(i==index)]=std::move(graph.channels[i]);
    graph.channels.swap(next);graph.order.swap(order);++publishedGraph;
    return true;
  }
  void publish(const Song &s) {
    MixGraph next;
    next.build(s, samples,&graph);
    if(next.stems.size()>=3&&!stemWorkers)stemWorkers=std::make_unique<StemWorkers>();
    next.workers=stemWorkers.get();
    for(auto& c:next.channels)c->room.prepare(sr,c->lane.crown.room);
    next.preparePitch(sr);
    double duration = next.tempo.realAt(s.end());
    const ScopedLock guard(devices.getAudioCallbackLock());
    bool same = graph.channels.size() == next.channels.size();
    for (int i = 0; i < int(jmin(graph.channels.size(),next.channels.size())); i++) {
        auto &a = *graph.channels[i];
        auto &b = *next.channels[i];
        if (a.lane.rack->id != b.lane.rack->id) {
          if (i < int(s.lanes.size()))
            same = false;
          continue;
        }
        if(a.lane.crown.room==b.lane.crown.room&&!graph.reset)
          a.room.fx.swap(b.room.fx);
        b.pitchActive=a.pitchActive;
        if (b.keepPlayer && b.lane.sound.valid() && !b.lane.printed) {
          a.player->sound = b.lane.sound;
          a.player.swap(b.player);
        }
      }
    if(same)for(size_t j=0;j<graph.channels.size();++j)
      next.channels[j]->releaseLayer=graph.channels[j]->releaseLayer;
    if (same && !graph.reset)
      next.reset = false;
    if(next.masterSpace)next.masterSpace->lane.rack->prepare(sr);
    next.setupGuard(s,sr);
    next.spaceTail=graph.spaceTail;
    quietSamples=0;
    double editPosition=graph.tempo.nominalAt(position);
    graph.releaseAutomation();std::swap(graph, next);++publishedGraph;
    position=graph.tempo.realAt(editPosition);cursor=editPosition;
    tempoAutomated=!graph.tempo.segments.empty();effectiveTempo=graph.tempo.bpmAt(position);
    if(naturalEnd!=duration||s.loop||s.rangeOnly)seekThrough=0;
    naturalEnd=duration;
    end=jmax(duration,seekThrough);
    bpm = s.bpm;
    numerator = s.numerator;
    denominator = s.denominator;
    guardConfig=s.finalGuard();guardFX.setup(guardConfig,sr);
    master = Decibels::decibelsToGain(s.master, -60.f);
    click = s.click;
    loop = s.loop;
    loopIn = 0;
    if ((loop||s.rangeOnly) && s.outPoint > s.inPoint && s.outPoint <= s.end()+1.e-6) {
      loopIn = graph.tempo.realAt(s.inPoint);
      end = graph.tempo.realAt(s.outPoint);
    }
  }
  void route(int channel, int format) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (rec)
      return;
    input = channel;
    mode = format;
    monitor = false;
  }
  float lastTransport[2]{},seekFrom[2]{};
  int seekRamp=0,seekLength=1;
  double naturalEnd=0,seekThrough=0;
  void seek(double t,double extent=0) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (!rec) {
      if(seekThrough>0){end=naturalEnd;seekThrough=0;}
      if(extent>0&&end>0&&end==naturalEnd&&!loop&&graph.tempo.realAt(t)>=end){
        // Permit audition in the silent part of a measure without lengthening the project.
        const double bar=240.*numerator/(bpm*denominator);
        end=seekThrough=graph.tempo.realAt(jmax(extent,(std::floor(t/bar)+1)*bar));
      }
      if(running){
        seekFrom[0]=lastTransport[0];seekFrom[1]=lastTransport[1];
        seekRamp=seekLength=jmax(1,int(sr*.003));
      }else seekRamp=0;
      guardFX.clear();
      cursor = jmax(0.,t);position=graph.tempo.realAt(cursor.load());
      effectiveTempo=graph.tempo.bpmAt(position);
      graph.chase=running;
      graph.reset = true;
    }
  }
  void play(bool on) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (rec)
      return;
    if (on && (position >= end||position<loopIn) && end > 0)
      position = loopIn;
    // Bridge the last output to the live graph (including its tails) on either edge.
    if(on!=running)smoothComparison(on);
    graph.reset = true;graph.chase=on;
    if(!on){
      if(running)tail=jmax(tail,512);
      seekRamp=0;graph.releaseAutomation();
    }
    playing = running = on;
    cursor = graph.tempo.nominalAt(position);
  }
  bool begin(File folder, String name, bool count, int latency) {
    if (rec || folder.createDirectory().failed() || folder.getBytesFreeOnVolume() < 16777216)
      return false;
    auto c = std::make_unique<Capture>();
    {
      const ScopedLock guard(devices.getAudioCallbackLock());
      c->rate = sr;
    }
    for (int i = 0; i < (mode == 2 ? 2 : 1); i++) {
      Take t;
      t.first = mode ? i : input;
      t.channels = mode == 1 ? 2 : 1;
      auto stem = File::createLegalFileName(name) + (mode == 2 ? " input " + String(i + 1) : String()) +
                  " - Take ";
      int index = 1;
      do {
        t.lane.name = stem + String(index++).paddedLeft('0', 2);
        t.lane.file = folder.getChildFile(t.lane.name + ".wav");
      } while (t.lane.file.exists());
      if (!t.lane.file.create().wasOk())
        return false;
      auto out = t.lane.file.createOutputStream();
      if (!out || out->failedToOpen())
        return false;
      auto *w = WavAudioFormat().createWriterFor(out.get(), c->rate, unsigned(t.channels), 24, {}, 0);
      if (!w)
        return false;
      out.release();
      t.writer = std::make_unique<Take::Writer>(w, disk, 262144);
      t.writer->setFlushInterval(int(c->rate));
      c->takes.push_back(std::move(t));
    }
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (c->rate != sr)
      return false;
    c->remaining = count ? int64(std::round(sr * 240 * numerator / denominator / bpm)) : 0;
    for (auto &t : c->takes)
      t.lane.start = jmax(0., position - latency / sr);
    drops = 0;
    interrupted = false;
    countLeft = c->remaining / sr;
    rec = std::move(c);
    playing = running = true;
    return true;
  }
  std::vector<Lane> finish(Library &lib) {
    std::unique_ptr<Capture> done;
    {
      const ScopedLock guard(devices.getAudioCallbackLock());
      running = false;
      playing = false;
      monitor = false;
      countLeft = 0;
      done.swap(rec);
    }
    std::vector<Lane> result;
    if (done)
      for (auto &t : done->takes) {
        t.writer.reset();
        if (done->frames > 0) {
          if (!lib.read(t.lane) || t.lane.data->getNumSamples() != done->frames)
            drops++;
          result.push_back(std::move(t.lane));
        }
      }
    return result;
  }
  void audioDeviceAboutToStart(AudioIODevice *d) override {
    outputReceived = false;
    const auto previousRate = sr;
    sr = d->getCurrentSampleRate();
    if (previousRate > 0 && sr > 0) {
      ratio *= previousRate / sr;
      for (auto& voice : voices)
        if (voice.active) voice.speed *= previousRate / sr;
    }
    graph.reset = true;
    guardFX.setup(guardConfig,sr);guardFX.clear();
    if (!suspended)
      graph.prepare(sr);
    monitor = false;
  }
  void audioDeviceStopped() override {
    outputReceived = false;
    monitor = false;
    running = playing = false;
    if (rec)
      interrupted = true;
    inPeak = left = right = 0;
  }
  void audioDeviceError(const String &) override { interrupted = true; }
  static void peak(std::atomic<float> &meter, float x) {
    if (x > meter.load())
      meter.store(x);
  }
  static float tick(double t, double beats, int meter = 4) {
    double b = t * beats / 60.;
    double f = (b - std::floor(b)) * 60. / beats;
    return f < .035 ? float(.16 * std::sin(f * (int(std::floor(b)) % meter == 0 ? 9600 : 6400)) *
                            std::exp(-110 * f))
                    : 0;
  }
  void audioDeviceIOCallbackWithContext(const float *const *in, int ni, float *const *out, int no, int n,
                                        const AudioIODeviceCallbackContext &) override {
    ScopedNoDenormals guard;
    for (int c = 0; c < no; c++)
      if (out[c])
        FloatVectorOperations::clear(out[c], n);
    if (suspended){
      if(auto* monitor=exportMonitor.load())monitor->readDevice(out,no,n);
      return;
    }
    // Some backends expose sparse physical channel slots, others pack the active pair.
    float* activeOutputs[2]{};
    int activeCount = 0;
    for (int c = 0; c < no && activeCount < 2; ++c)
      if (out[c]) activeOutputs[activeCount++] = out[c];
    out = activeOutputs;
    no = activeCount;
    if (no && n > 0) outputReceived = true;
    auto source = [&](int c) { return c >= 0 && c < ni ? in[c] : nullptr; };
    const float *mono = source(mode ? 0 : input);
    const float *other = mode ? source(1) : mono;
    const int skip = rec ? int(jmin<int64>(rec->remaining, n)) : 0;
    if (rec && running && skip < n) {
      for (auto &t : rec->takes) {
        const float *ptr[2] = {source(t.first), source(t.first + 1)};
        if (!ptr[0] || (t.channels == 2 && !ptr[1])) {
          interrupted = true;
          running = false;
          break;
        }
        ptr[0] += skip;
        if (ptr[1])
          ptr[1] += skip;
        if (!t.writer->write(ptr, n - skip)) {
          drops++;
          interrupted = true;
          running = false;
          break;
        }
      }
      rec->frames += n - skip;
      if (rec->frames > 129000000) {
        interrupted = true;
        running = false;
      }
    }
    float li = 0, ri = 0, ip = 0;
    const bool listen = monitor.load();
    // Instrument editors can initiate their own notes and grooves without MIDI or transport.
    bool liveKeys = graph.spaceTail || tail > 0 || liveHeld.any() || pedalling;
    if(running||listen||liveKeys||graph.reset||!pending.isEmpty()||auditionEditor.load()||panicStrip>=0)
      quietSamples=0;
    liveKeys |= graph.runInstruments && (!graph.canSleep||quietSamples<sr*5);
    tail = jmax(0, tail - n);
    int active[128], voiceCount = 0;
    for (int i = 0; i < 128; i++)
      if (voices[i].active)
        active[voiceCount++] = i;
    liveKeys |= voiceCount > 0;
    if (previewSeconds >= 0 && no > 0) {
      double t = previewSeconds;
      auto &a = clipPreview;
      for (int i = 0; i < n; i += 512) {
        int size = jmin(512, n - i);
        previewBuffer.clear();
        if (!a.mute)
          MixGraph::mix(previewBuffer, a.data, a.rate, 0, a.length(), a.offset,
                        Decibels::decibelsToGain(a.clipGain), 0, t, sr, size, &a, bpm);
        for (int c = 0; c < jmin(2, no); c++)
          if (out[c])
            FloatVectorOperations::copy(out[c] + i, previewBuffer.getReadPointer(c), size);
        t += size / sr;
      }
      double expected = previewSeconds.load();
      if (expected >= 0)
        previewSeconds.compare_exchange_strong(expected, t >= a.length() ? -1. : t);
    }
    int at = 0, next = 0;
    bool loopWrapped = false;
    for (int i = 0; i < n; i++) {
      float a = mono ? mono[i] : 0, b = other ? other[i] : 0;
      ip = jmax(ip, std::abs(a), std::abs(b));
      int arm = monitorStrip.load();
      float met=0;
      float l = listen && arm == -1 ? a : 0, r = listen && arm == -1 ? b : 0;
      if (running && i < skip) {
        float pulse =
            tick((std::round(sr * 240 * numerator / denominator / bpm) - rec->remaining + i) / sr,
                 bpm * denominator / 4, numerator);
        met += pulse;
      } else if (running || listen || liveKeys) {
        double renderEnd=end+(loop||rec?0.:(graph.pdc+guardFX.delay)/sr);
        if (running && !rec && position >= renderEnd - 1.e-10 && end > 0) {
          if (loop) {
            position = loopIn;
            loopWrapped = !graph.reset;
            graph.reset = true;
          } else
            running = false;
        }
        if (!rec && end == 0 && !click)
          running = false;
        if (i >= next) {
          at = i;
          int len = jmin(512, n - i);
          if (running && !rec && end > position)
            len = jmin(len, jmax(1, int(jmin(512., std::ceil((end - position) * sr - 1.e-6)))));
          if(running)len=graph.tempo.quantum(position,sr,len);
          if (voiceCount) {
            sampleBus.clear();
            for (int j = 0; j < voiceCount; j++) {
              auto &v = voices[active[j]];
              for (int f = 0; f < len; f++) {
                if (v.pos >= v.sample->getNumSamples()) {
                  v.active = false;
                  break;
                }
                for (int c = 0; c < 2; c++)
                  sampleBus.addSample(
                      c, f,
                      .42f * v.gain *
                          v.sample->getSample(jmin(c, v.sample->getNumChannels() - 1), int(v.pos)));
                v.pos += v.speed;
              }
            }
          }
          if (graph.reset && live != -1 && pending.isEmpty() && !sampleTarget.data) {
            if (pedalling)
              pending.addEvent(MidiMessage::controllerEvent(1, 64, 127), 0);
            for (int k = 0; k < 128; k++)
              if (liveHeld[k])
                pending.addEvent(MidiMessage::noteOn(1, k, liveVel[k]), 0);
          }
          graph.releaseAtEnd=!loop&&!rec&&end>0&&std::abs(position-end)<1./sr;
          graph.tap=feed.active.load(std::memory_order_relaxed);
          graph.render(sum, position, sr, graph.tempo.bpmAt(position), len, running&&(rec||end<=0||position<end-1.e-10), arm, mono ? mono + i : nullptr,
                       other ? other + i : nullptr, listen, -1, live, &pending,
                       voiceCount ? &sampleBus : nullptr, sampleStrip, panicStrip,live==-2?&layerParts:nullptr,
                       loopWrapped);
          loopWrapped = false;
          liveKeys |= graph.spaceTail;
          if(!running&&!listen&&graph.canSleep&&graph.runInstruments){
            bool silent=sum.getMagnitude(0,len)<1.e-8f&&!graph.spaceTail;
            for(auto& c:graph.channels)if(c->work.getMagnitude(0,len)>=1.e-8f){silent=false;break;}
            quietSamples=silent?quietSamples+len:0;
          }
          panicStrip = -1;
          pending.clear();
          next = i + len;
        }
        if (running || listen || liveKeys) {
          float a=sum.getSample(0,i-at),b=sum.getSample(1,i-at);
          if(seekRamp>0){
            float weight=float(seekRamp--)/seekLength;
            a+=(seekFrom[0]-a)*weight;b+=(seekFrom[1]-b)*weight;
          }
          l+=(lastTransport[0]=a);r+=(lastTransport[1]=b);
        }
        if (running) {
          if (click&&(rec||end<=0||position<end)) {
            auto tone = tick(graph.tempo.nominalAt(position), bpm * denominator / 4, numerator);
            met += tone;
          }
          position += 1 / sr;
        }
      }

      if (lead > 0) {
        auto pulse = tick((totalLead - lead--) / sr, bpm * denominator / 4, numerator);
        l += pulse;
        r += pulse;
      }
      if (audition && auditionAt < audition->getNumSamples()) {
        l += auditionGain.load() * audition->getSample(0, int(auditionAt));
        r += auditionGain.load() * audition->getSample(audition->getNumChannels() - 1, int(auditionAt));
        auditionAt += ratio;
      }
      if (no > 0 && out[0])
        l += .5f * out[0][i];
      if (no > 1 && out[1])
        r += .5f * out[1][i];
      l *= master;
      r *= master;
      guardFX.tick(l,r);
      if(graph.tap&&i<next&&feed.active.load(std::memory_order_relaxed))
        feed.push({graph.tapInput[0][i-at],graph.tapInput[1][i-at],l,r,guardFX.gain*graph.movedGuard.gain});
      float compare=compareLevel.load();l*=compare;r*=compare;
      if(smoothLeft>0){
        float u=float(smoothLeft--)/smoothLength;u=u*u*(3-2*u);
        l+=u*(comparisonFrom[0]-l);r+=u*(comparisonFrom[1]-r);
      }
      comparisonLast[0]=l;comparisonLast[1]=r;
      float cue=met*clickLevel.load();l+=cue;r+=cue;
      li = jmax(li, std::abs(l));
      ri = jmax(ri, std::abs(r));
      if (no > 0 && out[0])
        out[0][i] = jlimit(-1.f, 1.f, no == 1 ? (l + r) * .5f : l);
      if (no > 1 && out[1])
        out[1][i] = jlimit(-1.f, 1.f, r);
    }
    if (rec) {
      rec->remaining -= skip;
      countLeft = rec->remaining / sr;
    }
    if(playing&&!running)graph.releaseAutomation();
    cursor = graph.tempo.nominalAt(position);
    if(tempoAutomated)effectiveTempo=graph.tempo.bpmAt(position);
    playing = running;
    reduction=-Decibels::gainToDecibels(guardFX.gain*graph.movedGuard.gain,-90.f);
    peak(left, li);
    peak(right, ri);
    peak(inPeak, ip);
  }
};
} // namespace kks
