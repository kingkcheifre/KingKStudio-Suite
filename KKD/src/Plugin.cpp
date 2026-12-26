#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
 #define NOMINMAX
 #endif
 #define Rectangle WinGdiRectangle
 #include <windows.h>
 #undef Rectangle
 #undef min
 #undef max
 #undef DrawText
#endif
#include <array>
#include <regex>
#include <mutex>
#include <map>
#include <set>
#include <tuple>
#include <cstring>
using namespace juce;
using Buf = AudioBuffer<float>;
using Rect = Rectangle<int>;
const StringArray drums = {"Kick R",    "Kick L",   "Snare",     "Rimshot", "Side stick", "Hat closed",
                           "Hat loose", "Hat open", "Hat foot",  "Rack 1",  "Rack 2",     "Rack 3",
                           "Floor 1",   "Floor 2",  "Crash L",   "Crash R", "Ride",       "Ride bell",
                           "China",     "Splash",   "Overheads", "Room",    "Master"};
const StringArray kits = {"Modern Warfare", "Extinction", "Concrete", "Precision"};
const StringArray maps = {"General MIDI", "MT Power 2", "GGD M&M Halpern", "Superior 3",
                          "EZdrummer 3",  "E-kit CC4",  "SSD5 / GM core"};
const int gm[] = {36, 35, 38, 40, 37, 42, 23, 46, 44, 50, 48, 45, 43, 41, 49, 57, 51, 53, 52, 55};
const StringArray params = {"Gain", "Pan",   "Low",   "Air",     "Comp",      "Attack", "Drive",
                            "Tune", "Decay", "Layer", "OH send", "Room send", "Fade in"};
enum { Gain, Pan, Low, Air, Comp, Punch, Drive, Tune, Decay, Layer, OH, Room, Fade, NP };
const float lo[] = {-60, -1, -12, -12, 0, -1, 0, -12, .08, 0, 0, 0, 0},
            hi[] = {12, 1, 12, 12, 1, 1, 1, 12, 6, 1, 1, 1, 100};
const StringArray returns04 = {"Master",     "Kick",    "Snare",     "Toms", "Hi-Hat",
                               "Crashes",    "Room",    "Overheads", "Ride", "China + Splash",
                               "Percussion", "Group A", "Group B"};
int destination04(int i) {
  constexpr int paths[] = {1,1,2,2,2,4,4,4,4,3,3,3,3,3,5,5,8,8,9,9,7,6,0,10,11,12};
  return isPositiveAndBelow(i,int(std::size(paths))) ? paths[i] : 0;
}
const StringArray mixReadyNames{"Raw Studio","Modern Metalcore","Deathcore","Hardcore","Nu-Metal",
                                 "Progressive Metal","Arena Rock","Classic Metalcore"};
