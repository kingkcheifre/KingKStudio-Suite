// Original 48 kHz, 15-channel DrumGizmo recordings, mapped without copying.
struct CrocellBank {
  std::vector<Sound> notes[128];
  bool ready=false;
  static constexpr int primary[20]={36,35,38,40,37,42,80,46,44,48,47,43,54,41,49,57,51,53,52,55};
  static int strip(int n) noexcept {
    switch(n){
      case 36:return 0;case 35:return 1;case 38:case 39:return 2;
      case 40:return 3;case 37:return 4;case 42:case 78:return 5;
      case 80:return 6;case 46:return 7;case 44:case 73:return 8;
      case 48:return 9;case 47:return 10;case 43:return 11;case 41:return 13;
      case 49:case 56:return 14;case 57:case 75:case 59:return 15;
      case 51:return 16;case 53:return 17;case 52:return 18;case 54:return 12;
      case 55:case 58:return 19;default:return -1;
    }
  }
  static bool mapFile(Sample& s,const File& file,const Array<var>& channels) {
    if(channels.size()!=15)return false;
    for(int i=0;i<15;++i){int c=int(channels[i]);if(!isPositiveAndBelow(c,15))return false;s.crocellChannels[i]=c;}
    s.mapping=std::make_unique<MemoryMappedFile>(file,MemoryMappedFile::readOnly);
    auto* b=static_cast<const uint8_t*>(s.mapping->getData());
    size_t size=s.mapping->getSize();
    if(!b||size<44||std::memcmp(b,"RIFF",4)||std::memcmp(b+8,"WAVE",4))return false;
    auto u16=[&](size_t p){uint16_t v;std::memcpy(&v,b+p,2);return v;};
    auto u32=[&](size_t p){uint32_t v;std::memcpy(&v,b+p,4);return v;};
    bool fmt=false;
    for(size_t p=12;p+8<=size;){
      uint32_t len=u32(p+4);size_t data=p+8;
      if(len>size-data)return false;
      if(!std::memcmp(b+p,"fmt ",4)){
        if(len<16||u16(data)!=3||u16(data+2)!=15||u32(data+4)!=48000||u16(data+14)!=32)return false;
        fmt=true;
      } else if(!std::memcmp(b+p,"data",4)){
        if(!fmt||len%60||len/60<2||len/60>48000*40)return false;
        s.crocell=b+data;s.frames=int(len/60);s.rate=48000;s.file=file;return true;
      }
      p=data+len+(len&1);
    }
    return false;
  }
  bool load(const File& folder) {
    auto doc=JSON::parse(folder.getChildFile("index.json"));
    auto* list=doc["instruments"].getArray();if(!list||list->size()!=27)return false;
    int count=0;
    for(auto& item:*list){
      int note=int(item["note"]);auto* takes=item["takes"].getArray();
      if(!isPositiveAndBelow(note,128)||strip(note)<0||!notes[note].empty()||!takes||takes->isEmpty())return false;
      for(auto& take:*takes){
        auto file=folder.getChildFile(take["file"].toString());auto* channels=take["channels"].getArray();
        auto s=std::make_shared<Sample>();
        if(!file.isAChildOf(folder)||!channels||!mapFile(*s,file,*channels))return false;
        notes[note].push_back(std::move(s));++count;
      }
    }
    return count==758;
  }
  Sample* select(int note,int velocity,bool rr,int& previous) const noexcept {
    if(!isPositiveAndBelow(note,128)||notes[note].empty())return nullptr;
    auto& pool=notes[note];int n=int(pool.size());
    int pick=jlimit(0,n-1,roundToInt((velocity-1)*(n-1)/126.0));
    if(rr&&n>1){
      int low=jmax(0,pick-2),high=jmin(n-1,pick+2);
      previous=(previous+1)%(high-low+1);
      pick=low+previous;
    }
    return pool[pick].get();
  }
};
