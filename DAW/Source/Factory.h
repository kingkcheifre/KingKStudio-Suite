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
                                    {"Additional Instruments", "Choir", 52}, {"Crown Strings","Crown Guitar",-3}, {"Crown Strings","Crown Bass",-4}, {"Crown Strings","Double-Tracked Guitar",-5}};
constexpr int patchCount = int(std::size(patches));
#include "Strings.h"
struct Sound {
  int id = -1;
  String mapPath, sfPath;
  int sfPreset=0;
  std::shared_ptr<tsf> external;
  static std::shared_ptr<tsf> openBank(const String& path){
    if(!File::isAbsolutePath(path))return {};
    File f(path);
    if(!f.hasFileExtension("sf2")||f.getSize()>200000000)return {};
    MemoryBlock bytes;
    if(!f.loadFileAsData(bytes)||bytes.getSize()<1024)return {};
    return {tsf_load_memory(bytes.getData(),int(bytes.getSize())),tsf_close};
  }
  std::shared_ptr<const StringBank> custom;
  int edges[4]{25,50,75,100};
  int panL=-100,panR=100,levelL=0,levelR=0,lag=6,rightTone=-1,rightPick=-1;
  int fretSpan=0,velocityCurve=0;
  Performance performance;
  int extra=0,drop=0,position=0,strum=0,preferred=0,attackStyle=1,pickup=0;
  bool metal=true;int pickMode=0,tone=0,technique=0;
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
    auto *node = e.createNewChildElement("Factory");performance.save(*node);
    if(sfPath.isNotEmpty()){node->setAttribute("sf2",sfPath);node->setAttribute("sfPreset",sfPreset);}
    node->setAttribute("extraStrings",extra);node->setAttribute("drop",drop);
    node->setAttribute("fretPosition",position);node->setAttribute("strum",strum);
    node->setAttribute("fretSpan",fretSpan);node->setAttribute("velocityCurve",velocityCurve);
    node->setAttribute("preferredString",preferred);node->setAttribute("attackStyle",attackStyle);node->setAttribute("pickup",pickup);
    if(mapPath.isNotEmpty())node->setAttribute("regionMap",mapPath);
    for(int i=0;i<4;i++)node->setAttribute("edge"+String(i),edges[i]);
    node->setAttribute("panL",panL);node->setAttribute("panR",panR);
    node->setAttribute("levelL",levelL);node->setAttribute("levelR",levelR);
    node->setAttribute("lag",lag);node->setAttribute("rightTone",rightTone);node->setAttribute("rightPick",rightPick);
    node->setAttribute("tone",tone);node->setAttribute("technique",technique);node->setAttribute("id", id);node->setAttribute("metal",metal);node->setAttribute("pickMode",pickMode);
    for (int i = 0; i < 16; i++)
      node->setAttribute("p" + String(i), v[i]);
  }
  void read(XmlElement &e) {
    if (auto *node = e.getChildByName("Factory")) {performance.read(*node);
      sfPath=node->getStringAttribute("sf2");sfPreset=node->getIntAttribute("sfPreset");
      external=openBank(sfPath);
      extra=jlimit(0,2,node->getIntAttribute("extraStrings"));drop=jlimit(0,5,node->getIntAttribute("drop"));
      position=jlimit(0,17,node->getIntAttribute("fretPosition"));strum=jlimit(0,35,node->getIntAttribute("strum"));
      fretSpan=jlimit(0,12,node->getIntAttribute("fretSpan"));velocityCurve=jlimit(0,2,node->getIntAttribute("velocityCurve"));
      preferred=jlimit(0,8,node->getIntAttribute("preferredString"));attackStyle=jlimit(1,4,node->getIntAttribute("attackStyle",1));pickup=jlimit(0,16,node->getIntAttribute("pickup"));
      mapPath=node->getStringAttribute("regionMap");custom.reset();
      if(File::isAbsolutePath(mapPath)&&File(mapPath).hasFileExtension("txt;kkmap"))custom=std::make_shared<StringBank>(false,File(mapPath));
      for(int i=0;i<4;i++)edges[i]=jlimit(i?edges[i-1]+1:1,123+i,node->getIntAttribute("edge"+String(i),25*(i+1)));
      panL=jlimit(-100,100,node->getIntAttribute("panL",-100));panR=jlimit(-100,100,node->getIntAttribute("panR",100));
      levelL=jlimit(-60,12,node->getIntAttribute("levelL"));levelR=jlimit(-60,12,node->getIntAttribute("levelR"));
      lag=jlimit(0,30,node->getIntAttribute("lag",6));rightTone=jlimit(-1,4,node->getIntAttribute("rightTone",-1));rightPick=jlimit(-1,2,node->getIntAttribute("rightPick",-1));
      tone=jlimit(0,4,node->getIntAttribute("tone"));technique=jlimit(0,19,node->getIntAttribute("technique"));id = node->getIntAttribute("id", -1);metal=node->getBoolAttribute("metal",true);pickMode=jlimit(0,4,node->getIntAttribute("pickMode",0));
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
  std::unique_ptr<Strings> strings;
  tsf synth{};
  tsf_preset preset{};
  std::array<tsf_voice, 128> voices{};
  std::vector<tsf_region> regions;
  std::vector<float> generated;
  Sound sound;
  float glide[128]{},noteBend[128]{};int bendKey=-1;float wheel=0;
  int wheelRange=2,rpnMSB=127,rpnLSB=127;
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
    if(program<=-3){strings=std::make_unique<Strings>(program,sound.custom.get());return;}
    if (program >= 0) {
      auto *bank = sound.sfPath.isEmpty()?soundBank():sound.external.get();
      if (!bank)
        return;
      int ix = sound.external?sound.sfPreset:tsf_get_presetindex(bank, 0, program);
      if (!isPositiveAndBelow(ix,bank->presetNum))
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
    if(strings){strings->panic();return;}
    for (auto &v : voices)
      v.playingPreset = -1;
    for (auto &h : sustained)
      h = false;
    pedal = false;std::fill_n(noteBend,128,0.f);bendKey=-1;wheel=0;
    last = -1;
    for (auto &f : lp)
      f = {};
    for (auto &f : hp)
      f = {};
  }
  void event(MidiMessage m) {
    if(m.getChannel()==16&&m.isControllerOfType(116)){bendKey=m.getControllerValue();return;}
    if(m.isPitchWheel()){
      float amount=(m.getPitchWheelValue()-8192)/8192.f;
      if(m.getChannel()==16&&bendKey>=0)noteBend[bendKey]=24*amount;
      else wheel=wheelRange*amount;
      bendKey=-1;return;
    }
    if(m.isController()&&m.getChannel()==1){
      if(m.getControllerNumber()==101)rpnMSB=m.getControllerValue();
      if(m.getControllerNumber()==100)rpnLSB=m.getControllerValue();
      if(m.getControllerNumber()==6&&rpnMSB==0&&rpnLSB==0)wheelRange=jlimit(1,24,m.getControllerValue());
    }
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
    if (!strings && !synth.fontSamples)
      return;
    if(!strings)tsf_set_output(&synth, TSF_STEREO_UNWEAVED, int(sr), 0);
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
        if(!strings)for (auto &voice : voices)
          if (voice.playingPreset >= 0)
            tsf_voice_calcpitchratio(&voice, mod + wheel + noteBend[voice.playingKey] + glide[voice.playingKey], float(sr));
        if (v[13] <= 0) {
          for (auto &a : glide)
            a = 0;
        } else {
          float step = float(std::exp(-5. * len / (sr * .001 * v[13])));
          for (auto &a : glide)
            a *= step;
        }
        if(strings){strings->perf=sound.performance;strings->tone=sound.tone;strings->rightTone=sound.rightTone;strings->render(buf,len,sr,v,mod);
          if(strings->doubled){
            float left=Decibels::decibelsToGain(float(sound.levelL),-60.f),right=Decibels::decibelsToGain(float(sound.levelR),-60.f);
            for(int j=0;j<len;j++){
              float a=buf[j]*left,b=buf[len+j]*right;
              buf[j]=a*jmin(1.f,1-sound.panL*.01f)+b*jmin(1.f,1-sound.panR*.01f);
              buf[len+j]=a*jmin(1.f,1+sound.panL*.01f)+b*jmin(1.f,1+sound.panR*.01f);
            }
          }}else tsf_render_float(&synth, buf, len, 0);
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
      if(strings){strings->perf=sound.performance;strings->rows=patches[sound.id].program==-4?4+sound.extra:6+sound.extra;
        strings->position=sound.position;strings->drop=sound.drop;strings->strum=sound.strum;
        strings->fretSpan=sound.fretSpan;strings->velocityCurve=sound.velocityCurve;
        strings->preferred=sound.preferred;strings->pickup=sound.pickup;
        strings->attackStyle=sound.attackStyle>=3&&!sound.custom&&
          !(strings->bass&&sound.attackStyle==3)?1:sound.attackStyle;
        if(strings->bass&&sound.pickMode==4)strings->attackStyle=3;
        std::copy_n(sound.edges,4,strings->edges);strings->automatic=sound.metal;strings->pickMode=sound.pickMode==4?0:sound.pickMode;strings->artDefault=sound.technique;strings->lag=sound.lag;strings->rightPick=sound.rightPick;strings->event(meta.getMessage(),int(v[12]),v[11]*.01);}else event(meta.getMessage());
    }
    render(n);
  }
};
} // namespace kks