#include "MixerPreset.h"
// v2.0.13/14 saved the unprocessed knobs and a separate processing offset.
// Convert these once on recall so subsequent edits address the audible values.
struct MixVoice { float low,air,comp,attack,trim; };
static constexpr MixVoice mixReadyTable[][4]={
  // kick                        snare                       toms                       metalwork
  {{0,0,0,0,0},                  {0,0,0,0,0},                {0,0,0,0,0},                {0,0,0,0,0}},
  {{2,6,.49f,.59f,-2},         {1,4,.48f,.54f,-1},        {2,3,.40f,.36f,-1},       {-4,3,.18f,.13f,-1}},
  {{3,7,.67f,.74f,-3},         {2,5,.59f,.66f,-2},        {3,4,.55f,.50f,-2},       {-5,2,.27f,.19f,-1}},
  {{2,3,.45f,.50f,-1},         {3,3,.57f,.70f,-1},        {2,2,.43f,.41f,-1},       {-3,2,.22f,.21f,-1}},
  {{5,2,.56f,.42f,-2},         {1,5,.44f,.43f,-1},        {4,1,.48f,.32f,-1},       {-4,1,.24f,.08f,0}},
  {{1,4,.28f,.40f,-1},         {1,3,.27f,.38f,-1},        {1,3,.22f,.32f,-1},       {-3,4,.10f,.10f,-2}},
  {{3,2,.34f,.33f,-1},         {2,2,.31f,.35f,0},         {2,1,.26f,.24f,0},        {-2,2,.14f,.06f,-1}},
  {{4,1,.40f,.20f,-1},         {-1,3,.36f,.18f,0},        {1,1,.30f,.12f,-1},       {-6,3,.20f,-.07f,-1}}
};
struct Strip {
  float start = 0, end = 1;
  int group = -1;
  String name;
  float p[NP] = {0, 0, 0, 0, 0, 0, 0, 0, 4, 0, .7f, .35f, 0};
  bool mute = false, solo = false, flip = false;
  int bus = 0;
  float bass[6]{}, smooth[6]{}, env = 0, fast = 0;
};
struct Sample {
  std::unique_ptr<MemoryMappedFile> mapping;
  const float* multi = nullptr;
  const uint8_t* crocell=nullptr;
  int crocellChannels[15]{};
  int frames = 0;
  bool metalMic=false;
  const uint8_t* baked=nullptr;
  std::shared_ptr<Sample> original;
  int bakedPrimary=-1,bakedSecondary=-1;
  int length() const { return (multi||baked||crocell) ? frames : pcm.getNumSamples(); }
  Buf pcm;
  double rate = 0;
  File file;
  bool read(File f) {
    static AudioFormatManager formats;
    static std::once_flag once;
    std::call_once(once, [] { formats.registerBasicFormats(); });
    std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(f));
    if (!r || r->lengthInSamples < 2 || r->sampleRate < 8000 || r->sampleRate > 192000 ||
        r->lengthInSamples > r->sampleRate * 30)
      return false;
    rate = r->sampleRate;
    pcm.setSize(2, (int)r->lengthInSamples);
    file = f;
    return r->read(&pcm, 0, pcm.getNumSamples(), 0, true, true);
  }
};
using Sound = std::shared_ptr<Sample>;
File home() {
  auto test = SystemStats::getEnvironmentVariable("KKD_HOME", "");
  if (File::isAbsolutePath(test))
    return File(test);
  return File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("KingKStudio/KingKDrums");
}
File root() {
  // Resolve the factory library relative to the host as well as the plug-in.
  // Hosts may change the process working directory during VST3 discovery.
  auto cwd = File::getCurrentWorkingDirectory().getChildFile("bank");
  if (cwd.getChildFile("manifest.json").existsAsFile()) return cwd;
  for (auto location : {File::hostApplicationPath, File::currentApplicationFile}) {
    auto dir = File::getSpecialLocation(location).getParentDirectory();
    for (int i = 0; i < 8 && dir != File(); ++i, dir = dir.getParentDirectory()) {
      auto bank = dir.getChildFile("PrivateRC1Bank");
      if (bank.getChildFile("manifest.json").existsAsFile()) return bank;
    }
  }
  auto local = SystemStats::getEnvironmentVariable("LOCALAPPDATA", "");
  if (File::isAbsolutePath(local)) {
    auto bank = File(local).getChildFile("KingKStudio/Suite2/PrivateRC1Bank");
    if (bank.getChildFile("manifest.json").existsAsFile()) return bank;
  }
  return File::getSpecialLocation(File::commonApplicationDataDirectory)
           .getChildFile("KingKStudio/KingKDrums/Factory");
}
#include "Muldjord.h"
#include "BakedBank.h"
#include "CrocellBank.h"
#include "ProductionDSP.h"
#include "ProductionV2.h"
struct Library {
  MuldjordBank full;
  CrocellBank crocell;
  BakedBank baked[8];
  Sound splash[2][10][3];
  bool splashReady=false;
  Sound metal[6][3][4][3];
  bool metalReady=false;
  static int metalIndex(int id) noexcept {
    switch(id){case 0:case 1:return 0;case 2:return 1;case 9:return 2;
      case 10:return 3;case 11:return 4;case 13:return 5;default:return -1;}
  }
  Sound s[22][6][3];
  int count = 0;
  Library() {
    auto folder = root();
    full.ready = full.load(folder.getChildFile("MuldjordKit3"));
    crocell.ready=crocell.load(folder.getChildFile("CrocellKit"));
    for(int p=1;p<=7;++p)
      baked[p].ready=baked[p].load(folder.getChildFile("MuldjordProduction").getChildFile("Profile-"+String(p)),full);
    auto splashFolder=folder.getChildFile("NakedSplash");
    splashReady=true;
    for(int v=0;v<2;++v)for(int rr=0;rr<10;++rr)for(int m=0;m<3;++m){
      auto sample=std::make_shared<Sample>();
      auto file=splashFolder.getChildFile(String(v)+"-"+String(rr)+"-"+String(m)+".flac");
      if(sample->read(file))splash[v][rr][m]=sample;
      else splashReady=false;
    }
    auto metalFolder=folder.getChildFile("NakedMetal");
    constexpr int ids[]={0,2,9,10,11,13};
    metalReady=metalFolder.getChildFile("manifest.json").existsAsFile();
    if(metalReady)for(int i=0;i<6;++i)for(int v=0;v<3;++v)for(int rr=0;rr<4;++rr)for(int m=0;m<3;++m){
      auto sample=std::make_shared<Sample>();
      auto file=metalFolder.getChildFile(String(ids[i])+"-"+String(v)+"-"+String(rr)+"-"+String(m)+".flac");
      if(sample->read(file)){sample->metalMic=true;metal[i][v][rr][m]=sample;}else metalReady=false;
    }
    for (int i = 0; i < 22; i++)
      for (int j = 0; j < 6; j++)
        for (int k = 0; k < 3; k++) {
          auto f = folder.getChildFile(String(i) + "-" + String(j) + "-" + String(k) + ".flac");
          if (!f.existsAsFile())
            continue;
          auto x = std::make_shared<Sample>();
          if (x->read(f)) {
            s[i][j][k] = x;
            count++;
          }
        }
  }
};
struct Zone {
  Sound sound;
  int low = 1, high = 127;
  bool layer = false;
  int mic = 0, take=0, articulation=0;
};
struct Voice {
  Sample *sample = nullptr;
  double pos = 0, step = 0;
  int id = 0, mic = 0;
  float amp = 0, release = 1;
  bool stop = false;
  int delay=0;
};
struct Hit {
  double beat;
  int key, vel;
};
struct Clip {
  String name;
  double length = 8;
  std::vector<Hit> notes;
  int bpm = 0;
  bool expressive = false;
  double from = 0, to = 0;
};
#include "Feel.h"
#include "Composer.h"
std::vector<Clip> patterns() {
  StringArray styles = {"Breakdown", "Double bass", "Blast",         "Two-step",
                        "Skank",     "Half-time",   "Djent",         "Progressive",
                        "Tom run",   "Cymbal fill", "Triplet stomp", "Gravity"};
  std::vector<Clip> all;
  for (int t = 0; t < 12; t++)
    for (int v = 0; v < 10; v++) {
      Clip c;
      c.name = styles[t] + "  /  " + String(v + 1).paddedLeft('0', 2);
      int div = t == 10 ? 6 : 4;
      c.length = t == 7 ? 7 : 8;
      int n = int(c.length) * div;
      for (int k = 0; k < n; k++) {
        int b = k / div, r = k % div;
        bool fill = (t == 8 || t == 9) && k >= n - 8;
        auto hit = [&](int id, int strength) {
          c.notes.push_back({k / double(div), gm[id], jlimit(1, 127, strength - (k * 7 + v) % 10)});
        };
        if (fill) {
          hit(t == 8 ? 9 + (k - n + 8) * 5 / 8 : (k % 2 ? 18 : 15), 122);
          if (k % 2 == 0)
            hit(0, 114);
          continue;
        }
        if (k == 0 || k == n - div && v % 2)
          hit(v % 3 == 0 ? 18 : 14, 124);
        else if (k % (t == 2 || t == 4 || v == 9 ? 2 : div) == 0)
          hit(t == 0 ? 18 : t == 11 ? 17 : v % 3 == 1 ? 16 : v % 3 == 2 ? 7 : 5, r ? 88 : 110);
        if (t == 2              ? k % 2 == 1
            : t == 11 || t == 4 ? k % 2 == 0
            : t == 3            ? r == 0 && b % 2
            : t == 7            ? b % 4 == 2 && !r
                                : !r && (t == 0 || t == 5 || t == 6 ? b % 4 == 2 : b % 2 == 1))
          hit(v > 6 ? 3 : 2, 122);
        else if (k % 8 == 3 && v % 2)
          hit(2, 40);
        bool kick = !k || (t == 1              ? (v % 3 != 1 || k % 8 != 7)
                           : t == 2 || t == 11 ? k % 2 == 0
                           : t == 4            ? k % 4 == 2
                           : t == 6            ? (k + v) % (5 + v % 3) < 2
                           : t == 10 ? k % 3 == 0
                                     : (!r && b % 2 == 0) || ((k * 13 + v * 7) % 31) < (t == 0 ? 4 : 7));
        if (kick)
          hit(0, r ? 108 : 124);
        if (k == n - 1 - v * 2)
          hit(v % 2 ? 19 : 17, 98);
      }
      all.push_back(c);
    }
  modern(all);
  return all;
}
#include "KitScan.h"
struct Engine : AudioProcessor {
  static BusesProperties layout() {
    auto b = BusesProperties().withOutput("Master", AudioChannelSet::stereo(), true);
    for (int i = 1; i <= 12; i++)
      b = b.withOutput(returns04[i], AudioChannelSet::stereo(), false);
    return b;
  }
  SharedResourcePointer<Library> lib;
  bool nativeKit = false;
  MicInput inputs[16];
  bool productionRevision=true;
  bool approvedProduction=true;
  bool productionV2=true;
  bool metalShells=true;
  bool crocellKit=false;
  bool restoreNakedAfterRaw=false;
  bool bakedMode() const noexcept {
    int p=mixReady.load();
    return nativeKit&&!crocellKit&&approvedProduction&&productionRevision&&p>0&&p<8&&lib->baked[p].ready;
  }
  DrumProduction::StripDSP production[32];
  bool productionLive[32]{}, productionDirty[32]{};
  float micWeights[16][2]{}, bakedMicWeights[16][2]{}, productionWeights[20][16][2]{};
  MicInput cachedInputs[16];
  bool micWeightsValid=false, cachedProduction=false, cachedNative=false;
  double mixCoefficientRate=0;
  float mixLp=0,mixHp=0,mixRelease=0,mixFast=0;
  DrumProduction::MasterDSP productionMaster;
  Reverb ambience;
  void prepareRoom(double sampleRate){
    Reverb::Parameters settings;
    settings.dryLevel=.5f;settings.wetLevel=roomVerb;
    settings.roomSize=.45f+roomVerb;
    ambience.setParameters(settings);
    ambience.setSampleRate(sampleRate);
  }
  float parallel=0, roomVerb=0, gate=0;
  float busLow[26]{},busSmooth[26]{};
  void setMicMix(int index){
    resetInputs();
    auto& style=inputMixes[index];
    parallel=style.parallel;roomVerb=style.verb;gate=style.gate;
    inputs[15].db=style.trigger;inputs[15].mute=style.trigger<=-60;
    inputs[9].db=style.bottom;
    inputs[7].pan=-.55f;inputs[8].pan=.55f;
    inputs[2].pan=-.34f;
    for(int i:{2,7,8})inputs[i].db=style.spot;
    for(int i=11;i<=14;++i)inputs[i].pan=(i-12.5f)*.28f;
  }
  std::atomic<float> inputPeak[16]{};
  int previousTake[128]{};
  void resetInputs() {
    for (auto& m : inputs) m = {};
    inputs[0].pan = inputs[5].pan = -1;
    inputs[1].pan = inputs[6].pan = 1;
    inputs[9].invert = true;
    inputs[15].mute = true;
  }
  int bankIndex() const noexcept { return !nativeKit ? 0 : crocellKit ? 3 : metalShells ? 2 : 1; }
  void chooseBank(int bank) {
    const ScopedLock lock(getCallbackLock());
    if(bank<0||bank>3||(bank>0&&!lib->full.ready)||(bank==2&&!lib->metalReady)||(bank==3&&!lib->crocell.ready))return;
    if(bank==bankIndex())return;
    int prior[128]{}, defaults[128]{};
    std::copy_n(map,128,prior);
    if(mode==0){mapping(0);std::copy_n(map,128,defaults);}
    silence();
    // Translate factory strip defaults for the new source while retaining edits.
    // Routing, mute/solo, input gains and custom control values remain untouched.
    const bool oldNative=nativeKit;
    const int profile=mixReady.load();
    Strip saved[32], oldFactory[32];
    MicInput savedInputs[16];
    const float savedParallel=parallel,savedVerb=roomVerb,savedGate=gate;
    if(nativeKit&&profile>=0){
      std::copy_n(mix,32,saved);std::copy_n(inputs,16,savedInputs);
      applyMixer(profile);std::copy_n(mix,32,oldFactory);
    }
    restoreNakedAfterRaw=false;
    nativeKit=bank!=0;metalShells=bank==2;crocellKit=bank==3;
    if((nativeKit||productionV2)&&profile>=0){
      applyMixer(profile);
      if(bank!=0 && oldNative){
        for(int i=0;i<32;++i){
          float next[NP];std::copy_n(mix[i].p,NP,next);
          mix[i]=saved[i];
          for(int k=0;k<NP;++k)if(saved[i].p[k]==oldFactory[i].p[k])mix[i].p[k]=next[k];
        }
        std::copy_n(savedInputs,16,inputs);parallel=savedParallel;roomVerb=savedVerb;gate=savedGate;
      }
    }
    if(mode==0){mapping(0);for(int n=0;n<128;++n)if(prior[n]!=defaults[n])map[n]=prior[n];}
    reseed();
  }
  Strip mix[32];
  std::atomic<int> mixReady{-1}; // legacy kits retain their exact processing
  bool bakedModeFor(int index) const noexcept {return nativeKit&&!crocellKit&&approvedProduction&&productionRevision&&index>0&&lib->baked[index].ready;}
  void applyMixer(int index){
    if(!isPositiveAndBelow(index,int(std::size(drumMixes))))return;
    const auto& style=drumMixes[index];
    for(int i=0;i<=23;i++){
      auto p=mix[i].p;
      if(i>=20&&i<=22){
        p[Gain]=i==20?style.overhead:i==21?style.room:style.master;
        p[Pan]=p[Low]=p[Air]=p[Comp]=p[Punch]=p[Drive]=0;
        if(index&&i==20){p[Low]=-2;p[Air]=.5f*style.cymbal.air;p[Comp]=style.cymbal.comp;}
        if(i==21){p[Air]=style.roomAir;p[Comp]=style.roomComp;p[Drive]=style.roomComp*.2f;}
        continue;
      }
      bool hat=i>=5&&i<=8, tom=i>=9&&i<=13;
      auto& v=i<2?style.kick:i<5||i==23?style.snare:tom&&!(nativeKit&&i==12)?style.tom:style.cymbal;
      auto dest=destination04(i);
      float trim=hat?-3.5f:i==4?-3.f:i==3?-1.f:i==17?-1.5f:i==19?-2.f:0.f;
      p[Gain]=v.db+trim;
      Strip base;stripDefaults(i,kit,base.p);
      p[Pan]=jlimit(-.9f,.9f,base.p[Pan]*style.width);
      p[Low]=v.low+(index&&tom&&i>=12?.8f:0.f);
      p[Air]=v.air-(index&&hat?1.5f:index&&dest==9?.7f:0.f);
      p[Comp]=v.comp;p[Punch]=v.attack;p[Drive]=v.drive;
      p[Decay]=v.decay;p[OH]=v.oh;p[Room]=v.room;
      // Some imported pieces only have distant microphones.
      if(!index&&!zones[i].empty()){
        bool close=false,over=false;
        for(auto& z:zones[i]){close|=z.mic==0;over|=z.mic==1;}
        if(!close){p[OH]=over?1:0;p[Room]=over?0:1;}
      }
    }
    if(nativeKit){
      setMicMix(index);
      for(int i=0;i<20;++i){
        auto p=mix[i].p;
        if(!index){
          p[Gain]=p[Pan]=p[Tune]=p[Fade]=0;
          p[OH]=p[Room]=1;
        }else if(!crocellKit){
          // Recorded hat and ride spots are quieter than the shells.
          if(i>=5&&i<=8)p[Gain]+=8;
          if(i==14||i==15||i==18)p[Gain]+=2.5f;
          if(i==15)p[Gain]+=2;
          if(i==13)p[Gain]+=2;
          if(i==17)p[Gain]+=2;
          if(i==16||i==19)p[Gain]+=10;
          if(i==12){p[Gain]=style.cymbal.db+2;p[Pan]=-.3f;p[Decay]=style.cymbal.decay;}
          if(i==19)p[Pan]=-.3f;
        }
      }
      mix[22].p[Gain]+=inputMixes[index].trim;
      mix[22].p[Comp]=parallel;
      if(!index)mix[20].p[Gain]=mix[21].p[Gain]=0;
    }
    if(nativeKit) {
      for(int i=0;i<20;++i) {
        mix[i].p[Low]*=.65f;
        mix[i].p[Air]*=.55f;
      }
      if(index==0) {
        // Transparent studio balance retains the recorded dynamics and ambience.
        for(int i=0;i<20;++i) {
          bool kick=i<2,snare=i>=2&&i<5,tom=i>=9&&i<=13&&i!=12;
          mix[i].p[Comp]=kick?.16f:snare?.18f:tom?.12f:.04f;
          mix[i].p[Punch]=kick||snare?.08f:tom?.04f:0.f;
          mix[i].p[Drive]=kick||snare?.025f:0.f;
        }
      }
      // The phase-coherent close strike supplies reinforcement. The optional
      // trigger is available in the input mixer but is not added by default.
      inputs[15].mute=!crocellKit;
      mix[22].p[Gain]-=3.f;
    }
    if(nativeKit && !crocellKit && approvedProduction && productionRevision && index>0 && lib->baked[index].ready){
      resetInputs();parallel=roomVerb=gate=0;
      for(int i=0;i<=23;++i){
        auto p=mix[i].p;
        p[Gain]=p[Pan]=p[Low]=p[Air]=p[Comp]=p[Punch]=p[Drive]=p[Tune]=p[Fade]=0;
        p[Decay]=6;p[OH]=p[Room]=1;
      }
      if(metalShells&&lib->metalReady){
        for(int i: {0,1,2,9,10,11,13}){
          auto p=mix[i].p;const auto& v=i<2?style.kick:i==2?style.snare:style.tom;
          p[Gain]=v.db;p[Low]=v.low;p[Air]=v.air;p[Comp]=v.comp;
          p[Punch]=v.attack;p[Drive]=v.drive;p[Decay]=v.decay;p[OH]=v.oh;p[Room]=v.room;
          Strip base;stripDefaults(i,kit,base.p);p[Pan]=base.p[Pan]*style.width;
        }
      }
      // Fixed linear headroom for simultaneous strikes. No additional dynamics.
      mix[22].p[Gain]=-7.f;
    }
    // Apply the same trim to the complete strike, including its overhead and room
    // contribution. The shared ambience buses remain independently adjustable.
    if(index>0 && crocellKit){
      // Crocell's close and ambient cymbal strikes are much quieter than its
      // shells. Calibrate the full strike before the shared OH/room buses.
      for(int i=5;i<=8;++i)mix[i].p[Gain]=style.cymbal.db+10.f;
      for(int i:{12,14,15,18})mix[i].p[Gain]=style.cymbal.db+11.f;
      for(int i:{16,17,19})mix[i].p[Gain]=style.cymbal.db+15.f;
    }else if(index>0){
      for(int i=5;i<=8;++i)mix[i].p[Gain]-=2.5f;
      for(int i:{14,15,18,19})mix[i].p[Gain]-=4.5f;
      for(int i:{16,17})mix[i].p[Gain]-=3.5f;
      if(nativeKit)mix[12].p[Gain]-=3.5f;
    }
    if(productionV2){
      const auto& bank=DrumCalibration::banks[bankIndex()];
      for(int i=0;i<20;++i){
        auto p=mix[i].p;
        p[Gain]=jlimit(lo[Gain],hi[Gain],p[Gain]+DrumCalibration::trim(bank,DrumCalibration::family(i)));
        if(index==0){p[Low]=p[Air]=p[Comp]=p[Punch]=p[Drive]=0;continue;}
        if(bakedModeFor(index)){
          const auto& v=i<2?style.kick:i<5?style.snare:DrumCalibration::family(i)==2?style.tom:style.cymbal;
          p[Low]=v.low*.30f;p[Air]=v.air*.30f;p[Comp]=v.comp*.24f;
          p[Punch]=v.attack*.22f;p[Drive]=v.drive*.18f;
        }
      }
      mix[20].p[Gain]=jlimit(lo[Gain],hi[Gain],mix[20].p[Gain]+bank.oh);
      mix[21].p[Gain]=jlimit(lo[Gain],hi[Gain],mix[21].p[Gain]+bank.room);
      mix[22].p[Gain]=jlimit(lo[Gain],hi[Gain],mix[22].p[Gain]+bank.master+(nativeKit&&!crocellKit&&index>0&&lib->baked[index].ready?7.f:0.f));
      if(index>0){
        mix[22].p[Comp]=style.roomComp*.25f;
        mix[22].p[Punch]=.035f;mix[22].p[Drive]=style.roomComp*.09f;
      }else mix[22].p[Comp]=mix[22].p[Punch]=mix[22].p[Drive]=0;
    }
    mixReady=index;
  }
  void selectMix(int index){
    {const ScopedLock lock(getCallbackLock());productionRevision=true;approvedProduction=true;productionV2=true;if(index==0 && metalShells){restoreNakedAfterRaw=true;metalShells=false;}else if(index>0 && restoreNakedAfterRaw){metalShells=lib->metalReady;restoreNakedAfterRaw=false;}applyMixer(index);}
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
  }
  std::atomic<float> meters[32]{}, flash[24]{};
  int groups = 0;
  bool separate = true, stereoOnly = false;
  Sound audition;
  double listenPos = 0;
  StringArray missing;
  void listen(File file) {
    auto a = std::make_shared<Sample>();
    if (!a->read(file))
      return;
    const ScopedLock lock(getCallbackLock());
    audition = a;
    listenPos = 0;
  }
  void outputs(bool multi) {
    const ScopedLock lock(getCallbackLock());
    stereoOnly = !multi;
    if (multi) {
      separate = true;
      for (int i = 0; i < 32; i++)
        mix[i].bus = crocellKit && i==12 ? 9 : nativeKit && i==12 ? 8 : destination04(i);
    }
  }

