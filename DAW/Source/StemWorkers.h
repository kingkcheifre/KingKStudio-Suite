#pragma once
// Only live independent effect chains use these lanes. The callback also
// consumes work and retracts any dispatch a helper has not started.
struct StemDispatchStats {
  std::atomic<juce::int64> calls{0},waitTicks{0},waits{0},routedTicks{0},jobTicks{0};
};
inline std::atomic<StemDispatchStats*> stemStats{nullptr};
struct StemWorkers {
  struct Worker final : juce::Thread {
    Worker():Thread("KKS stem DSP"){}
    enum {idle, offered, busy, exiting};
    std::atomic<int> state{idle};
    void* context=nullptr;
    void (*invoke)(void*)=nullptr;
    std::atomic<bool> multimediaTask{false};
    void run() override {
#if JUCE_WINDOWS && defined(_MSC_VER)
      // Load only the system copy, once per worker, outside the callback.
      struct AudioTask {
        juce::DynamicLibrary library;
        void* handle=nullptr;
        using Revert=int (__stdcall*)(void*);
        Revert revert=nullptr;
        AudioTask(std::atomic<bool>& active){
          auto path=juce::File::getSpecialLocation(juce::File::windowsSystemDirectory).getChildFile("avrt.dll");
          if(!library.open(path.getFullPathName()))return;
          using Register=void* (__stdcall*)(const wchar_t*,unsigned long*);
          using Priority=int (__stdcall*)(void*,int);
          auto reg=reinterpret_cast<Register>(library.getFunction("AvSetMmThreadCharacteristicsW"));
          auto priority=reinterpret_cast<Priority>(library.getFunction("AvSetMmThreadPriority"));
          revert=reinterpret_cast<Revert>(library.getFunction("AvRevertMmThreadCharacteristics"));
          if(!reg||!priority||!revert)return;
          unsigned long index=0;handle=reg(L"Pro Audio",&index);
          if(handle){priority(handle,1);active.store(true);}
        }
        ~AudioTask(){if(handle&&revert)revert(handle);}
      } audioTask(multimediaTask);
#endif      juce::ScopedNoDenormals guard;
      for(;;){
        state.wait(idle);
        int expected=offered;
        if(!state.compare_exchange_strong(expected,busy)){
          if(expected==exiting)return;
          continue;
        }
        invoke(context);
        state.store(idle);
        state.notify_one();
      }
    }
    ~Worker() override{
      state.store(exiting);state.notify_one();waitForThreadToExit(-1);
    }
  };
  Worker helpers[4];
  int count=0;
  StemWorkers(){
    const int limit=juce::jlimit(0,4,juce::SystemStats::getNumCpus()/2-1);
    while(count<limit&&helpers[count].startThread(juce::Thread::Priority::highest))++count;
  }
  template<typename F,typename G> void dispatch(F& job,G& routed){
    for(int i=0;i<count;i++){
      auto& w=helpers[i];w.context=&job;
      w.invoke=[](void* fn){(*static_cast<F*>(fn))();};
      w.state.store(Worker::offered);w.state.notify_one();
    }
    auto* stats=stemStats.load(std::memory_order_relaxed);
    auto t=stats?juce::Time::getHighResolutionTicks():0;
    routed();
    auto u=stats?juce::Time::getHighResolutionTicks():0;
    job();
    if(stats){stats->calls.fetch_add(1,std::memory_order_relaxed);stats->routedTicks.fetch_add(u-t,std::memory_order_relaxed);stats->jobTicks.fetch_add(juce::Time::getHighResolutionTicks()-u,std::memory_order_relaxed);}
    for(int i=0;i<count;i++){
      auto& w=helpers[i];int expected=Worker::offered;
      if(!w.state.compare_exchange_strong(expected,Worker::idle)&&expected==Worker::busy){
        auto t=stats?juce::Time::getHighResolutionTicks():0;
        w.state.wait(Worker::busy);
        if(stats){stats->waits.fetch_add(1,std::memory_order_relaxed);stats->waitTicks.fetch_add(juce::Time::getHighResolutionTicks()-t,std::memory_order_relaxed);}
      }
    }
  }
};