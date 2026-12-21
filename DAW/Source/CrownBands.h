// Transparent when absent in a legacy project. Complementary residuals sum to the input.
struct CrownBands {
  // Legacy three-way width stays bit compatible until the four-way imager is selected.
  struct Timing {float threshold=-18.786f,ratio=5,attack=1000.f/48,release=1000.f/7;};
  Timing timing[3]{{},{},{-26.0206f}};
  float lo=200,hi=3500,split[3]{120,1600,8000},air=1,saturation=4;
  bool four=false,mono=false;
  void expand(){if(!four){air=image[2];four=true;}}
  float squeeze[3]{},image[3]{1,1,1},heat[3]{},duck[3]{};
  bool off[4]{},flip=false;
  String role;
  float room=0;
  void save(XmlElement& doc)const{
    auto* x=doc.createNewChildElement("CrownBands");
    x->setAttribute("four",four);x->setAttribute("mono",mono);x->setAttribute("air",air);
    x->setAttribute("lo",lo);x->setAttribute("hi",hi);x->setAttribute("sat",saturation);
    for(int i=0;i<3;i++){
      auto k=String(i);auto& t=timing[i];
      x->setAttribute("split"+k,split[i]);x->setAttribute("th"+k,t.threshold);x->setAttribute("rt"+k,t.ratio);
      x->setAttribute("atk"+k,t.attack);x->setAttribute("rel"+k,t.release);
    }
    x->setAttribute("room",room);x->setAttribute("role",role);x->setAttribute("phase",flip);
    for(int j=0;j<4;j++)x->setAttribute("off"+String(j),off[j]);
    for(int i=0;i<3;i++){
      auto k=String(i);
      x->setAttribute("comp"+k,squeeze[i]);x->setAttribute("width"+k,image[i]);
      x->setAttribute("drive"+k,heat[i]);x->setAttribute("cut"+k,duck[i]);
    }
  }
  void read(XmlElement& doc){
    *this={};if(auto* x=doc.getChildByName("CrownBands")){
      auto getv=[&](String key,float& a,float minV,float maxV){
        auto v=x->getDoubleAttribute(key,a);if(std::isfinite(v))a=jlimit(minV,maxV,float(v));};
      four=x->getBoolAttribute("four");mono=x->getBoolAttribute("mono");getv("air",air,0,2);
      getv("lo",lo,35,850);getv("hi",hi,900,16000);getv("sat",saturation,1,16);
      for(int i=0;i<3;i++){
        auto k=String(i);auto& t=timing[i];
        getv("split"+k,split[i],i==0?35:i==1?410:4100,i==0?400:i==1?4000:18000);
        getv("th"+k,t.threshold,-60,0);getv("rt"+k,t.ratio,1,20);
        getv("atk"+k,t.attack,.1f,200);getv("rel"+k,t.release,10,1500);
      }
      double wet=x->getDoubleAttribute("room");room=std::isfinite(wet)?float(jlimit(0.,.5,wet)):0;
      role=x->getStringAttribute("role");flip=x->getBoolAttribute("phase");
      for(int j=0;j<4;j++)off[j]=x->getBoolAttribute("off"+String(j));
      for(int i=0;i<3;i++){
        auto get=[&](String key,double max,double init=0.){auto v=x->getDoubleAttribute(key+String(i),init);return float(std::isfinite(v)?jlimit(0.,max,v):init);};
        squeeze[i]=get("comp",1);image[i]=get("width",2,1);heat[i]=get("drive",1);duck[i]=get("cut",9);
      }
    }
  }
};
// Room memory is prepared off the render path, only for wet channels.
struct EngineerRoom {
  std::unique_ptr<juce::Reverb> fx;
  void prepare(double sr,float wet){
    if(wet<=0){fx.reset();return;}
    fx=std::make_unique<juce::Reverb>();
    juce::Reverb::Parameters p;
    p.roomSize=.38f;p.damping=.62f;p.width=.9f;
    p.dryLevel=.5f;p.wetLevel=wet/3.f;
    fx->setParameters(p);fx->setSampleRate(sr);fx->reset();
  }
  void apply(Buffer& b,int n,bool clear){
    if(!fx)return;
    if(clear)fx->reset();
    fx->processStereo(b.getWritePointer(0),b.getWritePointer(1),n);
  }
};
struct CrownSplit {
  float sideLP[3]{};
  float low[2]{},upper[2]{},env[3]{},fast[3]{};
  void apply(Buffer& b,const CrownBands& p,double sr,int n,bool clear){
    if(clear)*this={};
    bool active=!p.off[1]&&(p.mono||(p.four&&p.air!=1));
    for(int i=0;i<3;i++)active|=(!p.off[0]&&p.squeeze[i]>0)||(!p.off[1]&&p.image[i]!=1)||(!p.off[2]&&p.heat[i]>0)||(!p.off[3]&&p.duck[i]>0);
    if(p.flip)b.applyGain(0,n,-1.f);
    if(!active)return;
    auto pole=[sr](double x){return float(1-std::exp(-x/sr));};
    float a=pole(6.283185*p.lo),h=pole(6.283185*p.hi),sense=pole(380);
    float slope[3],atk[3],rel[3],threshold[3],ratio[3];
    for(int i=0;i<3;i++){
      slope[i]=pole(6.283185*p.split[i]);auto& t=p.timing[i];
      atk[i]=pole(1000./t.attack);rel[i]=pole(1000./t.release);
      threshold[i]=Decibels::decibelsToGain(t.threshold);ratio[i]=(1-1/t.ratio)*p.squeeze[i];
    }
    auto l=b.getWritePointer(0),r=b.getWritePointer(1);
    for(int j=0;j<n;j++){
      float v[2][3],x=0,y=0;
      for(int c=0;c<2;c++){
        float z=c?r[j]:l[j];low[c]+=a*(z-low[c]);upper[c]+=h*(z-upper[c]);
        v[c][0]=low[c];v[c][1]=upper[c]-low[c];v[c][2]=z-upper[c];
      }
      for(int i=0;i<3;i++){
        float peak=jmax(std::abs(v[0][i]),std::abs(v[1][i]));
        env[i]+=(peak-env[i])*(peak>env[i]?atk[i]:rel[i]);
        fast[i]+=(peak-fast[i])*(peak>fast[i]?sense:rel[i]);
        float gain=1,th=i==2?.05f:.115f;
        if(!p.off[0]&&p.squeeze[i]>0&&env[i]>threshold[i])gain=std::pow(threshold[i]/env[i],ratio[i]);
        if(!p.off[3]&&p.duck[i]>0)gain*=Decibels::decibelsToGain(-p.duck[i]*jlimit(0.f,1.f,(fast[i]-.08f*th)/(1.3f*th)));
        float mid=.5f*(v[0][i]+v[1][i]),side=.5f*(v[0][i]-v[1][i])*(p.off[1]||p.four?1:p.image[i]);
        auto excite=[&](float z){float d=p.off[2]?0:p.heat[i];return gain*(d>0?z+.22f*d*(std::tanh(p.saturation*z)-z):z);};
        x+=excite(mid+side);y+=excite(mid-side);
      }
      if(!p.off[1]&&(p.four||p.mono)){
        float mid=.5f*(x+y),side=.5f*(x-y),prev=0,out=0;
        for(int i=0;i<3;i++){
          sideLP[i]+=slope[i]*(side-sideLP[i]);out+=(sideLP[i]-prev)*p.image[i];prev=sideLP[i];
        }
        out=p.mono?0:out+(side-prev)*p.air;
        x=mid+out;y=mid-out;
      }
      l[j]=x;r[j]=y;
    }
  }
};
