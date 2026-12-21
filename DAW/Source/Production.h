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
    for(auto& fx:lane.rack->slots)if(fx->desc.isInstrument)label+=" "+fx->desc.name.toLowerCase();
    int hint=0;
    for(int i=1;i<=7;i++)if(label.contains(names()[i].toLowerCase())||(i==5&&label.contains("vox"))||(i==4&&label.contains("gtr"))||(i==2&&label.contains("808"))||(i==6&&label.contains("hat"))){
      hint=i;break;
    }
    auto f=features(m);std::vector<std::pair<double,int>> dist;
    for(auto& [x,id]:examples){double d=0;for(int i=0;i<4;i++)d+=(f[i]-x[i])*(f[i]-x[i]);dist.emplace_back(d,id);}
    std::sort(dist.begin(),dist.end());
    if(dist.size()<5||dist[0].first>.12){
      why=hint?"Label only / 65%":"Unknown / 0%";return hint?hint:8;
    }
    int votes[9]{},best=0;
    for(int i=0;i<5;i++){int k=dist[i].second;if(++votes[k]>votes[best])best=k;}
    double vote=votes[best]*.2*std::exp(-dist.front().first*6.);
    double score=hint?(best==hint?.7+.29*vote:.7-.18*vote):vote;
    why=String(hint?"Label + audio ":"Audio ")+String(roundToInt(score*100))+"%";
    return hint?hint:(votes[best]>=3&&score>.35?best:8);
  }
};
#include "Intent.h"
struct Production {
  Profile baseline;bool baselineValid=false;
  Direction direction;
  Roles classifier;
  struct RefCache {File path;int64 size,time;Profile stats;};
  std::vector<RefCache> cache;
  double previousLU=-120;
  bool mastering=false,revision=false;
  int style=0,only=-1;
  double intensity=.75,target=-14,aim=-14,boostLimit=18;
  bool explicitTarget=false,retarget=false;
  std::vector<TonePlot> spectra;
  // Look for a narrow peak above both shoulders, not the slope of a shelving curve.
  static double resonance(const TonePlot& plot,double& excess){
    double hz=0;excess=8;
    if(plot.frames<3)return 0;
    for(int i=3;i<TonePlot::count-3;++i){
      double f=TonePlot::hz(i/double(TonePlot::count-1));
      if(f<290||f>10000||plot.db(i)<-55)continue;
      double rise=plot.db(i)-jmax(plot.db(i-3),plot.db(i+3));
      if(rise>excess){hz=f;excess=rise;}
    }
    return hz;
  }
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
    direction=Direction::interpret(prompt,style,direction,revision,mastering);
    if(!references.empty())direction.referenceTone=direction.referenceLevel=true;
    if(!mastering&&direction.protectOnly&&direction.protect&&roles.size()==s.lanes.size()){
      reason="Protected channels retained. Other settings unchanged.";return;
    }
    ProposalDelta::State start(s,mastering);
    if(direction.relativeAmount&&direction.delta){
      previousLU=aim=input.lu;boostLimit=18;
      direction.delta->revise(s,mastering,direction.relativeAmount*intensity*direction.weight*.65,only,notes);
      reason=direction.goal.tags+" / revision "+String(direction.turn)+" / manual overrides retained";
    }else decide(s,formats);
    direction.delta=std::make_shared<ProposalDelta>(start,s,mastering);
  }
  void decide(Song& s,AudioFormatManager& formats){
    auto& intent=direction;auto g=intent.goal;
    previousLU=input.lu;
    double strength=jlimit(0.,1.,intensity*(revision?.52:1.)*intent.weight);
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
    // Compare band energies in dB. Linear share differences hid large relative
    // deficits in quiet high bands. Bound the correction and avoid boosting silence.
    for(int i=0;i<3;i++){
      double actual=input.audio.share(i),expected=targetBand[i];
      double gap=10*std::log10((expected+.012)/(actual+.012));
      double response=references.empty()?.46:intent.referenceTone?.85:.68;
      tonal[i]=jlimit(-3.8,3.8,gap*response);
      if(actual<.002)tonal[i]=jmin(0.,tonal[i]);
    }
    double crest=input.tp-input.audio.rms();
    double preserve=g.preserve?.18:1.;
    auto edit=[&](ChannelEQ& eq,int i,double db){auto& b=eq.bands[i];if(!eq.bypass&&!b.bypass)b.db=jlimit(-18.,18.,b.db+strength*db);};
    auto adjust=[&](float& v,double amount,double max=1){v=float(jlimit(0.,max,v+strength*amount));};
    reason="Offline  /  "+(g.tags.isEmpty()?Goals::styles()[style]:g.tags.trim())+"   /   "+String(int(references.size()))+(references.size()==1?" reference":" references");
    if(prompt.isNotEmpty()&&g.tags.isEmpty()&&!g.heavy&&!g.preserve&&!g.guitar&&!g.bass&&!g.kick&&!g.vocal)reason="No recognized instruction. Using measurements and profile.";
    if(intent.turn>1)reason+=" / revision "+String(intent.turn);
    if((intent.referenceTone||intent.referenceLevel)&&references.empty())reason+=" / no reference loaded";
    if(mastering){
      aim=explicitTarget?target:jlimit(-24.,-7.,.65*refLevel+.35*target+g.loud);
      if(refine&&!retarget&&g.loud==0)aim=input.lu;
      if(intent.referenceLevel&&!references.empty()&&!retarget)aim=jlimit(-24.,-7.,refLevel);
      if(intent.hold)aim=input.lu;
      if(!intent.hold&&!intent.referenceLevel&&!explicitTarget&&g.loud){
        // A level direction is relative to this mix, even when a louder reference is present.
        double relative=jlimit(-70.,-7.,input.lu+g.loud);
        aim=refine?relative:g.loud<0?jmin(aim,relative):jmax(aim,relative);
      }
      double excess=0,ring=resonance(input.plot,excess);
      if(input.tp>-.3)reason+=" / peak risk";
      if(input.audio.corr()<0)reason+=" / phase risk";
      if(crest<7)reason+=" / dense input";
      if(input.width<.025)reason+=" / mono source";
      if(input.range>12)reason+=" / wide dynamics";
      if(ring>0){
        reason+=" / narrow peak "+String(roundToInt(ring))+" Hz";
        int b=ring<3500?1:2;auto& node=s.eq.bands[b];
        if(!revision&&!s.eq.bypass&&!node.bypass&&node.db==0&&node.q==1&&node.hz==ChannelEQ{}.bands[b].hz&&tonal[b]<=0){
          node.hz=ring;node.q=3.2;tonal[b]=jlimit(-3.5,-.5,-.25*(excess-6));
        }
      }
      auto& c=s.crown;
      double bassEnergy=input.audio.share(0),airEnergy=input.audio.share(2);
      double stereoRoom=jlimit(0.,1.,(input.audio.corr()+.04)*1.5)*jlimit(0.,1.,(1-input.width)*1.8);
      if(intent.tight){
        g.bottom-=jlimit(.2,2.2,.35+(bassEnergy-targetBand[0])*6);
        adjust(c.duck[0],.35+2.6*bassEnergy,9);
        adjust(c.squeeze[0],.04+.25*bassEnergy);
      }
      if(intent.smooth){
        double sharp=jlimit(.1,1.,airEnergy*2+input.audio.edge()*.65+jmax(0.,excess-8)*.03);
        adjust(c.duck[ring>1200&&ring<3500?1:2],.7+sharp*3.,9);
        g.tilt-=.35*sharp;adjust(c.heat[2],-.15*sharp);
      }
      if(intent.compatible||g.space||intent.referenceTone||intent.tight){
        c.expand();
        if(intent.compatible)g.space=g.space>0?g.space*stereoRoom:g.space;
        adjust(c.air,(g.space+(refWidth-input.width)*.9)*stereoRoom+(input.audio.corr()<0?-.32:0),2);
        if(intent.compatible||intent.tight)adjust(c.image[0],-.5-.4*bassEnergy,2);
      }
      double pressure=preserve*jlimit(0.,1.,(crest-6)/5)*jlimit(0.,.6,.025*shortGap+(crest-refCrest)*.035+(input.contrast-variation)*.04+(crest-12)*.022+.025*jmax(0.,aim-input.lu));
      for(int i=0;i<3;i++){
        if(refine&&!intent.referenceTone&&!retarget)tonal[i]*=.12;
        if(intent.smooth&&i==2)tonal[i]=jlimit(-.4,.1,tonal[i]);
        if(!c.off[0]&&(pressure>.015||(intent.tight&&!i)||g.preserve)){
          auto& t=c.timing[i];double share=input.audio.share(i);
          auto blend=[&](float& v,double targetValue){v=float(v+strength*(targetValue-v));};
          blend(t.threshold,jlimit(-42.,-8.,input.audio.rms()+10*std::log10(jmax(.01,share))+crest*.6));
          blend(t.ratio,1.2+pressure*4+(!i&&intent.tight?.8:0));
          blend(t.attack,g.preserve?46.:jlimit(5.,38.,10+crest-i*3));
          blend(t.release,jlimit(45.,270.,85+share*170-20*g.punch));
        }
        edit(s.eq,i,(i==2?jlimit(-.4,.4,edgeGap):0)+tonal[i]+(i==0?g.bottom:i==1?.25*g.punch:g.tilt));
        adjust(c.squeeze[i],pressure*(.5+input.audio.share(i))*(i==0?.75:1.));
        adjust(c.image[i],i==0?-.55*input.width:jlimit(-.4,.4,(refWidth-input.width)*1.6+refPhase*.12+g.space+(input.audio.corr()<0?-.4:0)),2);
        adjust(c.heat[i],(g.drive+.025*jmax(0.,aim-input.lu))*(i==1?.8:.28));
        if(ring>0&&i==(ring<3500?1:2))adjust(c.duck[i],jmin(1.6,(excess-7)*.14),9);
        if(tonal[i]<-.8)adjust(c.duck[i],-.35*tonal[i],9);
      }
      if(!revision&&!c.off[0]&&!s.comp.v[Comp::On]&&pressure>.15&&crest>11){
        s.comp.suggest(input.audio.rms(),crest,input.audio.edge(),true);
        s.comp.v[Comp::Ratio]=1.45f;s.comp.v[Comp::Makeup]=0;s.comp.v[Comp::Mix]=float(45*strength);
        reason+=" / gentle peak control";
      }
      auto& lim=s.guard;
      // Bound estimated limiter work, including any existing limiter drive.
      double margin=g.preserve?2.:jlimit(1.,5.,(crest-5)*.55);
      if(!lim.enabled){reason+=" / limiter remains bypassed";return;}
      lim.threshold=jmin(lim.ceiling,lim.threshold);
      boostLimit=jlimit(-18.,18.,lim.input+lim.threshold-input.tp+margin);
      lim.input=float(jlimit(-18.,boostLimit,lim.input+strength*(aim-input.lu)));
      lim.release=float(jlimit(40.,320.,110.+45*g.punch+4*(crest-12)));
      reason+="  /  aim "+String(aim,1)+" LUFS   /   crest "+String(crest,1)+" dB   /   "+(g.preserve?"transient priority":"adaptive dynamics");
      return;
    }
    auto& model=classifier;if(model.examples.empty())model.learn(formats);trained=int(model.examples.size());
    int n=int(tracks.size());roles.resize(n);notes.resize(n);
    double power=0;int count=0;int pairs=0;
    for(int i=0;i<n;i++){
      auto& m=tracks[i];roles[i]=model.classify(s.lanes[i],m,notes[i]);
      if(m.rms()>-70&&s.lanes[i].kind!="bus"){power+=m.power/jmax(1.,2.*m.frames);count++;if(roles[i]==4)pairs++;}
    }
    double centre=jlimit(-32.,-16.,MixReading::db(std::sqrt(power/jmax(1,count))));
    // Keep one very hot stem from setting the level target for the entire band.
    std::vector<double> levels;
    for(int j=0;j<n;j++)if(tracks[j].rms()>-70&&s.lanes[j].kind!="bus")levels.push_back(tracks[j].rms());
    if(levels.size()>=4){
      std::sort(levels.begin(),levels.end());
      centre=.55*centre+.45*jlimit(-32.,-16.,levels[levels.size()/2]);
    }
    int guitar=0;
    for(int i=0;i<n;i++){
      auto& l=s.lanes[i];auto& m=tracks[i];auto& c=l.crown;int k=roles[i];
      if(k==4&&m.rms()>-70)guitar++;
      if(m.rms()<=-70||l.printed||l.gain<=-60||l.kind=="bus"||(only>=0&&only!=i)){notes[i]+="  /  unchanged";continue;}
      if(intent.keep(k)||(intent.focusOnly&&!intent.targets(k))){
        notes[i]+=" / protected";continue;
      }
      double transient=MixReading::db(m.peak)-m.rms();
      double bias=k==1?1+g.punch+(g.kick?1:0):k==2?.5+g.bottom:k==5?2+(g.vocal?1:0):k==6?-4:k==3?g.punch:k==4?-.7:0;
      double gain=jlimit(-8.,4.,jmin(-4.-MixReading::db(m.peak),(transient>18?.36:.62)*jlimit(-14.,9.,centre-m.rms())+bias+jmin(0.,-2-input.tp)));
      if(refine)gain*=.25;
      if(k==5&&g.vocal)gain+=.5;
      if(intent.targets(k)&&intent.level!=0){
        double need=jlimit(.7,3.,1.8+.09*(centre-m.rms())*intent.level);
        gain=need*intent.level;
      }
      if(k==2&&g.bass)gain+=.35;
      if(k==1&&g.kick)gain+=.5;
      gain=jlimit(-8.,4.,jmin(-3.-MixReading::db(m.peak),gain));
      l.gain=float(jlimit(-60.,12.,l.gain+strength*gain));
      auto& info=notes[i];info+="   /   "+String(m.rms(),1)+" RMS   "+String(transient,1)+" crest   r "+String(m.corr(),2);
      info+="   /   Gain "+String(strength*gain,1)+" dB";
      if(m.clips)info+="   /   "+String(m.clips)+" clipped samples";
      if(transient>16)info+="   /   high dynamics";
      double balance=2*m.left/jmax(m.power,1.e-16)-1;
      if(std::abs(balance)>.24){
        info+="   /   "+String(balance>0?"left":"right")+" heavy";
        if(std::abs(l.pan)<.05&&std::abs(balance)<.98&&!(k==4&&pairs>=2))
          l.pan=float(jlimit(-1.,1.,l.pan+strength*balance*.32));
      }
      if(i<int(spectra.size())){
        double rise=0,hz=resonance(spectra[i],rise);
        if(hz>0){
          info+="   /   narrow peak "+String(roundToInt(hz))+" Hz";
          int b=hz<3500?1:2;
          adjust(c.duck[b],jmin(2.,.14*(rise-7)),9);
          auto& node=l.eq.bands[b];
          if(!revision&&!l.eq.bypass&&!node.bypass&&node.db==0&&node.q==1&&k!=1&&k!=2){
            node.hz=hz;node.q=4;edit(l.eq,b,-jmin(2.,.15*(rise-7)));
          }
        }
      }
      bool targeted=g.vocal||g.guitar||g.bass||g.kick;
      bool applies=!targeted||(g.vocal&&k==5)||(g.guitar&&k==4)||(g.bass&&k==2)||(g.kick&&k==1);
      if(intent.tight&&(k==1||k==2)){
        double weight=m.share(0);
        adjust(c.duck[0],weight*(k==2?2.8:.8),9);
        if(k==1)edit(l.eq,1,.4+.65*(1-m.edge()));
        else edit(l.eq,0,-weight*1.4);
        info+="   /   shared low-end control";
      }
      if(intent.targets(k)&&(k==3||k==7||k==1)&&g.punch>0){
        edit(l.eq,2,g.punch*jlimit(.3,1.5,1.5-m.edge()));
        if(l.comp.v[Comp::On])l.comp.set(Comp::Attack,float(l.comp.v[Comp::Attack]+strength*10*g.punch));
      }
      if(intent.referenceTone&&k!=1&&k!=2)edit(l.eq,0,tonal[0]*m.share(0));
      if(intent.referenceTone)edit(l.eq,1,tonal[1]*m.share(1));
      if(applies&&g.ambience!=0){
        if(g.ambience==-1)c.room=0;
        else adjust(c.room,g.ambience*(1.-.4*jlimit(0.,1.,m.edge())),.5);
      }else if(!revision&&!targeted&&!c.room&&(k==5||k==3)&&m.corr()>.8&&transient>8){
        adjust(c.room,(k==5?.075:.045)*m.corr()*(g.heavy?.65:1.),.5);
      }
      if(c.room>0)info+="   /   room "+String(100*c.room,1)+"%";
      if(m.corr()<-.2){adjust(c.image[0],-.45,2);info+="   /   mono risk";}
      if(k==4&&pairs>=2&&std::abs(l.pan)<.1)l.pan=float((guitar%2?-1:1)*jlimit(0.,.95,(g.heavy?.82:.48)+g.space)*strength);
      if(k==1||k==2)adjust(c.image[0],-.6,2);
      if(k==1||k==3){edit(l.eq,1,g.punch*1.4);if(!g.preserve)adjust(c.squeeze[0],jmax(0.,g.punch)*.12);}
      if(applies)edit(l.eq,2,g.tilt+tonal[2]*.55);
      if(k==2||k==1)edit(l.eq,0,g.bottom+tonal[0]*.6);
      if(applies&&g.space!=0&&m.corr()>.15)adjust(c.image[1],g.space,2);
      if(applies&&g.drive!=0)adjust(c.heat[1],g.drive*(k==4||k==5?.75:.3));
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
        if(b<0){
          if(j>=i||k==1||k==5||roles[j]==2||(k==4&&roles[j]==4))continue;
          double common=.35;
          for(int h=0;h<3;h++){
            double share=jmin(m.share(h),tracks[j].share(h));
            if(share>common){common=share;b=h;}
          }
          if(b<0)continue;
        }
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
        double overlap=(intent.tight&&k==2&&roles[j]==1?1.4:1.)*coincident*std::sqrt(m.share(b)*tracks[j].share(b))*jlimit(.1,1.,1+(m.rms()-tracks[j].rms())/25);
        if(overlap>worst){worst=overlap;band=b;other=j;}
      }
      if(other>=0){
        double priority=(k==2&&roles[other]==1)||(k==4&&roles[other]==5)?1.25:1.;
        double depth=jmin(1.25,priority*worst);
        edit(l.eq,band,-depth*(g.heavy?2.65:1.85));adjust(c.duck[band],depth*(g.heavy?4:3),9);
        info+="   /   "+String(band==2?"High":band?"Mid":"Low")+" overlap "+String(roundToInt(worst*100))+"% with "+s.lanes[other].name;
      }
    }
  }
};
