struct Goals {
  double ambience=0;
  double tilt=0,punch=0,drive=0,space=0,bottom=0,loud=0;
  bool preserve=false,kick=false,vocal=false,guitar=false,bass=false,heavy=false;
  String tags;
  static StringArray styles(){return {"Balanced","Metal","Metalcore","Hardcore","Deathcore","Rock","Pop","Rap","R&B","Electronic"};}
  static Goals parse(String text,int style){
    Goals g;auto t=" "+text.toLowerCase().replaceCharacters(".,!?-","     ")+" ";
    auto has=[&](String s){return t.contains(s);};
    auto match=[&](String word,double dark,double attack,double dirt,double width,double low,double level){
      if(!has(word))return;
      g.tags+=word+"  ";g.tilt+=dark;g.punch+=attack;g.drive+=dirt;g.space+=width;g.bottom+=low;g.loud+=level;
    };
    if(style>0)t+=styles()[style].toLowerCase()+" ";
    g.heavy=has("metal")||has("hardcore")||has("deathcore")||has("knocked loose")||has("spiritbox")||has("attila")||has("sworn in");
    if(g.heavy){g.tilt=.45;g.punch=.45;g.drive=.15;g.bottom=-.45;g.loud=2;}
    match("metalcore",.25,.2,.1,.07,0,.5);match("hardcore",.15,.3,.25,-.04,0,.6);match("deathcore",-.25,.4,.18,0,.25,.8);
    match("rock",.25,.35,.15,.06,0,1);match("pop",.7,.05,.06,.08,0,1);
    match("rap",.2,.3,.08,0,1,1);match("r&b",-.4,.1,.12,.08,.6,0);match("electronic",.35,.35,.1,.12,.8,2);
    match("knocked loose",-.35,.4,.23,0,.1,1);match("spiritbox",.6,.15,.03,.12,-.15,.4);
    match("attila",.1,.4,.19,0,.45,.7);match("sworn in",-.95,.1,.16,.04,.2,.5);
    match("dark",-1.6,0,.1,0,.25,0);match("bright",1.5,0,0,0,-.2,0);match("warm",-.8,0,.2,0,.35,0);
    match("punch",0,.6,.08,0,0,0);match("aggress",.4,.4,.36,0,0,1.3);match("polish",.5,0,.04,.06,-.25,0);
    match("clar",.55,.05,0,0,-.3,0);match("wide",0,0,0,.24,0,0);match("narrow",0,0,0,-.25,0,0);
    match("less bass",0,0,0,0,-1.5,0);match("more bass",0,0,0,0,1.5,0);match("loud",0,0,0,0,0,3);
    match("quiet",0,0,0,0,0,-3);match("softer",-.3,-.2,-.15,0,0,-1.5);
    g.preserve=has("transient")||has("dynamic")||has("preserv");g.kick=has("kick");g.vocal=has("vocal");g.guitar=has("guitar");g.bass=has("bass");
    if(has("less loud")||has("not loud"))g.loud=-2;
    if(has("less bright"))g.tilt=-1;
    if(has("less aggressive")){g.drive=-.22;g.punch=-.15;g.loud=-1;}
    if(has("less wide"))g.space=-.16;
    if(has("clean"))g.drive=-.2;
    if(has("reverb")||has("room")||has("spacious")||has("ambient")){
      g.ambience=has("lush")||has("ambient")?.22:.13;
      g.tags+="room  ";
    }
    if(has("dry")||has("no reverb")||has("less reverb")||has("without reverb")){
      g.ambience=has("less reverb")?-.06:-1;
      g.tags+="drier  ";
    }
    return g;
  }
};
struct TonePlot {
  static constexpr int count=80;
  double power[count]{};
  int frames=0;
  static double hz(double f){return 20*std::pow(1000.,f);}
  void add(const float* l,const float* r,int n,double sr){
    if(n<32)return;
    ++frames;
    // Same tapered Goertzel bins, with independent recurrences across contiguous bins.
    double a[count];for(int i=0;i<count;i++)a[i]=2*std::cos(6.283185*hz(i/double(count-1))/sr);
    for(auto data:{l,r}){
      double u[count]{},v[count]{};
      for(int j=0;j<n;j++){
        double sample=data[j]*(1.-std::abs(2.*j/n-1));
        for(int i=0;i<count;i++){double z=sample+a[i]*u[i]-v[i];v[i]=u[i];u[i]=z;}
      }
      for(int i=0;i<count;i++)power[i]+=jmax(0.,u[i]*u[i]+v[i]*v[i]-a[i]*u[i]*v[i])*8./(n*n);
    }
  }
  double db(int i)const{return 10*std::log10(jmax(1.e-10,power[i]/jmax(1,frames)));}
};
