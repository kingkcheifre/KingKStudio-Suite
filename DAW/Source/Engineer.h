struct Dynamics {
  float envelope=0;
  void process(Buffer& b,int n,double sr,float amount,bool reset){
    if(reset||amount<=0)envelope=0;
    if(amount<=0)return;
    float attack=float(1-std::exp(-1./(.004*sr))),release=float(1-std::exp(-1./(.13*sr)));
    auto l=b.getWritePointer(0),r=b.getWritePointer(1);
    for(int j=0;j<n;j++){
      float p=jmax(std::abs(l[j]),std::abs(r[j]));
      envelope+=(p-envelope)*(p>envelope?attack:release);
      if(envelope>.126f){
        float gain=std::pow(.126f/envelope,.75f*amount);
        l[j]*=gain;r[j]*=gain;
      }
    }
  }
};
struct Engineer {
  static String recommend(Song& mix,const std::vector<MixReading>& readings,int genre,double intensity){
    int count=jmin(int(mix.lanes.size()),int(readings.size()));
    double target=-18.-10*std::log10(jmax(1,count));
    int active=0;
    for(auto& x:readings)if(x.rms()>-65)++active;
    target=-18.-10*std::log10(jmax(1,active));
    String report;
    for(int i=0;i<count;i++){
      auto& l=mix.lanes[i];auto& m=readings[i];
      if(m.rms()<=-65)continue;
      auto name=l.name.toLowerCase();
      if(l.sound.id>=0&&l.sound.id<patchCount)name+=" "+String(patches[l.sound.id].name).toLowerCase();
      for(auto& slot:l.rack->slots)if(slot->desc.isInstrument)name+=" "+slot->desc.name.toLowerCase();
      bool voice=name.contains("vox")||name.contains("voc")||name.contains("lead");
      bool bass=name.contains("bass")||name.contains("kick")||name.contains("808");
      bool guitar=name.contains("guitar");
      double bias=voice?(genre==2?3:1.5):bass?(genre==3?2:0):guitar&&genre==1?1:-1;
      double gain=jlimit(-12.,5.,jmin(-4.-MixReading::db(m.peak),target+bias-m.rms()))*intensity;
      int mask=-1,other=-1;double worst=.35;
      for(int j=0;j<count;j++)if(i!=j&&readings[j].rms()>-65&&std::abs(readings[j].rms()-m.rms())<12){
        if(mix.lanes[j].bus==l.rack->id||l.bus==mix.lanes[j].rack->id)continue;
        for(int k=0;k<3;k++){
          double overlap=jmin(m.share(k),readings[j].share(k));
          if(overlap>worst){worst=overlap;mask=k;other=j;}
        }
      }
      report<<String(i+1)<<"  "<<l.name<<"   peak "<<String(MixReading::db(m.peak),1)<<"   RMS "<<String(m.rms(),1)<<" dBFS   clips "<<String(m.clips)<<"\n";
      report<<"Low / mid / high   ";
      for(int k=0;k<3;k++)report<<String(100*m.share(k),0)<<"%  ";
      if(mask>=0)report<<"  possible masking with "<<mix.lanes[other].name;
      if(l.kind=="bus"||l.gain<=-60){report<<"   (manual)\n";continue;}
      l.gain=jlimit(-60.f,6.f,l.gain+float(gain));
      double balance=m.left/m.power-.5;
      double pan=(voice||bass)?-l.pan:(guitar||other>=0)?(other>=0&&other<i?.22:-.22)-balance:0;
      l.pan=jlimit(-1.f,1.f,l.pan+float(intensity*pan));
      double crest=MixReading::db(m.peak)-m.rms();
      l.compression=jlimit(0.f,1.f,l.compression+float(intensity*jlimit(0.,.7,(crest-(genre==1?9.:12.))*.045)));
      report<<"\nGain "<<String(l.gain,1)<<" dB   pan "<<String(l.pan,2)<<"   compression "<<String(100*l.compression,0)<<"%";
      if(mask>=0&&!l.eq.bypass&&!l.eq.bands[mask].bypass&&!(bass&&mask==0)&&!(voice&&mask==1)){
        auto& band=l.eq.bands[mask];
        band.db=jmax(-18.,band.db-intensity*worst*(genre==1?3.:2.));
        report<<"   EQ "<<String(band.hz,0)<<" Hz "<<String(band.db,1)<<" dB";
      }
      report<<"\n\n";
    }
    return report;
  }
};
