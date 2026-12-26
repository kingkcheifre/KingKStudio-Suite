#pragma once
#include <JuceHeader.h>
#include "SpaceFX.h"
#include "RoyalFX.h"
#include "PluginChrome.h"
namespace kks {
using namespace juce;
struct Clock : AudioPlayHead {
  PositionInfo info;
  Optional<PositionInfo> getPosition() const override { return info; }
  void update(double pos, double rate, double bpm, bool play, int beats = 4, int unit = 4,
              double musicalSeconds = -1, double baseBpm = 0) {
    info.setTimeSignature(AudioPlayHead::TimeSignature{beats, unit});
    info.setBpm(bpm);
    info.setTimeInSeconds(pos);
    info.setTimeInSamples(int64(pos * rate + .5));
    info.setPpqPosition((musicalSeconds>=0?musicalSeconds*baseBpm:pos*bpm)/60);
    info.setIsPlaying(play);
  }
};
struct Native : DocumentWindow, private Timer {
  Suite::Style skin;
  Rectangle<int> restored;
  bool enlarged=false;
  Native(AudioPluginInstance &p, AudioProcessorEditor *e)
      : DocumentWindow(p.getName(), Colour(0xff181820), closeButton|minimiseButton|(e->isResizable()?maximiseButton:0)) {
    skin.theme(Suite::read("KingKStudio DAW",0));setLookAndFeel(&skin);
    setUsingNativeTitleBar(false);setTitleBarHeight(30);
    setResizable(e->isResizable(), false);
    e->setScaleFactor(2.f/3.f); 
    setContentOwned(e, true); 
    centreWithSize(roundToInt(e->getWidth()*2.f/3.f),roundToInt(e->getHeight()*2.f/3.f)+30); 
    setVisible(true);startTimerHz(4);
  }
  ~Native()override{stopTimer();setLookAndFeel(nullptr);}
  int theme=0;
  void timerCallback()override{
    int t=Suite::read("KingKStudio DAW",0);if(t!=theme){theme=t;skin.theme(t);sendLookAndFeelChange();}
  }
  void minimiseButtonPressed()override{setMinimised(true);}
  void maximiseButtonPressed()override{
    if(enlarged){setBounds(restored);enlarged=false;}
    else{restored=getBounds();auto r=Desktop::getInstance().getDisplays().getDisplayForRect(getBounds())->userArea;setBounds(r);enlarged=true;}
  }
  void closeButtonPressed() override { setVisible(false); }
};
bool nativeEntry(const String& path);
inline PluginDescription description(File f) {
  VST3PluginFormat fmt;
  OwnedArray<PluginDescription> items;
  if(f.hasFileExtension("dll")){if(nativeEntry(f.getFullPathName()))VSTPluginFormat().findAllTypesForFile(items,f.getFullPathName());}
  else fmt.findAllTypesForFile(items, f.getFullPathName());
  return items.size() ? *items[0] : PluginDescription();
}
inline bool suiteProbe = false;
inline File standard(String name) {
  if (suiteProbe) {
    auto qa = SystemStats::getEnvironmentVariable("KKS_QA_VST3", "");
    auto base = File::isAbsolutePath(qa) ? File(qa) : File::getCurrentWorkingDirectory().getChildFile("VST3");
    return base.getChildFile(name + ".vst3");
  }

  auto bundled = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("VST3/" + name + ".vst3");
  if (bundled.exists()) return bundled;
  return File::getSpecialLocation(File::globalApplicationsDirectory)
      .getChildFile("Common Files/VST3/" + name + ".vst3");
}
struct Slot {
  // Audio-thread only. Sleep only known zero-input processors, never generators.
  bool sleepEligible=false,hasSignal=false;
  int silentInput=0, silentOutput=0;
  String token=Uuid().toString();
  bool crownStrings()const{
    return desc.isInstrument&&((desc.name=="CrownBass"&&desc.uniqueId==-1211434636)||
                               (desc.name=="CrownGuitar"&&desc.uniqueId==-1211434631));
  }
  // Editor geometry belongs to this insert, independent of the plug-in's own state.
  struct WindowState {
    Rectangle<int> bounds;
    double scale=0;
    bool maximized=false;
  } windowState;
  PluginDescription desc;
  bool bypass = false;
  String error;
  MemoryBlock state;
  // A VST3 controller can change before its next process block. Persist stable
  // parameter IDs alongside the opaque processor state for the suite effects.
  std::map<String, float> controller;
  std::map<int,String> midiBindings;
  std::map<int,int> rigTriggers;
  std::atomic<bool> measure{false};
  std::atomic<float> outPower{0},inPeak{0},outPeak{0},cpuShare{0},trimDb{0};
  float previousTrim=1;
  void finishMeter(AudioBuffer<float>& b,int n,double sr,double elapsed){
    float power=0,peak=0;
    for(int i=0;i<2;i++){
      auto rms=b.getRMSLevel(i,0,n);
      power+=.5f*rms*rms;
      peak=jmax(peak,b.getMagnitude(i,0,n));
    }
    auto alpha=float(1-std::exp(-n/(.35*sr)));
    outPower=outPower.load()+alpha*(power-outPower.load());
    outPeak=jmax(peak,outPeak.load()*(1-alpha));
    cpuShare=cpuShare.load()+alpha*(float(elapsed*.1*sr/n)-cpuShare.load());
  }
  static float matchDb(float target,float source){
    return source>1.e-7f&&target>1.e-7f?jlimit(-12.f,12.f,10.f*std::log10(target/source)):0.f;
  }
  void applyTrim(AudioBuffer<float>& b,int n){
    float db=trimDb.load();
    if(db==0&&previousTrim==1)return;
    auto v=Decibels::decibelsToGain(db);
    for(int c=0;c<b.getNumChannels();++c)b.applyGainRamp(c,0,n,previousTrim,v);
    previousTrim=v;
  }
  SpaceFX* space=nullptr;
  bool suiteEffect() const { return RoyalFX::matches(desc) || SpaceFX::matches(desc) || desc.name == "Crown Compressor" || desc.name == "KingKVox" || desc.name == "KingKGuitar" || desc.name == "KingKBass"; }
  void parameters(bool restoring) {
    if (!suiteEffect() || !plugin)
      return;
    if (!restoring)
      controller.clear();
    for (int i = 0; i < plugin->getParameters().size(); ++i)
      if (auto *p = plugin->getHostedParameter(i)) {
        if (!p->isAutomatable() || p->isMetaParameter())
          continue;
        auto id = p->getParameterID();
        if (id.isEmpty())
          continue;
        if (!restoring) {
          float v = p->getValue();
          if (std::isfinite(v))
            controller[id] = v;
        } else if (auto it = controller.find(id);
                   it != controller.end() && std::abs(p->getValue() - it->second) > 1.e-6f)
          p->setValueNotifyingHost(it->second);
      }
  }
  Clock clock;
  std::unique_ptr<AudioPluginInstance> plugin;
  std::atomic<int> latencyOffset{0};
  int latency()const{return plugin?jlimit(0,384000,plugin->getLatencySamples()+latencyOffset.load()):0;}
  std::unique_ptr<Native> window;
  ~Slot() {
    window.reset();
    if (plugin) {
      plugin->releaseResources();
      plugin->setPlayHead(nullptr);
    }
  }
  bool load(double sr, bool multi = false,bool keyed=false) {
    auto opt=Suite::pref("Plugin wrapper").getParentDirectory().getChildFile(String(desc.name.hashCode64())+".xml");
    if(auto x=XmlDocument::parse(opt))latencyOffset=jlimit(-384000,384000,x->getIntAttribute("latency"));
    AudioPluginFormatManager fm;
    fm.addFormat(new VST3PluginFormat());
    fm.addFormat(new VSTPluginFormat());
    space=nullptr;
    if(SpaceFX::matches(desc)){
      auto effect=std::make_unique<SpaceFX>(desc.name=="Crown Delay");
      space=effect.get();plugin=std::move(effect);
    }else if(RoyalFX::matches(desc)) plugin=std::make_unique<RoyalFX>(RoyalFX::Kind(RoyalFX::index(desc.name)));
    else plugin = fm.createPluginInstance(desc, sr, 512, error);
    if (!plugin)
      return false;
    sleepEligible=!desc.isInstrument&&(desc.name=="KingKGuitar"||desc.name=="KingKBass"||desc.name=="KingKVox");
    hasSignal=false;silentInput=silentOutput=0;
    plugin->setPlayHead(&clock);
    if (multi)
      plugin->enableAllBuses();
    if (state.getSize()) {
      plugin->setStateInformation(state.getData(), int(state.getSize()));
      cachePads();
    }
    if(keyed&&!desc.isInstrument&&plugin->getBusCount(true)>1)plugin->getBus(true,1)->enable(true);
    plugin->prepareToPlay(sr, 512);
    parameters(true);
    return true;
  }
  std::array<int, 29> padMap{36, 38, 42, 46, 50, 48, 43, 49, 57, 51, 53, 52, 55, 40, 37,
                             44, 41, 35, 36, 40, 43, 42, 38, 50, 49, 46, 51, 44, 52};
  bool drumKeys = false;
  std::array<String,128> drumLabels{};
  void cachePads() {
    if (desc.name != "KingKDrums")
      return;
    auto doc = AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    if (!doc)
      return;
    auto *comp = doc->getChildByName("IComponent");
    MemoryBlock payload;
    if (!comp || !payload.fromBase64Encoding(comp->getAllSubText()))
      return;
    auto xml = AudioProcessor::getXmlFromBinary(payload.getData(), int(payload.getSize()));
    if (!xml || !xml->getBoolAttribute("groove05"))
      return;
    drumKeys = xml->getBoolAttribute("keyboard");
    int gm[] = {36, 35, 38, 40, 37, 42, 23, 46, 44, 50, 48, 45, 43, 41, 49, 57, 51, 53, 52, 55};
    int map[128];
    std::fill_n(map, 128, -1);
    for (auto line : StringArray::fromLines(xml->getStringAttribute("map"))) {
      auto i = line.getIntValue();
      if (isPositiveAndBelow(i, 128) && line.contains(","))
        map[i] = line.fromFirstOccurrenceOf(",", false, false).getIntValue();
    }
    for(auto* strip:xml->getChildWithTagNameIterator("strip")){
      int piece=strip->getIntAttribute("id",-1);
      for(auto* sample:strip->getChildWithTagNameIterator("sample")){
        int art=sample->getIntAttribute("articulation");
        if(art>=1&&art<=6&&piece==(art==3?15:2)&&map[83+art]<0)map[83+art]=40+art;
      }
    }
    static const char* drums[]={"Kick R","Kick L","Snare","Rimshot","Stick","Hat shut","Hat loose","Hat open","Hat foot","Rack 1","Rack 2","Rack 3","Floor 1","Floor 2","Crash L","Crash R","Ride","Bell","China","Splash"};
    static const char* extras[]={"Flam","Roll","Crash 3","Center","Off ctr","Edge"};
    for(int key=0;key<128;key++){
      int hit=map[key];
      drumLabels[key]=isPositiveAndBelow(hit,20)?String(drums[hit]):hit>=41&&hit<=46?String(extras[hit-41]):String();
    }
    for (int i = 0; i < 29; i++) {
      int id = xml->getIntAttribute("pad" + String(i), -1);
      if (!isPositiveAndBelow(id, 20))
        continue;
      int n = gm[id];
      if (map[n] != id)
        for (int j = 0; j < 128; j++)
          if (map[j] == id) {
            n = j;
            break;
          }
      padMap[i] = n;
    }
  }
  void save() {
    if (plugin) {
      parameters(false);
      state.reset();
      plugin->getStateInformation(state);
      cachePads();
    }
  }
  bool show() {
    if (!plugin)
      return false;
    if (!window) {
      auto *e = plugin->createEditorIfNeeded();
      if (!e)
        return false;
      window = std::make_unique<Native>(*plugin, e);
    }
    window->setVisible(true);
    window->toFront(true);
    return true;
  }
  // Only the known KingKDrums VST3 schema. Keep JUCE's appended private state verbatim.
  bool kit04 = false;
  bool split() {
    if (!plugin || desc.name != "KingKDrums" || plugin->getBusCount(false) != 13)
      return false;
    save();
    auto head = AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    if (!head)
      return false;
    auto *comp = head->getChildByName("IComponent");
    if (!comp)
      return false;
    MemoryBlock data;
    if (!data.fromBase64Encoding(comp->getAllSubText()) || data.getSize() < 9)
      return false;
    auto xml = AudioProcessor::getXmlFromBinary(data.getData(), int(data.getSize()));
    if (!xml || !xml->hasTagName("KingKDrums"))
      return false;
    kit04 = xml->hasAttribute("routing04");
    if (kit04) {
      xml->setAttribute("routing04", 1);
      xml->setAttribute("stereoOnly", 0);
    }
    constexpr int legacy[] = {1, 2, 3, 3, 3, 4, 4, 4, 4, 5, 6, 7, 8, 9, 10, 10, 11, 11, 12, 12, 0, 0, 0};
    constexpr int paths[] = {1, 1, 2, 2, 2, 4, 4, 4, 4, 3, 3,  3,  3,
                             3, 5, 5, 8, 8, 9, 9, 7, 6, 0, 10, 11, 12};
    for (auto *t : xml->getChildWithTagNameIterator("strip")) {
      int id = t->getIntAttribute("id", -1);
      if (kit04 && isPositiveAndBelow(id, 26))
      {
        // Native Muldjord labels differ from the legacy GM strip layout.
        constexpr int nativePaths[] = {1,1,2,2,2,4,4,4,4,3,3,3,8,3,5,5,8,8,9,9,7,6,0,10,11,12};
        t->setAttribute("bus",xml->getBoolAttribute("muldjord3")?nativePaths[id]:paths[id]);
      }
      else if (isPositiveAndBelow(id, 23))
        t->setAttribute("bus", legacy[id]);
    }
    auto bytes = ByteOrder::littleEndianInt(static_cast<const char *>(data.getData()) + 4) + 9u;
    if (bytes > data.getSize())
      return false;
    MemoryBlock next;
    AudioProcessor::copyXmlToBinary(*xml, next);
    next.append(static_cast<const char *>(data.getData()) + bytes, data.getSize() - bytes);
    comp->deleteAllChildElements();
    comp->addTextElement(next.toBase64Encoding());
    AudioProcessor::copyXmlToBinary(*head, state);
    plugin->releaseResources();
    plugin->enableAllBuses();
    plugin->setStateInformation(state.getData(), int(state.getSize()));
    for (int k = 0; k < plugin->getBusCount(false); k++)
      if (plugin->getBus(false, k)->getNumberOfChannels() != 2)
        return false;
    return plugin->getTotalNumOutputChannels() == 26;
  }
};
using Insert = std::shared_ptr<Slot>;
struct Rack {
  String id = Uuid().toString();
  std::vector<Insert> slots;
  // Sparse mixer positions are presentation metadata. Processing always uses slots in order.
  std::map<String,int> mixerRows;
  int mixerRow(int index) const {
    int previous=-1, result=index;
    for(int i=0;i<int(slots.size());++i){
      auto it=mixerRows.find(slots[i]->token);
      int row=it==mixerRows.end()?previous+1:it->second;
      if(row<=previous||row>=9)return index;
      if(i==index)result=row;
      previous=row;
    }
    return result;
  }
  int mixerIndex(int row) const {
    for(int i=0;i<int(slots.size());++i)if(mixerRow(i)==row)return i;
    return -1;
  }
  std::atomic<float> stereo[2]{};
  std::atomic<float> peak{0.f};
  bool split = false;
  double rate = 0;
  void prepare(double sr) {
    if (rate == sr)
      return;
    rate = sr;
    for (auto &s : slots)
      if (s->plugin) {
        s->plugin->releaseResources();
        s->plugin->prepareToPlay(sr, 512);
      }
  }
  void serialize(XmlElement &x) {
    x.setAttribute("id", id);
    x.setAttribute("multi", int(split));
    int rowIndex=0;
    for (auto &s : slots) {
      s->save();
      auto *e = x.createNewChildElement("Insert");
      e->setAttribute("token",s->token);e->setAttribute("bypass", int(s->bypass));
      e->setAttribute("row",mixerRow(rowIndex++));
      auto &ui=s->windowState;
      if(!ui.bounds.isEmpty()){
        e->setAttribute("editorBounds",ui.bounds.toString());
        e->setAttribute("editorScale",ui.scale);
        e->setAttribute("editorMax",ui.maximized);
      }
      e->setAttribute("state", s->state.toBase64Encoding());
      e->addChildElement(s->desc.createXml().release());
      e->setAttribute("compareTrimDb",s->trimDb.load());
      for(auto& binding:s->rigTriggers){
        auto* item=e->createNewChildElement("RigTrigger");
        item->setAttribute("cc",binding.first);item->setAttribute("slot",binding.second);
      }
      for(auto& binding:s->midiBindings){
        auto* item=e->createNewChildElement("MidiBinding");
        item->setAttribute("cc",binding.first);
        item->setAttribute("uid",binding.second);
      }
      for (auto &[id, v] : s->controller) {
        auto *item = e->createNewChildElement("Control");
        item->setAttribute("uid", id);
        item->setAttribute("value", v);
      }
    }
  }
  void restore(XmlElement &x) {
    id = x.getStringAttribute("id", id);
    split = x.getBoolAttribute("multi");
    for (auto *e : x.getChildWithTagNameIterator("Insert")) {
      auto s = std::make_shared<Slot>();
      if (!e->getFirstChildElement() || !s->desc.loadFromXml(*e->getFirstChildElement()))
        continue;
      s->token=e->getStringAttribute("token",s->token);s->bypass = e->getBoolAttribute("bypass");
      auto trim=e->getDoubleAttribute("compareTrimDb");
      s->trimDb=std::isfinite(trim)?float(jlimit(-12.,12.,trim)):0.f;
      s->previousTrim=Decibels::decibelsToGain(s->trimDb.load());
      for(auto* item:e->getChildWithTagNameIterator("RigTrigger")){
        int cc=item->getIntAttribute("cc",-1),rig=item->getIntAttribute("slot");
        if(isPositiveAndBelow(cc,2048)&&rig>0&&rig<=5)s->rigTriggers[cc]=rig;
      }
      for(auto* item:e->getChildWithTagNameIterator("MidiBinding")){
        auto cc=item->getIntAttribute("cc",-1);
        auto uid=item->getStringAttribute("uid");
        if(isPositiveAndBelow(cc,16*128)&&uid.isNotEmpty())s->midiBindings[cc]=uid;
      }
      auto &ui=s->windowState;
      ui.bounds=Rectangle<int>::fromString(e->getStringAttribute("editorBounds"));
      ui.scale=e->getDoubleAttribute("editorScale",0.);
      ui.maximized=e->getBoolAttribute("editorMax");
      if(ui.bounds.isEmpty()||ui.bounds.getWidth()>32768||ui.bounds.getHeight()>32768||
         !std::isfinite(ui.scale)||ui.scale<0||ui.scale>16)ui={};
      s->state.fromBase64Encoding(e->getStringAttribute("state"));
      for (auto *item : e->getChildWithTagNameIterator("Control")) {
        auto v = item->getDoubleAttribute("value", -1);
        if (v >= 0 && v <= 1)
          s->controller[item->getStringAttribute("uid")] = float(v);
      }
      if(e->hasAttribute("row"))mixerRows[s->token]=e->getIntAttribute("row");
      slots.push_back(s);
    }
  }
};
inline int scanWorker(File f) {
  auto item = f.getChildFile("target.txt").loadFileAsString();
  if (!File::isAbsolutePath(item) || !File(item).hasFileExtension("vst3;dll"))
    return 2;
  VST3PluginFormat fmt;
  OwnedArray<PluginDescription> all;
  if(File(item).hasFileExtension("dll")){
    if(!nativeEntry(item))return 2;
    VSTPluginFormat().findAllTypesForFile(all,item);
  }else fmt.findAllTypesForFile(all, item);
  XmlElement results("Classes");
  for (auto *d : all)
    if (d->name.isNotEmpty())
      results.addChildElement(d->createXml().release());
  return results.getNumChildElements() && results.writeTo(f.getChildFile("result.xml")) ? 0 : 1;
}
} // namespace kks
