static int checkMetalPerformance(Processor& p,const juce::File& root,const juce::File& out){
  using namespace juce;
  AudioFormatManager formats;formats.registerBasicFormats();
  const char* notes[]={"E.wav","G.wav","A.wav","C.wav"};
  std::vector<std::vector<float>> clips;
  for(auto name:notes){
    std::unique_ptr<AudioFormatReader> r(formats.createReaderFor(root.getChildFile(name)));
    if(!r||r->sampleRate!=44100||r->lengthInSamples<12000)return 1;
    AudioBuffer<float> b(1,12000);if(!r->read(&b,0,12000,0,true,false))return 2;
    clips.emplace_back(b.getReadPointer(0),b.getReadPointer(0)+12000);
  }
  constexpr int rate=44100, length=rate*4;
  std::vector<float> source(length,0);
  constexpr int pitches[]={0,0,0,0,1,0,2,0,0,0,3,1,0,0,2,1};
  for(int beat=0;beat<16;++beat){
    int start=beat*rate/4, count=jmin(rate/4,length-start);
    float velocity=beat%4==0?1.f:beat%2?.72f:.87f;
    for(int n=0;n<count;++n){float fade=jmin(1.f,float(n)/32.f)*jmin(1.f,float(count-n)/480.f);
      source[start+n]+=clips[pitches[beat]][n]*velocity*fade*.65f;}
  }
  auto render=[&](int preset){
    p.bassPreset(preset);p.prepareToPlay(rate,256);MidiBuffer midi;AudioBuffer<float> b(2,256);
    std::vector<float> result(length);
    for(int start=0;start<length;start+=256){int n=jmin(256,length-start);b.setSize(2,n,false,false,true);
      for(int c=0;c<2;++c)for(int k=0;k<n;++k)b.setSample(c,k,source[start+k]);
      p.processBlock(b,midi);std::copy_n(b.getReadPointer(0),n,result.data()+start);
    }return result;
  };
  auto clean=render(0),metal=render(2);double diff=0,energy=0;float peak=0;
  for(int i=0;i<length;++i){if(!std::isfinite(metal[i]))return 3;
    diff+=double(metal[i]-clean[i])*(metal[i]-clean[i]);energy+=double(metal[i])*metal[i];peak=jmax(peak,std::abs(metal[i]));}
  printf("Recorded bass phrase: peak %.5f RMS %.5f difference %.5f\n",peak,std::sqrt(energy/length),std::sqrt(diff/length));
  if(peak>1||energy/length<1.e-5||diff/length<1.e-5)return 4;
  if(out!=File()){
    auto stream=out.createOutputStream();if(!stream)return 5;
    WavAudioFormat fmt;std::unique_ptr<AudioFormatWriter> w(fmt.createWriterFor(stream.get(),rate,1,24,{},0));
    if(!w)return 6;stream.release();AudioBuffer<float> b(1,length);b.copyFrom(0,0,metal.data(),length);
    if(!w->writeFromAudioSampleBuffer(b,0,length))return 7;
  }
  return 0;
}
