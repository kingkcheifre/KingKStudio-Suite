#include <numeric>
// Opt-in diagnostic. No per-callback instrumentation is installed in normal use.
struct RealtimeProfile final : AudioIODeviceCallback {
  kks::Engine& engine;
  const int64 ticks=Time::getHighResolutionTicksPerSecond();
  std::atomic<int64> count{0},work{0},budget{0},maximum{0},late{0},gaps{0},maxGap{0};
  std::array<std::atomic<int64>,32> histogram{};
  std::atomic<float> signalPeak{0};
  std::vector<int64> durations;
  std::vector<double> positions;
  struct SpikeTiming {double position=0;int64 total=0,routed=0,job=0,wait=0;};
  std::array<SpikeTiming,128> spikes{};
  int spikeCount=0;
  int64 previous=0;
  double rate=44100;
  explicit RealtimeProfile(kks::Engine& e,bool capture=false):engine(e){
    if(capture){durations.resize(500000);positions.resize(500000);}
  }
  static void high(std::atomic<int64>& v,int64 x){auto old=v.load(std::memory_order_relaxed);while(x>old&&!v.compare_exchange_weak(old,x,std::memory_order_relaxed)){};}
  void audioDeviceAboutToStart(AudioIODevice* d) override {rate=d->getCurrentSampleRate();engine.audioDeviceAboutToStart(d);}
  void audioDeviceStopped() override {engine.audioDeviceStopped();}
  void audioDeviceError(const String& s) override {engine.audioDeviceError(s);}
  void audioDeviceIOCallbackWithContext(const float* const* in,int ni,float* const* out,int no,int n,const AudioIODeviceCallbackContext& ctx) override {
    auto start=Time::getHighResolutionTicks();
    auto position=durations.empty()?0.:engine.cursor.load(std::memory_order_relaxed);
    auto available=int64(n*ticks/rate);
    if(previous){auto gap=start-previous;high(maxGap,gap);if(gap>available*18/10)gaps.fetch_add(1,std::memory_order_relaxed);}
    previous=start;
    auto* dispatch=kks::stemStats.load(std::memory_order_relaxed);
    auto routedBefore=dispatch?dispatch->routedTicks.load(std::memory_order_relaxed):0;
    auto jobBefore=dispatch?dispatch->jobTicks.load(std::memory_order_relaxed):0;
    auto waitBefore=dispatch?dispatch->waitTicks.load(std::memory_order_relaxed):0;
    engine.audioDeviceIOCallbackWithContext(in,ni,out,no,n,ctx);
    float peak=0;
    for(int c=0;c<no;++c)if(out[c])for(int i=0;i<n;++i)peak=jmax(peak,std::abs(out[c][i]));
    if(peak>signalPeak.load(std::memory_order_relaxed))signalPeak.store(peak,std::memory_order_relaxed);
    auto elapsed=Time::getHighResolutionTicks()-start;
    auto index=count.fetch_add(1,std::memory_order_relaxed);
    if(index<int64(durations.size())){durations[size_t(index)]=elapsed;positions[size_t(index)]=position;}
    work.fetch_add(elapsed,std::memory_order_relaxed);
    budget.fetch_add(available,std::memory_order_relaxed);high(maximum,elapsed);
    if(elapsed>available){
      late.fetch_add(1,std::memory_order_relaxed);
      if(spikeCount<int(spikes.size())){
        auto& s=spikes[size_t(spikeCount++)];s.position=position;s.total=elapsed;
        if(dispatch){
          s.routed=dispatch->routedTicks.load(std::memory_order_relaxed)-routedBefore;
          s.job=dispatch->jobTicks.load(std::memory_order_relaxed)-jobBefore;
          s.wait=dispatch->waitTicks.load(std::memory_order_relaxed)-waitBefore;
        }
      }
    }
    int bin=jlimit(0,31,int(double(elapsed)/jmax<int64>(1,available)*16));
    histogram[bin].fetch_add(1,std::memory_order_relaxed);
  }
  String report() const {
    auto c=count.load(),b=budget.load();
    String s="callbacks="+String(c)+" avg_util_pct="+String(b?100.*work.load()/b:0,3)+
      " max_ms="+String(1000.*maximum.load()/ticks,4)+" deadline_misses="+String(late.load())+
      " long_gaps="+String(gaps.load())+" max_gap_ms="+String(1000.*maxGap.load()/ticks,4)+" peak="+String(signalPeak.load(),6)+" bins_1_16_budget=";
    for(auto& v:histogram)s+=String(v.load())+",";
    s+="\n";
    if(!durations.empty()){
      auto size=jmin<int64>(c,int64(durations.size()));
      std::vector<int64> sorted(durations.begin(),durations.begin()+size);
      std::sort(sorted.begin(),sorted.end());
      auto percentile=[&](double p){return size?1000.*sorted[size_t(std::ceil(p*size))-1]/ticks:0.;};
      s+="avg_ms="+String(c?1000.*work.load()/ticks/c:0,4)+" p95_ms="+String(percentile(.95),4)+" p99_ms="+String(percentile(.99),4)+"\n";
      std::vector<size_t> ix(size_t(size),0);std::iota(ix.begin(),ix.end(),size_t(0));
      std::partial_sort(ix.begin(),ix.begin()+jmin<size_t>(10,ix.size()),ix.end(),[&](size_t a,size_t b){return durations[a]>durations[b];});
      for(size_t i=0;i<jmin<size_t>(10,ix.size());++i)s+="spike position_s="+String(positions[ix[i]],3)+" ms="+String(1000.*durations[ix[i]]/ticks,4)+"\n";
    }
    for(int i=0;i<spikeCount;++i){
      const auto& x=spikes[size_t(i)];auto ms=[&](int64 v){return String(1000.*v/ticks,4);};
      s+="over_budget position_s="+String(x.position,3)+" total_ms="+ms(x.total)+
        " routed_ms="+ms(x.routed)+" job_ms="+ms(x.job)+" wait_ms="+ms(x.wait)+"\n";
    }
    return s;
  }
};
