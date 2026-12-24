// Single producer / single consumer stereo monitor shared by the render worker and device callback.
struct MonitorRing {
  static constexpr uint32_t capacity=32768,mask=capacity-1;
  struct Data {
    std::atomic<uint32_t> read{0},write{0};
    float audio[2][capacity]{};
  };
  Data* data=nullptr;
#if JUCE_WINDOWS
  HANDLE handle=nullptr;
#endif
  MonitorRing()=default;
  ~MonitorRing(){close();}
  void close(){
#if JUCE_WINDOWS
    if(data)UnmapViewOfFile(data);
    if(handle)CloseHandle(handle);
    handle=nullptr;
#endif
    data=nullptr;
  }
  bool open(String name,bool create){
#if JUCE_WINDOWS
    close();
    // Keep the backing string alive for the Win32 call.
    String full="Local\\KingKMonitor-"+name;
    handle=create?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Data),full.toWideCharPointer()):
                  OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,full.toWideCharPointer());
    if(!handle)return false;
    data=static_cast<Data*>(MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Data)));
    if(!data){close();return false;}
    if(create)new(data) Data();
    return true;
#else
    ignoreUnused(name,create);return false;
#endif
  }
  bool writeBlock(const Buffer& b,int n){
    if(!data)return false;
    auto w=data->write.load(std::memory_order_relaxed),r=data->read.load(std::memory_order_acquire);
    if(w-r+uint32_t(n)>capacity)return false;
    for(int i=0;i<n;++i)for(int c=0;c<2;++c)data->audio[c][(w+i)&mask]=b.getSample(c,i);
    data->write.store(w+uint32_t(n),std::memory_order_release);return true;
  }
  void readDevice(float* const* out,int channels,int n){
    if(!data)return;
    auto r=data->read.load(std::memory_order_relaxed),w=data->write.load(std::memory_order_acquire);
    int count=jmin(n,int(w-r));
    int available=0;for(int c=0;c<channels;++c)if(out[c])++available;
    int active=0;
    for(int c=0;c<channels;++c)if(out[c]){
      int side=jmin(active++,1);
      for(int i=0;i<count;++i)out[c][i]=available==1?.5f*(data->audio[0][(r+i)&mask]+data->audio[1][(r+i)&mask]):data->audio[side][(r+i)&mask];
      if(active>=2)break;
    }
    data->read.store(r+uint32_t(count),std::memory_order_release);
  }
};
