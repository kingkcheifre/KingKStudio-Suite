#pragma once
struct Loudness {
  TonePlot plot;
  float frame[2][4096]{};
  int at=0;
  double sections()const{
    if(hops.size()<4)return 0;
    double total=0,high=0;
    for(size_t i=0;i<hops.size();i+=20){double s=0;for(size_t j=i;j<jmin(i+20,hops.size());j++)s+=hops[j];total+=s;high=jmax(high,s);}
    return units(high)-units(total/((hops.size()+19)/20));
  }
  struct Filter {
    double b0=0,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    double tick(double x){double y=x*b0+z1;z1=x*b1-a1*y+z2;z2=x*b2-a2*y;return y;}
  } shelf[2],cut[2];
  OutputGuard interpolator;
  MixReading spectrum;
  double sr,power=0,peak=0,shortTerm=-120,shortMax=-120,side=0,integrated=-120,spread=0;
  int samples=0,hop;
  std::vector<double> hops,blocks,windows;
  explicit Loudness(double rate):sr(rate),hop(roundToInt(rate*.1)){
    double k=std::tan(MathConstants<double>::pi*1681.974450955533/rate),q=.7071752369554196;
    double a=1+k/q+k*k,h=std::pow(10.,3.999843853973347/20.),b=std::pow(h,.4996667741545416);
    shelf[0]=shelf[1]={(h+b*k/q+k*k)/a,2*(k*k-h)/a,(h-b*k/q+k*k)/a,2*(k*k-1)/a,(1-k/q+k*k)/a};
    k=std::tan(MathConstants<double>::pi*38.13547087602444/rate);q=.5003270373238773;a=1+k/q+k*k;
    cut[0]=cut[1]={1,-2,1,2*(k*k-1)/a,(1-k/q+k*k)/a};
  }
  static double units(double x){return -.691+10*std::log10(jmax(1.e-12,x));}
  void scanPeak(float l,float r){
    auto& u=interpolator;
    for(int c=0;c<2;c++){
      auto& history=u.history[c];history[u.pos]=c?r:l;
      peak=jmax(peak,std::abs(double(history[u.pos])));
      // Read history once for all three inter-sample phases. Preserve tap order.
      double a=0,b=0,d=0;
      for(int j=0;j<32;j++){
        float v=history[(u.pos+512-j)&511];
        a+=u.taps[0][j]*v;b+=u.taps[1][j]*v;d+=u.taps[2][j]*v;
      }
      peak=jmax(peak,std::abs(a),std::abs(b),std::abs(d));
    }
    u.pos=(u.pos+1)&511;
  }
  void flushHop(){
    hops.push_back(power/jmax(1,samples));power=0;samples=0;
    auto mean=[&](int n){double sum=0;for(int j=1;j<=n;j++)sum+=hops[hops.size()-j];return sum/n;};
    if(hops.size()>=4)blocks.push_back(mean(4));
    if(hops.size()>=30){shortTerm=units(mean(30));shortMax=jmax(shortMax,shortTerm);windows.push_back(shortTerm);}
  }
  void add(const Buffer& audio,int n){
    spectrum.push(audio,n,sr);
    for(int j=0;j<n;j++){
      if(at<4096){frame[0][at]=audio.getSample(0,j);frame[1][at]=audio.getSample(1,j);}
      if(++at==4096)plot.add(frame[0],frame[1],4096,sr);
      if(at>=int(sr/4)&&at>=4096)at=0;
    }
    for(int i=0;i<n;i++){
      double l=audio.getSample(0,i),r=audio.getSample(1,i);
      scanPeak(float(l),float(r));side+=(l-r)*(l-r)*.5;
      for(int c=0;c<2;c++){double x=cut[c].tick(shelf[c].tick(c?r:l));power+=x*x;}
      if(++samples==hop)flushHop();
    }
  }
  void finish(){
    for(int i=0;i<32;i++)scanPeak(0,0);
    if(samples&&hops.size()<4)flushHop();
    if(blocks.empty())blocks=hops;
    auto gated=[&](double floor){double total=0;int n=0;for(auto b:blocks)if(units(b)>=floor){total+=b;++n;}return units(total/jmax(1,n));};
    integrated=gated(jmax(-70.,gated(-70)-10));
    std::erase_if(windows,[&](double v){return v<jmax(-70.,integrated-20);});
    if(!windows.empty()){std::sort(windows.begin(),windows.end());spread=windows[size_t(.95*windows.size())]-windows[size_t(.10*windows.size())];}
  }
  double dbtp()const{return MixReading::db(peak);}
  String summary()const{
    String line;line<<String(integrated,1)<<" LUFS-I    "<<(hops.size()<30?"<3 s":String(shortTerm,1)+" LUFS-S (max "+String(shortMax,1)+")")<<"    "<<String(dbtp(),2)<<" dBTP\n";
    line<<"Peak / loudness "<<String(dbtp()-integrated,1)<<" dB   short-term spread "<<String(spread,1)<<" LU\nLow / mid / high  ";
    for(int b=0;b<3;b++)line<<String(100*spectrum.share(b),1)<<"%  ";
    return line+"\n";
  }
};
