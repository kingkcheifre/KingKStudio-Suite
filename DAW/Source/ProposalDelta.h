// One bounded, parameter-only turn. Never retain media or plug-in instances here.
struct ProposalDelta {
  struct State {
    MixPoint bus;
    GuardSettings guard;
    std::map<String,MixPoint> tracks;
    State(const Song& s,bool master):bus{s.master,s.width,s.glue,s.eq,s.comp,s.crown},guard(s.guard){
      if(!master)for(auto& l:s.lanes)tracks.emplace(l.rack->id,MixPoint{l.gain,l.pan,l.compression,l.eq,l.comp,l.crown});
    }
  };
  State before,after;
  ProposalDelta(const State& initial,const Song& s,bool master):before(initial),after(s,master){}
  void revise(Song& s,bool master,double amount,int only,std::vector<String>& notes)const{
    // If the user turned a control since the proposal, their setting wins.
    auto move=[amount](auto& value,double start,double end,double low,double high){
      if(value==end&&start!=end)value=jlimit(low,high,end+amount*(end-start));
    };
    auto process=[&](auto& dest,const MixPoint& a,const MixPoint& b){
      if(!dest.eq.bypass)for(int j=0;j<3;j++){
        auto& eq=dest.eq.bands[j];auto& l=a.eq.bands[j];auto& r=b.eq.bands[j];
        if(!eq.bypass){move(eq.db,l.db,r.db,-18,18);move(eq.hz,l.hz,r.hz,20,20000);move(eq.q,l.q,r.q,.15,12);}
      }
      auto& c=dest.crown;auto& l=a.crown;auto& r=b.crown;
      for(int j=0;j<3;j++){
        if(!c.off[0]){
          move(c.squeeze[j],l.squeeze[j],r.squeeze[j],0,1);
          auto& t=c.timing[j];auto& u=l.timing[j];auto& v=r.timing[j];
          move(t.attack,u.attack,v.attack,.1,200);move(t.release,u.release,v.release,10,1500);
          move(t.ratio,u.ratio,v.ratio,1,20);move(t.threshold,u.threshold,v.threshold,-60,0);
        }
        if(!c.off[1])move(c.image[j],l.image[j],r.image[j],0,2);
        if(!c.off[2])move(c.heat[j],l.heat[j],r.heat[j],0,1);
        if(!c.off[3])move(c.duck[j],l.duck[j],r.duck[j],0,9);
      }
      if(!c.off[1])move(c.air,l.four?l.air:l.image[2],r.air,0,2);
      move(c.room,l.room,r.room,0,.5);
      if(dest.comp.v[Comp::On]){
        auto& v=dest.comp.v;
        for(int j=0;j<Comp::Mode;j++){
          auto& spec=Comp::spec[j];
          move(v[j],j==Comp::Mix&&!a.comp.v[Comp::On]?0:a.comp.v[j],b.comp.v[j],spec.low,spec.high);
        }
      }
    };
    if(master){
      process(s,before.bus,after.bus);
      if(s.guard.enabled){
        move(s.guard.input,before.guard.input,after.guard.input,-18,18);
        move(s.guard.release,before.guard.release,after.guard.release,10,1000);
        move(s.guard.threshold,before.guard.threshold,after.guard.threshold,-24,0);
      }
    }else{
      if(only<0)move(s.master,before.bus.gain,after.bus.gain,-60,6);
      for(int i=0;i<int(s.lanes.size());i++){
        auto& l=s.lanes[i];auto id=l.rack->id;
        if((only>=0&&i!=only)||!before.tracks.count(id)||!after.tracks.count(id))continue;
        auto& a=before.tracks.at(id);auto& b=after.tracks.at(id);
        process(l,a,b);move(l.gain,a.gain,b.gain,-60,12);move(l.pan,a.pan,b.pan,-1,1);
        if(i<int(notes.size()))notes[i]=String(amount<0?"Reduced":"Extended")+" previous adjustment. Manual overrides retained.";
      }
    }
  }
};
