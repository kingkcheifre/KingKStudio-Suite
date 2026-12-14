#pragma once
#include <JuceHeader.h>
namespace kks {
using namespace juce;
struct Clock : AudioPlayHead {
  PositionInfo info;
  Optional<PositionInfo> getPosition() const override { return info; }
  void update(double pos, double rate, double bpm, bool play, int beats = 4, int unit = 4) {
    info.setTimeSignature(AudioPlayHead::TimeSignature{beats, unit});
    info.setBpm(bpm);
    info.setTimeInSeconds(pos);
    info.setTimeInSamples(int64(pos * rate + .5));
    info.setPpqPosition(pos * bpm / 60);
    info.setIsPlaying(play);
  }
};
struct Native : DocumentWindow {
  Native(AudioPluginInstance &p, AudioProcessorEditor *e)
      : DocumentWindow(p.getName(), Colour(0xff181820), closeButton) {
    setUsingNativeTitleBar(true);
    setResizable(e->isResizable(), false);
    setContentOwned(e, true);
    centreWithSize(getWidth(), getHeight());
    setVisible(true);
  }
  void closeButtonPressed() override { setVisible(false); }
};
inline PluginDescription description(File f) {
  VST3PluginFormat fmt;
  OwnedArray<PluginDescription> items;
  fmt.findAllTypesForFile(items, f.getFullPathName());
  return items.size() ? *items[0] : PluginDescription();
}
inline bool suiteProbe = false;
inline File standard(String name) {
  if (suiteProbe)
    return File::getCurrentWorkingDirectory().getChildFile("VST3/" + name + ".vst3");
  return File::getSpecialLocation(File::globalApplicationsDirectory)
      .getChildFile("Common Files/VST3/" + name + ".vst3");
}
struct Slot {
  PluginDescription desc;
  bool bypass = false;
  String error;
  MemoryBlock state;
  // A VST3 controller can change before its next process block. Persist stable
  // parameter IDs alongside the opaque processor state for the suite effects.
  std::map<String, float> controller;
  bool suiteEffect() const { return desc.name == "KingKVox" || desc.name == "KingKGuitar"; }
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
  std::unique_ptr<Native> window;
  ~Slot() {
    window.reset();
    if (plugin) {
      plugin->releaseResources();
      plugin->setPlayHead(nullptr);
    }
  }
  bool load(double sr, bool multi = false) {
    AudioPluginFormatManager fm;
    fm.addFormat(new VST3PluginFormat());
    plugin = fm.createPluginInstance(desc, sr, 512, error);
    if (!plugin)
      return false;
    plugin->setPlayHead(&clock);
    if (multi)
      plugin->enableAllBuses();
    if (state.getSize()) {
      plugin->setStateInformation(state.getData(), int(state.getSize()));
      cachePads();
    }
    plugin->prepareToPlay(sr, 512);
    parameters(true);
    return true;
  }
  std::array<int, 29> padMap{36, 38, 42, 46, 50, 48, 43, 49, 57, 51, 53, 52, 55, 40, 37,
                             44, 41, 35, 36, 40, 43, 42, 38, 50, 49, 46, 51, 44, 52};
  bool drumKeys = false;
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
        t->setAttribute("bus", paths[id]);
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
    for (auto &s : slots) {
      s->save();
      auto *e = x.createNewChildElement("Insert");
      e->setAttribute("bypass", int(s->bypass));
      e->setAttribute("state", s->state.toBase64Encoding());
      e->addChildElement(s->desc.createXml().release());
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
      s->bypass = e->getBoolAttribute("bypass");
      s->state.fromBase64Encoding(e->getStringAttribute("state"));
      for (auto *item : e->getChildWithTagNameIterator("Control")) {
        auto v = item->getDoubleAttribute("value", -1);
        if (v >= 0 && v <= 1)
          s->controller[item->getStringAttribute("uid")] = float(v);
      }
      slots.push_back(s);
    }
  }
};
inline int scanWorker(File f) {
  auto item = f.getChildFile("target.txt").loadFileAsString();
  if (!File::isAbsolutePath(item) || !item.endsWithIgnoreCase(".vst3"))
    return 2;
  VST3PluginFormat fmt;
  OwnedArray<PluginDescription> all;
  fmt.findAllTypesForFile(all, item);
  XmlElement results("Classes");
  for (auto *d : all)
    if (d->name.isNotEmpty())
      results.addChildElement(d->createXml().release());
  return results.getNumChildElements() && results.writeTo(f.getChildFile("result.xml")) ? 0 : 1;
}
} // namespace kks