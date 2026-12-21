// Long arrangements: scan the entire source timeline before spending DSP on excerpts.
// Shared by baseline, proposal and revisions. Neither transport nor export uses this path.
void selectSections(){
  if(!renders||!renders->spans.empty()||song.end()<=45)return;
  const int bins=int(std::ceil(song.end()*2));
  const int64 length=int64(std::round(song.end()*sr));
  std::vector<double> energy(bins),change(bins),rare(bins);
  int channel=0;
  for(auto& ptr:graph.channels){
    if(threadShouldExit())return;
    auto& ch=*ptr;auto& l=ch.lane;
    std::vector<float> level(bins);
    auto scan=[&](const Audio& audio,double rate,double start,double duration,double offset,double speed,bool reverse){
      if(!audio||rate<=0||duration<=0)return;
      int first=jmax(0,int(std::floor(2*start))),end=jmin(bins,int(std::ceil(2*(start+duration))));
      for(int i=first;i<end;i++){
        if(threadShouldExit())return;
        double a=jmax(0.,.5*i-start),b=jmin(duration,.5*(i+1)-start);
        if(reverse){auto t=duration-a;a=duration-b;b=t;}
        auto frame=[&](double t){return int(jlimit(0.,double(audio->getNumSamples()),rate*(offset+t*speed)));};
        int x=frame(a),y=frame(b);
        if(y>x)level[i]=jmax(level[i],audio->getMagnitude(x,y-x));
      }
    };
    if(l.printed)scan(l.printed,l.printRate,0,l.printed->getNumSamples()/l.printRate,0,1,false);
    else{
      scan(l.data,l.rate,l.start,l.length(),l.offset,l.ratio(),l.reverse);
      for(auto& h:ch.hits){
        if(h.audio)scan(h.audio,h.rate,h.start,h.length,h.skip,1,false);
        else for(int i=jmax(0,int(2*h.start));i<jmin(bins,int(std::ceil(2*(h.start+h.length))));i++)
          level[i]+=h.velocity/127.f;
      }
    }
    double peak=*std::max_element(level.begin(),level.end());
    if(peak>1.e-6){
      int active=0;double prev=0;
      for(int i=0;i<bins;i++){
        double v=level[i]/peak;energy[i]+=v*v;change[i]+=std::abs(v-prev);prev=v;active+=v>.02;
      }
      if(active<bins/4)for(int i=0;i<bins;i++)rare[i]+=level[i]/peak*std::sqrt(double(bins)/jmax(1,active));
    }
    progress=.12f+.05f*(++channel)/jmax(1,int(graph.channels.size()));
  }
  // Cover every time stratum. Include quiet contrasts, section boundaries, rare entries
  // and the strongest source peaks even when they fall between the regular windows.
  std::vector<int> picks;
  auto add=[&](int index){
    for(int i:picks)if(std::abs(i-index)<3)return;
    picks.push_back(index);
  };
  auto strongest=[&](auto& scores){return int(std::max_element(scores.begin(),scores.end())-scores.begin());};
  add(strongest(energy));add(strongest(change));
  for(int n=0;n<5;n++){
    int best=strongest(rare);if(rare[best]<=0)break;
    add(best);
    for(int i=jmax(0,best-5);i<jmin(bins,best+6);i++)rare[i]=0;
  }
  const int count=jlimit(6,16,int(std::ceil(song.end()/30)));
  for(int part=0;part<count;part++){
    int lo=part*bins/count,hi=(part+1)*bins/count;
    int best=(lo+hi)/2;double rank=-1;
    for(int i=lo;i<hi;i++){
      if(energy[i]==0)continue;
      double score=(part%3==0?change[i]+.1*energy[i]:part%3==1?energy[i]:1/(.1+energy[i]))-
        .01*std::abs(i-(lo+hi)/2)/(hi-lo);
      if(score>rank){best=i;rank=score;}
    }
    add(best);
  }
  std::sort(picks.begin(),picks.end());
  for(int i:picks){
    int64 frames=sr*3/2;
    int64 start=jlimit<int64>(0,length-frames,int64(i)*sr/2-sr/2);
    int warm=int(jmin<int64>(start,sr/4));
    renders->spans.push_back({start-warm,frames,warm});
  }
}