  std::vector<Zone> zones[24];
  Voice voices[128];
  unsigned cycles[30][2][128]{};
  bool autoDoubleKick = true;
  int rr[24][3]{}, map[128]{}, foot = -1, alternate = 0;
  std::atomic<int> learn{-1}, last{-1}, preview{-1};
  int kit = 0, mode = 0, pattern = 0;
  float human = .04f, tempo = 120;
  bool follow = false, play = false, arrange = false, tempoLink=true;
  bool hostRate()const{return sync()||(tempoLink&&wrapperType==wrapperType_VST3);}
  double effectiveRate()const{double b=reportedBpm.load();return hostRate()&&b>0?b:double(tempo);}
  std::atomic<double> reportedBpm{0};
  std::atomic<bool> hostPlaying{false};
  bool sync() const { return follow && wrapperType != wrapperType_Standalone; }
  void setTempo(double value) {
    if (!std::isfinite(value))
      return;
    const ScopedLock lock(getCallbackLock());
    if (!sync())
      tempo = float(jlimit(40., 300., value));
  }
  void togglePreview() {
    const ScopedLock lock(getCallbackLock());
    if (sync())
      return;
    play = !play;
    beat = 0;
  }
  double sr = 48000, beat = 0;
  Random random{813};
  std::vector<Clip> clips = patterns();
  std::vector<int> song;
  Buf scratch;
  Feel feel;
  bool autoPlay = false;
  int padStrength = 108;
  // Opt-in performance profile. Zero crossfeed is the original direct mic path.
  int pedalLow=35,pedalHigh=90,curve=100,position=0,snareCC=-1;
  bool pedalSounds=false;
  int leak[20][2]{};
  int pedalAge=0;
  bool keyboard = false;
  int pads[29] = {0, 2,  5, 7, 9, 10, 12, 14, 15, 16, 17, 18, 19, 3, 4,
                  8, 13, 1, 0, 3, 12, 5,  2,  9,  14, 7,  16, 8,  18};
  std::atomic<bool> panic05{false};
  std::atomic<int> padVel[24]{};
  bool runBefore = false;
  void reseed() {
    random.setSeed(feel.seed);
    std::fill_n(previousTake,128,-1);
    std::memset(cycles,0,sizeof cycles);
    for (auto &a : rr)
      for (auto &b : a)
        b = 0;
    alternate = 0;
  }
  Engine() : AudioProcessor(layout()) {
    resetInputs();
    nativeKit=lib->full.ready;
    metalShells=lib->metalReady;
    mapping(0);
    reseed();
    factory(0);
    if(nativeKit||productionV2)applyMixer(7);
    pattern = 121;
  }
  void mapping(int m) {
    const ScopedLock lock(getCallbackLock());
    mode = m;
    std::fill_n(map, 128, -1);
    for (int i = 0; i < 20; i++)
      map[gm[i]] = i;
    for (int key : {39, 54, 56, 58, 60, 61, 62, 63, 64, 65, 66, 67, 68,
                    69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81})
      map[key] = 40;
    if (m == 6) {
      map[35] = 0;
      map[39] = 2;
      map[40] = 3;
      map[44] = 8;
    }
    map[47] = 10;
    map[59] = 16;
    if (nativeKit && m == 0) {
      for (int i : {0,1,2,4,5,7,9,10,11,12,13,14,15,16,17,18,19})
        map[MuldjordBank::note[i]] = i;
      map[43] = 13;
      map[112] = 47; // Left ride bell, separate from GM splash.
    }
    if(crocellKit && m==0){
      for(int n:{35,36,37,38,39,40,41,42,43,44,46,47,48,49,51,52,53,54,55,56,57,58,59,73,75,78,80})
        map[n]=CrocellBank::strip(n);
      map[112]=17;
    }
    map[83] = 99;
    if (m == 1) {
      map[33] = map[35] = 0;
      map[39] = map[40] = 2;
      map[43] = 13;
      map[47] = 11;
      map[48] = 9;
      map[44] = map[61] = 6;
      map[65] = 8;
      map[62] = map[63] = 5;
      map[60] = 7;
      map[58] = 35;
    }
    if (m == 2) {
      std::fill_n(map, 128, -1);
      for (auto [n, id] :
           std::map<int, int>{{36, 0},  {37, 2},  {38, 2},  {39, 2},  {40, 4},  {41, 2},  {42, 9},
                              {43, 12}, {45, 12}, {46, 13}, {48, 5},  {49, 5},  {52, 6},  {53, 6},
                              {54, 7},  {55, 8},  {57, 8},  {58, 14}, {59, 34}, {61, 15}, {62, 35},
                              {71, 18}, {72, 38}, {73, 16}, {74, 17}, {76, 16}, {77, 19}, {83, 39}})
        map[n] = id;
    }
    if (m == 3 || m == 4) {
      map[34] = 0;
      map[48] = 9;
      map[50] = 34;
      map[58] = 35;
      map[83] = 34;
      map[52] = m == 3 ? 18 : 16;
      map[54] = m == 3 ? 38 : 36;
      map[55] = m == 3 ? 15 : 19;
      map[56] = m == 3 ? 35 : 39;
      for (int n : {7, 8, 9, 18, 19, 20, 22, 61, 62, 63})
        map[n] = 5;
      map[10] = map[21] = 8;
      map[24] = map[25] = map[64] = 6;
      map[26] = map[60] = 7;
      map[30] = 17;
      map[76] = m == 3 ? 4 : 3;
      map[67] = 4;
    }
  }
  void factory(int k) {
    const ScopedLock lock(getCallbackLock());
    int oldBus[32];
    for (int i = 0; i < 32; i++)
      oldBus[i] = mix[i].bus;
    kit = k;
    silence();
    groups = 0;
    missing.clear();
    for (int j = 23; j < 32; j++)
      mix[j] = Strip{};
    for (auto &z : zones)
      z.clear();
    for (int i = 0; i < 23; i++) {
      auto &ch = mix[i];
      ch = Strip{};
      auto p = ch.p;
      stripDefaults(i, k, p);
    }
    for (int i = 0; i < 24; i++)
      mix[i].bus = oldBus[i];
    if(mixReady>=0)applyMixer(mixReady.load());
  }
  static void stripDefaults(int i, int k, float *p) {
    float pans[] = {0,     0,    0,    0,    0,     -.34f, -.34f, -.34f, -.34f, -.38f,
                    -.17f, .05f, .28f, .46f, -.55f, .5f,   .3f,   .3f,   .55f,  -.1f};
    if (i < 20)
      p[Pan] = pans[i];
    p[Gain] = i == 22   ? (k == 2 ? -1 : 1)
              : i == 21 ? (k == 2 ? -2 : -6)
              : i == 20 ? -2
              : i < 2   ? 0
              : i < 5   ? 1.5f
              : i < 9   ? -10
              : i < 14  ? -2
                        : -5;
    p[Comp] = k == 1 ? .55f : k == 3 ? .16f : .35f;
    p[Drive] = k == 2 ? .37f : .09f;
    if (i < 20) {
      p[Room] = k == 2 ? .64f : k == 3 ? .15f : .34f;
      p[OH] = i >= 14 ? 1 : .48f;
      if (i < 5 || i >= 9 && i <= 13) {
        p[Tune] = k == 1 ? -1.4f : k == 2 ? -2 : k == 3 ? 1 : 0;
        p[Punch] = k == 1 ? .65f : k == 3 ? .36f : .25f;
        p[Decay] = k == 3 ? .64f : k == 1 ? .88f : 2.5f;
      }
      if (i == 1)
        p[Gain] += 2.5f;
      if (i == 3)
        p[Gain] += 2;
      if (i == 13)
        p[Tune] -= 3;
      if (i < 2) {
        p[Layer] = k == 0 ? .37f : k == 1 ? .65f : k == 2 ? .15f : .25f;
        p[Air] = k == 1 ? 5 : 3;
        p[Low] = 2;
      }
      if (i == 2) {
        p[Layer] = k == 2 ? .82f : k == 3 ? .12f : k == 1 ? .62f : .36f;
        p[Air] = k == 1 ? 4 : 2;
        p[Tune] += k == 2 ? -1 : k == 1 ? 3 : 0;
      }
    }
  }
  void silence() {
    for (auto &v : voices)
      v.sample = nullptr;
    ambience.reset();
    for(auto& d:production)d.reset();
    std::fill_n(productionLive,32,false);std::fill_n(productionDirty,32,false);
    productionMaster.reset();
    std::fill_n(busLow,26,0.f);std::fill_n(busSmooth,26,0.f);
    for(auto& peak:inputPeak)peak=0;
    alternate = 0;
    foot = -1;pedalAge=0;
    for (auto &a : mix) {
      std::fill_n(a.bass,6,0.f);std::fill_n(a.smooth,6,0.f);a.env=a.fast=0;
    }
    for (auto &a : flash)
      a = 0;
    for (auto &a : meters)
      a = 0;
  }
  void choke(int id) {
    for (auto &v : voices)
      if (v.sample &&
          (v.id == id || (id == 99 && ((v.id >= 14 && v.id <= 19) || (nativeKit && v.id==12))) || (id == 5 && v.id >= 5 && v.id <= 8)))
        v.stop = true;
  }
  int mappedHit(int note) const {
    if(note>=84&&note<=89&&map[note]<0){
      int art=note-83;
      for(auto& z:zones[art==3?15:2])if(z.articulation==art)return 40+art;
    }
    return map[note];
  }
  void hit(int id, int vel, bool autoFoot = true, int delaySamples=0, float hitGain=1.f, int sourceNote=-1) {
    bool leftBell=id==47;
    if(leftBell)id=12;
    int art=id>=41&&id<=46?id-40:0;
    if(art)id=art==3?15:2;
    if (id == 40)
      id = 23;
    else if (id >= 20) {
      choke(id == 99 ? 99 : id - 20);
      return;
    }
    if (id < 0)
      return;
    if (autoDoubleKick && autoFoot && id == 0 && zones[0].empty() && zones[1].empty())
      id = alternate++ % 2;
    if (id >= 5 && id <= 8)
      choke(5);
    int l = vel < 51   ? 0
            : vel < 97 ? 1
                       : 2,
        seq = feel.v[Feel::RR] ? rr[id][l]++ : 0, variant = l * 2 + (seq & 1);
    float amp = .44f * std::pow(vel / 127.f, 1.18f) * (1 - human * random.nextFloat());
    flash[id] = .35f+.65f*vel/127.f;
    if(id==12)flash[20]=leftBell?flash[id].load():0.f;
    auto p = mix[id].p;
    double speed = std::exp2((p[Tune] + human * (random.nextFloat() - .5f)) / 12.);
    int strike=position;
    if(id==2&&(art==0||art>=4)){
      if(art>=4)strike=art==4?0:art==5?64:127;
      const int wanted=strike<43?4:strike<86?5:6;
      int best=100;art=0;
      for(const auto& z:zones[2]){
        if(z.layer||vel<z.low||vel>z.high||!z.sound||z.sound->pcm.getNumSamples()<2)continue;
        if(z.articulation!=0&&z.articulation<4)continue;
        // Untagged snare takes are the neutral alternative to a missing position.
        int cost=z.articulation==0?1:2*std::abs(z.articulation-wanted);
        if(cost<best){best=cost;art=z.articulation;}
      }
      if(art==0&&strike>0){speed*=std::exp2(strike/1524.);amp*=1.f-strike*.002f;}
    }
    auto add = [&](Sample *s, int mic, float weight) {
      if (!s || weight <= 0)
        return;
      auto v = &voices[0];
      for (auto &a : voices) {
        if (!a.sample) {
          v = &a;
          break;
        }
        if (a.pos > v->pos)
          v = &a;
      }
      // Source calibration compensates for the recording banks' different
      // capture levels before the user-adjustable strip and shared buses.
      float sourceTrim=0.f;
      if(productionV2){
        int family=DrumCalibration::family(id);
        if(s->crocell){
          constexpr float trims[]={8.f,10.f,7.f,22.f,19.f};
          sourceTrim=trims[family];
        }else if(s->metalMic){
          constexpr float trims[]={8.f,9.f,7.f,0.f,0.f};
          sourceTrim=trims[family];
        }else if(!nativeKit){
          constexpr float trims[]={4.f,4.f,5.f,14.f,14.f};
          sourceTrim=trims[family];
        }else if(id==19&&!s->baked){
          sourceTrim=8.f;
        }
      }
      *v = {s,
            double(mix[id].start) * (s->length() - 2),
            speed * s->rate / sr,
            id,
            mic,
            amp * weight * Decibels::decibelsToGain(sourceTrim),
            1,
            false};
      v->delay=delaySamples;
    };
    bool custom = false, explicitMic[3]{};
    for(bool layer:{false,true}){
      int group=art;
      if(layer&&art>=4&&std::none_of(zones[id].begin(),zones[id].end(),[&](const Zone& z){
        return z.layer&&z.articulation==art&&vel>=z.low&&vel<=z.high;
      }))group=0;
      auto eligible=[&](const Zone& z){return z.articulation==group&&z.layer==layer&&vel>=z.low&&vel<=z.high&&z.sound&&z.sound->pcm.getNumSamples()>1;};
      // Direct takes lead. For ambient-only kits use the most complete microphone.
      int counts[3]{}, lead=0;
      for(auto& z:zones[id])if(eligible(z))++counts[z.mic];
      if(!counts[0])lead=counts[1]>=counts[2]?1:2;
      if(!counts[lead])continue;
      Zone* primary=nullptr;
      for(auto& z:zones[id])if(eligible(z)&&z.mic==lead){primary=&z;break;}
      auto& counter=cycles[group?23+group:id][layer][primary->low];
      int index=feel.v[Feel::RR]?int(counter++%counts[lead]):0;
      int offset=index;
      for(auto& z:zones[id])if(eligible(z)&&z.mic==lead&&offset--==0){primary=&z;break;}
      for(int mic=0;mic<3;mic++){
        int pos=index;
        for(auto& z:zones[id])if(eligible(z)&&z.mic==mic){
          if(mic==lead?&z!=primary:(primary->take>0?z.take!=primary->take:pos--!=0))continue;
          if(z.sound->pcm.getNumSamples()>1)add(z.sound.get(),mic,layer?p[Layer]:1);
          if(!layer){explicitMic[mic]=true;if(!mic||z.take>0)custom=true;}
          break;
        }
      }
    }
    if(crocellKit && !custom && !art && id<20){
      int key=sourceNote>=0?sourceNote:leftBell?53:CrocellBank::primary[id];
      if(auto* sound=lib->crocell.select(key,vel,feel.v[Feel::RR]!=0,previousTake[key]))add(sound,0,1.f);
      return;
    }
    if(nativeKit && id==19 && !custom && !art && lib->splashReady){
      int layer=vel<64?0:1;
      int take=feel.v[Feel::RR]?rr[19][layer]++%10:0;
      for(int mic=0;mic<3;++mic)add(lib->splash[layer][take][mic].get(),mic,1.f);
      return;
    }
    const int shell=Library::metalIndex(id);
    if(nativeKit&&metalShells&&lib->metalReady&&shell>=0&&!custom&&!art){
      int layer=vel<43?0:vel<85?1:2;
      int take=feel.v[Feel::RR]?rr[id][layer]++%4:0;
      for(int mic=0;mic<3;++mic)add(lib->metal[shell][layer][take][mic].get(),mic,1.f);
      return;
    }
    // The full kit has no rimshot, half-open hat or pedal recording.
    // Keep the corresponding licensed legacy articulations for those slots.
    if (nativeKit && id < 20 && id!=3 && id!=6 && id!=8 && id!=19 && !custom && !art) {
      const int key = leftBell ? 55 : MuldjordBank::note[id];
      if(bakedMode()){
        auto& pool=lib->baked[mixReady.load()].notes[key];
        if(pool.empty())return;
        // Match the velocity anchors and adjacent round robins used in the
        // approved offline audition. All source takes remain available.
        constexpr int vv[]={1,25,65,100,125,127};
        constexpr float rrk[]={0,.10f,.40f,.72f,.96f,1};
        constexpr float sn[]={.12f,.40f,.55f,.90f,1,1};
        constexpr float ki[]={.55f,.75f,.84f,.94f,1,1};
        constexpr float ot[]={.12f,.32f,.54f,.80f,1,1};
        const float* gg=id<2?ki:(id<5?sn:ot);
        int j=1;while(j<5&&vel>vv[j])++j;
        float t=float(vel-vv[j-1])/float(vv[j]-vv[j-1]);
        float rank=rrk[j-1]+t*(rrk[j]-rrk[j-1]);
        int count=int(pool.size()),pick=jlimit(0,count-1,roundToInt(rank*(count-1)));
        if(feel.v[Feel::RR]&&count>1&&previousTake[key]==pick)
          pick+=pick==0?1:pick==count-1?-1:random.nextBool()?1:-1;
        previousTake[key]=pick;
        amp=(gg[j-1]+t*(gg[j]-gg[j-1]))*hitGain;
        add(pool[pick].get(),0,1.f);
        return;
      }
      auto& pool = lib->full.notes[key];
      const int count = int(pool.size());
      // XML power ranks are sorted at import. No artificial velocity bands.
      int pick = jlimit(0,count-1, (vel-1)*count/127);
      if (feel.v[Feel::RR] && count>1 && previousTake[key]==pick)
        pick += pick==0 ? 1 : pick==count-1 ? -1 : random.nextBool() ? 1 : -1;
      previousTake[key]=pick;
      add(pool[pick].get(),0,1.f);
      return;
    }
    if (id != 23 && !custom && !art)
      for (int m = 0; m < 3; m++) {
        if (explicitMic[m])
          continue;
        bool carry = !productionV2 && m == 1 && !lib->s[id][variant][0] && mix[id].bus && !stereoOnly && separate;
        add(lib->s[id][variant][m].get(), carry ? 0 : m,
            carry                 ? p[OH]
            : id == 2 && kit == 2 ? .42f
                                  : 1.f);
        if (id <= 2 && zones[id].empty())
          add(lib->s[id < 2 ? 20 : kit == 1 ? 3 : 21][variant][m].get(), m, p[Layer]);
      }
  }
  void message(const MidiMessage &m) {
    if (m.isController() && m.getControllerNumber() == 4) {
      int previous=foot;
      foot = m.getControllerValue();
      if (foot>pedalHigh){
        choke(5);
        if(previous>=0&&previous<=pedalHigh){
          pedalAge=int(sr*.18);
          if(pedalSounds)hit(8,jlimit(25,127,(foot-previous)*2));
        }
      }else if(foot<=pedalLow&&pedalAge>0){
        if(pedalSounds)hit(7,55);
        pedalAge=0;
      }
    }
    if(m.isController()&&m.getControllerNumber()==snareCC)position=m.getControllerValue();
    if (m.isAftertouch() && m.getAfterTouchValue() > 0) {
      int id = map[m.getNoteNumber()];
      if(id==47)id=12;
      if ((id >= 14 && id <= 19) || (nativeKit && id==12))
        choke(id);
      else if (id >= 5 && id <= 7)
        choke(5);
    }
    if (m.isAllNotesOff() || m.isAllSoundOff()) {
      silence();
      reseed();
    }
    if (!m.isNoteOn())
      return;
    int n = m.getNoteNumber(), target = learn.exchange(-1);
    last = n;
    if (target >= 0)
      map[n] = target;
    if((bakedMode()||crocellKit)&&map[n]<0&&(n==90||n==91)){
      int vel=curve==100?int(m.getVelocity()):jlimit(1,127,roundToInt(127*std::pow(m.getVelocity()/127.,curve*.01)));
      if(n==90){
        hit(2,vel,false,0,.65f);
        hit(2,vel,false,roundToInt(sr*.025));
      }else{
        for(int k=0;k<16;++k)hit(2,vel,false,roundToInt(sr*.075*k),.45f+.55f*k/15.f);
      }
      return;
    }
    int id = mappedHit(n);
    if (foot >= 0 && id >= 5 && id <= 7)
      id = foot > pedalHigh ? 5 : foot > pedalLow ? 6 : 7;
    int velocity=curve==100?int(m.getVelocity()):jlimit(1,127,roundToInt(127*std::pow(m.getVelocity()/127.,curve*.01)));
    int key=crocellKit&&CrocellBank::strip(n)==id?n:-1;
    hit(id,velocity,true,0,1.f,key);
  }
  void render(int begin, int end) {
    pedalAge=jmax(0,pedalAge-(end-begin));
    float (&weights)[16][2]=micWeights, (&bakedWeights)[16][2]=bakedMicWeights;
    float (&voiceWeights)[20][16][2]=productionWeights;
    float peaks[16]{};
    const bool produced=nativeKit && productionRevision && mixReady>=0;
    bool changed=!micWeightsValid||cachedProduction!=produced||cachedNative!=nativeKit;
    for(int i=0;i<16&&!changed;++i){auto& a=inputs[i];auto& b=cachedInputs[i];
      changed=a.db!=b.db||a.pan!=b.pan||a.mute!=b.mute||a.solo!=b.solo||a.invert!=b.invert;}
    if(changed){
      std::copy_n(inputs,16,cachedInputs);cachedProduction=produced;cachedNative=nativeKit;micWeightsValid=true;
      std::fill_n(&weights[0][0],32,0.f);std::fill_n(&bakedWeights[0][0],32,0.f);
    if(nativeKit){
      bool anySolo=false;
      for(auto& m:inputs) anySolo |= m.solo;
      for(int i=0;i<16;++i){
        auto& m=inputs[i];
        if(m.mute || (anySolo && !m.solo))continue;
        float gain=Decibels::decibelsToGain(m.db,-59.9f)*(m.invert?-1.f:1.f);
        weights[i][0]=gain*jmin(1.f,1-m.pan);
        weights[i][1]=gain*jmin(1.f,1+m.pan);
        float defaultPan=(i==0||i==5)?-1.f:(i==1||i==6)?1.f:0.f;
        float pan=jlimit(-1.f,1.f,m.pan-defaultPan);
        float bg=Decibels::decibelsToGain(m.db,-59.9f)*((m.invert!=(i==9))?-1.f:1.f);
        bakedWeights[i][0]=bg*jmin(1.f,1-pan);
        bakedWeights[i][1]=bg*jmin(1.f,1+pan);
      }
    }
    if(produced)
      for(int id=0;id<20;++id)for(int m=0;m<16;++m)for(int c=0;c<2;++c)
        voiceWeights[id][m][c]=weights[m][c]*DrumProduction::micWeight(id,m);
    }
    for (auto &v : voices)
      if (v.sample) {
        auto &s = *v.sample;
        auto &b = s.pcm;
        int id = v.id;
        auto p = mix[id].p;
        float gain = v.amp * (v.mic == 1 ? p[OH] : v.mic == 2 ? p[Room] : 1.f);
        float dec = float(std::exp(-v.step / (s.rate * p[Decay])));
        double first = mix[id].start * (s.length() - 2);
        int last = jmax(1, int(mix[id].end * (s.baked ? s.length() : s.length()-1)));
        float e = std::exp(float(-(v.pos - first) / (s.rate * p[Decay])));
        if((s.baked && p[Decay]>=6.f) || ((s.multi||s.crocell) && mixReady==0 && p[Decay]>=6.f)) e=dec=1;
        for (int k = begin; k < end; k++) {
          if(v.delay>0){--v.delay;continue;}
          int a = int(v.pos);
          if (a >= last || v.release <= .0001f) {
            v.sample = nullptr;
            break;
          }
          float frac = float(v.pos - a);
          if (v.stop)
            v.release = jmax(0.f, v.release - float(1. / (.014 * sr)));
          float scale =
              e * gain * v.release *
              (p[Fade] > 0 ? jmin(1.f, float((v.pos - first) * 1000 / (s.rate * p[Fade]))) : 1);
          if(s.crocell){
        auto read=[&](int frame,int channel){float x;std::memcpy(&x,s.crocell+(size_t(frame)*15+s.crocellChannels[channel])*4,4);return x;};
        float ch[15];
        for(int j=0;j<15;++j){float x=read(a,j);ch[j]=scale*(x+frac*(read(a+1,j)-x));}
        float mapped[16]={ch[0],ch[1],ch[2],ch[3],ch[4],ch[5],ch[6],
          .70710678f*ch[7],.70710678f*ch[7],ch[8],ch[9],ch[10],ch[11],ch[12],ch[13],.70710678f*ch[14]};
        float sums[3][2]{};
        for(int m=0;m<16;++m){int pair=m<2?2:(m==5||m==6||m==15)?1:0;
          for(int c=0;c<2;++c){float x=mapped[m]*weights[m][c];sums[pair][c]+=x;peaks[m]=jmax(peaks[m],std::abs(x));}}
        for(int pair=0;pair<3;++pair)for(int c=0;c<2;++c)
          scratch.addSample(pair*40+id*2+c,k,sums[pair][c]*(pair==1?p[OH]:pair==2?p[Room]:1.f));
      }else if(s.baked){
            auto f=s.baked+a*18;
            float ch[6];
            for(int j=0;j<6;++j){
              float x=BakedBank::read(f+j*3);
              float next=a+1<s.frames?BakedBank::read(f+18+j*3):x;
              ch[j]=scale*(x+frac*(next-x));
            }
            int primary=s.bakedPrimary,secondary=s.bakedSecondary;
            for(int c=0;c<2;++c){
              float close=ch[0]*bakedWeights[primary][c];
              if(secondary>=0)close+=ch[1]*bakedWeights[secondary][c];
              if(id<2 && s.original && a<s.original->frames-1 && !inputs[15].mute){
                auto raw=s.original->multi+a*16;
                float trigger=raw[15]+frac*(raw[31]-raw[15]);
                close+=scale*trigger*bakedWeights[15][c];
              }
              float oh=ch[2+c]*bakedWeights[5+c][c];
              float room=ch[4+c]*bakedWeights[c][c];
              peaks[primary]=jmax(peaks[primary],std::abs(close));
              peaks[5+c]=jmax(peaks[5+c],std::abs(oh));
              peaks[c]=jmax(peaks[c],std::abs(room));
              scratch.addSample(id*2+c,k,close);
              scratch.addSample(40+id*2+c,k,oh*p[OH]);
              scratch.addSample(80+id*2+c,k,room*p[Room]);
            }
          }else if(s.multi){
            // One voice clock, one interpolator position and one release for every mic.
            auto frame=s.multi+a*16;
            float sums[3][2]{};
            for(int m=0;m<16;++m){
              int pair=m<2?2:(m==5||m==6)?1:0;
              float x=scale*(frame[m]+frac*(frame[m+16]-frame[m]));
              bool produced=productionRevision && mixReady>=0 && id<20;
              float l=x*(produced?voiceWeights[id][m][0]:weights[m][0]);
              float r=x*(produced?voiceWeights[id][m][1]:weights[m][1]);
              peaks[m]=jmax(peaks[m],std::abs(l),std::abs(r));
              sums[pair][0]+=l;
              sums[pair][1]+=r;
            }
            for(int pair=0;pair<3;++pair)
              for(int c=0;c<2;++c)
                scratch.addSample(pair*40+id*2+c,k,sums[pair][c]*(pair==1?p[OH]:pair==2?p[Room]:1.f));
          }else for (int c = 0; c < 2; c++) {
            auto x = b.getReadPointer(c) + a;
            float y = scale * (x[0] + frac * (x[1] - x[0]));
            if(s.metalMic){
              int close=id==0?3:id==1?4:id==2?10:id==9?11:id==10?12:id==11?13:14;
              int input=v.mic==1?5+c:v.mic==2?c:close;
              y*=weights[input][c];peaks[input]=jmax(peaks[input],std::abs(y));
            }
            if(v.mic==0&&id<20)for(int j=0;j<2;j++)if(leak[id][j]&&id!=2*j)
              scratch.addSample(j*4+c,k,y*(.01f*leak[id][j]));
            scratch.addSample(id == 23 ? 126 + c : v.mic * 40 + id * 2 + c, k, y);
          }
          v.pos += v.step;
          e *= dec;
        }
      }
    if(nativeKit)for(int i=0;i<16;++i)
      inputPeak[i]=jmax(peaks[i],inputPeak[i].load()*float(std::exp(-(end-begin)/(.16*sr))));
  }
  void processMix(Buf &out, int offset, int n) {
    const int profile=mixReady.load();
    bool solo = false, ms = false;
    solo = mix[23].solo;
    for (int i = 0; i < 20; i++)
      solo |= mix[i].solo;
    for (int i = 20; i <= 21; i++)
      ms |= mix[i].solo;
    if(mixCoefficientRate!=sr){
      mixCoefficientRate=sr;
      mixLp=1-std::exp(-1256.f/float(sr));mixHp=1-std::exp(-30160.f/float(sr));
      mixRelease=std::exp(-1.f/float(.09*sr));mixFast=std::exp(-1.f/float(.006*sr));
    }
    const float lp=mixLp,hp=mixHp;
    bool gs = false;
    for (int j = 24; j < 24 + groups; j++)
      gs |= mix[j].solo;
    for (int step = 0; step < 24 + groups; step++) {
      int i = step == 23 + groups ? 22 : step >= 22 ? step + 1 : step;
      auto &ch = mix[i];
      auto p=ch.p;
      if(nativeKit && i==22 && ch.mute){out.clear(offset,n);meters[i]=0;continue;}
      if ((i >= 24 && gs && !ch.solo) || (gs && i < 24 && i != 22 && ch.group < 24) ||
          (i == 23 && solo && !ch.solo) || ch.mute || (i < 20 && solo && !ch.solo) ||
          (i >= 20 && i < 22 && ms && !ch.solo))
        continue;
      // Skip only provably empty strips. Microphone sends and filter memory
      // must be drained before a strip can sleep, including split returns.
      const int base = i < 20 ? i * 2 : 120 + (i - 20) * 2;
      if(nativeKit && i==21 && roomVerb>0){
        Reverb::Parameters settings;
        settings.dryLevel=.5f;settings.wetLevel=roomVerb;
        settings.roomSize=.45f+roomVerb;
        ambience.setParameters(settings);
        ambience.processStereo(scratch.getWritePointer(base),scratch.getWritePointer(base+1),n);
      }
      auto emptyPair=[&](int c){return scratch.getMagnitude(c,0,n)==0.f&&scratch.getMagnitude(c+1,0,n)==0.f;};
      const bool usesProduction=(productionV2||nativeKit&&productionRevision)&&profile>=0;
      if(usesProduction&&!productionLive[i]&&productionDirty[i]){
        production[i].reset();productionDirty[i]=false;
      }
      if(!(nativeKit&&i==22)&&!(usesProduction&&productionLive[i])&&ch.env==0&&ch.fast==0&&ch.bass[0]==0&&ch.bass[1]==0&&ch.smooth[0]==0&&ch.smooth[1]==0&&
         emptyPair(base)&&(i>=20||(emptyPair(base+40)&&emptyPair(base+80)))){
        meters[i]=meters[i].load()*.94f;
        continue;
      }
      int bus = stereoOnly ? 0 : ch.bus;
      bool grouped = i != 22 && i < 24 && ch.group >= 24 && ch.group < 24 + groups;
      if (grouped)
        bus = 0;
      if (bus < 0 || bus >= getBusCount(false) || !getBus(false, bus)->isEnabled() || i == 22)
        bus = 0;
      int dest = getChannelIndexInProcessBlockBuffer(false, bus, 0);
      float g = Decibels::decibelsToGain(p[Gain], -59.9f) * (ch.flip ? -1 : 1), peak = 0;
      float bass = Decibels::decibelsToGain(p[Low]) - 1, bright = Decibels::decibelsToGain(p[Air]) - 1;
      const float rel=mixRelease,fast=mixFast;
      auto tone=[&](float x,int c){
        ch.bass[c]+=lp*(x-ch.bass[c]);ch.smooth[c]+=hp*(x-ch.smooth[c]);
        return x+bass*ch.bass[c]+bright*(x-ch.smooth[c]);
      };
      if(profile>=0 && (productionV2 || (nativeKit && productionRevision && (!bakedMode() || (metalShells&&lib->metalReady&&Library::metalIndex(i)>=0))))) {
        if(i==22) {
          productionMaster.process(out,offset,n,sr,p,profile,productionV2);
          float peak=0;
          for(int c=0;c<out.getNumChannels();++c)peak=jmax(peak,out.getMagnitude(c,offset,n));
          meters[i]=jmax(peak,meters[i].load()*.94f);
          continue;
        }
        auto& dsp=production[i];
        int family=DrumCalibration::family(i);
        int shape=i>=20?5:family==0?0:family==1?1:family==2?2:family==3?3:4;
        float color=productionV2?(bakedMode()?DrumCalibration::banks[bankIndex()].color:1.f):1.f;
        dsp.configure(productionV2?shape:DrumProduction::role(i),sr,p[Low],p[Air],profile,color);
        for(int k=0;k<n;++k) {
          float x[6]{};
          int count=i<20?6:2;
          for(int c=0;c<count;++c)if(c<2)x[c]=scratch.getSample(base+c,k);
          // Microphone sends occupy separate stereo pairs in the scratch buffer.
          if(i<20)for(int mic=1;mic<=2;++mic)for(int c=0;c<2;++c)
            x[mic*2+c]=scratch.getSample(base+mic*40+c,k);
          if(productionV2&&profile==0){for(int c=0;c<count;++c)x[c]*=g;}
          else dsp.process(x,count,g,p[Comp],p[Punch],p[Drive]);
          for(int c=0;c<2;++c) {
            float pan=jmin(1.f,1+(c?1:-1)*p[Pan]);
            float y=x[c]*pan;
            if(i<20) {
              for(int mic=1;mic<=2;++mic) {
                float send=x[mic*2+c]*pan;
                peak=jmax(peak,std::abs(send));
                scratch.addSample(118+mic*2+c,k,send);
              }
              if(ms)y=0;
            }
            peak=jmax(peak,std::abs(y));
            if(grouped)scratch.addSample(120+(ch.group-20)*2+c,k,y);
            else {
              scratch.addSample(124+c,k,y);
              out.addSample(dest+c,offset+k,y);
            }
          }
        }
        productionDirty[i]=true;productionLive[i]=dsp.active();
        meters[i]=jmax(peak,meters[i].load()*.94f);
        continue;
      }
      for (int k = 0; k < n; k++) {

        float level =
            jmax(std::abs(scratch.getSample(base, k)), std::abs(scratch.getSample(base + 1, k)));
        if(profile>=0&&i<20)for(int mic:{40,80})
          level=jmax(level,std::abs(scratch.getSample(base+mic,k)),std::abs(scratch.getSample(base+mic+1,k)));
        ch.env = jmax(ch.env * rel, level);
        ch.fast = jmax(ch.fast * fast, level);
        float f = g * (1 + p[Punch] * ch.fast / (.03f + ch.env)) /
                  (1 + p[Comp] * jmax(0.f, ch.env - .18f) * 3);
        if(nativeKit && i==21)f/=1+8*p[Comp]*ch.env;
        if(nativeKit && gate>0 && (i<5 || (i>=9&&i<=13&&i!=12)))
          f*=jmin(1.f,ch.env/gate);
        for (int c = 0; c < 2; c++) {
          int ix = base + c;
          float x = scratch.getSample(ix, k);
          float vol = f * jmin(1.f, 1 + (c ? 1 : -1) * p[Pan]);
          if(nativeKit && i==22){
            // Filter each return linearly, then apply ONE detector and one
            // nonlinear transfer ratio derived from the sum to every return.
            float sum=0;
            for(int j=c;j<out.getNumChannels();j+=2){
              float a=out.getSample(j,offset+k);
              busLow[j]+=lp*(a-busLow[j]);busSmooth[j]+=hp*(a-busSmooth[j]);
              a+=bass*busLow[j]+bright*(a-busSmooth[j]);
              out.setSample(j,offset+k,a);sum+=a;
            }
            vol*=1-parallel+parallel*2.5f/(1+6*ch.env);
            vol*=(1+p[Drive])/(1+2*p[Drive]*std::abs(sum*vol));
            float combined=sum*vol;
            if(!bakedMode() && profile!=0 && std::abs(combined)>1.e-7f)vol*=std::tanh(combined)/combined;
            for(int j=c;j<out.getNumChannels();j+=2)
              out.setSample(j,offset+k,out.getSample(j,offset+k)*vol);
            peak=jmax(peak,std::abs(sum*vol));
            continue;
          }
          float y = tone(x,c) * vol;
          if (p[Drive] > 0)
            y = y * (1 + p[Drive]) / (1 + p[Drive] * std::abs(y) * 2);
          if (i < 20) {
            for (int mic = 1; mic <= 2; mic++) {
              float raw = scratch.getSample(ix + mic * 40, k);
              float send = (profile>=0?tone(raw,2*mic+c):raw)*vol;
              peak = jmax(peak, std::abs(send));
              if (!nativeKit && bus && (!separate || (!mix[19 + mic].bus && mix[19 + mic].group < 24)))
                y += send;
              else
                scratch.addSample(118 + mic * 2 + c, k, send);
            }
            if (ms)
              y = 0;
          }
          if (i == 22)
            y = std::tanh(y);
          peak = jmax(peak, std::abs(y));
          if (grouped)
            scratch.addSample(120 + (ch.group - 20) * 2 + c, k, y);
          else if(nativeKit){
            scratch.addSample(124+c,k,y);
            out.addSample(dest+c,offset+k,y);
          }
          else if (bus || i == 22)
            out.addSample(dest + c, offset + k, y);
          else
            scratch.addSample(124 + c, k, y);
        }
      }
      meters[i] = jmax(peak, meters[i].load() * .94f);
    }
  }
  double length() const {
    if (!arrange || song.empty()) {
      auto &c = clips[pattern];
      return c.to > c.from ? c.to - c.from : c.length;
    }
    double n = 0;
    for (auto j : song)
      n += clips[j].length;
    return n;
  }
  template <typename Fn> void sequence(Fn fn) const {
    if (!arrange || song.empty()) {
      fn(clips[pattern], 0.);
      return;
    }
    double t = 0;
    for (int j : song) {
      fn(clips[j], t);
      t += clips[j].length;
    }
  }
  template <class Fn> void performed(Fn fn) const {
    sequence([&](const Clip &c, double t) {
      bool range = (!arrange || song.empty()) && c.to > c.from;
      for (auto h : c.notes) {
        if (c.expressive)
          h = feel.shape(h, c.length);
        if (!h.vel)
          continue;
        if (range) {
          if (h.beat < c.from || h.beat >= c.to)
            continue;
          h.beat -= c.from;
        }
        fn(h, t);
      }
    });
  }
  void processBlock(Buf &out, MidiBuffer &midi) override {
    ScopedNoDenormals denorm;
    out.clear();
    if (panic05.exchange(false))
      silence();
    // Consume editor auditions after host resets at sample zero, before
    // the first nonempty render span. Later MIDI resets still silence voices.
    auto renderSpan = [&](int from, int to) {
      if (from == 0 && to > 0) {
        for (int i = 0; i < 24; i++)
          if (auto vel = padVel[i].exchange(0))
            hit(i == 23 ? 40 : i, vel, false);
        int tap = preview.exchange(-1);
        if (tap >= 0)
          hit(tap & 255, tap>255 ? jlimit(1,127,tap>>8) : 115, false);
      }
      render(from, to);
    };
    double bpm = tempo;
    const bool synced = sync();
    bool run = !synced && play, transport = false;
    double hostTempo = 0;
    if (auto host = getPlayHead())
      if (auto pos = host->getPosition()) {
        transport = pos->getIsPlaying();
        if (auto t = pos->getBpm(); t && std::isfinite(*t) && *t > 0)
          hostTempo = *t;
        if(hostRate()&&hostTempo>0)bpm=hostTempo;
        if (synced) {
          run = transport;
          if (auto q = pos->getPpqPosition(); q && std::isfinite(*q))
            beat = *q;
        }
      }
    if (run && !runBefore)
      reseed();
    runBefore = run;
    reportedBpm.store(hostTempo);
    hostPlaying.store(transport);
    // Keep the cursor in quarter notes. A BPM edit changes only the next block's slope.
    const double step = bpm / (60. * sr);
    auto it = midi.begin();
    for (int start = 0; start < out.getNumSamples(); start += 512) {
      int n = jmin(512, out.getNumSamples() - start);
      scratch.clear(0, n);
      std::array<std::pair<int, Hit>, 256> events;
      int count = 0;
      if (run) {
        double len = length();
        beat = std::fmod(beat, len);
        if (beat < 0)
          beat += len;
        performed([&](Hit h, double t) {
          double delta = h.beat + t - beat;
          if (delta < -1.e-9)
            delta += len;
          else if (delta < 0)
            delta = 0;
          if (delta >= n * step - 1.e-9)
            return;
          int at = int(std::floor(delta / step));
          if (at >= 0 && at < n && count < 256)
            events[count++] = {at, h};
        });
        std::sort(events.begin(), events.begin() + count,
                  [](auto &a, auto &b) { return a.first < b.first; });
        beat += n * step;
      }
      int cursor = 0, j = 0;
      while (j < count || (it != midi.end() && (*it).samplePosition < start + n)) {
        int a = j < count ? events[j].first : n,
            b = it == midi.end() ? n : jmax(0, (*it).samplePosition - start);
        int next = jmin(a, b);
        if (start == 0) renderSpan(cursor, next); else render(cursor, next);
        cursor = next;
        if (a <= b && j < count) {
          auto h = events[j++].second;
          int id = h.key < 0 ? mappedHit(-h.key - 1) : -1;
          for (int z = 0; z < 20; z++)
            if (gm[z] == h.key)
              id = z;
          if(h.key>=84&&h.key<=86)id=mappedHit(h.key);
          hit(id, h.vel);
        } else {
          message((*it).getMessage());
          ++it;
        }
      }
      if (start == 0) renderSpan(cursor, n); else render(cursor, n);
      processMix(out, start, n);
      if (audition)
        for (int k = 0; k < n && listenPos < audition->pcm.getNumSamples();
             k++, listenPos += audition->rate / sr)
          for (int c = 0; c < 2; c++)
            out.addSample(c, start + k, .6f * audition->pcm.getSample(c, int(listenPos)));
    }
    midi.clear();
  }
  void prepareToPlay(double r, int) override {
    sr = r;
    prepareRoom(r);
    scratch.setSize(144, 512);
    silence();
    reseed();
    runBefore = false;
  }
  void reset() override {
    silence();
    reseed();
    runBefore = false;
    beat = 0;
    preview = -1;
    for (auto &pad : padVel)
      pad = 0;
    if (audition)
      listenPos = audition->pcm.getNumSamples();
  }
  void releaseResources() override { silence(); }
  bool isBusesLayoutSupported(const BusesLayout &b) const override {
    if (b.getMainOutputChannelSet() != AudioChannelSet::stereo())
      return false;
    for (auto &o : b.outputBuses)
      if (!o.isDisabled() && o != AudioChannelSet::stereo())
        return false;
    return true;
  }
  const String getName() const override { return "KingKDrums"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 6; }
  int getNumPrograms() override { return 4; }
  int getCurrentProgram() override { return kit; }
  void setCurrentProgram(int i) override {
    if (isPositiveAndBelow(i, 4))
      factory(i);
  }
  const String getProgramName(int i) override { return kits[i]; }
  void changeProgramName(int, const String &) override {}
  bool hasEditor() const override { return true; }
  AudioProcessorEditor *createEditor() override;
  bool importMidi(File f) {
    FileInputStream in(f);
    MidiFile file;
    if (!file.readFrom(in) || file.getTimeFormat() <= 0)
      return false;
    Clip c;
    c.name = f.getFileNameWithoutExtension();
    c.length = 4;
    for (int t = 0; t < file.getNumTracks(); t++)
      for (auto e : *file.getTrack(t)) {
        auto &m = e->message;
        if (!m.isNoteOn())
          continue;
        double time = m.getTimeStamp() / file.getTimeFormat();
        if (time > 4096 || c.notes.size() >= 32000)
          return false;
        c.notes.push_back({time, -1 - m.getNoteNumber(), m.getVelocity()});
        c.length = jmax(c.length, 4 * (1 + std::floor(time / 4)));
      }
    if (c.notes.empty())
      return false;
    const ScopedLock lock(getCallbackLock());
    pattern = (int)clips.size();
    clips.push_back(c);
    beat = 0;
    return true;
  }
  bool exportMidi(File f) {
    MidiMessageSequence seq;
    performed([&](Hit h, double t) {
      double at = (t + h.beat) * 960;
      if (h.key < 0)
        h.key = -h.key - 1;
      else {
        int target = -1;
        for (int j = 0; j < 20; j++)
          if (gm[j] == h.key)
            target = j;
        if (map[h.key] != target)
          for (int n = 0; n < 128; n++)
            if (map[n] == target) {
              h.key = n;
              break;
            }
      }
      seq.addEvent(MidiMessage::noteOn(10, h.key, (uint8)h.vel), at);
      seq.addEvent(MidiMessage::noteOff(10, h.key), at + 64);
    });
    seq.addEvent(MidiMessage::endOfTrack(), length() * 960);
    MidiFile file;
    file.setTicksPerQuarterNote(960);
    file.addTrack(seq);
    FileOutputStream out(f);
    out.setPosition(0);
    out.truncate();
    return file.writeTo(out, 0);
  }
  String mapText() const {
    String s;
    for (int i = 0; i < 128; i++)
      s << i << "," << map[i] << "\n";
    return s;
  }
  void readMap(String text) {
    const ScopedLock lock(getCallbackLock());
    for (auto row : StringArray::fromLines(text))
      if (row.contains(",")) {
        int n = row.getIntValue(), v = row.fromFirstOccurrenceOf(",", false, false).getIntValue();
        if (isPositiveAndBelow(n, 128) && (v == -1 || v == 99 || isPositiveAndBelow(v, 48)))
          map[n] = v;
      }
  }
  bool addFile(File f, int id, bool layer, bool replace, int low = 1, int high = 127) {
    if ((id != 23 && !isPositiveAndBelow(id, 20)) || (!replace && zones[id].size() >= 128))
      return false;
    auto x = std::make_shared<Sample>();
    if (!x->read(f))
      return false;
    const ScopedLock lock(getCallbackLock());
    silence();
    auto &list = zones[id];
    if (replace)
      std::erase_if(list, [&](auto &a) { return a.layer == layer; });
    list.push_back({x, low, high, layer});
    if (layer)
      mix[id].p[Layer] = .5f;
    return true;
  }
  Plan sfzPlan(File f) {
    Plan rows;
    if (f.getSize() > 4000000)
      return {};
    auto text = f.loadFileAsString().toStdString();
    std::regex regions("<(group|region)>([^<]*)"), opcode(R"((\w+)\s*=\s*(.*?)(?=\s+\w+\s*=|\r|\n|$))");
    std::map<std::string, String> group;
    int added = 0;
    for (std::sregex_iterator it(text.begin(), text.end(), regions), end; it != end; ++it) {
      auto part = (*it)[2].str();
      if (part.size() > 2048)
        continue;
      bool isGroup = (*it)[1].str() == "group";
      if (isGroup)
        group.clear();
      auto fields = group;
      for (std::sregex_iterator q(part.begin(), part.end(), opcode); q != end; ++q)
        fields[(*q)[1].str()] = String((*q)[2].str()).trim().unquoted();
      if (isGroup) {
        group = fields;
        continue;
      }
      auto key = fields.count("key") ? fields["key"] : fields["lokey"];
      if (key.isEmpty() || !key.containsOnly("0123456789"))
        continue;
      int n = key.getIntValue();
      if (n < 0 || n > 127)
        continue;
      if (fields["sample"].isEmpty() || File::isAbsolutePath(fields["sample"]))
        continue;
      auto file = f.getSiblingFile(fields["sample"].replaceCharacter('\\', '/'));
      if (file.isAChildOf(f.getParentDirectory()))
        rows.push_back({file, map[n] == 40 ? 23 : map[n], jlimit(1, 127, fields["lovel"].getIntValue()),
                        fields.count("hivel") ? jlimit(1, 127, fields["hivel"].getIntValue()) : 127,
                        fields["seq_position"].getIntValue()});
    }
    orderTakes(rows);
    return rows;
  }
  int sfz(File f) {
    int count = 0;
    for (auto r : sfzPlan(f))
      if (addFile(r.file, r.id, false, false, r.low, r.high))
        count++;
    return count;
  }
  int applyPlan(Plan rows, bool layer = false) {
    orderTakes(rows);
    std::vector<Zone> pending[24];
    int count = 0;
    int64 frames = 0;
    for (auto &r : rows) {
      if (r.id < 0)
        continue;
      int art=r.id>=41&&r.id<=46?r.id-40:0;
      if(art)r.id=art==3?15:2;
      if ((r.id >= 20 && r.id != 23) || r.low > r.high || r.low < 1 || r.high > 127 || r.mic < 0 ||
          r.mic > 2 || (r.id == 23 && r.mic))
        return 0;
      auto a = std::make_shared<Sample>();
      if (!a->read(r.file))
        return 0;
      frames += a->pcm.getNumSamples();
      if (frames > 100000000)
        return 0;
      pending[r.id].push_back({a, r.low, r.high, layer, r.mic,r.rr,art});
      count++;
    }
    const ScopedLock guard(getCallbackLock());
    silence();
    for (int i = 0; i < 24; i++)
      if (!pending[i].empty()) {
        auto &z = zones[i];
        std::erase_if(z, [&](auto &old) {
          return old.layer == layer && std::any_of(pending[i].begin(), pending[i].end(),
                                                   [&](auto &t) { return t.mic == old.mic && t.articulation==old.articulation; });
        });
        z.insert(z.end(), pending[i].begin(), pending[i].end());
        if (layer)
          mix[i].p[Layer] = .5f;
      }
    return count;
  }
  int relink(File dir) {
    auto doc = state();
    int n = 0;
    for (auto *el : doc->getChildWithTagNameIterator("strip"))
      for (auto *node : el->getChildWithTagNameIterator("sample")) {
        File old(node->getStringAttribute("path"));
        if (old.existsAsFile())
          continue;
        Array<File> found;
        for (auto &e :
             RangedDirectoryIterator(dir, true, "*", File::findFiles, File::FollowSymlinks::no))
          if (e.getFile().getFileName().equalsIgnoreCase(old.getFileName()))
            found.add(e.getFile());
        if (found.size() == 1) {
          node->setAttribute("path", found[0].getFullPathName());
          n++;
        }
      }
    return n && recall(*doc) ? n : 0;
  }
  std::unique_ptr<XmlElement> state(File folder = {}) {
    auto x = std::make_unique<XmlElement>("KingKDrums");
    x->setAttribute("kit", kit);
    x->setAttribute("muldjord3",nativeKit);
    x->setAttribute("splashMapping",1);
    x->setAttribute("productionRevision",productionRevision);
    x->setAttribute("approvedProduction",approvedProduction);
    x->setAttribute("productionV2",productionV2);
    x->setAttribute("metalShells",metalShells);
    x->setAttribute("crocellKit",crocellKit);
    x->setAttribute("sampleBank",bankIndex());
    x->setAttribute("restoreNakedAfterRaw",restoreNakedAfterRaw);
    x->setAttribute("parallel",parallel);x->setAttribute("roomVerb",roomVerb);x->setAttribute("gate",gate);
    for(auto& m:inputs){
      auto* e=x->createNewChildElement("MicInput");
      e->setAttribute("db",m.db);e->setAttribute("pan",m.pan);
      e->setAttribute("mute",m.mute);e->setAttribute("solo",m.solo);e->setAttribute("invert",m.invert);
    }
    if(mixReady>=0){x->setAttribute("mixReady",mixReady.load());x->setAttribute("mixerSnapshot",true);}
    x->setAttribute("mode", mode);
    x->setAttribute("map", mapText());
    x->setAttribute("human", human);
    x->setAttribute("tempo", tempo);
    x->setAttribute("follow", follow);x->setAttribute("tempoLink",tempoLink);
    x->setAttribute("pattern", pattern);
    x->setAttribute("arrange", arrange);
    x->setAttribute("routing04", separate);
    x->setAttribute("stereoOnly", stereoOnly);
    x->setAttribute("groups", groups);
    for (int i = 0; i < 24 + groups; i++) {
      auto y = x->createNewChildElement("strip");
      auto &a = mix[i];
      y->setAttribute("id", i);
      for (int k = 0; k < NP; k++)
        y->setAttribute("p" + String(k), a.p[k]);
      y->setAttribute("group", a.group);
      y->setAttribute("name", a.name);
      y->setAttribute("start", a.start);
      y->setAttribute("end", a.end);
      y->setAttribute("bus", a.bus);
      y->setAttribute("mute", a.mute);
      y->setAttribute("solo", a.solo);
      y->setAttribute("flip", a.flip);
      if (i < 20 || i == 23) {
        int j = 0;
        for (auto &z : zones[i]) {
          auto file = z.sound->file;
          String path = file.getFullPathName();
          if (folder != File()) {
            path = String(i) + "-" + String(j++) + file.getFileExtension();
            auto to = folder.getChildFile(path);
            if (to != file && !file.copyFileTo(to))
              return {};
          }
          auto q = y->createNewChildElement("sample");
          q->setAttribute("path", path);
          q->setAttribute("low", z.low);
          q->setAttribute("high", z.high);
          q->setAttribute("layer", z.layer);
          q->setAttribute("mic", z.mic);
          q->setAttribute("take",z.take);q->setAttribute("articulation",z.articulation);
        }
      }
    }
    x->setAttribute("velocity05", padStrength);
    x->setAttribute("pedalLow",pedalLow);x->setAttribute("pedalHigh",pedalHigh);x->setAttribute("curve",curve);
    x->setAttribute("positionCC",snareCC);x->setAttribute("pedalSounds",pedalSounds);x->setAttribute("position",position);
    for(int i=0;i<20;i++)for(int j=0;j<2;j++)x->setAttribute("leak"+String(2*i+j),leak[i][j]);
    x->setAttribute("keyboard", keyboard);
    feel.save(*x);
    x->setAttribute("autoDoubleKick", autoDoubleKick);
    x->setAttribute("groove05", true);
    x->setAttribute("autoPlay", autoPlay);
    for (int j = 0; j < 29; j++)
      x->setAttribute("pad" + String(j), pads[j]);
    for (size_t i = 0; i < clips.size(); i++) {
      auto &c = clips[i];
      auto el = x->createNewChildElement("clip");
      el->setAttribute("bpm", c.bpm);
      el->setAttribute("feel", c.expressive);
      el->setAttribute("from", c.from);
      el->setAttribute("to", c.to);
      el->setAttribute("name", c.name);
      el->setAttribute("length", c.length);
      for (auto h : c.notes) {
        auto n = el->createNewChildElement("hit");
        n->setAttribute("beat", h.beat);
        n->setAttribute("key", h.key);
        n->setAttribute("vel", h.vel);
      }
    }
    for (int j : song)
      x->createNewChildElement("section")->setAttribute("id", j);
    return x;
  }
  bool recall(XmlElement &x, File folder = {}) {
    if(x.getIntAttribute("sampleBank",-1)==3&&!lib->crocell.ready){missing.add("CrocellKit 1.1 factory library");return false;}
    if(x.getBoolAttribute("muldjord3") && !lib->full.ready)return false;
    if (!x.hasTagName("KingKDrums"))
      return false;
    StringArray lost;
    std::vector<Zone> pending[24];
    for (auto el : x.getChildIterator())
      if (el->hasTagName("strip")) {
        int i = el->getIntAttribute("id");
        if (i != 23 && !isPositiveAndBelow(i, 20))
          continue;
        for (auto q : el->getChildIterator()) {
          auto path = q->getStringAttribute("path");
          if (path.isEmpty())
            return false;
          if (!File::isAbsolutePath(path) && folder == File())
            return false;
          File f = File::isAbsolutePath(path) ? File(path) : folder.getChildFile(path);
          if (!f.hasFileExtension("wav;flac;ogg;aif;aiff"))
            return false;
          auto s = std::make_shared<Sample>();
          if (!s->read(f)) {
            s->pcm.setSize(0, 0);
            s->file = f;
            lost.add(f.getFullPathName());
          }
          pending[i].push_back({s, q->getIntAttribute("low"), q->getIntAttribute("high"),
                                q->getBoolAttribute("layer"), jlimit(0, 2, q->getIntAttribute("mic")),q->getIntAttribute("take"),jlimit(0,6,q->getIntAttribute("articulation"))});
        }
      }
    const ScopedLock lock(getCallbackLock());
    nativeKit=x.getBoolAttribute("muldjord3");
    productionRevision=x.getBoolAttribute("productionRevision",false);
    approvedProduction=x.getBoolAttribute("approvedProduction",false);
    productionV2=x.getBoolAttribute("productionV2",false);
    metalShells=x.getBoolAttribute("metalShells",false);
    crocellKit=false;
    restoreNakedAfterRaw=x.getBoolAttribute("restoreNakedAfterRaw",false);
    if(x.hasAttribute("sampleBank")){
      int bank=jlimit(0,3,x.getIntAttribute("sampleBank"));
      nativeKit=bank!=0;metalShells=bank==2;crocellKit=bank==3&&lib->crocell.ready;
    }
    resetInputs();
    parallel=jlimit(0.f,1.f,float(x.getDoubleAttribute("parallel")));
    roomVerb=jlimit(0.f,.5f,float(x.getDoubleAttribute("roomVerb")));
    gate=jlimit(0.f,.1f,float(x.getDoubleAttribute("gate")));
    int channelIndex=0;
    for(auto* e:x.getChildWithTagNameIterator("MicInput")){
      if(channelIndex==16)break;
      auto& m=inputs[channelIndex++];
      m.db=jlimit(-60.f,12.f,float(e->getDoubleAttribute("db")));
      m.pan=jlimit(-1.f,1.f,float(e->getDoubleAttribute("pan")));
      m.mute=e->getBoolAttribute("mute");m.solo=e->getBoolAttribute("solo");m.invert=e->getBoolAttribute("invert");
    }
    mixReady=-1;
    factory(jlimit(0, 3, x.getIntAttribute("kit")));
    mixReady=jlimit(-1,7,x.getIntAttribute("mixReady",-1));
    missing = lost;
    separate = x.getBoolAttribute("routing04");
    stereoOnly = x.getBoolAttribute("stereoOnly");
    groups = jlimit(0, 8, x.getIntAttribute("groups"));
    mode = jlimit(0, 6, x.getIntAttribute("mode"));
    readMap(x.getStringAttribute("map"));
    if(nativeKit && !x.hasAttribute("splashMapping")){
      for(int& target:map)if(target==12)target=47;else if(target==19)target=12;
      if(mode==0 && map[55]==47)map[55]=19;
      if(mode==0 && map[112]<0)map[112]=47;
    }
    human = jlimit(0.f, .5f, float(x.getDoubleAttribute("human")));
    tempo = jlimit(40.f, 300.f, float(x.getDoubleAttribute("tempo", 165)));
    follow = x.getBoolAttribute("follow");tempoLink=x.getBoolAttribute("tempoLink",false);
    arrange = x.getBoolAttribute("arrange");
    keyboard = x.getBoolAttribute("keyboard");
    padStrength = jlimit(1, 127, x.getIntAttribute("velocity05", 108));
    pedalLow=jlimit(0,125,x.getIntAttribute("pedalLow",35));pedalHigh=jlimit(pedalLow+1,126,x.getIntAttribute("pedalHigh",90));
    curve=jlimit(30,250,x.getIntAttribute("curve",100));pedalSounds=x.getBoolAttribute("pedalSounds");
    snareCC=jlimit(-1,119,x.getIntAttribute("positionCC",-1));position=jlimit(0,127,x.getIntAttribute("position"));
    for(int i=0;i<20;i++)for(int j=0;j<2;j++)leak[i][j]=jlimit(0,100,x.getIntAttribute("leak"+String(2*i+j)));
    feel.load(x);
    // Old projects used the round-robin switch for both behaviours.
    autoDoubleKick = x.getBoolAttribute("autoDoubleKick", feel.v[Feel::RR] != 0);
    autoPlay = x.getBoolAttribute("autoPlay");
    for (int j = 0; j < 29; j++)
      pads[j] = jlimit(0, 19, x.getIntAttribute("pad" + String(j), pads[j]));
    reseed();
    runBefore = false;
    song.clear();
    if (x.getBoolAttribute("groove05"))
      clips.clear();
    else {
      clips = patterns();
      clips.resize(120);
    }
    play = false;
    beat = 0;
    for (auto el : x.getChildIterator()) {
      int i = el->getIntAttribute("id");
      if (el->hasTagName("strip") && isPositiveAndBelow(i, 24 + groups)) {
        auto &a = mix[i];
        for (int k = 0; k < NP; k++)
          a.p[k] = jlimit(lo[k], hi[k], float(el->getDoubleAttribute("p" + String(k))));
        a.name = el->getStringAttribute("name");
        a.group = el->getIntAttribute("group", -1);
        a.start = jlimit(0.f, .999f, float(el->getDoubleAttribute("start")));
        a.end = jlimit(a.start + .0001f, 1.f, float(el->getDoubleAttribute("end", 1)));
        a.bus = jlimit(0, 12, el->getIntAttribute("bus"));
        a.mute = el->getBoolAttribute("mute");
        a.solo = el->getBoolAttribute("solo");
        a.flip = el->getBoolAttribute("flip");
        if (i < 20 || i == 23)
          zones[i].swap(pending[i]);
      } else if (el->hasTagName("clip")) {
        Clip c;
        c.bpm = el->getIntAttribute("bpm");
        c.expressive = el->getBoolAttribute("feel");
        c.from = el->getDoubleAttribute("from");
        c.to = el->getDoubleAttribute("to");
        c.name = el->getStringAttribute("name");
        c.length = jlimit(1., 4100., el->getDoubleAttribute("length"));
        for (auto q : el->getChildIterator())
          c.notes.push_back({q->getDoubleAttribute("beat"), jlimit(-128, 127, q->getIntAttribute("key")),
                             jlimit(1, 127, q->getIntAttribute("vel"))});
        clips.push_back(c);
      } else if (el->hasTagName("section") && isPositiveAndBelow(i, int(clips.size())))
        song.push_back(i);
    }
    if (clips.empty())
      clips = patterns();
    else if (!x.getBoolAttribute("groove05"))
      modern(clips);
    if(mixReady>=0&&!x.getBoolAttribute("mixerSnapshot")){
      for(int i=0;i<24;i++)if(i<20||i==23){
        auto p=mix[i].p;
        auto v=mixReadyTable[mixReady.load()][i<2?0:i<5||i==23?1:i>=9&&i<=13?2:3];
        float base[NP]{};stripDefaults(i,kit,base);
        auto adjust=[&](int k,float target){p[k]=jlimit(lo[k],hi[k],target+p[k]-base[k]);};
        adjust(Low,v.low);adjust(Air,v.air);adjust(Comp,v.comp);adjust(Punch,v.attack);
        adjust(Drive,0);if(p[Gain]>-59.9f)p[Gain]+=v.trim;
      }
    }
    pattern = jlimit(0, int(clips.size()) - 1, x.getIntAttribute("pattern"));
    return true;
  }
  void getStateInformation(MemoryBlock &b) override {
    const ScopedLock lock(getCallbackLock());
    auto x = state();
    copyXmlToBinary(*x, b);
  }
  void setStateInformation(const void *d, int n) override {
    if (auto x = getXmlFromBinary(d, n))
      recall(*x);
  }
};
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Engine; }
#include "View.h"
#include "SuiteChecks.h"
#include "Tests.h"
