// Pure transformations for the Piano Roll tool preview. Each output is copied
// from the original note, retaining expression, channel and articulation data.
struct PianoToolSettings {
  enum Mode { quantize, randomize, arpeggiate, legato, chop };
  Mode mode=quantize;
  double grid=.25,strength=1,velocity=0,timing=0,pitch=0,duration=0;
  double gate=1,gap=0,overlap=0;
  int direction=0,octaves=1,subdivisions=2,seed=1;
};

inline Array<ValueTree> transformPianoNotes(const Array<ValueTree>& original,const PianoToolSettings& s){
  Array<ValueTree> result;
  Random random(s.seed);
  Array<ValueTree> sorted=original;
  std::sort(sorted.begin(),sorted.end(),[](const ValueTree& a,const ValueTree& b){
    double x=a["beat"],y=b["beat"];
    return x==y?int(a["pitch"])<int(b["pitch"]):x<y;
  });
  if(s.mode==PianoToolSettings::arpeggiate){
    double rate=jmax(.001,s.grid);
    for(int first=0;first<sorted.size();){
      int last=first+1;double start=sorted[first]["beat"],end=start+double(sorted[first]["length"]);
      while(last<sorted.size()&&std::abs(double(sorted[last]["beat"])-start)<1.e-6){
        end=jmax(end,start+double(sorted[last]["length"]));++last;
      }
      struct Tone {ValueTree source;int pitch;};
      std::vector<Tone> tones;
      for(int oct=0;oct<jlimit(1,5,s.octaves);++oct)
        for(int j=first;j<last;++j){
          int pitch=int(sorted[j]["pitch"])+12*oct;
          if(pitch<=127)tones.push_back({sorted[j],pitch});
        }
      int count=int(std::ceil((end-start)/rate-1.e-7));
      if(count<0||count>65536-result.size())return {};
      for(int j=0;j<count&&!tones.empty();++j){
        int k=j%int(tones.size());
        if(s.direction==1)k=int(tones.size())-1-k;
        if(s.direction==2&&tones.size()>1){
          int period=2*int(tones.size())-2;k=j%period;
          if(k>=int(tones.size()))k=period-k;
        }
        auto note=tones[k].source.createCopy();double at=start+j*rate;
        note.setProperty("beat",at,nullptr);note.setProperty("pitch",tones[k].pitch,nullptr);
        note.setProperty("length",jmax(.001,jmin(rate*jlimit(.01,1.,s.gate),end-at)),nullptr);
        result.add(note);
      }
      first=last;
    }
    return result;
  }
  for(int i=0;i<sorted.size();++i){
    auto source=sorted[i];
    double beat=source["beat"],length=source["length"];
    int pitch=source["pitch"],velocity=source["velocity"];
    auto emit=[&](double at,double duration,int key,int vel){
      auto note=source.createCopy();
      note.setProperty("beat",jmax(0.,at),nullptr);
      note.setProperty("length",jmax(.001,duration),nullptr);
      note.setProperty("pitch",jlimit(0,127,key),nullptr);
      note.setProperty("velocity",jlimit(1,127,vel),nullptr);
      result.add(note);
    };
    switch(s.mode){
      case PianoToolSettings::quantize:{
        double grid=jmax(.001,s.grid);
        emit(beat+(std::round(beat/grid)*grid-beat)*jlimit(0.,1.,s.strength),length,pitch,velocity);break;
      }
      case PianoToolSettings::randomize:{
        auto variation=[&](){return random.nextDouble()*2.-1.;};
        double t=variation()*s.timing,d=variation()*s.duration;
        int p=roundToInt(variation()*s.pitch),v=roundToInt(variation()*s.velocity);
        emit(beat+t,length*(1+d),pitch+p,velocity+v);break;
      }
      case PianoToolSettings::legato:{
        double end=beat+length;
        for(int j=i+1;j<sorted.size();++j){
          double next=sorted[j]["beat"];
          if(next>beat+.000001){end=next-s.gap+s.overlap;break;}
        }
        emit(beat,jmax(.001,end-beat),pitch,velocity);break;
      }
      case PianoToolSettings::chop:{
        int count=jlimit(1,64,s.subdivisions);
        double part=length/count;
        for(int j=0;j<count;++j)emit(beat+j*part,part*jlimit(.01,1.,s.gate),pitch,velocity);
        break;
      }
      case PianoToolSettings::arpeggiate:{
        int count=jlimit(1,256,int(std::ceil(length/jmax(.001,s.grid))));
        for(int j=0;j<count;++j){
          int octave=(j%jmax(1,s.octaves));
          if(s.direction==1)octave=jmax(1,s.octaves)-1-octave;
          if(s.direction==2){int period=jmax(1,2*s.octaves-2);octave=j%period;if(octave>=s.octaves)octave=period-octave;}
          double offset=j*s.grid;
          emit(beat+offset,jmin(s.grid*jlimit(.01,1.,s.gate),length-offset),pitch+12*octave,velocity);
        }
        break;
      }
    }
  }
  return result;
}
