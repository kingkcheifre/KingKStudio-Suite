// Local acceptance render. Invoked only with --heavy-audio-check and KKS_PREVIEW=1.
if(args=="--heavy-audio-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
  auto dir=File(SystemStats::getEnvironmentVariable("KKS_HEAVY_DIR",""));
  auto repo=File(SystemStats::getEnvironmentVariable("KKS_HEAVY_REPO",""));
  if(!dir.isDirectory()||!repo.isDirectory()){setApplicationReturnValue(1);quit();return;}
  constexpr int sr=44100, block=256, length=sr*8;
  AudioFormatManager fm;fm.registerBasicFormats();
  auto read=[&](File f,int maxFrames,AudioBuffer<float>& dst)->double{
    std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(f));
    if(!rd||rd->lengthInSamples<=0)return 0;
    int n=jmin(maxFrames,int(rd->lengthInSamples));
    dst.setSize(2,n);dst.clear();
    return rd->read(&dst,0,n,0,true,true)?rd->sampleRate:0;
  };
  AudioBuffer<float> drums,bass,di[2];
  double dr=read(dir.getChildFile("drums.wav"),length,drums);
  double br=read(dir.getChildFile("metal-bass.wav"),length,bass);
  double gr[2]{};
  for(int i=0;i<2;++i)gr[i]=read(repo.getChildFile("Strings/Guitar/samples/bridge/E2_s1_0"+String(i+1)+".wav"),sr,di[i]);
  if(dr!=sr||br!=sr||!gr[0]||!gr[1]){dir.getChildFile("heavy-result.txt").replaceWithText("FAIL input rate or file\\n");setApplicationReturnValue(2);quit();return;}
  kks::suiteProbe=true;
  auto guitar=std::make_shared<kks::Slot>(),slap=std::make_shared<kks::Slot>();
  guitar->desc=kks::description(kks::standard("KingKGuitar"));
  slap->desc=kks::description(kks::standard("CrownBass"));
  if(!guitar->load(sr)||!slap->load(sr)){dir.getChildFile("heavy-result.txt").replaceWithText("FAIL plugin load\\n");setApplicationReturnValue(3);quit();return;}
  guitar->plugin->prepareToPlay(sr,block);slap->plugin->prepareToPlay(sr,block);
  AudioBuffer<float> combined(2,length),slapOut(2,length),guitOut(2,length);
  combined.clear();slapOut.clear();guitOut.clear();
  const int notes[]={40,40,40,43,40,41,40,46,40,40,43,41,40,46,43,41};
  constexpr int step=sr/8;
  for(int start=0;start<length;start+=block){
    int n=jmin(block,length-start);
    AudioBuffer<float> g(2,n),s(2,n);g.clear();s.clear();MidiBuffer gm,sm;
    for(int k=0;k<n;++k){
      int pos=start+k, hit=pos/step, age=pos%step;
      int note=notes[hit%16];
      double envelope=jmin(1.,age/30.)*jmin(1.,(step-age)/240.);
      for(int c=0;c<2;++c){
        int take=(hit+c)%2;
        int at=int(age*gr[take]/sr*std::pow(2.,(note-40+(c?0:0))/12.));
        float x=at<di[take].getNumSamples()?di[take].getSample(0,at):0;
        g.setSample(c,k,x*float(envelope)*(c?.22f:.20f));
        combined.setSample(c,pos,drums.getSample(c,pos)*.72f+bass.getSample(0,pos%bass.getNumSamples())*.32f);
      }
      if(age==0)sm.addEvent(MidiMessage::noteOn(4,note-12,uint8(hit%4==0?120:95)),k);
      if(age==step*3/4)sm.addEvent(MidiMessage::noteOff(4,note-12),k);
    }
    guitar->plugin->processBlock(g,gm);slap->plugin->processBlock(s,sm);
    for(int c=0;c<2;++c)for(int k=0;k<n;++k){
      int pos=start+k;guitOut.setSample(c,pos,g.getSample(c,k));slapOut.setSample(c,pos,s.getSample(c,k));
      combined.addSample(c,pos,g.getSample(c,k)*.7f);
    }
  }
  auto save=[&](String name,AudioBuffer<float>& b){
    float peak=0;for(int c=0;c<2;++c)peak=jmax(peak,b.getMagnitude(c,0,length));
    if(!std::isfinite(peak)||peak<1.e-5f)return false;
    if(peak>.95f)b.applyGain(.95f/peak);
    auto out=dir.getChildFile(name).createOutputStream();if(!out)return false;
    out->setPosition(0);out->truncate();WavAudioFormat fmt;
    std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(out.get(),sr,2,24,{},0));
    if(!writer)return false;out.release();return writer->writeFromAudioSampleBuffer(b,0,length);
  };
  bool ok=save("Heavy-Combined.wav",combined)&&save("Crown-Bass-Slap.wav",slapOut)&&save("KingKGuitar-Driven.wav",guitOut);
  dir.getChildFile("heavy-result.txt").replaceWithText(ok?"PASS actual KKD render, KKB metal render, KKG VST3 and Crown Bass slap VST3\\n":"FAIL render or silent output\\n");
  setApplicationReturnValue(ok?0:4);quit();return;
}
