// Opt-in diagnostic wrapper. Never installed in the normal audio callback path.
struct DeviceProbe final : AudioIODeviceCallback {
  kks::Engine& engine;
  std::atomic<int64> frames{0},callbacks{0},late{0},gaps{0},maxWork{0},maxGap{0};
  std::array<std::atomic<float>,16> peaks;
  int64 previous=0,ticks=Time::getHighResolutionTicksPerSecond();
  double rate=44100,beat=1./3.;
  explicit DeviceProbe(kks::Engine& e):engine(e){for(auto& p:peaks)p.store(0);}
  static void maximum(std::atomic<int64>& dst,int64 n){
    auto old=dst.load();while(n>old&&!dst.compare_exchange_weak(old,n)){}
  }
  void audioDeviceAboutToStart(AudioIODevice* d) override{
    rate=d->getCurrentSampleRate();engine.audioDeviceAboutToStart(d);
  }
  void audioDeviceStopped() override{engine.audioDeviceStopped();}
  void audioDeviceError(const String& e) override{engine.audioDeviceError(e);}
  void audioDeviceIOCallbackWithContext(const float* const* in,int ni,float* const* out,int no,int n,
                                        const AudioIODeviceCallbackContext& ctx) override{
    auto now=Time::getHighResolutionTicks();
    if(previous){auto gap=now-previous;maximum(maxGap,gap);if(gap>1.8*n*ticks/rate)++gaps;}
    previous=now;
    bool playing=engine.playing.load();
    engine.audioDeviceIOCallbackWithContext(in,ni,out,no,n,ctx);
    if(playing){
      auto first=frames.fetch_add(n);
      for(int j=0;j<n;++j){
        int bin=int((first+j)/(rate*beat))%16;float peak=0;
        for(int c=0;c<no;++c)if(out[c])peak=jmax(peak,std::abs(out[c][j]));
        if(peak>peaks[bin].load(std::memory_order_relaxed))peaks[bin].store(peak,std::memory_order_relaxed);
      }
    }
    auto work=Time::getHighResolutionTicks()-now;maximum(maxWork,work);
    if(work>n*ticks/rate)++late;
    ++callbacks;
  }
};
