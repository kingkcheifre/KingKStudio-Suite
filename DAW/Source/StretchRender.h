#pragma once
// Render pitch-preserving time changes off the audio callback. The resulting
// buffer is immutable and is shared by live playback and offline rendering.
struct StretchRender {
  static std::shared_ptr<Lane> make(const Lane& src,const TempoMap& clock,
                                    const std::vector<Envelope>& curves,bool pitchEnabled,bool highQuality=true) {
    if(!src.data||src.rate<=0||src.length()<=0)return {};
    const auto a=src.edit.bypass?ClipParams{}:src.edit;
    const double stride=src.ratio(),rate=src.rate;
    const double start=clock.realAt(src.start),end=clock.realAt(src.start+src.length());
    const double frames=(end-start)*rate;
    if(!std::isfinite(frames)||frames<1||frames>double(std::numeric_limits<int>::max()-8192))return {};
    int count=int(std::ceil(frames)),channels=jmin(2,src.data->getNumChannels());
    if(channels<1)return {};
    auto result=std::make_shared<Lane>(src);
    auto audio=std::make_shared<Buffer>(channels,count);
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    if(highQuality)stretch.presetDefault(channels,float(rate),false);
    else stretch.presetCheaper(channels,float(rate),false);
    const int outDelay=stretch.outputLatency();
    auto mapped=[&](double t){return (clock.nominalAt(start+t)-src.start)*stride*rate;};
    double initialRate=jmax(.01,(mapped(.001)-mapped(0))/(.001*rate));
    int seek=stretch.outputSeekLength(float(initialRate));
    Buffer input(channels,jmax(seek,8192));
    auto fill=[&](int64 offset,int n){
      if(n>input.getNumSamples())input.setSize(channels,n,false,false,true);
      const double head=src.cutHead,tail=src.cutTail;
      double begin=jmax(0.,src.offset-(src.reverse?tail:head)*stride);
      double last=jmin(double(src.data->getNumSamples()),(begin+(src.length()+head+tail)*stride)*rate);
      double first=src.reverse?last-1-head*stride*rate:src.offset*rate;
      for(int c=0;c<channels;c++){
        auto* dst=input.getWritePointer(c);auto* data=src.data->getReadPointer(c);
        for(int i=0;i<n;i++){
          double x=first+(src.reverse?-1.:1.)*double(offset+i);
          dst[i]=x>=0&&x<src.data->getNumSamples()?data[int(x)]:0;
        }
      }
    };
    auto pitchAt=[&](double t){
      double semitones=a.pitch,shift=0;
      if(pitchEnabled)for(auto& e:curves)if(e.kind==6&&!e.mute&&t>=e.start&&t<e.start+e.duration)
        shift=(e.value(t)-.5)*48;
      return float((a.rateStretch?12*std::log2(stride):12*std::log2(jmax(.01,a.speed)))+semitones+shift);
    };
    stretch.setTransposeSemitones(pitchAt(start));
    fill(0,seek);stretch.outputSeek(input.getArrayOfReadPointers(),seek);
    int64 inputAt=seek;
    const double ahead=double(outDelay)/rate,origin=mapped(ahead);
    for(int at=0;at<count;){
      int n=jmin(512,count-at);
      double t=double(at+n/2)/rate;
      stretch.setTransposeSemitones(pitchAt(start+t+ahead));
      int64 next=seek+int64(std::llround(mapped(double(at+n)/rate+ahead)-origin));
      int take=int(jmax<int64>(0,next-inputAt));
      fill(inputAt,take);
      float* output[2]={audio->getWritePointer(0,at),channels>1?audio->getWritePointer(1,at):nullptr};
      stretch.process(input.getArrayOfReadPointers(),take,output,n);
      inputAt=next;at+=n;
    }
    result->data=audio;result->rate=rate;result->start=start;result->trim=end-start;
    result->offset=result->cutHead=result->cutTail=0;result->reverse=false;
    result->edit=a;result->edit.speed=result->edit.stretch=1;result->edit.pitch=0;
    result->edit.rateStretch=false;result->edit.bypass=false;
    return result;
  }
};
