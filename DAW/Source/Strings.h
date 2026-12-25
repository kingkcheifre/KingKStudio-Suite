#pragma once
// Included inside namespace kks. Immutable sample data shared by all players.
struct StringBank {
  struct Region {
    int lo,hi,root,minVel,maxVel;
    double rate;
    AudioBuffer<float> pcm;
    int articulation=0,stringNo=0,direction=0,style=0,pickup=0,release=0,take=0;
  };
  std::vector<Region> regions;
  int missing=0;bool hasRelease=false;
  StringBank(bool bass,File manifest={}){
    auto dir=manifest!=File()?manifest.getParentDirectory():File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Strings").getChildFile(bass?"Bass":"Guitar");
#ifdef CROWN_EXTERNAL
    if(manifest==File()){
      auto local=File::getSpecialLocation(File::currentApplicationFile).getParentDirectory();
      for(int i=0;i<5;i++,local=local.getParentDirectory()){
        auto folder=local.getChildFile("Strings").getChildFile(bass?"Bass":"Guitar");
        if(!folder.isDirectory())folder=local.getChildFile("KingKStudio DAW/Strings").getChildFile(bass?"Bass":"Guitar");
        if(folder.getChildFile("regions.txt").existsAsFile()){dir=folder;break;}
      }
    }
#endif
    if(manifest!=File()&&manifest.getSize()>1024*1024){missing=1;return;}
    WavAudioFormat wav;
    if(manifest==File())manifest=dir.getChildFile("regions.txt");
    int64 frames=0;
    for(auto line:StringArray::fromLines(manifest.loadFileAsString())){
      if(line.trim().isEmpty()||line.trimStart().startsWith("#"))continue;
      ++missing;
      auto cols=StringArray::fromTokens(line,"|","");
      if(cols.size()<6||cols.size()>13)continue;
      if(File::isAbsolutePath(cols[5]))continue;
      auto f=dir.getChildFile(cols[5]);
      if(!f.isAChildOf(dir))continue;
      std::unique_ptr<AudioFormatReader> reader(wav.createReaderFor(f.createInputStream().release(),true));
      if(!reader||reader->lengthInSamples<4||reader->lengthInSamples>8000000)continue;
      Region r{cols[0].getIntValue(),cols[1].getIntValue(),cols[2].getIntValue(),cols[3].getIntValue(),cols[4].getIntValue(),reader->sampleRate,{}};
      if(r.lo<0||r.hi>127||r.lo>r.hi||r.root<0||r.root>127||r.minVel<1||r.maxVel>127||r.maxVel<r.minVel||reader->sampleRate<8000||reader->sampleRate>384000)continue;
      if(cols.size()>6)r.articulation=cols[6].getIntValue();
      if(cols.size()>7)r.stringNo=cols[7].getIntValue();
      if(cols.size()>8)r.direction=cols[8].getIntValue();
      if(cols.size()>9)r.style=cols[9].getIntValue();
      if(cols.size()>10)r.pickup=cols[10].getIntValue();
      if(cols.size()>11)r.release=cols[11].getIntValue();
      if(cols.size()>12)r.take=cols[12].getIntValue();
      if(!isPositiveAndBelow(r.style,5)||!isPositiveAndBelow(r.pickup,17)||!isPositiveAndBelow(r.release,2)||!isPositiveAndBelow(r.take,1025))continue;
      if(!isPositiveAndBelow(r.articulation,20)||!isPositiveAndBelow(r.stringNo,9)||!isPositiveAndBelow(r.direction,3))continue;
      frames+=reader->lengthInSamples;if(frames>96000000)break;
      r.pcm.setSize(1,int(reader->lengthInSamples));
      if(reader->read(&r.pcm,0,r.pcm.getNumSamples(),0,true,false)){hasRelease|=r.release!=0;regions.push_back(std::move(r));--missing;}
    }
    std::stable_sort(regions.begin(),regions.end(),[](const Region& a,const Region& b){return a.take<b.take;});
  }
  static const StringBank& get(bool bass){
    if(bass){static const StringBank low(true);return low;}
    static const StringBank high(false);return high;
  }
};
#include "Performance.h"
#include "CrownStage.h"
struct Strings {
  Performance perf;
  bool bass;
  double low[2]{};
  unsigned seed=12345,strokeIndex=0;
  int variation(int depth){
    seed=1664525u*seed+1013904223u;
    return int((seed>>8)%unsigned(2*depth+1))-depth;
  }
  int tuned(int row)const{return perf.pitch(row,rows,drop,bass);}
  int lowest()const{int k=127;for(int i=0;i<rows;i++)k=jmin(k,tuned(i));return k;}
  const StringBank& bank;
  bool doubled,automatic;
  struct Voice {
    const StringBank::Region* region=nullptr;
    unsigned pulse=0,noise=0;double initial=0;
    int note=0,art=0,side=0,row=-1;
    double pos=0,age=0,gain=0,lp=0;int wait=0;bool up=false;
    bool released=false,held=false,finger=false,choked=false,modeledSlap=false;
    double slapVelocity=0,contact1=0,contact2=0,previous1=0,previous2=0;
    int impacts=0;
    const StringBank::Region* tail=nullptr;
  };
  std::array<Voice,64> voices{},tails{};
  int preferred=0,attackStyle=1,pickup=0;
  void releaseNote(Voice& v){
    if(!v.region||v.released)return;
    v.released=true;v.held=false;
    if(v.tail&&v.age>0){
      auto& t=tails[&v-voices.data()];t={};t.region=v.tail;t.side=v.side;
      t.note=v.note;t.gain=v.gain;t.art=4;t.released=true;
    }
  }
  unsigned next=0,rr[128][20][2]{};
  int edges[4]{25,50,75,100};
  int fretSpan=0,velocityCurve=0,nextArt=-1,previousRow=-1;
  double bpm=120,elapsed=1;
  bool previousUp=false;
  int stroke=0;int lag=6,rightTone=-1,rightPick=-1;int mode=-1,pickMode=0,artDefault=0,tone=0;double cab[2]{},bassCut[2]{};
  double bend=0,noteBend[128]{};int bendKey=-1;
  int wheelRange=2,rpnMSB=127,rpnLSB=127;
  bool sustain=false;
  int rows=6,drop=0,position=0,strum=0,hint=-1,hintNote=-1;
  static int openPitch(int row,int n,int lower){
    constexpr int standard[]={64,59,55,50,45,40,35,30};
    return (n<=5?43-row*5:standard[row])-(row==n-1?lower:0);
  }
  int stringFor(int key,bool legato=false){
    int best=-1,cost=10000;
    for(int i=0;i<rows;++i){
      int fret=key-tuned(i);
      if(fret<0||fret>24)continue;
      int score=std::abs(fret-position)-(i+1==preferred?24:0);
      bool occupied=false,wide=false;
      for(auto& v:voices){
        if(!v.region||v.released||v.row<0||v.row>=rows||v.note==key)continue;
        if(v.row==i){
          if(fretSpan&&!legato)occupied=true;
          score+=legato&&fretSpan?-32:32;
          if(!fretSpan)break;
        }else if(fretSpan&&fret>0){
          int other=v.note-tuned(v.row);
          if(other>0&&std::abs(fret-other)>fretSpan)wide=true;
        }
      }
      if(occupied||wide)continue;
      if(hintNote==key&&hint==i){hint=-1;return i;}
      if(score<cost){cost=score;best=i;}
    }
    return best;
  }
  Strings(int p,const StringBank* custom=nullptr):bass(p==-4),bank(custom?*custom:StringBank::get(p==-4)),doubled(p==-5),automatic(p!=-4){rows=p==-4?4:6;}
  void panic(){voices={};tails={};next=0;stroke=0;mode=-1;nextArt=previousRow=-1;elapsed=1;previousUp=false;cab[0]=cab[1]=bassCut[0]=bassCut[1]=0;sustain=false;bend=0;bendKey=-1;std::fill_n(noteBend,128,0.);for(auto& x:rr)for(auto& y:x)y[0]=y[1]=0;seed=12345;strokeIndex=0;low[0]=low[1]=0;}
  void event(const MidiMessage& m,int limit,double sensitivity){
    if(m.isAllNotesOff()||m.isAllSoundOff()){panic();return;}
    if(m.getChannel()==16&&m.isControllerOfType(116)){bendKey=m.getControllerValue();return;}
    if(m.isPitchWheel()&&m.getChannel()==16&&bendKey>=0){noteBend[bendKey]=24.*(m.getPitchWheelValue()-8192)/8192.;bendKey=-1;return;}
    if(m.isPitchWheel()){bend=wheelRange*(m.getPitchWheelValue()-8192)/8192.;return;}
    if(m.isController()&&m.getChannel()==1){
      if(m.getControllerNumber()==101)rpnMSB=m.getControllerValue();
      if(m.getControllerNumber()==100)rpnLSB=m.getControllerValue();
      if(m.getControllerNumber()==6&&rpnMSB==0&&rpnLSB==0)wheelRange=jlimit(1,24,m.getControllerValue());
    }
    if(m.isControllerOfType(117)&&m.getControllerValue()<=19){nextArt=m.getControllerValue();return;}
    if(m.isControllerOfType(119)){stroke=jlimit(0,2,m.getControllerValue());return;}
    if(m.isControllerOfType(118)){mode=jlimit(0,19,m.getControllerValue());return;}
    if(m.isControllerOfType(64)){
      sustain=m.getControllerValue()>=64;
      if(!sustain)for(auto& v:voices)if(v.held)releaseNote(v);
      return;
    }
    if(!m.isNoteOnOrOff())return;
    int key=m.getNoteNumber(),vel=m.getVelocity();
    if(key>=12&&key<=21&&key<lowest()){if(m.isNoteOn())mode=key-12;return;}
    if(m.isNoteOff()){
      for(auto& v:voices)if(v.region&&v.note==key){if(!sustain)releaseNote(v);else if(!v.released)v.held=true;}
      return;
    }
    auto once=stroke;stroke=0;
    int art=nextArt>=0?nextArt:m.getChannel()>1?m.getChannel()-1:(mode>=0?mode:artDefault);
    nextArt=-1;
    if(!art)art=!automatic?4:vel<=edges[0]?1:vel<=edges[1]?2:vel<=edges[2]?3:vel<=edges[3]?4:5;
    const int row=stringFor(key,art==10||art==11);
    if(fretSpan&&row<0)return;
    bool fast=previousRow>=0&&elapsed<=30./jlimit(30.,300.,bpm);
    bool economyUp=fast&&(row==previousRow?!previousUp:row>previousRow);
    if(!fretSpan&&(art==10||art==11))for(auto& prev:voices)
      if(prev.region&&std::abs(prev.note-key)<=7&&((art==10&&prev.note<key)||(art==11&&prev.note>key)))prev.released=true;
    vel=jlimit(1,127,vel+variation(perf.values[Performance::velocityJitter]));
    auto& counter=rr[key][art][vel>92];
    const auto strokeNumber=strokeIndex++;
    for(int side=0;side<=(int)doubled;side++){
      auto& v=voices[next++%unsigned(jlimit(1,32,limit)*(doubled?2:1))];

      int pick=side&&rightPick>=0?rightPick:pickMode;
      if(art==14)pick=1;if(art==15)pick=2;if(once)pick=once;
      const bool up=pick==3?(side?!economyUp:economyUp):pick==2||(pick==0&&(strokeNumber+side)%2);
      auto choose=[&](bool tail,int take)->const StringBank::Region*{
      const StringBank::Region* matches[64];unsigned count=0;int best=10000;
      for(auto& r:bank.regions){
        if(r.release!=int(tail)||(r.style&&r.style!=attackStyle)||(r.pickup&&r.pickup!=(tail?v.region->pickup:pickup)&&(tail||pickup))||
           (attackStyle>=3&&r.style!=attackStyle&&!(bass&&attackStyle==3&&!r.style))||(tail&&take&&r.take&&r.take!=take))continue;
        if(vel<r.minVel||vel>r.maxVel||(r.articulation&&r.articulation!=art)||
           (r.direction&&r.direction!=(up?2:1))||(r.stringNo&&r.stringNo!=row+1))continue;
        bool within=key>=r.lo&&key<=r.hi;
        if(!within&&(key<jmin(22,lowest())||key>96||r.articulation||r.direction||r.stringNo||tail||r.style||r.pickup))continue;
        int score=(r.style?0:8)+(pickup?(r.pickup==pickup?0:16):r.pickup*16)+(tail&&r.take!=take?32:0)+(within?0:500+std::abs(key-r.root))+(r.articulation?0:4)+(r.stringNo?0:2)+(r.direction?0:1);
        if(score<best){best=score;count=0;}
        if(score==best&&count<64)matches[count++]=&r;
      }
      return count?matches[(counter+(side?1+2*(counter%2):0))%count]:nullptr;
      };
      auto* selected=choose(false,0);if(!selected)continue;
      if(!side){
        previousRow=row;previousUp=up;elapsed=0;
        if(fretSpan)for(auto& old:voices)if(old.region&&!old.released&&old.row==row){
          old.released=true;old.held=false;old.choked=true;
        }
      }
      v={};v.region=selected;v.note=key;
      if(bank.hasRelease)v.tail=choose(true,selected->take);
      v.finger=attackStyle==2&&!selected->style;
      v.modeledSlap=bass&&attackStyle==3&&!selected->style;
      v.slapVelocity=vel/127.;
      v.art=v.region->articulation?4:art;v.side=side;v.row=row;
      if(!v.region->articulation&&(art==10||art==11))v.pos=jmin(rint(v.region->rate*.018),v.region->pcm.getNumSamples()*.05);
      v.up=up&&!v.region->direction;v.wait=side&&lag?lag+int((counter*7+key)%5)-2:0;
      v.wait=jmax(0,v.wait+variation(perf.values[Performance::timeJitter])+perf.values[Performance::timeJitter]);
      v.noise=seed;
      if(strum&&row>=0)v.wait+=strum*(pick==2?row:rows-1-row);
      v.initial=v.gain=(v.region->articulation?1.:art==5?1.28:art==7?.82:1.)*(1.-sensitivity*(1.-(velocityCurve==1?vel/127.:velocityCurve==2?std::pow(vel/127.,2.):std::sqrt(vel/127.))));
    }
    ++counter;
  }
  void render(float* buf,int len,double sr,const double* params,double mod){
    elapsed=jmin(2.,elapsed+len/sr);
    std::fill_n(buf,2*len,0.f);
    for(auto* group:{&voices,&tails})for(auto& v:*group)if(v.region){
      auto& r=*v.region;auto* p=r.pcm.getReadPointer(0);
      double step=r.rate/sr*std::exp2((v.note-r.root+mod+bend+noteBend[v.note]+(v.art==13?12.:0.))/12.);
      double decay=v.art==1?.058:v.art==2?.115:v.art==3?.23:v.art==6?.023:params[3]*.001;
      if(v.art==16||v.art==17)decay=.065;
      if(v.art<=3||v.art==16||v.art==17)decay*=std::exp2((50-perf.values[Performance::palm])*.025);
      auto interval=[&]{return 60./jlimit(30.,300.,bpm)*(v.art==16&&v.pulse%3==0?.5:v.art==17?.5:.25);};
      const bool repeat=v.art==8||v.art==16||v.art==17;
      double fade=std::exp(-1./(sr*decay)),rel=std::exp(-6./(sr*(v.choked?3.:params[5])*.001));
      double coeff=1.-std::exp(-6.283185*(v.art==1?1200:v.art==2?2100:v.art==3?3500:v.art==6?750:v.art==10||v.art==11?3800:v.art==13?1900:v.finger?1650:18000)/sr);
      // Fret contact excites two damped body modes. The second impact models
      // the string rebounding against the fret after the thumb strike.
      const double r1=v.modeledSlap?std::exp(-1./(.0045*sr)):0;
      const double r2=v.modeledSlap?std::exp(-1./(.0022*sr)):0;
      const double c1=v.modeledSlap?2*r1*std::cos(6.283185*(1250.+v.note*8.)/sr):0;
      const double c2=v.modeledSlap?2*r2*std::cos(6.283185*(2650.+v.note*12.)/sr):0;
      if(v.wait>0){v.age=-v.wait*.001;v.wait=0;}
      for(int j=0;j<len;j++){
        if(v.age<0){if(v.released){v.region=nullptr;break;}v.age+=1./sr;continue;}
        if(repeat&&v.age>=interval()&&!v.released){v.pos=0;v.age-=interval();++v.pulse;v.gain=v.initial;}
        int ix=int(v.pos);
        if(repeat&&!v.released&&ix+1>=r.pcm.getNumSamples()){v.age+=1./sr;continue;}
        if(ix+1>=r.pcm.getNumSamples()||(v.gain<.00001&&(!repeat||v.released))){v.region=nullptr;break;}
        double raw=p[ix]+(p[ix+1]-p[ix])*(v.pos-ix);
        if(v.modeledSlap){
          const double force=std::max(0.,v.slapVelocity-.18);
          if(v.impacts==0&&v.age>=.0007){v.contact1+=force*.038;v.contact2+=force*.021;v.impacts=1;}
          if(v.impacts==1&&v.age>=.0024-.0007*v.slapVelocity){v.contact1-=force*.016;v.contact2+=force*.013;v.impacts=2;}
          raw+=v.contact1+v.contact2;
          double n1=c1*v.contact1-r1*r1*v.previous1,n2=c2*v.contact2-r2*r2*v.previous2;
          v.previous1=v.contact1;v.previous2=v.contact2;v.contact1=n1;v.contact2=n2;
        }
        if(v.art==18||v.art==19){
          v.noise=1664525u*v.noise+1013904223u;
          double t=v.age*(v.art==18?3.:12.);
          raw=(.17*(double(v.noise)/2147483648.-1.)+.06*std::sin(7000.*v.age*(1.+t)))*std::exp(-4.*t);
        }
        v.lp+=coeff*(raw-v.lp);
        auto a=(v.up?.85*v.lp+.15*raw:v.lp)*jmin(1.,v.age/jmax(v.finger?.009:.00015,.001*params[2]))*v.gain*(v.up?.91:1.)*(1.-(1.-params[4]*.01)*jmin(1.,v.age/decay));
        a*=1.+(perf.values[Performance::attack]-50)*.014*std::exp(-70.*v.age);
        if(repeat&&!v.released)a*=jlimit(0.,1.,(interval()-v.age)*500.);
        if(doubled)buf[v.side*len+j]+=float(a);
        else{buf[j]+=float(a);buf[len+j]+=float(a);}
        v.age+=1./sr;v.pos+=step*(v.art==12?1.+.017*std::sin(35.*v.age)*jmin(1.,v.age*7.):v.art==9?std::exp2(-.25*jmax(0.,1.-v.age/.095)):1.);
        if(v.released)v.gain*=rel;
        else if(v.art<=3||v.art==6||v.art==16||v.art==17)v.gain*=fade;
      }
    }
    for(int c=0;c<2;c++){
      if(int hz=perf.values[Performance::lowCut]){
        const double k=1.-std::exp(-6.283185*hz/sr);
        for(int j=0;j<len;j++){auto& x=buf[c*len+j];low[c]+=k*(x-low[c]);x-=float(low[c]);}
      }
      int style=c&&doubled&&rightTone>=0?rightTone:tone;if(!style)continue;
      const double drive[]={1,1.65,5,18,3.4},cut[]={0,7600,5200,3900,2900};
      const double a=1-std::exp(-6.283185*cut[style]/sr),b=1-std::exp(-6.283185*(style==4?28.:style==3?105.:64.)/sr);
      for(int j=0;j<len;j++){
        auto& x=buf[c*len+j];bassCut[c]+=b*(x-bassCut[c]);
        double y=std::tanh((x-bassCut[c])*drive[style])/std::sqrt(drive[style]);
        cab[c]+=a*(y-cab[c]);x=float(cab[c]);
      }
    }
  }
};
