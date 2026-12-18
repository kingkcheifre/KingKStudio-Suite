#pragma once
inline bool audioFile(File f) { return f.hasFileExtension("wav;flac;ogg;aif;aiff"); }
inline String piece(int id) {
  if(id>=44&&id<=46)return StringArray{"Snare center (87)","Snare off-center (88)","Snare edge (89)"}[id-44];
  return id==41?"Snare Flam (84)":id==42?"Snare Roll (85)":id==43?"Crash 3 (86)":id == 23                               ? "Percussion"
         : isPositiveAndBelow(id, drums.size()) ? drums[id]
         : id >= 24                             ? "Group " + String(id - 23)
                                                : "Skip";
}
struct Take {
  File file;
  int id = -1, low = 1, high = 127, rr = 1, mic = 0, vel = 0;
};
inline Take identify(File file, String relative) {
  auto path = relative.toLowerCase();
  auto compact = path.retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
  auto has = [&](String word) { return compact.contains(word); };
  auto match = [&](const char *expr) { return std::regex_search(path.toStdString(), std::regex(expr)); };
  int id = -1;
  if (has("sidestick") || has("stickclick") || has("xstick") || has("crossstick"))
    id = 4;
  else if (has("rim"))
    id = 3;
  else if (has("kick") || has("bassdrum") || match("(^|[^a-z])bd([^a-z]|$)"))
    id = has("kickl") && !has("kicklow") ? 1 : 0;
  else if (has("snare") || match("(^|[^a-z])(sd|sn)([^a-z]|$)"))
    id = 2;
  else if (has("hihat") || has("hat") || match("(^|[^a-z])hh"))
    id = has("pedal") || has("foot")   ? 8
         : has("loose") || has("half") ? 6
         : has("open") || has("hho")   ? 7
                                       : 5;
  else if (has("floor") || has("lowtom") || has("tom4") || has("tom5"))
    id = has("floor2") || has("tom5") ? 13 : 12;
  else if (has("rack") || has("tom"))
    id = has("rack2") || has("tom2") || has("midtom") ? 10 : has("rack3") || has("tom3") ? 11 : 9;
  else if (has("ride"))
    id = has("bell") ? 17 : 16;
  else if (has("splash"))
    id = 19;
  else if (has("china"))
    id = 18;
  else if (has("crash"))
    id = has("crash2") || has("crashr") ? 15 : 14;
  else if (has("perc") || has("shaker") || has("clap") || has("tamb") || has("cowbell"))
    id = 23;
  if ((id==2||id<0) && has("flam"))id=41;
  if ((id==2||id<0) && match("(^|[^a-z])rolls?([^a-z]|$)"))id=42;
  if (has("crash3"))id=43;
  if(id==2){
    if(has("offcenter")||has("offcentre")||has("midradius"))id=45;
    else if(has("edge"))id=46;
    else if(has("center")||has("centre"))id=44;
  }
  auto num = [&](const std::regex &pattern, int def) {
    std::smatch m;
    auto s = path.toStdString();
    return std::regex_search(s, m, pattern) ? String(m[1].str()).getIntValue() : def;
  };
  static const std::regex velocity(R"((?:velocity|vel|layer|v)[-_ ]*(\d{1,3}))"),
      round(R"((?:round.?robin|rr|take|alt)[-_ ]*(\d{1,3}))");
  return {file,
          id,
          1,
          127,
          num(round, num(std::regex(R"((?:oh|room|hard|medium|soft|flam|roll|[ _-])[_ -]*(\d+)\.[a-z0-9]+$)"),1)),
          has("room")                                          ? 2
          : has("overhead") || match("(^|[^a-z])oh([^a-z]|$)") ? 1
                                                               : 0,
          num(velocity, has("supersoft")?1:has("soft")?2:has("medium")?3:has("hard")?4:0)};
}
using Plan = std::vector<Take>;
inline void orderTakes(Plan &rows) {
  std::stable_sort(rows.begin(), rows.end(), [](auto &a, auto &b) {
    return std::tie(a.id, a.mic, a.low, a.rr, a.file) < std::tie(b.id, b.mic, b.low, b.rr, b.file);
  });
}
inline Plan scanFolder(File rootDir) {
  Plan rows;
  std::map<std::pair<int, int>, std::set<int>> levels;
  for (auto &entry :
       RangedDirectoryIterator(rootDir, true, "*", File::findFiles, File::FollowSymlinks::no)) {
    auto f = entry.getFile();
    if (!audioFile(f))
      continue;
    auto r = identify(f, f.getRelativePathFrom(rootDir));
    if (r.id < 0)
      r = identify(f, rootDir.getFileName() + "/" + f.getFileName());
    // Untagged room/OH takes cover the full kit velocity range. They must
    // never add a phantom quiet layer to the direct microphone.
    if(r.vel||!r.mic)levels[{r.id,0}].insert(r.vel);
    rows.push_back(r);
    if (rows.size() > 4096)
      return {};
  }
  for (auto &r : rows) {
    if(r.mic&&!r.vel)continue;
    auto &v = levels[{r.id, 0}];
    int i = int(std::distance(v.begin(), v.find(r.vel))), n = int(v.size());
    r.low = 1 + 127 * i / n;
    r.high = 127 * (i + 1) / n;
  }
  orderTakes(rows);
  return rows;
}
inline File unpack(File archive) {
  ZipFile zip(archive);
  if (zip.getNumEntries() < 1 || zip.getNumEntries() > 8192)
    return {};
  auto dir = home().getChildFile("Imports").getChildFile(Uuid().toString());
  int64 remaining = 2147483648LL;
  int files = 0;
  for (int i = 0; i < zip.getNumEntries(); i++) {
    auto *e = zip.getEntry(i);
    if (!e || e->isSymbolicLink)
      return {};
    auto name = e->filename.replaceCharacter('\\', '/');
    if (name.startsWithChar('/') || name.containsAnyOf(":*?\"<>|") || name.contains(".."))
      return {};
    if (name.endsWithChar('/'))
      continue;
    auto f = dir.getChildFile(name);
    if (!f.isAChildOf(dir) || f.exists())
      return {};
    if (!audioFile(f) && !f.hasFileExtension("mid;midi;sfz"))
      continue;
    auto bytes = e->uncompressedSize;
    if (bytes < 0 || bytes > 268435456 || bytes > remaining ||
        f.getParentDirectory().createDirectory().failed())
      return {};
    std::unique_ptr<InputStream> in(zip.createStreamForEntry(i));
    FileOutputStream out(f);
    if (!in || out.failedToOpen() || out.writeFromInputStream(*in, bytes) != bytes)
      return {};
    out.flush();
    if (out.getStatus().failed())
      return {};
    remaining -= bytes;
    files++;
  }
  return files ? dir : File{};
}
