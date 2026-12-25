// Read-only, source-derived production stems. Each voice shares a single clock.
struct BakedBank {
  std::vector<Sound> notes[128];
  bool ready=false;
  bool load(const File& folder,const MuldjordBank& full) {
    auto doc=JSON::parse(folder.getChildFile("index.json"));
    auto parts=doc["instruments"].getDynamicObject();
    if(!parts || int(doc["version"])!=1 || int(doc["rate"])!=44100)return false;
    int total=0;
    for(auto& item:parts->getProperties()){
      auto part=item.value;int key=int(part["note"]);auto list=part["takes"].getArray();
      if(!isPositiveAndBelow(key,128)||!list||list->isEmpty()||!notes[key].empty())return false;
      for(const auto& take:*list){
        auto file=folder.getChildFile(take["file"].toString());
        if(!file.isAChildOf(folder)||!file.existsAsFile())return false;
        auto s=std::make_shared<Sample>();s->file=file;
        s->mapping=std::make_unique<MemoryMappedFile>(file,MemoryMappedFile::readOnly);
        if(!s->mapping->getData()||s->mapping->getSize()<32)return false;
        auto h=static_cast<const int32_t*>(s->mapping->getData());
        if(h[0]!=0x50444b4b||h[1]!=1||h[2]!=44100||h[3]<2||h[3]>44100*4||
           h[4]<0||h[4]>15||h[5]<-1||h[5]>15||h[6]!=6||
           int64(h[3])*18+32>int64(s->mapping->getSize()))return false;
        s->rate=h[2];s->frames=h[3];s->bakedPrimary=h[4];s->bakedSecondary=h[5];
        s->baked=reinterpret_cast<const uint8_t*>(h)+32;
        if(notes[key].size()>=full.notes[key].size())return false;
        s->original=full.notes[key][notes[key].size()];
        notes[key].push_back(std::move(s));++total;
      }
    }
    if(total!=302)return false;
    for(int key:MuldjordBank::note)if(notes[key].empty())return false;
    return ready=true;
  }
  static float read(const uint8_t* p) noexcept {
    int v=int(p[0])|(int(p[1])<<8)|(int(p[2])<<16);
    if(v&0x800000)v|=~0xffffff;
    return float(v)*(1.f/8388608.f);
  }
};
