
void releaseAutomation(){
  if(masterSpace)for(auto& link:masterSpace->links)if(link.applied){
    link.parameter->setValue(link.original);link.applied=false;
  }
  for(auto& ch:channels)for(auto& link:ch->links)if(link.applied){
    link.parameter->setValue(link.original);link.applied=false;
  }
}
static int segment(const Envelope& e,double t,double sr,int limit){
  if(t>=e.start+e.duration)return limit;
  auto next=e.start;
  if(t>=e.start){
    auto x=(t-e.start)/e.duration;
    auto pt=std::upper_bound(e.points.begin(),e.points.end(),x,[](double v,auto p){return v<p.x;});
    next=e.start+e.duration*(pt==e.points.end()?1:pt->x);
  }
  return jmin(limit,jmax(1,int(std::ceil(jmin(16.,(next-t)*sr)-1.e-8))));
}
static void dynamicsAutomation(CompDSP& dsp,Buffer& b,Buffer* key,int n,double rate,const Comp& base,bool clear,
                               const std::vector<Envelope>& curves,double pos){
  bool active=false;
  for(auto& a:curves)if(a.kind==2&&!a.mute&&pos+n/rate>a.start&&pos<a.start+a.duration){active=true;break;}
  if(!active){dsp.process(b,key,n,rate,base,clear);return;}
  for(int j=0;j<n;){
    auto c=base;double t=pos+j/rate;int len=jmin(16,n-j);
    for(auto& e:curves)if(!e.mute&&e.kind==2&&isPositiveAndBelow(e.native,int(Comp::Count))){
      len=segment(e,t,rate,len);if(e.start>t)continue;
      if(t>=e.start+e.duration)continue;
      auto d=Comp::spec[e.native];c.set(e.native,float(d.low+e.value(t)*(d.high-d.low)));

    }
    dsp.process(b,key,len,rate,c,clear&&!j,j);j+=len;
  }
}
static void insertAutomation(Channel& c,Slot& fx,Buffer& block,MidiBuffer& midi,double pos,double rate,int n){
  bool any=false;
  for(auto& link:c.links)if(link.slot==&fx){any=true;break;}
  if(!any){fx.plugin->processBlock(block,midi);return;}
  c.outputEvents.clear();
  for(int j=0;j<n;){
    int len=jmin(16,n-j);double t=pos+j/rate;
    for(auto& link:c.links)if(link.slot==&fx&&link.applied){
      auto& e=c.curves[link.envelope];
      if(t<e.start||t>=e.start+e.duration){link.parameter->setValue(link.original);link.applied=false;}
    }
    for(auto& link:c.links)if(link.slot==&fx){
      auto& e=c.curves[link.envelope];
      len=segment(e,t,rate,len);if(e.start>t)continue;
      if(t>=e.start+e.duration)continue;
      if(!link.applied){
        link.original=link.parameter->getValue();
        for(auto& x:c.links)if(x.applied&&x.parameter==link.parameter){link.original=x.original;break;}
        link.applied=true;
      }
      float v=float(e.value(t));if(std::abs(v-link.parameter->getValue())>1.e-6f)link.parameter->setValue(v);

    }
    Buffer part(block.getArrayOfWritePointers(),block.getNumChannels(),j,len);
    c.events.clear();c.events.addEvents(midi,j,len,-j);
    fx.clock.info.setTimeInSeconds(t);fx.clock.info.setTimeInSamples(int64(std::round(t*rate)));
    fx.plugin->processBlock(part,c.events);
    c.outputEvents.addEvents(c.events,0,len,j);j+=len;
  }
  midi.swapWith(c.outputEvents);
}
