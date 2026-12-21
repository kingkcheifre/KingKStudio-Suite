#pragma once
#include <JuceHeader.h>
namespace kks {
// Grid intervals are expressed in quarter-note beats.
inline const juce::StringArray& snapNames(){
  static const juce::StringArray names{"Free","1/16","1/8","1/6","1/4","1/2","Bar"};
  return names;
}
inline double snapBeats(int choice,double bar){
  const double values[]={0,.25,.5,2./3.,1,2,bar};
  return values[juce::jlimit(0,6,choice)];
}
class Session {
public:
  juce::ValueTree root{"KKSProject"};
  juce::UndoManager undo;
  Session() {
    root.setProperty("version", 1, nullptr);
    root.setProperty("bpm", 120.0, nullptr);
    for (auto type : {"Tracks", "Patterns", "Mixer"})
      root.addChild(juce::ValueTree(type), -1, nullptr);
  }
  juce::ValueTree addTrack(juce::String name, juce::String kind) {
    auto tracks = root.getChildWithName("Tracks");
    juce::ValueTree t("Track");
    t.setProperty("id", juce::Uuid().toString(), nullptr);
    t.setProperty("name", name, nullptr);
    t.setProperty("kind", kind, nullptr);
    t.setProperty("gain", 1.0, nullptr);
    t.setProperty("pan", 0.0, nullptr);
    t.setProperty("mute", false, nullptr);
    t.setProperty("solo", false, nullptr);
    t.setProperty("input", -1, nullptr);
    t.addChild(juce::ValueTree("Clips"), -1, nullptr);
    tracks.addChild(t, -1, &undo);
    return t;
  }
  juce::ValueTree addClip(juce::ValueTree track, juce::String path, double beat, double length) {
    juce::ValueTree c("Clip");
    c.setProperty("id", juce::Uuid().toString(), nullptr);
    c.setProperty("path", path, nullptr);
    c.setProperty("beat", juce::jmax(0.0, beat), nullptr);
    c.setProperty("length", juce::jmax(0.001, length), nullptr);
    c.setProperty("offset", 0.0, nullptr);
    track.getChildWithName("Clips").addChild(c, -1, &undo);
    return c;
  }
  juce::ValueTree addPattern(juce::String name, int steps = 16) {
    juce::ValueTree p("Pattern");
    p.setProperty("id", juce::Uuid().toString(), nullptr);
    p.setProperty("name", name, nullptr);
    p.setProperty("steps", juce::jlimit(1, 256, steps), nullptr);
    root.getChildWithName("Patterns").addChild(p, -1, &undo);
    return p;
  }
  void addNote(juce::ValueTree pattern, int pitch, double beat, double length, int velocity) {
    juce::ValueTree n("Note");
    n.setProperty("pitch", juce::jlimit(0, 127, pitch), nullptr);
    n.setProperty("beat", juce::jmax(0.0, beat), nullptr);
    n.setProperty("length", juce::jmax(0.001, length), nullptr);
    n.setProperty("velocity", juce::jlimit(1, 127, velocity), nullptr);
    pattern.addChild(n, -1, &undo);
  }
  bool save(const juce::File &file) {
    auto xml = root.createXml();
    juce::TemporaryFile temp(file);
    return xml && xml->writeTo(temp.getFile()) && temp.overwriteTargetFileWithTemporary();
  }
  bool load(const juce::File &file) {
    auto xml = juce::XmlDocument::parse(file);
    if (!xml)
      return false;
    auto candidate = juce::ValueTree::fromXml(*xml);
    if (!candidate.hasType("KKSProject") || int(candidate["version"]) != 1)
      return false;
    for (auto type : {"Tracks", "Patterns", "Mixer"})
      if (!candidate.getChildWithName(type).isValid())
        return false;
    root = candidate;
    undo.clearUndoHistory();
    return true;
  }
};
} // namespace kks
