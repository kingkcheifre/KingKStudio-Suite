#pragma once
// Editing coordinates are seconds at the project's base tempo. The clock
// integrates reciprocal BPM to convert those coordinates to elapsed seconds.
struct TempoMap {
  struct Segment { double a,b,r,s,v,w; };
  std::vector<Segment> segments;
  double base=120;
  static double elapsed(double length,double v,double w,double base) {
    double d=w-v;
    return std::abs(d)<1.e-9 ? length*base/v : length*base*std::log(w/v)/d;
  }
  void build(double bpm,const std::vector<Envelope>& all,const std::function<bool(int)>& audible) {
    base=bpm;segments.clear();
    std::vector<const Envelope*> curves;
    std::vector<double> cuts{0};
    for(auto& e:all)if(e.kind==5&&!e.mute&&audible(e.row)&&e.duration>0&&e.points.size()>=2){
      curves.push_back(&e);
      cuts.push_back(e.start);cuts.push_back(e.start+e.duration);
      for(size_t i=1;i<e.points.size();++i){
        int n=e.curve==1?64:1;
        for(int k=0;k<=n;k++)cuts.push_back(e.start+e.duration*(e.points[i-1].x+(e.points[i].x-e.points[i-1].x)*k/n));
      }
    }
    if(curves.empty())return;
    std::sort(cuts.begin(),cuts.end());cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
    double real=0;
    for(size_t i=1;i<cuts.size();i++){
      double a=cuts[i-1],b=cuts[i];if(b<=a)continue;
      const Envelope* active=nullptr;
      for(auto* e:curves)if((a+b)*.5>=e->start&&(a+b)*.5<e->start+e->duration)active=e;
      auto bpmAt=[&](double t){return active?30.+270.*active->value(t):base;};
      double v=bpmAt(std::nextafter(a,b)),w=bpmAt(std::nextafter(b,a));
      if(active&&active->curve==2)v=w=bpmAt((a+b)*.5);
      double next=real+elapsed(b-a,v,w,base);
      segments.push_back({a,b,real,next,v,w});real=next;
    }
  }
  double realAt(double t)const{
    if(segments.empty()||t<=0)return t;
    auto it=std::lower_bound(segments.begin(),segments.end(),t,[](auto& s,double x){return s.b<x;});
    if(it==segments.end()){auto& s=segments.back();return s.s+t-s.b;}
    auto& s=*it;double x=jlimit(0.,s.b-s.a,t-s.a);
    return s.r+elapsed(x,s.v,s.v+(s.w-s.v)*x/(s.b-s.a),base);
  }
  double nominalAt(double t)const{
    if(segments.empty()||t<=0)return t;
    auto it=std::lower_bound(segments.begin(),segments.end(),t,[](auto& s,double x){return s.s<x;});
    if(it==segments.end()){auto& s=segments.back();return s.b+t-s.s;}
    auto& s=*it;double x=jlimit(0.,s.s-s.r,t-s.r),d=s.w-s.v;
    double u=std::abs(d)<1.e-9?x*s.v/base:(s.b-s.a)*s.v*std::expm1(x*d/((s.b-s.a)*base))/d;
    return s.a+jlimit(0.,s.b-s.a,u);
  }
  int quantum(double t,double sr,int maximum)const{
    if(segments.empty()||t<0)return maximum;
    auto it=std::lower_bound(segments.begin(),segments.end(),t+1.e-12,[](auto& s,double x){return s.s<x;});
    if(it==segments.end())return maximum;
    int n=it->v==it->w?maximum:jmin(maximum,128);
    return jmax(1,jmin(n,int(std::ceil(jmin(double(n),jmax(0.,(it->s-t)*sr))-1.e-9))));
  }
  double bpmAt(double t)const{
    if(segments.empty()||t<0)return base;
    auto it=std::lower_bound(segments.begin(),segments.end(),t,[](auto& s,double x){return s.s<=x;});
    if(it==segments.end())return base;
    return it->v+(it->w-it->v)*(nominalAt(t)-it->a)/(it->b-it->a);
  }
};
