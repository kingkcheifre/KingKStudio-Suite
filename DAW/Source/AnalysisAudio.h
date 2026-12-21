// Attached exclusively to isolated offline graphs. A missing entry always renders normally.
struct AnalysisAudio {
  struct Stream {
    Buffer samples;
    String key;
    bool valid=false,read=false,capture=false;
    void begin(int channels,int64 frames,const String& signature,int64& remaining){
      int64 bytes=frames*channels*4;
      read=valid&&key==signature&&samples.getNumChannels()==channels&&samples.getNumSamples()==frames;
      capture=false;
      if(read)return;
      valid=false;
      if(frames>INT_MAX||bytes>remaining)return;
      samples.setSize(channels,int(frames));remaining-=bytes;capture=true;key=signature;
    }
    bool fetch(Buffer& dst,int at,int n)const{
      if(!read)return false;
      for(int c=0;c<samples.getNumChannels();c++)dst.copyFrom(c,0,samples,c,at,n);
      return true;
    }
    void write(const Buffer& src,int at,int n){
      if(capture)for(int c=0;c<samples.getNumChannels();c++)samples.copyFrom(c,at,src,c,0,n);
    }
    void finish(){if(capture)valid=true;capture=false;}
  };
  struct Stem:Stream{
    MixReading reading;
    TonePlot spectrum;
    std::vector<float> probes;
    int64 measuredFrames=-1;
    bool reuseStats=false;
  };
  std::vector<Stream> source;
  std::vector<Stem> output;
  int64 length=0;
  Stream stereo;
  // Absolute source positions; only the rendered windows occupy cache space.
  struct Span { int64 start=0,frames=0;int warm=0; };
  std::vector<Span> spans;
  int offset=0,hits=0;
  bool useStereo=false;
  static String controls(const Lane& l){
    XmlElement x("Mix");MixPoint{l.gain,l.pan,l.compression,l.eq,l.comp,l.crown}.save(x);
    return x.toString(XmlElement::TextFormat().singleLine());
  }
  void begin(auto& graph,int64 frames,bool mastering){
    // Limit the session footprint, including old entries on a cache miss.
    int64 budget=jlimit<int64>(64,768,SystemStats::getMemorySizeInMegabytes()/24)*1024*1024;
    length=frames;source.resize(graph.channels.size());output.resize(graph.channels.size());
    useStereo=mastering&&graph.guardIndex<0&&graph.studioIndex==int(graph.masterSpace?graph.masterSpace->lane.rack->slots.size():0);
    stereo.read=stereo.capture=false;
    if(useStereo){stereo.begin(2,frames,"sum",budget);if(stereo.read)++hits;}
    if(useStereo&&(stereo.capture||stereo.read)){
      source.clear();output.clear();length=frames;source.resize(graph.channels.size());output.resize(graph.channels.size());return;
    }
    std::vector<bool> incoming(source.size()),dirty(source.size());
    for(auto& ch:graph.channels)for(int dest:{ch->bus,ch->send})if(dest>=0)incoming[dest]=true;
    auto reserve=[&](Stream& s,int channels,String key){
      if(s.samples.getNumChannels())budget+=int64(s.samples.getNumSamples())*s.samples.getNumChannels()*4;
      s.begin(channels,frames,key,budget);
      if(!s.capture&&!s.read)s.samples.setSize(0,0);
      if(s.read){budget-=int64(s.samples.getNumSamples())*s.samples.getNumChannels()*4;++hits;}
    };
    auto debit=[&](Stream& s){
      budget-=int64(s.samples.getNumSamples())*s.samples.getNumChannels()*4;s.read=s.capture=false;
    };
    for(auto& s:source)debit(s);
    for(auto& s:output)debit(s);
    for(int i:graph.order){
      auto& ch=*graph.channels[i];
      if(!incoming[i]&&ch.key<0&&ch.parent<0&&!ch.lane.printed&&(ch.player||!ch.lane.rack->slots.empty()||(!spans.empty()&&ch.lane.data)))
        reserve(source[i],ch.work.getNumChannels(),"source");
    }
    for(int i:graph.order){
      auto& ch=*graph.channels[i];auto& s=output[i];
      if(ch.key>=0&&dirty[ch.key])dirty[i]=true;
      if(ch.parent>=0&&dirty[ch.parent])dirty[i]=true;
      if(ch.kitSource>=0)dirty[i]=true; // regenerate return from the live kit pass
      auto key=controls(ch.lane);
      if(dirty[i]||key!=s.key)s.valid=false;
      // Multi-output parents must supply every return even when the stereo pair is silent.
      if(ch.work.getNumChannels()==2)reserve(s,2,key);
      dirty[i]=!s.read;
      if(!s.read)s.measuredFrames=-1;
      s.reuseStats=s.read&&graph.measure&&s.measuredFrames==frames;
      if(dirty[i])for(int dest:{ch.bus,ch.send})if(dest>=0)dirty[dest]=true;
    }
  }
  void finish(){
    stereo.finish();for(auto& s:source)s.finish();for(auto& s:output)s.finish();
  }
};