#pragma once
#include "Host.h"
#include "OutputGuard.h"
#include "Factory.h"
#include "Session.h"
#include <map>
namespace kks {
using namespace juce;
using Buffer = AudioBuffer<float>;
using Audio = std::shared_ptr<Buffer>;
struct ChannelEQ {
  struct Band {
    double hz, db = 0, q = 1;
    bool bypass = false;
  };
  Band bands[3] = {{110}, {1000}, {8500}};
  bool bypass = false;
  void save(XmlElement &e) const {
    auto *x = e.createNewChildElement("ChannelEQ");
    x->setAttribute("off", bypass);
    for (auto b : bands) {
      auto *p = x->createNewChildElement("Band");
      p->setAttribute("hz", b.hz);
      p->setAttribute("gain", b.db);
      p->setAttribute("q", b.q);
      p->setAttribute("off", b.bypass);
    }
  }
  void read(XmlElement &e) {
    if (auto *x = e.getChildByName("ChannelEQ")) {
      bypass = x->getBoolAttribute("off");
      int i = 0;
      for (auto p : x->getChildWithTagNameIterator("Band")) {
        if (i >= 3)
          break;
        auto &b = bands[i++];
        auto value = [&](String name, double lo, double hi, double def) {
          double v = p->getDoubleAttribute(name, def);
          return std::isfinite(v) ? jlimit(lo, hi, v) : def;
        };
        b.hz = value("hz", 20, 20000, b.hz);
        b.db = value("gain", -18, 18, 0);
        b.q = value("q", .15, 12, 1);
        b.bypass = p->getBoolAttribute("off");
      }
    }
  }
};
struct ClipParams {
  double speed = 1, stretch = 1, pitch = 0, width = 1, balance = 0, trem = 0, autoPan = 0, hz = 4;
  bool invert = false, normal = false, sync = false, bypass = false;
};
#include "MixReading.h"
#include "Comp.h"
#include "CrownBands.h"
struct Lane {
  int alignSamples=0;
  String keySource;
  File printPath; Audio printed; double printRate=0;
  CrownBands crown;
  Comp comp;
  float compression=0;
  ChannelEQ eq;
  Sound sound;
  ClipParams edit;
  float sourcePeak = 0;
  double ratio() const { return edit.bypass ? 1. : edit.speed / edit.stretch; }
  double duration() const { return data ? data->getNumSamples() / rate : 0.; }
  int playlistRow = -1;
  String autoLabel;
  String name, kind = "audio", pattern, bus, send, parent;
  int pair = 0;
  double offset = 0, trim = 0, fadeIn = 0, fadeOut = 0;
  // Preserve the source clock and any ramps crossing a non-destructive cut.
  double cutHead = 0, cutTail = 0, fadeLead = 0, fadeTrail = 0;
  double envelope(double t) const {
    if (edit.bypass) return 1;
    double a = fadeIn > 0 ? jlimit(0., 1., (t + fadeLead) / fadeIn) : 1.;
    double b = fadeOut > 0 ? jlimit(0., 1., (length() - t + fadeTrail) / fadeOut) : 1.;
    return a*b;
  }
  float ramp = 0, wet = 0, clipGain = 0;
  bool reverse = false;
  std::shared_ptr<Rack> rack = std::make_shared<Rack>();
  File file;
  Audio data;
  double rate = 48000, start = 0;
  float gain = 0, pan = 0;
  bool mute = false, solo = false;
  int height = 0, colour = 0, mixerColour = -1;
  std::vector<float> peaks;
  double length() const { return trim > 0 ? trim : data ? jmax(0., duration() - offset) / ratio() : 0.; }
  void analyse() {
    peaks.clear();
    sourcePeak = 0;
    if (!data)
      return;
    int n = data->getNumSamples(), step = jmax(1, (n + 8191) / 8192);
    for (int i = 0; i < n; i += step) {
      float peak = data->getMagnitude(i, jmin(n - i, step));
      sourcePeak = jmax(sourcePeak, peak);
      peaks.push_back(peak);
    }
  }
};
struct Instance {
  String pattern;
  int track = 0;
  double start = 0, duration = 0;
  bool muted = false;
  double phaseBeats = 0;
  String cutGroup;
};
struct PlaylistRow {
  String name;
  int colour = -1, height = 0;
};
struct Envelope {
  String plugin,parameter;int native=-1;
  String rack,name;
  int row=0,kind=0,curve=0;
  bool mute=false;
  double start=0,duration=4;
  std::vector<Point<double>> points{{0,.5},{1,.5}};
  double value(double t) const{
    auto x=jlimit(0.,1.,(t-start)/duration);
    auto b=std::upper_bound(points.begin(),points.end(),x,[](double x,auto a){return x<a.x;});
    if(b==points.begin())return b->y;
    auto a=b-1;
    if(b==points.end()||curve==2)return a->y;
    double u=(x-a->x)/jmax(1.e-9,b->x-a->x);
    if(curve==1)u=u*u*(3-2*u);
    return a->y+(b->y-a->y)*u;
  }
};
struct Song {
  CrownBands crown;
  Comp comp;
  float width=1,glue=0;
  std::vector<Envelope> envelopes;
  ChannelEQ eq;
  std::map<int, PlaylistRow> playlist;
  int nextRow() const {
    int row = 0;
    for (auto &l : lanes)
      if (l.playlistRow >= 0 && (l.file != File() || l.length() > 0))
        row = jmax(row, l.playlistRow + 1);
    return jmin(511, row);
  }
  void assignMedia() {
    for (auto &l : lanes)
      if (l.playlistRow < 0 && (l.file != File() || l.length() > 0))
        l.playlistRow = nextRow();
  }
  std::vector<Instance> clips;
  String active;
  double period(String id) const {
    auto p = patterns.getChildWithProperty("id", id);
    return jlimit(1, 1048576, int(p["steps"])) * 15. / bpm;
  }
  double length(const Instance &c) const { return c.duration > 0 ? c.duration : period(c.pattern); }
  StringArray mixerOrder;
  std::vector<Lane> lanes;
  ValueTree patterns{"Patterns"};
  double bpm = 110;
  int numerator = 4, denominator = 4;
  bool preRoll = false;
  GuardSettings guard;
  float master = -3;
  double inPoint = 0, outPoint = 0;
  std::vector<double> markers;
  bool rangeOnly=false;
  bool click = false, loop = false;
  String title = "Untitled";
  double end() const {
    double t = 0;
    for(auto& e:envelopes)t=jmax(t,e.start+e.duration);
    for (auto &c : clips)
      t = jmax(t, c.start + length(c));
    for (auto &x : lanes)
      t = jmax(t, x.start + x.length());
    return t;
  }
};
struct Library {
  AudioFormatManager formats;
  std::map<String, std::weak_ptr<Buffer>> cache;
  std::map<String, double> rates;
  Library() { formats.registerBasicFormats(); }
  bool read(Lane &l) {
    auto key =
        l.file.getFullPathName() + "@" + String(l.file.getLastModificationTime().toMilliseconds());
    if (auto hit = cache[key].lock()) {
      l.data = hit;
      l.rate = rates[key];
      l.analyse();
      return true;
    }
    std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(l.file));
    if (!r || r->lengthInSamples <= 0 || r->lengthInSamples > 130000000 || r->sampleRate < 8000 ||
        r->sampleRate > 768000 || !r->numChannels)
      return false;
    auto b = std::make_shared<Buffer>(jmin(2, int(r->numChannels)), int(r->lengthInSamples));
    if (!r->read(b.get(), 0, b->getNumSamples(), 0, true, true))
      return false;
    l.rate = r->sampleRate;
    l.data = b;
    cache[key] = b;
    rates[key] = l.rate;
    l.analyse();
    return true;
  }
  // Write beside the destination, keep a separate copy of every displaced version.
  bool save(const Song &song, File path) {
    XmlElement doc("KINGK_SESSION");
    doc.setAttribute("schema", 4);
    for (auto &[index, r] : song.playlist) {
      auto e = doc.createNewChildElement("PlaylistRow");
      e->setAttribute("index", index);
      e->setAttribute("name", r.name);
      e->setAttribute("colour", r.colour);
      e->setAttribute("height", r.height);
    }
    for(auto& a:song.envelopes){
      auto* e=doc.createNewChildElement("Envelope");
      e->setAttribute("insert",a.plugin);e->setAttribute("parameter",a.parameter);e->setAttribute("native",a.native);
      e->setAttribute("rack",a.rack);e->setAttribute("label",a.name);
      e->setAttribute("row",a.row);e->setAttribute("kind",a.kind);
      e->setAttribute("mute",a.mute);e->setAttribute("curve",a.curve);
      e->setAttribute("start",a.start);e->setAttribute("duration",a.duration);
      for(auto p:a.points){auto* v=e->createNewChildElement("P");v->setAttribute("x",p.x);v->setAttribute("y",p.y);}
    }
    doc.setAttribute("active", song.active);
    for (auto &c : song.clips) {
      auto e = doc.createNewChildElement("Instance");
      e->setAttribute("pattern", c.pattern);
      e->setAttribute("track", c.track);
      e->setAttribute("start", c.start);
      e->setAttribute("duration", c.duration);
      e->setAttribute("mute", int(c.muted));
      if (c.cutGroup.isNotEmpty()) {
        e->setAttribute("phaseBeats", c.phaseBeats);
        e->setAttribute("cutGroup", c.cutGroup);
      }
    }
    doc.addChildElement(song.patterns.createXml().release());
    doc.setAttribute("numerator", song.numerator);
    doc.setAttribute("denominator", song.denominator);
    doc.setAttribute("preRoll", int(song.preRoll));
    song.comp.save(doc);song.crown.save(doc);song.eq.save(doc);doc.setAttribute("stereoWidth",song.width);doc.setAttribute("glue",song.glue);
    doc.setAttribute("title", song.title);
    doc.setAttribute("bpm", song.bpm);
    doc.setAttribute("loopIn", song.inPoint);
    doc.setAttribute("loopOut", song.outPoint);
    for (auto t : song.markers)
      doc.createNewChildElement("Marker")->setAttribute("time", t);
    doc.setAttribute("mixerOrder",song.mixerOrder.joinIntoString(","));
    doc.setAttribute("master", song.master);
    doc.setAttribute("limiter",song.guard.enabled);
    doc.setAttribute("limInput",song.guard.input);
    doc.setAttribute("limThreshold",song.guard.threshold);
    doc.setAttribute("limCeiling",song.guard.ceiling);
    doc.setAttribute("limAttack",song.guard.attack);
    doc.setAttribute("limRelease",song.guard.release);
    doc.setAttribute("click", int(song.click));
    doc.setAttribute("loop", int(song.loop));
    for (auto &l : song.lanes) {
      auto *t = doc.createNewChildElement("Track");
      t->setAttribute("autoLabel",l.autoLabel);
      t->setAttribute("name", l.name);
      l.sound.save(*t);
      if(l.printed)t->setAttribute("freeze",l.printPath.getFullPathName());
      t->setAttribute("align",l.alignSamples);t->setAttribute("keySource",l.keySource);l.comp.save(*t);l.crown.save(*t);l.eq.save(*t);t->setAttribute("compression",l.compression);
      t->setAttribute("kind", l.kind);
      t->setAttribute("pattern", l.pattern);
      t->setAttribute("bus", l.bus);
      t->setAttribute("send", l.send);
      t->setAttribute("ramp", l.ramp);
      t->setAttribute("wet", l.wet);
      t->setAttribute("parent", l.parent);
      t->setAttribute("pair", l.pair);
      t->setAttribute("clip_speed", l.edit.speed);
      t->setAttribute("clip_stretch", l.edit.stretch);
      t->setAttribute("clip_pitch", l.edit.pitch);
      t->setAttribute("clip_width", l.edit.width);
      t->setAttribute("clip_balance", l.edit.balance);
      t->setAttribute("clip_trem", l.edit.trem);
      t->setAttribute("clip_autoPan", l.edit.autoPan);
      t->setAttribute("clip_hz", l.edit.hz);
      t->setAttribute("clip_invert", l.edit.invert);
      t->setAttribute("clip_normal", l.edit.normal);
      t->setAttribute("clip_sync", l.edit.sync);
      t->setAttribute("clip_bypass", l.edit.bypass);
      t->setAttribute("skip", l.offset);
      t->setAttribute("trim", l.trim);
      t->setAttribute("clipGain", l.clipGain);
      t->setAttribute("attack", l.fadeIn);
      if (l.cutHead || l.cutTail) {
        t->setAttribute("cutHead",l.cutHead); t->setAttribute("cutTail",l.cutTail);
        t->setAttribute("fadeLead",l.fadeLead); t->setAttribute("fadeTrail",l.fadeTrail);
      }
      t->setAttribute("release", l.fadeOut);
      t->setAttribute("reverse", int(l.reverse));
      l.rack->serialize(*t);
      if (l.file != File())
        t->setAttribute("media", l.file.getRelativePathFrom(path.getParentDirectory()));
      t->setAttribute("source", l.file.getFullPathName());
      t->setAttribute("offset", l.start);
      t->setAttribute("gain", l.gain);
      t->setAttribute("pan", l.pan);
      t->setAttribute("playlistRow", l.playlistRow);
      t->setAttribute("mute", int(l.mute));
      t->setAttribute("solo", int(l.solo));
      t->setAttribute("height", l.height);
      t->setAttribute("colour", l.colour);
      t->setAttribute("mixColour",l.mixerColour);
    }
    TemporaryFile tmp(path);
    if (!doc.writeTo(tmp.getFile()) || !parseXML(tmp.getFile()))
      return false;
    if (path.existsAsFile()) {
      auto dir = path.getParentDirectory().getChildFile("Backups");
      if (dir.createDirectory().failed() || !path.copyFileTo(dir.getNonexistentChildFile(
                                                path.getFileNameWithoutExtension() + " - " +
                                                    Time::getCurrentTime().formatted("%Y%m%d-%H%M%S"),
                                                ".kks")))
        return false;
    }
    return tmp.overwriteTargetFileWithTemporary();
  }
  bool load(File f, Song &result) {
    auto doc = parseXML(f);
    if (!doc)
      return false;
    if (doc->hasTagName("KKSProject")) {
      Session legacy;
      if (!legacy.load(f))
        return false;
      Song s;
      s.title = f.getFileNameWithoutExtension();
      s.patterns = legacy.root.getChildWithName("Patterns").createCopy();
      s.bpm = jlimit(20., 400., double(legacy.root["bpm"]));
      if (!std::isfinite(s.bpm))
        return false;
      for (auto t : legacy.root.getChildWithName("Tracks"))
        for (auto c : t.getChildWithName("Clips")) {
          Lane l;
          l.name = t["name"].toString();
          l.gain = Decibels::gainToDecibels(float(t["gain"]), -60.f);
          l.pan = jlimit(-1.f, 1.f, float(t["pan"]));
          l.mute = bool(t["mute"]);
          l.solo = bool(t["solo"]);
          l.start = double(c["beat"]) * 60 / s.bpm;
          l.trim = double(c["length"]) * 60 / s.bpm;
          l.offset = double(c["offset"]) * 60 / s.bpm;
          if (!std::isfinite(l.start + l.trim + l.offset + l.gain) || l.start < 0 || l.trim <= 0 ||
              l.offset < 0 || l.trim > 864000)
            return false;
          if (c.hasProperty("patternId")) {
            l.pattern = c["patternId"].toString();
            l.kind = "pattern";
          } else {
            l.file = f.getParentDirectory().getChildFile(c["path"].toString());
            read(l);
          }
          s.lanes.push_back(l);
        }
      result = std::move(s);
      return true;
    }
    if (!doc->hasTagName("KINGK_SESSION") || !isPositiveAndBelow(doc->getIntAttribute("schema") - 1, 4))
      return false;
    Song song;
    song.title = doc->getStringAttribute("title", f.getFileNameWithoutExtension());
    auto num = [](XmlElement &e, String key, double a, double b, double fallback) {
      auto v = e.getDoubleAttribute(key, fallback);
      return std::isfinite(v) ? jlimit(a, b, v) : fallback;
    };
    for(auto e:doc->getChildWithTagNameIterator("Envelope")){
      Envelope a;a.rack=e->getStringAttribute("rack");a.name=e->getStringAttribute("label");
      a.row=jlimit(0,511,e->getIntAttribute("row"));a.kind=jlimit(0,3,e->getIntAttribute("kind"));a.plugin=e->getStringAttribute("insert");a.parameter=e->getStringAttribute("parameter");a.native=e->getIntAttribute("native",-1);
      a.mute=e->getBoolAttribute("mute");a.curve=jlimit(0,2,e->getIntAttribute("curve"));
      a.start=num(*e,"start",0,864000,0);a.duration=num(*e,"duration",.001,864000,4);
      a.points.clear();
      for(auto p:e->getChildWithTagNameIterator("P")){
        auto x=num(*p,"x",0,1,0);
        if(a.points.empty()||x>a.points.back().x)a.points.emplace_back(x,num(*p,"y",0,1,.5));
      }
      if(a.points.size()>=2)song.envelopes.push_back(a);
    }
    song.comp.read(*doc);song.crown.read(*doc);song.eq.read(*doc);song.width=float(num(*doc,"stereoWidth",0,2,1));song.glue=float(num(*doc,"glue",0,1,0));
    song.guard={doc->getBoolAttribute("limiter",false),float(num(*doc,"limInput",-18,18,0)),float(num(*doc,"limThreshold",-24,0,-1)),float(num(*doc,"limCeiling",-12,0,-1)),float(num(*doc,"limAttack",.1,4,.6)),float(num(*doc,"limRelease",10,1000,110))};
    song.inPoint = num(*doc, "loopIn", 0, 864000, 0);
    song.outPoint = num(*doc, "loopOut", 0, 864000, 0);
    for (auto m : doc->getChildWithTagNameIterator("Marker"))
      song.markers.push_back(num(*m, "time", 0, 864000, 0));
    song.bpm = num(*doc, "bpm", 30, 300, 110);
    song.mixerOrder=StringArray::fromTokens(doc->getStringAttribute("mixerOrder"),",","");
    song.master = float(num(*doc, "master", -60, 6, -3));
    song.numerator = jlimit(1, 16, doc->getIntAttribute("numerator", 4));
    song.denominator = doc->getIntAttribute("denominator", 4);
    if (!isPowerOfTwo(song.denominator) || song.denominator < 2 || song.denominator > 16)
      song.denominator = 4;
    song.preRoll = doc->getBoolAttribute("preRoll");
    song.loop = doc->getBoolAttribute("loop");
    song.click = doc->getBoolAttribute("click");
    if (auto *bank = doc->getChildByName("Patterns"))
      song.patterns = ValueTree::fromXml(*bank);
    for (auto *t : doc->getChildWithTagNameIterator("Track")) {
      Lane l;
      l.autoLabel=t->getStringAttribute("autoLabel");
      l.name = t->getStringAttribute("name", "Audio");
      l.start = num(*t, "offset", 0, 864000, 0);
      l.gain = float(num(*t, "gain", -60, 12, 0));
      l.pan = float(num(*t, "pan", -1, 1, 0));
      l.playlistRow =
          jlimit(-1, 511,
                 t->getIntAttribute("playlistRow",
                                    doc->getIntAttribute("schema") < 4 ? int(song.lanes.size()) : -1));
      l.mute = t->getBoolAttribute("mute");
      l.solo = t->getBoolAttribute("solo");
      l.height = t->getIntAttribute("height") ? jlimit(36, 220, t->getIntAttribute("height")) : 0;
      l.mixerColour=jlimit(-1,5,t->getIntAttribute("mixColour",-1));
      l.colour = jlimit(0, 5, t->getIntAttribute("colour"));
      l.sound.read(*t);
      l.alignSamples=jlimit(0,8192,t->getIntAttribute("align"));l.keySource=t->getStringAttribute("keySource");l.comp.read(*t);l.crown.read(*t);l.eq.read(*t);l.compression=float(num(*t,"compression",0,1,0));
      l.kind = t->getStringAttribute("kind", "audio");
      l.pattern = t->getStringAttribute("pattern");
      l.bus = t->getStringAttribute("bus");
      l.send = t->getStringAttribute("send");
      l.ramp = float(num(*t, "ramp", -48, 12, 0));
      l.wet = float(num(*t, "wet", 0, 1, 0));
      l.parent = t->getStringAttribute("parent");
      l.pair = t->getIntAttribute("pair");
      l.edit.speed = num(*t, "clip_speed", 0.25, 4, 1);
      l.edit.stretch = num(*t, "clip_stretch", 0.5, 2, 1);
      l.edit.pitch = num(*t, "clip_pitch", -12, 12, 0);
      l.edit.width = num(*t, "clip_width", 0, 2, 1);
      l.edit.balance = num(*t, "clip_balance", -1, 1, 0);
      l.edit.trem = num(*t, "clip_trem", 0, 1, 0);
      l.edit.autoPan = num(*t, "clip_autoPan", 0, 1, 0);
      l.edit.hz = num(*t, "clip_hz", 0.125, 16, 4);
      l.edit.invert = t->getBoolAttribute("clip_invert");
      l.edit.normal = t->getBoolAttribute("clip_normal");
      l.edit.sync = t->getBoolAttribute("clip_sync");
      l.edit.bypass = t->getBoolAttribute("clip_bypass");
      l.offset = num(*t, "skip", 0, 864000, 0);
      l.trim = num(*t, "trim", 0, 864000, 0);
      l.clipGain = float(num(*t, "clipGain", -60, 24, 0));
      l.cutHead=num(*t,"cutHead",0,864000,0); l.cutTail=num(*t,"cutTail",0,864000,0);
      l.fadeLead=num(*t,"fadeLead",0,864000,0); l.fadeTrail=num(*t,"fadeTrail",0,864000,0);
      l.fadeIn = num(*t, "attack", 0, 864000, 0);
      l.fadeOut = num(*t, "release", 0, 864000, 0);
      l.reverse = t->getBoolAttribute("reverse");
      l.rack->restore(*t);
      auto freeze=t->getStringAttribute("freeze");
      if(File::isAbsolutePath(freeze)){
        Lane cached;cached.file=File(freeze);
        if(read(cached)){l.printed=cached.data;l.printRate=cached.rate;l.printPath=cached.file;}
      }
      auto path = t->getStringAttribute("media");
      if (path.isEmpty()) {
        song.lanes.push_back(l);
        continue;
      }
      l.file = f.getParentDirectory().getChildFile(path);
      auto absolute = t->getStringAttribute("source");
      if (!l.file.existsAsFile() && File::isAbsolutePath(absolute))
        l.file = File(absolute);
      read(l);
      song.lanes.push_back(std::move(l));
    }
    for (auto e : doc->getChildWithTagNameIterator("PlaylistRow")) {
      auto &r = song.playlist[jlimit(0, 511, e->getIntAttribute("index"))];
      r.name = e->getStringAttribute("name");
      r.colour = jlimit(-1, 5, e->getIntAttribute("colour", -1));
      int h = e->getIntAttribute("height");
      r.height = h ? jlimit(36, 220, h) : 0;
    }
    if (doc->getIntAttribute("schema") < 4)
      for (auto &l : song.lanes)
        if (l.height && l.playlistRow >= 0)
          song.playlist[l.playlistRow].height = l.height;
    song.active = doc->getStringAttribute("active");
    for (auto e : doc->getChildWithTagNameIterator("Instance")) {
      String id = e->getStringAttribute("pattern");
      if (song.clips.size() >= 10000 || !song.patterns.getChildWithProperty("id", id).isValid())
        return false;
      song.clips.push_back({id, jlimit(0, 511, e->getIntAttribute("track")),
                            num(*e, "start", 0, 864000, 0), num(*e, "duration", 0, 864000, 0),
                            e->getBoolAttribute("mute"), num(*e,"phaseBeats",0,4320000,0), e->getStringAttribute("cutGroup")});
    }
    result = std::move(song);
    return true;
  }
};
inline File root() {
  auto env = SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", "");
  if (File::isAbsolutePath(env))
    return File(env);
  auto app = File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();


  if (app.getChildFile("portable.flag").existsAsFile())
    return app;
  return File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("KingKStudio/Crown 2/DAW");
}
inline File sub(String name) {
  auto f = root().getChildFile(name);
  f.createDirectory();
  return f;
}
inline File packRoot() {
  return root().getFileName() == "DAW" ? root().getSiblingFile("USER PACKS") : sub("USER PACKS");
}
inline void packs() {
  for (auto name :
       {"Drums", "Kicks", "Snares", "Claps", "Hi-Hats", "Cymbals", "Percussion", "808s", "Bass", "Loops",
        "Sound FX", "Vocals", "Instruments", "MIDI", "Presets", "Custom Packs"})
    packRoot().getChildFile(name).createDirectory();
}
} // namespace kks
