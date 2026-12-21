// Post-fader analysis, enabled only during capture. No allocation in the callback.
struct MixReading {
  double cross=0,flux=0,last[2]{},attack=0;
  double corr()const{return jlimit(-1.,1.,cross/std::sqrt(jmax(1.e-24,left*(power-left))));}
  double edge()const{return std::sqrt(flux/jmax(1.e-18,power));}
  double power=0,peak=0,left=0,bands[3]{},lo[2]{},hi[2]{};
  int64 frames=0,clips=0;
  static double db(double amplitude){return 20*std::log10(jmax(1.e-6,amplitude));}
  double rms()const{return db(std::sqrt(power/jmax(1.,2.*frames)));}
  double share(int b)const{return bands[b]/jmax(1.e-16,bands[0]+bands[1]+bands[2]);}
  void push(const Buffer& b,int n,double rate){
    double a=1-std::exp(-6.283185*200/rate),h=1-std::exp(-6.283185*3500/rate);
    for(int c=0;c<2;c++){
      auto x=b.getReadPointer(c);
      for(int j=0;j<n;j++){
        double v=x[j];if(!c)cross+=v*b.getSample(1,j);double dx=v-last[c];flux+=dx*dx;attack=jmax(attack,std::abs(dx));last[c]=v;power+=v*v;if(!c)left+=v*v;
        peak=jmax(peak,std::abs(v));clips+=std::abs(v)>=1.;
        lo[c]+=a*(v-lo[c]);hi[c]+=h*(v-hi[c]);
        double mid=hi[c]-lo[c],air=v-hi[c];
        bands[0]+=lo[c]*lo[c];bands[1]+=mid*mid;bands[2]+=air*air;
      }
    }
    frames+=n;
  }
};
