#pragma once
#include "Graph.h"
#include <bitset>
#include "Recorder.h"
namespace kks {
struct Engine final : MidiInputCallback, AudioIODeviceCallback, RecordingState {
  AudioDeviceManager devices;
  std::atomic<bool> outputReceived{false};
  TimeSliceThread disk{"KingK disk writer"};
  Library samples;
  std::atomic<int> armed{-1},monitorStrip{-1};
  std::atomic<bool> suspended{false};
  MixGraph graph;
  OutputGuard guardFX;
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
  bool running = false, click = false, loop = false;
  std::atomic<float> compareLevel{1.f};
  float master = 1;
  int numerator = 4, denominator = 4;
  int input = 0, mode = 0;
  std::atomic<double> cursor{0}, countLeft{0};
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
      if (inputCount < 512)
        inputEvents[inputCount++] = {key, vel, Time::getMillisecondCounterHiRes()};
      if (sampleTarget.data) {
        pianoKey(key, vel != 0, sampleTarget, -1, vel);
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
  void pianoKey(int note, bool down, const Lane &sample, int target, int velocity = 108) {
    const ScopedLock guard(devices.getAudioCallbackLock());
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
    pedalling = false;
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
  void publish(const Song &s) {
    MixGraph next;
    next.build(s, samples);
    double duration = s.end();
    const ScopedLock guard(devices.getAudioCallbackLock());
    bool same = graph.channels.size() == next.channels.size();
    if (same)
      for (int i = 0; i < int(next.channels.size()); i++) {
        auto &a = *graph.channels[i];
        auto &b = *next.channels[i];
        if (a.lane.rack->id != b.lane.rack->id) {
          if (i < int(s.lanes.size()))
            same = false;
          continue;
        }
        if (a.player && b.player && a.lane.sound.id == b.lane.sound.id &&
            a.lane.sound.custom==b.lane.sound.custom && a.lane.sound.external==b.lane.sound.external && a.lane.sound.sfPreset==b.lane.sound.sfPreset) {
          a.player->sound = b.lane.sound;
          a.player.swap(b.player);
        }
      }
    if(same)for(size_t j=0;j<graph.channels.size();++j)
      next.channels[j]->releaseLayer=graph.channels[j]->releaseLayer;
    if (same && !graph.reset)
      next.reset = false;
    graph.releaseAutomation();std::swap(graph, next);
    end = duration;
    bpm = s.bpm;
    numerator = s.numerator;
    denominator = s.denominator;
    guardConfig=s.guard;guardFX.setup(guardConfig,sr);
    master = Decibels::decibelsToGain(s.master, -60.f);
    click = s.click;
    loop = s.loop;
    loopIn = 0;
    if ((loop||s.rangeOnly) && s.outPoint > s.inPoint && s.outPoint <= duration+1.e-6) {
      loopIn = s.inPoint;
      end = s.outPoint;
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
  void seek(double t) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (!rec) {
      guardFX.clear();
      cursor = position = jmax(0., t);
      graph.reset = true;
    }
  }
  void play(bool on) {
    const ScopedLock guard(devices.getAudioCallbackLock());
    if (rec)
      return;
    if (on && (position >= end||position<loopIn) && end > 0)
      position = loopIn;
    graph.reset = true;
    if(!on)graph.releaseAutomation();
    playing = running = on;
    cursor = position;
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
    if (suspended)
      return;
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
    bool liveKeys = tail > 0 || liveHeld.any() || pedalling;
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
        if (!rec && position >= renderEnd - 1.e-10 && end > 0) {
          if (loop) {
            position = loopIn;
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
          graph.render(sum, position, sr, bpm, len, running&&(rec||end<=0||position<end-1.e-10), arm, mono ? mono + i : nullptr,
                       other ? other + i : nullptr, listen, -1, live, &pending,
                       voiceCount ? &sampleBus : nullptr, sampleStrip, panicStrip,live==-2?&layerParts:nullptr);
          panicStrip = -1;
          pending.clear();
          next = i + len;
        }
        if (running || listen || liveKeys) {
          l += sum.getSample(0, i - at);
          r += sum.getSample(1, i - at);
        }
        if (running) {
          if (click&&(rec||end<=0||position<end)) {
            auto tone = tick(position, bpm * denominator / 4, numerator);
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
      float compare=compareLevel.load();l*=compare;r*=compare;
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
    cursor = position;
    playing = running;
    reduction=-Decibels::gainToDecibels(guardFX.gain,-90.f);
    peak(left, li);
    peak(right, ri);
    peak(inPeak, ip);
  }
};
} // namespace kks
