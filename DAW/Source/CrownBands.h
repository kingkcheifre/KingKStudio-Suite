// Transparent when absent in a legacy project. Complementary residuals sum to the input.
struct CrownBands {
  float squeeze[3]{},image[3]{1,1,1},heat[3]{},duck[3]{};
  bool off[4]{},flip=false;
  String role;
  void save(XmlElement& doc)const{
    auto* x=doc.createNewChildElement("CrownBands");
    x->setAttribute("role",role);x->setAttribute("phase",flip);
    for(int j=0;j<4;j++)x->setAttribute("off"+String(j),off[j]);
    for(int i=0;i<3;i++){
      auto k=String(i);
      x->setAttribute("comp"+k,squeeze[i]);x->setAttribute("width"+k,image[i]);
      x->setAttribute("drive"+k,heat[i]);x->setAttribute("cut"+k,duck[i]);
    }
  }
  void read(XmlElement& doc){
    *this={};if(auto* x=doc.getChildByName("CrownBands")){
      role=x->getStringAttribute("role");flip=x->getBoolAttribute("phase");
      for(int j=0;j<4;j++)off[j]=x->getBoolAttribute("off"+String(j));
      for(int i=0;i<3;i++){
        auto get=[&](String key,double max,double init=0.){auto v=x->getDoubleAttribute(key+String(i),init);return float(std::isfinite(v)?jlimit(0.,max,v):init);};
        squeeze[i]=get("comp",1);image[i]=get("width",2,1);heat[i]=get("drive",1);duck[i]=get("cut",9);
      }
    }
  }
};
struct CrownSplit {
  float low[2]{},upper[2]{},env[3]{},fast[3]{};
  void apply(Buffer& b,const CrownBands& p,double sr,int n,bool clear){
    if(clear)*this={};
    bool active=false;
    for(int i=0;i<3;i++)active|=(!p.off[0]&&p.squeeze[i]>0)||(!p.off[1]&&p.image[i]!=1)||(!p.off[2]&&p.heat[i]>0)||(!p.off[3]&&p.duck[i]>0);
    if(p.flip)b.applyGain(0,n,-1.f);
    if(!active)return;
    auto pole=[sr](double x){return float(1-std::exp(-x/sr));};
    float a=pole(6.283185*200),h=pole(6.283185*3500),atk=pole(48),rel=pole(7),sense=pole(380);
    auto l=b.getWritePointer(0),r=b.getWritePointer(1);
    for(int j=0;j<n;j++){
      float v[2][3],x=0,y=0;
      for(int c=0;c<2;c++){
        float z=c?r[j]:l[j];low[c]+=a*(z-low[c]);upper[c]+=h*(z-upper[c]);
        v[c][0]=low[c];v[c][1]=upper[c]-low[c];v[c][2]=z-upper[c];
      }
      for(int i=0;i<3;i++){
        float peak=jmax(std::abs(v[0][i]),std::abs(v[1][i]));
        env[i]+=(peak-env[i])*(peak>env[i]?atk:rel);
        fast[i]+=(peak-fast[i])*(peak>fast[i]?sense:rel);
        float gain=1,th=i==2?.05f:.115f;
        if(!p.off[0]&&p.squeeze[i]>0&&env[i]>th)gain=std::pow(th/env[i],.8f*p.squeeze[i]);
        if(!p.off[3]&&p.duck[i]>0)gain*=Decibels::decibelsToGain(-p.duck[i]*jlimit(0.f,1.f,(fast[i]-.08f*th)/(1.3f*th)));
        float mid=.5f*(v[0][i]+v[1][i]),side=.5f*(v[0][i]-v[1][i])*(p.off[1]?1:p.image[i]);
        auto excite=[&](float z){float d=p.off[2]?0:p.heat[i];return gain*(d>0?z+.22f*d*(std::tanh(4*z)-z):z);};
        x+=excite(mid+side);y+=excite(mid-side);
      }
      l[j]=x;r[j]=y;
    }
  }
};
