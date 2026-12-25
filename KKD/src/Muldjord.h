// Loaded once by the shared factory library. One mapped WAV per strike.
// The preparation tool verifies the archive, channel order and RIFF layout.
struct MuldjordBank {
  std::vector<Sound> notes[128];
  bool ready = false;
  int takes = 0;
  static constexpr int note[20] = {36,35,38,38,37,42,46,46,42,48,47,45,59,41,49,57,51,53,52,55};
  bool load(const File& folder) {
    auto doc = JSON::parse(folder.getChildFile("index.json"));
    auto instruments = doc["instruments"].getDynamicObject();
    if (!instruments || int(doc["rate"]) != 44100) return false;
    for (auto& item : instruments->getProperties()) {
      auto& part = item.value;
      int key = int(part["note"]);
      auto list = part["takes"].getArray();
      if (!isPositiveAndBelow(key,128) || !list || list->isEmpty() ||
          list->size()>127 || !notes[key].empty()) return false;
      for (const auto& take : *list) {
        auto sound = std::make_shared<Sample>();
        sound->file = folder.getChildFile(take["file"].toString());
        int frames = int(take["frames"]), offset = int(take["offset"]);
        if (!sound->file.isAChildOf(folder) || frames<2 || frames>44100*40 ||
            offset<44 || offset%4 || offset + int64(frames)*64 > sound->file.getSize()) return false;
        sound->mapping = std::make_unique<MemoryMappedFile>(sound->file, MemoryMappedFile::readOnly);
        if (!sound->mapping->getData() || sound->mapping->getSize()<size_t(offset)+size_t(frames)*64)
          return false;
        sound->multi = static_cast<const float*>(sound->mapping->getData()) + offset/4;
        sound->frames = frames;
        sound->rate = 44100;
        notes[key].push_back(std::move(sound));
        ++takes;
      }
    }
    for (int key : note) if (notes[key].empty()) return false;
    return true;
  }
};
const StringArray crocellMicNames {"Ambience L","Ambience R","Hi-hat","Kick inside","Kick outside","OH L","OH R",
                                  "Ride L","Ride R","Snare bottom","Snare top","Tom 1","Tom 2","Floor tom 1","Floor tom 2","OH center"};
struct MicInput {
  float db=0, pan=0;
  bool mute=false, solo=false, invert=false;
};
const StringArray micNames {"Room L","Room R","Hi-hat","Kick L","Kick R","OH L","OH R",
                            "Ride L","Ride R","Snare bottom","Snare top","Tom 1","Tom 2",
                            "Tom 3","Floor tom","Kick trigger"};
