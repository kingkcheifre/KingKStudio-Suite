struct Profile {
  MixReading audio;
  TonePlot plot;
  double lu=-120,tp=-120,shortMax=-120,range=0,width=0,contrast=0;
  void set(const Loudness& m){
    audio=m.spectrum;plot=m.plot;lu=m.integrated;tp=m.dbtp();shortMax=m.shortMax;range=m.spread;
    width=std::sqrt(m.side/jmax(1.e-16,audio.power));contrast=m.sections();
  }
  String line()const{
    return String(lu,1)+" LUFS-I    "+(shortMax<=-120?String("--"):String(shortMax,1))+" S max    "+String(tp,1)+" dBTP    "+String(audio.rms(),1)+" RMS    "+String(range,1)+" LU spread    r "+String(audio.corr(),2);
  }
};
struct Roles {
  static StringArray names(){return {"Auto","Kick","Bass","Snare","Guitar","Vocal","Cymbals","Drums","Other"};}
  using Features=std::array<double,4>;
  std::vector<std::pair<Features,int>> examples;
  static Features features(const MixReading& m){
    return {m.share(0),m.share(2)*1.3,jmin(1.,m.edge()),.018*jlimit(0.,30.,MixReading::db(m.peak)-m.rms())};
  }
  void learn(AudioFormatManager& fmt){
    auto home=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();
    const char* folders[]={"KKS Factory 01/Kicks","KKS Factory 01/Bass","KKS Factory 01/Snares","Strings/Guitar/samples/bridge","","KKS Factory 01/Cymbals"};
    Buffer b(2,32768);
    for(int k:{1,2,3,4,6}){
      auto list=home.getChildFile(folders[k-1]).findChildFiles(File::findFiles,false,"*.wav");list.sort();
      for(int j=0;j<jmin(12,list.size());j++){
        std::unique_ptr<AudioFormatReader> r(fmt.createReaderFor(list[j*list.size()/jmin(12,list.size())]));
        if(!r)continue;
        int n=int(jmin<int64>(32768,r->lengthInSamples));
        if(!r->read(&b,0,n,0,true,true))continue;
        if(r->numChannels==1)b.copyFrom(1,0,b,0,0,n);
        MixReading m;m.push(b,n,r->sampleRate);if(m.peak>.0001)examples.emplace_back(features(m),k);
      }
    }
  }
  int classify(const Lane& lane,const MixReading& m,String& why)const{
    int saved=names().indexOf(lane.crown.role);if(saved>0){why="Manual";return saved;}
    auto label=(lane.name+" "+lane.file.getFileNameWithoutExtension()).toLowerCase();
    for(int i=1;i<=7;i++)if(label.contains(names()[i].toLowerCase())||(i==5&&label.contains("vox"))||(i==4&&label.contains("gtr"))||(i==2&&label.contains("808"))||(i==6&&label.contains("hat"))){
      why="Track label";return i;
    }
    auto f=features(m);std::vector<std::pair<double,int>> dist;
    for(auto& [x,id]:examples){double d=0;for(int i=0;i<4;i++)d+=(f[i]-x[i])*(f[i]-x[i]);dist.emplace_back(d,id);}
    std::sort(dist.begin(),dist.end());
    if(dist.size()<5||dist[0].first>.12){why="Low confidence";return 8;}
    int votes[9]{},best=0;
    for(int i=0;i<5;i++){int k=dist[i].second;if(++votes[k]>votes[best])best=k;}
    why=String(votes[best])+"/5 neighbours";return votes[best]>=3?best:8;
  }
};
struct Production {
  bool mastering=false,revision=false;
  int style=0,only=-1;
  double intensity=.75,target=-14;
  String prompt,reason;
  Array<File> refs;
  std::vector<Profile> references;
  Profile input,output;
  std::vector<std::vector<float>> probes;
  std::vector<MixReading> tracks;
  std::vector<String> notes;
  std::vector<int> roles;
  int trained=0;
  void suggest(Song& s,AudioFormatManager& formats){
    auto g=Goals::parse(prompt,style);
    double strength=intensity*(revision?.52:1.);
    bool refine=revision&&prompt.isNotEmpty();
    double edgeGap=0,shortGap=0,refPhase=0;
    for(auto& r:references){
      double w=1./references.size();
      edgeGap+=w*(r.audio.edge()-input.audio.edge());
      if(r.shortMax>-120&&input.shortMax>-120)shortGap+=w*((input.shortMax-input.lu)-(r.shortMax-r.lu));
      refPhase+=w*(input.audio.corr()-r.audio.corr());
    }
    double targetBand[]={.26,.59,.15},refLevel=target,refWidth=input.width,refCrest=input.tp-input.audio.rms(),variation=input.contrast;
    if(!references.empty()){
      refLevel=refWidth=refCrest=variation=0;for(auto& b:targetBand)b=0;
      for(auto& r:references){
        double w=1./references.size();
        refLevel+=r.lu*w;refWidth+=r.width*w;refCrest+=(r.tp-r.audio.rms())*w;variation+=r.contrast*w;
        for(int i=0;i<3;i++)targetBand[i]+=r.audio.share(i)*w;
      }
    }
    double tonal[3]{};
    for(int i=0;i<3;i++)tonal[i]=jlimit(-2.5,2.5,(targetBand[i]-input.audio.share(i))*8);
    double crest=input.tp-input.audio.rms();
    double preserve=g.preserve?.18:1.;
    auto edit=[&](ChannelEQ& eq,int i,double db){auto& b=eq.bands[i];if(!eq.bypass&&!b.bypass)b.db=jlimit(-18.,18.,b.db+strength*db);};
    auto adjust=[&](float& v,double amount,double max=1){v=float(jlimit(0.,max,v+strength*amount));};
    reason="Offline  /  "+(g.tags.isEmpty()?Goals::styles()[style]:g.tags.trim())+"   /   "+String(int(references.size()))+(references.size()==1?" reference":" references");
    if(prompt.isNotEmpty()&&g.tags.isEmpty()&&!g.heavy&&!g.preserve&&!g.guitar&&!g.bass&&!g.kick&&!g.vocal)reason="No recognized instruction. Using measurements and profile.";
    if(mastering){
      double aim=jlimit(-23.,-7.,.65*refLevel+.35*target+g.loud);
      auto& c=s.crown;
      double pressure=preserve*jlimit(0.,.6,.025*shortGap+(crest-refCrest)*.035+(input.contrast-variation)*.04+(crest-12)*.022+.025*jmax(0.,aim-input.lu));
      for(int i=0;i<3;i++){
        edit(s.eq,i,(i==2?jlimit(-.4,.4,edgeGap):0)+tonal[i]+(i==0?g.bottom:i==1?.25*g.punch:g.tilt));
        adjust(c.squeeze[i],pressure*(.5+input.audio.share(i))*(i==0?.75:1.));
        adjust(c.image[i],i==0?-.55*input.width:jlimit(-.4,.4,(refWidth-input.width)*1.6+refPhase*.12+g.space+(input.audio.corr()<0?-.4:0)),2);
        adjust(c.heat[i],(g.drive+.025*jmax(0.,aim-input.lu))*(i==1?.8:.28));
        if(tonal[i]<-.8)adjust(c.duck[i],-.35*tonal[i],9);
      }
      if(!revision&&!s.comp.v[Comp::On]&&pressure>.15&&crest>11){
        s.comp.suggest(input.audio.rms(),crest,input.audio.edge(),true);
        s.comp.v[Comp::Ratio]=1.45f;s.comp.v[Comp::Makeup]=0;s.comp.v[Comp::Mix]=float(45*strength);
        reason+=" / gentle peak control";
      }
      auto& lim=s.guard;lim.enabled=true;lim.ceiling=jmin(-1.f,lim.ceiling);lim.threshold=jmin(lim.ceiling,lim.threshold);
      if(!refine||g.loud!=0)lim.input=float(jlimit(-18.,18.,lim.input+strength*(aim-input.lu)));
      lim.release=float(jlimit(40.,320.,110.+45*g.punch+4*(crest-12)));
      reason+="  /  aim "+String(aim,1)+" LUFS   /   crest "+String(crest,1)+" dB   /   "+(g.preserve?"transient priority":"adaptive dynamics");
      return;
    }
    Roles model;model.learn(formats);trained=int(model.examples.size());
    int n=int(tracks.size());roles.resize(n);notes.resize(n);
    double power=0;int count=0;int pairs=0;
    for(int i=0;i<n;i++){
      auto& m=tracks[i];roles[i]=model.classify(s.lanes[i],m,notes[i]);
      if(m.rms()>-70&&s.lanes[i].kind!="bus"){power+=m.power/jmax(1.,2.*m.frames);count++;if(roles[i]==4)pairs++;}
    }
    double centre=jlimit(-32.,-16.,MixReading::db(std::sqrt(power/jmax(1,count))));
    int guitar=0;
    for(int i=0;i<n;i++){
      auto& l=s.lanes[i];auto& m=tracks[i];auto& c=l.crown;int k=roles[i];
      if(k==4&&m.rms()>-70)guitar++;
      if(m.rms()<=-70||l.kind=="bus"||(only>=0&&only!=i)){notes[i]+="  /  unchanged";continue;}
      double transient=MixReading::db(m.peak)-m.rms();
      double bias=k==1?1+g.punch+(g.kick?1:0):k==2?.5+g.bottom:k==5?2+(g.vocal?1:0):k==6?-4:k==3?g.punch:k==4?-.7:0;
      double gain=jlimit(-8.,4.,jmin(-4.-MixReading::db(m.peak),.4*(centre-m.rms())+bias+jmin(0.,-2-input.tp)));
      if(refine)gain*=.25;
      if(k==5&&g.vocal)gain+=.5;
      if(k==2&&g.bass)gain+=.35;
      if(k==1&&g.kick)gain+=.5;
      gain=jlimit(-8.,4.,jmin(-3.-MixReading::db(m.peak),gain));
      l.gain=float(jlimit(-60.,12.,l.gain+strength*gain));
      auto& info=notes[i];info+="   /   "+String(m.rms(),1)+" RMS   "+String(transient,1)+" crest   r "+String(m.corr(),2);
      info+="   /   Gain "+String(strength*gain,1)+" dB";
      if(m.corr()<-.2){adjust(c.image[0],-.45,2);info+="   /   mono risk";}
      if(k==4&&pairs>=2&&std::abs(l.pan)<.1)l.pan=float((guitar%2?-1:1)*jlimit(0.,.95,(g.heavy?.82:.48)+g.space)*strength);
      if(k==1||k==2)adjust(c.image[0],-.6,2);
      if(k==1||k==3){edit(l.eq,1,g.punch*1.4);if(!g.preserve)adjust(c.squeeze[0],jmax(0.,g.punch)*.12);}
      if(k==4||k==5||(!g.guitar&&!g.vocal))edit(l.eq,2,g.tilt+tonal[2]*.55);
      if(k==2||k==1)edit(l.eq,0,g.bottom+tonal[0]*.6);
      if(g.space!=0&&m.corr()>.15)adjust(c.image[1],g.space,2);
      if(g.drive!=0)adjust(c.heat[1],g.drive*(k==4||k==5?.75:.3));
      if(!revision&&!l.comp.v[Comp::On]&&transient>10&&m.peak>.08&&strength>.05){
        l.comp.suggest(m.rms()-l.gain,transient,m.edge(),g.preserve||k==1||k==3);
        l.comp.v[Comp::Mode]=k==5||k==2?1:k==3||k==1?3:0;
        l.comp.v[Comp::Mix]*=float(strength);
        info+="   /   "+Comp::styles()[int(l.comp.v[Comp::Mode])]+" crest control";
      }
      if(!l.comp.v[Comp::On]&&transient>10&&m.peak>.08)adjust(c.squeeze[k==2?0:1],preserve*jlimit(0.,.55,(transient-9)*.035)*(k==1||k==3?.28:1.));
      double worst=.15;int band=-1,other=-1;
      for(int j=0;j<n;j++)if(j!=i&&tracks[j].rms()>-65&&s.lanes[j].kind!="bus"){
        int b=(roles[j]==1&&k!=1)?0:(roles[j]==5&&k!=5)||(roles[j]==3&&k==4)?1:-1;
        if(b<0&&j>=i)continue;
        double coincident=1;
        if(probes.size()==tracks.size()){
          double a=0,z=0,ab=0,both=0;
          for(size_t t=0;t<probes[i].size();t++){
            double x=probes[i][t],y=probes[j][t];a+=x*x;z+=y*y;ab+=x*y;both+=std::abs(x*y);
          }
          double norm=std::sqrt(a*z+1.e-24);coincident=jmin(1.,2*both/norm);
          if(ab/norm<-.7)info+="   /   phase risk vs "+s.lanes[j].name;
        }
        if(b<0)continue;
        double overlap=coincident*std::sqrt(m.share(b)*tracks[j].share(b))*jlimit(.1,1.,1+(m.rms()-tracks[j].rms())/25);
        if(overlap>worst){worst=overlap;band=b;other=j;}
      }
      if(other>=0){
        edit(l.eq,band,-worst*(g.heavy?1.6:1.));adjust(c.duck[band],worst*(g.heavy?3:2),9);
        info+="   /   "+String(band?"Mid":"Low")+" overlap "+String(roundToInt(worst*100))+"% with "+s.lanes[other].name;
      }
    }
  }
};
