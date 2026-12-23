// Each edge has its own delay. A send may arrive at a different time than the main route.
struct PathDelay {
  Buffer memory;
  int cursor=0;
  void setup(int samples){memory.setSize(2,jmax(0,samples));memory.clear();cursor=0;}
  void feed(const Buffer& src,Buffer& dst,int n,bool clear,float gain=1,bool add=true){
    int size=memory.getNumSamples();
    if(!size){
      if(&src==&dst)return;
      for(int c=0;c<2;c++)if(add)dst.addFrom(c,0,src,c,0,n,gain);else dst.copyFrom(c,0,src,c,0,n);
      return;
    }
    if(clear){memory.clear();cursor=0;}
    for(int i=0;i<n;i++){
      for(int c=0;c<2;c++){
        float v=memory.getSample(c,cursor);memory.setSample(c,cursor,src.getSample(c,i));
        if(add)dst.addSample(c,i,v*gain);else dst.setSample(c,i,v);
      }
      if(++cursor>=size)cursor=0;
    }
  }
  void process(Buffer& b,int n,bool clear){feed(b,b,n,clear,1,false);}
};
struct Timing {
  PathDelay direct,send,local,master,side,phase;
  std::vector<PathDelay> sideStages;
  Buffer arrivals,key;
  int arrival=0,total=0,own=0;
};
bool latencyChanged()const{
  if(masterDelay!=rackDelay())return true;
  for(auto& c:channels)if(!c->lane.printed){
    int latency=c->routedPitch?c->routedPitch->delay:0;
    for(auto& slot:c->lane.rack->slots)if(!slot->bypass&&slot->plugin)latency+=slot->latency();
    if(latency!=c->time.own)return true;
  }
  return false;
}
void timing(){
  pdc=0;
  for(int i:order){
    auto& c=*channels[i];auto& t=c.time;
    t.arrival=0;t.own=c.routedPitch?c.routedPitch->delay:0;t.total=0;
    if(!c.lane.printed)for(auto& slot:c.lane.rack->slots)
      if(!slot->bypass&&slot->plugin)t.own+=slot->latency();
    for(auto& src:channels)if(src->bus==i||src->send==i)
      t.arrival=jmax(t.arrival,src->time.total);
    if(c.key>=0)t.arrival=jmax(t.arrival,channels[c.key]->time.total);
    if(c.parent>=0)t.arrival=jmax(t.arrival,channels[c.parent]->time.total);
    t.total=t.arrival+t.own;pdc=jmax(pdc,t.total);
  }
  for(auto& cp:channels){
    auto& c=*cp;auto& t=c.time;
    t.phase.setup(c.lane.printed?0:c.lane.alignSamples);t.arrivals.setSize(2,512);t.key.setSize(2,512);
    t.local.setup(t.arrival-(c.parent<0?0:channels[c.parent]->time.total));
    if(c.bus>=0)t.direct.setup(channels[c.bus]->time.arrival-t.total);
    if(c.send>=0)t.send.setup(channels[c.send]->time.arrival-t.total);
    t.master.setup(pdc-t.total);
    if(c.key>=0){
      t.side.setup(t.arrival-channels[c.key]->time.total);
      t.sideStages.resize(c.lane.rack->slots.size());
      int k=0;for(auto& slot:c.lane.rack->slots)if(!slot->bypass&&slot->plugin)
        t.sideStages[k++].setup(jlimit(0,384000,slot->plugin->getLatencySamples()));
    }
  }
  masterDelay=rackDelay();pdc+=masterDelay;
}
