// Shared by the native strip, mastering chain and VST3. Stable parameter keys are part of the session format.
struct Comp {
  struct Definition {const char *key,*label,*unit;float low,high,initial,step;};
  enum {Threshold,Ratio,Attack,Release,Knee,Input,Makeup,Mix,Low,High,Bass,Body,Air,Mode,Rms,External,Multi,Auto,On,Tube,Count};
  static constexpr Definition spec[Count]={
    {"threshold","Threshold"," dB",-60,0,-18,.1f},{"ratio","Ratio"," : 1",1,30,3,.01f},
    {"attack","Attack"," ms",.05f,200,16,.05f},{"release","Release"," ms",10,2000,130,1},
    {"knee","Knee"," dB",0,24,6,.1f},{"input","Input"," dB",-24,24,0,.1f},
    {"makeup","Makeup"," dB",-18,24,0,.1f},{"mix","Mix"," %",0,100,100,.1f},
    {"lowHz","Low split"," Hz",30,800,170,1},{"highHz","High split"," Hz",900,16000,3600,1},
    {"bass","Low offset"," dB",-24,24,0,.1f},{"body","Mid offset"," dB",-24,24,0,.1f},{"air","High offset"," dB",-24,24,0,.1f},
    {"style","Circuit","",0,3,0,1},{"rms","RMS","",0,1,0,1},{"external","Sidechain","",0,1,0,1},
    {"multi","Multiband","",0,1,0,1},{"adaptive","Auto","",0,1,0,1},{"active","Enabled","",0,1,0,1},{"tube","Tube circuit","",0,1,0,1}};
  std::array<float,Count> v{};
  Comp(){for(int i=0;i<Count;i++)v[i]=spec[i].initial;}
  void set(int i,float x){auto& d=spec[i];v[i]=std::isfinite(x)?jlimit(d.low,d.high,d.step==1?std::round(x):x):d.initial;}
  void save(XmlElement& doc)const{auto* e=doc.createNewChildElement("Compressor");for(int i=0;i<Count;i++)e->setAttribute(spec[i].key,v[i]);}
  void read(const XmlElement& doc){*this={};if(auto* e=doc.getChildByName("Compressor"))for(int i=0;i<Count;i++)set(i,float(e->getDoubleAttribute(spec[i].key,v[i])));}
  static StringArray styles(){return {"Transparent","Optical","FET","VCA"};}
  static StringArray names(){return {"Clean level","Vocal / Silk","Metalcore / Snare","Rock / Parallel drums","Bass / Optical","Metal / Rhythm guitar","Pop / Vocal","Electronic / Pump","Master / Glue","Rap / Lead","Acoustic / Pick"};}
  static Comp factory(int i){
    constexpr float f[][8]={{-18,2,25,180,9,0,100,0},{-23,3,9,240,12,1,90,2},{-16,5,28,75,3,3,95,1},{-24,9,4,68,2,2,40,4},{-22,4,18,260,9,1,100,2},{-17,3,12,95,4,3,80,1},{-20,3,7,145,10,0,95,2},{-24,6,2,280,3,3,100,0},{-12,1.6f,35,160,12,3,85,0},{-24,4,6,90,5,2,80,3},{-18,2,35,165,9,0,85,1}};
    auto a=f[jlimit(0,10,i)];Comp c;for(int j=0;j<5;j++)c.v[j]=a[j];c.v[Mode]=a[5];c.v[Mix]=a[6];c.v[Makeup]=a[7];c.v[On]=1;c.v[Rms]=i==1||i==4||i==8;c.v[Multi]=i==5||i==8;c.v[Air]=i==5?-5:0;return c;
  }
  float reduction(float db,int band=-1)const{
    float x=db-v[Threshold]-(band<0?0:v[Bass+band]),k=v[Knee],a=1-1/v[Ratio];
    if(x<=-.5f*k)return 0;
    if(x>=.5f*k)return x*a;
    float t=x+.5f*k;return a*t*t/(2*k);
  }
  void suggest(double rms,double crest,double edge,bool protect=false){
    if(rms< -75)return;
    v[On]=1;set(Threshold,float(rms+crest*.44));set(Ratio,float(1.5+.12*jmax(0.,crest-6)));
    set(Attack,float((protect?24:6)+crest*.55+edge*9));set(Release,float(75+135/(1+edge*8)));
    set(Knee,float(jlimit(3.,12.,12-crest*.35)));set(Makeup,float(jmin(3.,crest*.10)));v[Mix]=protect?70:90;
  }
};
struct CompStats {float reduction=0,band[3]{},in=-100,out=-100,rms=-100,crest=0,edge=0,threshold=-18;bool keyed=false;};
struct CompDSP {
  struct Split{float low=0,high=0;
    void tick(float x,float a,float b,float* y){low+=a*(x-low);high+=b*(x-high);y[0]=low;y[1]=high-low;y[2]=x-high;}
  } splits[4];
  float env[3]{},rms2[3]{},memory[3]{},match=1;
  double dryPower=0,wetPower=0;
  bool audition=false,wasOn=false;
  MixReading reading;
  CompStats stats;
  void process(Buffer& b,const Buffer* key,int n,double sr,Comp c,bool reset,int start=0){
    if(reset){bool a=audition;*this={};audition=a;}
    bool on=c.v[Comp::On]>0;
    if(!on&&!wasOn&&!audition)return;
    if(!on){*this={};return;}
    wasOn=true;
    auto& v=c.v;
    int style=v[Comp::Tube]>0?4:int(v[Comp::Mode]);bool multi=v[Comp::Multi]>0;
    bool external=v[Comp::External]>0;stats.keyed=external&&key;
    float pre=Decibels::decibelsToGain(v[Comp::Input]),post=Decibels::decibelsToGain(v[Comp::Makeup]),mix=v[Comp::Mix]*.01f;
    auto coef=[sr](double x){return float(-std::expm1(-x/sr));};
    float a=coef(6.283185*v[Comp::Low]),h=coef(6.283185*v[Comp::High]),smooth=coef(90),tail=coef(3);
    float attack=coef(1000./(v[Comp::Attack]*(style==1?1.85:style==2?.23:style==3?.72:style==4?1.4:1)));
    float release=coef(1000./(v[Comp::Release]*(style==2?.62:style==4?1.5:1)));
    Buffer view(b.getArrayOfWritePointers(),2,start,n);
    if(external&&key&&key->getNumChannels()>=2){Buffer side(const_cast<Buffer*>(key)->getArrayOfWritePointers(),2,start,n);reading.push(side,n,sr);}else reading.push(view,n,sr);
    if(reading.frames>=.35*sr){
      stats.rms=float(reading.rms());stats.crest=float(MixReading::db(reading.peak)-reading.rms());stats.edge=float(reading.edge());reading={};
    }
    if(v[Comp::Auto]&&stats.rms>-75){c.suggest(stats.rms+(external?0:v[Comp::Input]),stats.crest,stats.edge,stats.crest>14);attack=coef(1000./v[Comp::Attack]);release=coef(1000./v[Comp::Release]);}
    stats.threshold=v[Comp::Threshold];stats.in=stats.out=-100;
    float pin=0,pout=0,blockReduction=0;
    for(int i=start;i<start+n;i++){
      float wet[2]{},src[2][3]{},side[2][3]{};
      for(int ch=0;ch<2;ch++){
        float x=b.getSample(ch,i)*pre;pin=jmax(pin,std::abs(x));
        float k=external?(key?key->getSample(jmin(ch,key->getNumChannels()-1),i):0):x;
        if(multi){splits[ch].tick(x,a,h,src[ch]);splits[ch+2].tick(k,a,h,side[ch]);}
        else {src[ch][0]=x;side[ch][0]=k;}
      }
      stats.reduction=0;
      for(int j=0;j<(multi?3:1);j++){
        float l=side[0][j],r=side[1][j];rms2[j]+=smooth*(.5f*(l*l+r*r)-rms2[j]);
        float level=v[Comp::Rms]?std::sqrt(jmax(0.f,rms2[j])):jmax(std::abs(l),std::abs(r));
        float target=c.reduction(Decibels::gainToDecibels(level,-120.f),multi?j:-1);
        memory[j]+=tail*(target-memory[j]);
        float up=style==3?jmin(1.f,attack*(1+.1f*target)):attack;
        float down=style==1?release/(1+.45f*memory[j]):release;
        env[j]+=(target-env[j])*(target>env[j]?up:down);
        stats.band[j]=env[j];stats.reduction=jmax(stats.reduction,env[j]);
        blockReduction=jmax(blockReduction,env[j]);
        float g=Decibels::decibelsToGain(-env[j]);
        for(int ch=0;ch<2;ch++){
          float z=src[ch][j]*g;
          if(style==2)z=std::tanh(1.25f*z)*.8f;
          if(style==4)z=std::tanh(1.6f*z)/1.6f;
          wet[ch]+=z;
        }
      }
      for(int ch=0;ch<2;ch++){
        float x=b.getSample(ch,i),y=x+mix*(wet[ch]*post-x);
        dryPower+=tail*.5*(x*x-dryPower);wetPower+=tail*.5*(y*y-wetPower);
        if(wetPower>1.e-9)match+=tail*(jlimit(.25f,4.f,float(std::sqrt(dryPower/wetPower)))-match);
        float out=audition?x/jmin(4.f,jmax(.25f,match)):y;
        pout=jmax(pout,std::abs(out));b.setSample(ch,i,out);
      }
    }
    stats.reduction=blockReduction;
    stats.in=Decibels::gainToDecibels(pin,-100.f);stats.out=Decibels::gainToDecibels(pout,-100.f);
  }
};
