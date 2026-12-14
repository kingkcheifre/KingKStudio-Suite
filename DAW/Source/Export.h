#pragma once
#include "Engine.h"
namespace kks {
struct Export : Thread {
  Song song;
  File dir;
  int sr, bits;
  bool stems;
  double tail;
  std::atomic<float> progress{0};
  String result;
  Library lib;
  MixGraph graph;
  Export(const Song &s, File f, bool all, int rate, int depth, double seconds)
      : Thread("WAV mixdown"), song(s), dir(f), sr(rate), bits(depth), stems(all), tail(seconds) {
    graph.build(song, lib);
    graph.prepare(sr);
  }
  ~Export() override {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
  }
  void run() override {
    if (graph.missing || song.end() <= 0) {
      result = "No playable project or media missing. Relink before export.";
      return;
    }
    if (dir.exists() || dir.createDirectory().failed()) {
      result = "Choose a new writable destination.";
      return;
    }
    for (auto &c : graph.channels)
      for (auto &fx : c->lane.rack->slots)
        if (!fx->plugin && !fx->bypass) {
          result = "Missing plug-in. Restore it or bypass it before rendering.";
          return;
        }
    int count = stems ? 1 + int(song.lanes.size()) : 1;
    Buffer sum(2, 512);
    int64 target = int64(std::ceil((song.end() + tail) * sr));
    if (target * 2 * (bits / 8) > 4100000000LL) {
      result = "Mix exceeds standard WAV capacity.";
      return;
    }
    for (int stem = -1; stem < count - 1; stem++) {
      graph.reset = true;
      for (auto &c : graph.channels)
        for (auto &f : c->lane.rack->slots)
          if (f->plugin)
            f->plugin->reset();
      auto baseName = stem < 0 ? String("00 Stereo mix")
                               : String(stem + 1).paddedLeft('0', 2) + " " +
                                     File::createLegalFileName(song.lanes[stem].name);
      File dest = dir.getChildFile(baseName + ".wav");
      TemporaryFile tmp(dest);
      auto stream = tmp.getFile().createOutputStream();
      if (!stream || stream->failedToOpen()) {
        result = "Cannot write " + baseName;
        return;
      }
      std::unique_ptr<AudioFormatWriter> w(
          WavAudioFormat().createWriterFor(stream.get(), sr, 2, bits, {}, 0));
      if (!w) {
        result = "WAV writer failed.";
        return;
      }
      stream.release();
      for (int64 i = 0; i < target + graph.pdc; i += 512) {
        if (threadShouldExit()) {
          result = "Cancelled. Completed files kept.";
          return;
        }
        int n = int(jmin<int64>(512, target + graph.pdc - i));
        graph.render(sum, double(i) / sr, sr, song.bpm, n, true, -1, nullptr, nullptr, false, stem);
        sum.applyGain(Decibels::decibelsToGain(song.master, -60.f));
        int skip = int(jlimit<int64>(0, n, graph.pdc - i));
        if (n > skip && !w->writeFromAudioSampleBuffer(sum, skip, n - skip)) {
          result = "WAV write failed. Check disk space.";
          return;
        }
        progress = float((stem + 1 + double(i) / target) / count);
      }
      w.reset();
      if (!tmp.overwriteTargetFileWithTemporary()) {
        result = "Cannot complete WAV.";
        return;
      }
    }
    progress = 1;
    result = "Exported " + String(count) + " WAV files to " + dir.getFullPathName();
  }
};
inline PluginDescription isolate(File path, std::vector<PluginDescription> *found = nullptr) {
  auto dir = sub("Scanner").getChildFile(Uuid().toString());
  dir.createDirectory();
  auto q =
      sub("Quarantine").getChildFile(String::toHexString(path.getFullPathName().hashCode64()) + ".txt");
  auto request = dir.getChildFile("target.txt");
  request.replaceWithText(path.getFullPathName());
  q.replaceWithText(path.getFullPathName());
  if (path.existsAsFile()) {
    FileInputStream stream(path);
    if (!stream.openedOk() || stream.readShort() != 0x5a4d) {
      request.deleteFile();
      dir.deleteFile();
      return {};
    }
  }
  ChildProcess proc;
  if (!proc.start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),
                              "--probe", dir.getFullPathName()},
                  0))
    return {};
  if (!proc.waitForProcessToFinish(20000)) {
    proc.kill();
    return {};
  }
  auto result = dir.getChildFile("result.xml");
  auto xml = parseXML(result);
  PluginDescription desc;
  if (xml)
    for (auto *x : xml->getChildIterator()) {
      PluginDescription d;
      if (d.loadFromXml(*x)) {
        if (found)
          found->push_back(d);
        if (desc.name.isEmpty())
          desc = d;
      }
    }
  if (desc.name.isNotEmpty())
    q.deleteFile();
  result.deleteFile();
  request.deleteFile();
  dir.deleteFile();
  return desc;
}
struct Scan : Thread {
  Array<File> list;
  std::vector<PluginDescription> found;
  std::atomic<int> current{0};
  Array<File> roots;
  StringArray known, failed, checked;
  std::atomic<int> total{0};
  void gather(File dir, int depth, std::set<String> &seen) {
    if (depth > 48 || threadShouldExit() || dir.isSymbolicLink() ||
        !seen.insert(dir.getFullPathName().toLowerCase()).second)
      return;
    for (auto f : dir.findChildFiles(File::findFilesAndDirectories, false)) {
      if (threadShouldExit())
        return;
      if (f.isSymbolicLink())
        continue;
      if (f.hasFileExtension("vst3")) {
        if (!known.contains(f.getFullPathName(), true))
          list.addIfNotAlreadyThere(f);
      } else if (f.isDirectory())
        gather(f, depth + 1, seen);
    }
  }
  Scan() : Thread("Plugin scans") {}
  ~Scan() override {
    signalThreadShouldExit();
    waitForThreadToExit(-1);
  }
  void run() override {
    std::set<String> seen;
    for (auto dir : roots)
      gather(dir, 0, seen);
    total = list.size();
    for (auto &f : list) {
      if (threadShouldExit())
        break;
      auto path = f.getFullPathName();
      if (checked.contains(path, true))
        continue;
      checked.add(path);
      if (isolate(f, &found).name.isEmpty())
        failed.add(path);
      current++;
    }
  }
};
} // namespace kks