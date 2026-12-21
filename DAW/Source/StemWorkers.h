#pragma once
// Only live independent effect chains use these lanes. The callback also
// consumes work and retracts any dispatch a helper has not started.
struct StemWorkers {
  struct Worker final : juce::Thread {
    Worker():Thread("KKS stem DSP"){}
    enum {idle, offered, busy, exiting};
    std::atomic<int> state{idle};
    void* context=nullptr;
    void (*invoke)(void*)=nullptr;
    void run() override {
      juce::ScopedNoDenormals guard;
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
    routed();
    job();
    for(int i=0;i<count;i++){
      auto& w=helpers[i];int expected=Worker::offered;
      if(!w.state.compare_exchange_strong(expected,Worker::idle)&&expected==Worker::busy)
        w.state.wait(Worker::busy);
    }
  }
};