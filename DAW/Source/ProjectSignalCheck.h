#pragma once
// Read-only fixture. Compare serial and scheduled audio before any DSP profiling.
inline int projectSignalCheck(kks::Desk& desk,const juce::File& project,const juce::File& home) {
  using namespace juce;
  String log="Project signal and scheduler equivalence check\n";
  if(!project.existsAsFile())return 1;
  desk.install(false,project);
  if(desk.session!=project)return 1;
  auto& graph=desk.engine.graph;
  std::vector<double> windows;
  auto add=[&](double t) {
    if(!std::isfinite(t)||t<0)return;
    t=std::floor(t*44100/512)*512/44100;
    for(double w:windows)if(std::abs(w-t)<.05)return;
    windows.push_back(t);
  };
  std::vector<bool> expected;
  for(auto& c:graph.channels) {
    auto& l=c->lane;
    bool source=false;
    if(c->audible&&l.data&&l.length()>0) {
      auto& a=*l.data;
      int begin=jlimit(0,a.getNumSamples(),int(l.offset*l.rate));
      int end=jlimit(begin,a.getNumSamples(),int((l.offset+l.length()*l.ratio())*l.rate));
      for(int i=begin;i<end;i+=512) {
        int n=jmin(512,end-i);
        if(a.getMagnitude(i,n)<=.0001f)continue;
        int j=i;while(j<i+n&&a.getMagnitude(j,1)<=.0001f)++j;
        double t=l.reverse?l.length()-(double(j)/l.rate-l.offset)/l.ratio()
                          :(double(j)/l.rate-l.offset)/l.ratio();
        add(graph.tempo.realAt(l.start+jmax(0.,t)));source=true;break;
      }
    }
    bool notes=c->audible&&!c->hits.empty();
    if(notes){
      double first=1.e30;
      for(auto& h:c->hits)first=jmin(first,h.start);
      if(first<1.e20)add(first);
      if(c->drumBus){
        std::array<double,128> firstPitch;firstPitch.fill(1.e30);
        for(auto& h:c->hits)if(!h.audio&&h.pitch>=0&&h.pitch<128)
          firstPitch[h.pitch]=jmin(firstPitch[h.pitch],h.start);
        for(double t:firstPitch)if(t<1.e20)add(t);
      }
    }
    expected.push_back(c->audible&&l.gain> -60.f&&(source||notes));
  }
  if(windows.empty()||windows.size()>64)return 1;
  std::sort(windows.begin(),windows.end());
  constexpr int block=512,blocks=24;
  size_t lanes=graph.channels.size(),stride=(lanes+1)*2*block;
  std::vector<float> reference(windows.size()*blocks*stride);
  std::vector<double> peak(lanes+1),error(lanes+1),energy(lanes+1),best(lanes);
  std::vector<int> bestWindow(lanes,-1);
  std::vector<String> names;
  for(auto& c:graph.channels)names.push_back(c->lane.name);
  names.push_back("Master");expected.push_back(true);
  auto pass=[&](bool parallel) {
    graph.auditSignals=true;
    auto* workers=graph.workers;
    if(!parallel)graph.workers=nullptr;
    AudioBuffer<float> out(2,block);
    size_t cursor=0;
    for(size_t wi=0;wi<windows.size();++wi) {
      double start=windows[wi];graph.reset=true;graph.chase=true;
      for(int b=0;b<blocks;++b) {
        graph.render(out,start+double(b*block)/44100,44100,desk.song.bpm,block,true,
                     -1,nullptr,nullptr,false);
        for(size_t i=0;i<=lanes;++i)for(int ch=0;ch<2;++ch) {
          const float* p=i==lanes?out.getReadPointer(ch):graph.channels[i]->work.getReadPointer(ch);
          for(int j=0;j<block;++j,++cursor) {
            float v=p[j];
            if(!parallel)reference[cursor]=v;
            else {
              double r=reference[cursor],delta=double(v)-r;
              peak[i]=jmax(peak[i],std::abs(double(v)));
              energy[i]+=r*r;error[i]+=delta*delta;
              if(i<lanes&&graph.channels[i]->kitSource>=0&&std::abs(double(v))>best[i]){
                best[i]=std::abs(double(v));bestWindow[i]=int(wi);
              }
            }
          }
        }
      }
    }
    graph.workers=workers;
  };
  pass(false);
  // A fresh graph also resets round-robin and instrument history.
  desk.install(false,File());desk.install(false,project);
  if(desk.session!=project)return 1;
  pass(true);
  int failures=0;
  for(size_t i=0;i<lanes;++i){
    auto& c=*graph.channels[i];
    if(c.kitSource>=0&&c.audible&&c.lane.gain> -60.f&&c.auditIncoming>1.e-7f)expected[i]=true;
    if(c.lane.kind=="instrument"&&c.audible&&!c.hits.empty()){
      bool ok=c.auditNotes>0&&c.auditGenerated>1.e-7f;
      if(!ok)++failures;
      log+=String(ok?"PASS instrument ":"FAIL instrument ")+names[i]+" notes="+String(c.auditNotes)+
           " generated="+String(c.auditGenerated,8)+"\n";
    }
  }
  graph.auditSignals=false;
  for(size_t i=0;i<=lanes;++i) {
    double rel=std::sqrt(error[i]/jmax(1.e-20,energy[i]));
    bool signal=!expected[i]||peak[i]>1.e-7;
    bool equivalent=std::isfinite(rel)&&(energy[i]>1.e-12?rel<1.e-4:error[i]<1.e-12);
    if(!signal||!equivalent)++failures;
    if(expected[i]||energy[i]>1.e-12||error[i]>1.e-12)
      log+=String(signal&&equivalent?"PASS ":"FAIL ")+names[i]+" peak="+String(peak[i],8)+
           " relative="+String(rel,8)+"\n";
  }
  // Verify a real fader change on each sounding KKD return, with sibling
  // returns checked for leakage. The project on disk is never modified.
  auto* workers=graph.workers;graph.workers=nullptr;
  std::vector<int> returns;
  for(int i=0;i<int(lanes);++i)if(graph.channels[i]->kitSource>=0&&bestWindow[i]>=0&&best[i]>1.e-7)returns.push_back(i);
  constexpr int fblocks=24;
  for(int target:returns){
    double start=windows[bestWindow[target]];
    // Start at the strongest window's beginning. Capture a full second of
    // this window's first blocks, then repeat with the target attenuated.
    auto render=[&](std::vector<float>& values){
      AudioBuffer<float> out(2,block);graph.reset=true;graph.chase=true;
      size_t cursor=0;
      for(int b=0;b<fblocks;++b){
        graph.render(out,start+double(b*block)/44100,44100,desk.song.bpm,block,true,-1,nullptr,nullptr,false);
        for(int id:returns)for(int ch=0;ch<2;++ch){
          auto* p=graph.channels[id]->work.getReadPointer(ch);
          for(int j=0;j<block;++j)values[cursor++]=p[j];
        }
      }
    };
    std::vector<float> before(fblocks*returns.size()*2*block),after(before.size());
    render(before);
    auto& gain=graph.channels[target]->lane.gain;float old=gain;gain-=6.0205999f;
    render(after);gain=old;
    double e=0,d=0, targetEnergy=0,targetError=0;size_t cursor=0;
    for(int b=0;b<fblocks;++b)for(int id:returns)for(int ch=0;ch<2;++ch)for(int j=0;j<block;++j,++cursor){
      double r=before[cursor],wanted=id==target?r*.5:r;
      e+=wanted*wanted;double delta=after[cursor]-wanted;d+=delta*delta; if(id==target){targetEnergy+=wanted*wanted;targetError+=delta*delta;}
    }
    double rel=std::sqrt(d/jmax(1.e-20,e));
    double targetRel=std::sqrt(targetError/jmax(1.e-20,targetEnergy));
    bool ok=targetEnergy>1.e-12&&std::isfinite(rel)&&rel<1.e-4&&targetRel<1.e-4;
    if(!ok)++failures;
    log+=String(ok?"PASS fader ":"FAIL fader ")+names[target]+" relative="+String(rel,8)+" target="+String(targetRel,8)+"\n";
  }
  graph.workers=workers;
  if(returns.empty()){++failures;log+="FAIL no sounding KKD returns\n";}
  log+="windows="+String(int(windows.size()))+" faders="+String(int(returns.size()))+
       " failures="+String(failures)+"\n";
  home.getChildFile("Project-signal.txt").replaceWithText(log);
  return failures;
}
