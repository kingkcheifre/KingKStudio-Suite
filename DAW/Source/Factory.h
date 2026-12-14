#pragma once
#define TSF_IMPLEMENTATION
#include "../vendor/tsf.h"
namespace kks {
using namespace juce;
struct Patch {
  const char *family;
  const char *name;
  int program;
};
inline constexpr Patch patches[] = {{"Keys", "Acoustic Grand Piano", 0},
                                    {"Keys", "Electric Piano", 4},
                                    {"Keys", "Organ", 19},
                                    {"Keys", "Harpsichord", 6},
                                    {"Brass", "Trumpet", 56},
                                    {"Brass", "Trombone", 57},
                                    {"Brass", "French Horn", 60},
                                    {"Brass", "Brass Ensemble", 61},
                                    {"Strings", "Violin", 40},
                                    {"Strings", "Cello", 42},
                                    {"Strings", "String Ensemble", 48},
                                    {"Strings", "Pizzicato Strings", 45},
                                    {"Woodwinds", "Flute", 73},
                                    {"Woodwinds", "Clarinet", 71},
                                    {"Woodwinds", "Saxophone", 65},
                                    {"Bells & Mallets", "Glockenspiel", 9},
                                    {"Bells & Mallets", "Marimba", 12},
                                    {"Bells & Mallets", "Vibraphone", 11},
                                    {"Bells & Mallets", "Tubular Bells", 14},
                                    {"Bells & Mallets", "Celesta", 8},
                                    {"Synthesizers", "Lead", 81},
                                    {"Synthesizers", "Pad", 89},
                                    {"Synthesizers", "Pluck", 87},
                                    {"Synthesizers", "Bass", 38},
                                    {"Synthesizers", "Sub Bass", -1},
                                    {"Synthesizers", "808", -2},
                                    {"Additional Instruments", "Acoustic Guitar", 25},
                                    {"Additional Instruments", "Electric Bass", 33},
                                    {"Additional Instruments", "Choir", 52}};
constexpr int patchCount = int(std::size(patches));
struct Sound {
  int id = -1;
  struct Spec {
    const char *name;
    const char *unit;
    double lo, hi, step;
  };
  static constexpr Spec spec[] = {{"Gain", " dB", -60, 12, .1},      {"Pan", " %", -100, 100, 1},
                                  {"Attack", " ms", 0, 3000, .1},    {"Decay", " ms", 1, 5000, 1},
                                  {"Sustain", " %", 0, 100, 1},      {"Release", " ms", 5, 4000, 1},
                                  {"Pitch", " st", -24, 24, 1},      {"Fine", " ct", -100, 100, 1},
                                  {"Low pass", " Hz", 80, 20000, 1}, {"High pass", " Hz", 15, 5000, 1},
                                  {"Resonance", " Q", .4, 5, .01},   {"Velocity", " %", 0, 100, 1},
                                  {"Polyphony", "", 1, 32, 1},       {"Glide", " ms", 0, 1000, 1},
                                  {"Vibrato", " ct", 0, 100, 1},     {"Rate", " Hz", .1, 12, .1}};
  double v[16] = {-12, 0, 2, 1400, 85, 240, 0, 0, 18000, 20, .71, 90, 16, 0, 0, 5};
  bool valid() const { return isPositiveAndBelow(id, patchCount); }
  void save(XmlElement &e) const {
    if (!valid())
      return;
    auto *node = e.createNewChildElement("Factory");
    node->setAttribute("id", id);
    for (int i = 0; i < 16; i++)
      node->setAttribute("p" + String(i), v[i]);
  }
  void read(XmlElement &e) {
    if (auto *node = e.getChildByName("Factory")) {
      id = node->getIntAttribute("id", -1);
      for (int i = 0; i < 16; i++) {
        double x = node->getDoubleAttribute("p" + String(i), v[i]);
        if (std::isfinite(x))
          v[i] = jlimit(spec[i].lo, spec[i].hi, x);
      }
    }
  }
};
inline File bankFile() {
  return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("FluidR3_GM.sf2");
}
inline tsf *soundBank() {
  static std::unique_ptr<tsf, decltype(&tsf_close)> bank(
      []() -> tsf * {
        MemoryBlock b;
        if (!bankFile().loadFileAsData(b) || b.getSize() > 200000000)
          return nullptr;
        return tsf_load_memory(b.getData(), int(b.getSize()));
      }(),
      tsf_close);
  return bank.get();
}
// Own all mutable voice state. Only the immutable sample pool is shared.
struct Player {
  tsf synth{};
  tsf_preset preset{};
  std::array<tsf_voice, 128> voices{};
  std::vector<tsf_region> regions;
  std::vector<float> generated;
  Sound sound;
  float glide[128]{};
  int last = -1;
  double phase = 0;
  bool pedal = false;
  bool sustained[128]{};
  struct Filter {
    double s1 = 0, s2 = 0;
    double run(double x, double g, double damp, bool high) {
      double v = (s1 + g * (x - s2)) / (1 + g * (g + damp)), low = s2 + g * v;
      s1 = 2 * v - s1;
      s2 = 2 * low - s2;
      return high ? x - damp * v - low : low;
    }
  } lp[2], hp[2];
  Player(Sound config) : sound(config) {
    int program = patches[sound.id].program;
    if (program >= 0) {
      auto *bank = soundBank();
      if (!bank)
        return;
      int ix = tsf_get_presetindex(bank, 0, program);
      if (ix < 0)
        return;
      auto &src = bank->presets[ix];
      regions.assign(src.regions, src.regions + src.regionNum);
      synth.fontSamples = bank->fontSamples;
    } else {
      generated.resize(44100 * 4 + 4);
      for (int j = 0; j < int(generated.size()); j++) {
        double t = j / 44100., p = MathConstants<double>::twoPi *
                                   (55 * t + (program == -2 ? 2.1 * (1 - std::exp(-44 * t)) : 0));
        generated[j] = float(.58 * std::tanh(std::sin(p) * (program == -2 ? 2.2 : 1.1)) *
                             (program == -2 ? std::exp(-1.45 * t) : 1.));
      }
      synth.fontSamples = generated.data();
      tsf_region r{};
      r.hikey = r.hivel = 127;
      r.sample_rate = 44100;
      r.pitch_keycenter = 33;
      r.pitch_keytrack = 100;
      r.end = 44100 * 4;
      r.initialFilterFc = 13500;
      if (program == -1) {
        r.loop_mode = TSF_LOOPMODE_CONTINUOUS;
        r.loop_start = 44100;
        r.loop_end = 88199;
      }
      regions.push_back(r);
    }
    preset.regions = regions.data();
    preset.regionNum = int(regions.size());
    synth.presets = &preset;
    synth.presetNum = 1;
    synth.voices = voices.data();
    synth.voiceNum = synth.maxVoiceNum = int(voices.size());
    panic();
  }
  void panic() {
    for (auto &v : voices)
      v.playingPreset = -1;
    for (auto &h : sustained)
      h = false;
    pedal = false;
    last = -1;
    for (auto &f : lp)
      f = {};
    for (auto &f : hp)
      f = {};
  }
  void event(MidiMessage m) {
    if (m.isAllNotesOff() || m.isAllSoundOff()) {
      panic();
      return;
    }
    if (m.isControllerOfType(64)) {
      pedal = m.getControllerValue() >= 64;
      if (!pedal)
        for (int i = 0; i < 128; i++)
          if (sustained[i]) {
            tsf_note_off(&synth, 0, i);
            sustained[i] = false;
          }
      return;
    }
    int key = m.isNoteOnOrOff() ? m.getNoteNumber() : 0;
    auto *v = sound.v;
    if (m.isNoteOff()) {
      if (pedal)
        sustained[key] = true;
      else
        tsf_note_off(&synth, 0, key);
    }
    if (!m.isNoteOn())
      return;
    if (sustained[key]) {
      tsf_note_off(&synth, 0, key);
      sustained[key] = false;
    }
    unsigned order[128];
    int count = 0;
    for (auto &voice : voices)
      if (voice.playingPreset >= 0) {
        bool seen = false;
        for (int j = 0; j < count; j++)
          seen |= order[j] == voice.playIndex;
        if (!seen)
          order[count++] = voice.playIndex;
      }
    if (count >= int(v[12])) {
      auto oldest = *std::min_element(order, order + count);
      for (auto &voice : voices)
        if (voice.playIndex == oldest)
          voice.playingPreset = -1;
    }
    glide[key] = last >= 0 && v[13] > 0 ? float(last - key) : 0;
    last = key;
    for (auto &r : regions) {
      r.ampenv.attack = float(v[2] * .001);
      r.ampenv.decay = float(v[3] * .001);
      r.ampenv.sustain = float(v[4] * .01);
      r.ampenv.release = float(v[5] * .001);
      r.ampenv.keynumToDecay = 0;
    }
    tsf_note_on(&synth, 0, key, float(1 - (1 - m.getFloatVelocity()) * v[11] * .01));
  }
  void process(AudioBuffer<float> &out, MidiBuffer &events, int n, double sr) {
    if (!synth.fontSamples)
      return;
    tsf_set_output(&synth, TSF_STEREO_UNWEAVED, int(sr), 0);
    auto *v = sound.v;
    double g = std::tan(MathConstants<double>::pi * jmin(.45, v[8] / sr)),
           hi = std::tan(MathConstants<double>::pi * jmin(.45, v[9] / sr));
    int at = 0;
    auto render = [&](int end) {
      while (at < end) {
        int len = jmin(64, end - at);
        float buf[128];
        float mod = float(v[6] + (v[7] + v[14] * std::sin(phase)) * .01);
        phase = std::fmod(phase + MathConstants<double>::twoPi * v[15] * len / sr,
                          MathConstants<double>::twoPi);
        for (auto &voice : voices)
          if (voice.playingPreset >= 0)
            tsf_voice_calcpitchratio(&voice, mod + glide[voice.playingKey], float(sr));
        if (v[13] <= 0) {
          for (auto &a : glide)
            a = 0;
        } else {
          float step = float(std::exp(-5. * len / (sr * .001 * v[13])));
          for (auto &a : glide)
            a *= step;
        }
        tsf_render_float(&synth, buf, len, 0);
        for (int c = 0; c < 2; c++) {
          double amp = Decibels::decibelsToGain(v[0], -60.) * jmin(1., 1 + (c ? 1 : -1) * v[1] * .01);
          for (int j = 0; j < len; j++)
            out.addSample(c, at + j,
                          float(amp * lp[c].run(hp[c].run(buf[c * len + j], hi, 1.414, true), g,
                                                1 / v[10], false)));
        }
        at += len;
      }
    };
    for (auto meta : events) {
      render(jlimit(0, n, meta.samplePosition));
      event(meta.getMessage());
    }
    render(n);
  }
};
} // namespace kks
