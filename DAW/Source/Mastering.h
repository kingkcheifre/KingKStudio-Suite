// K-weighted stereo energy in 100 ms hops. Integrated gates use 400 ms
// overlapping blocks; short-term uses the last 30 hops.

#include "Loudness.h"
#include "Production.h"
struct MasterPass:Export {
  Song proposed;
  File reference;
  int style=0;
  double intensity=.7,target=-14,width=1,match=0;
  bool ready=false;
  MasterPass(const Song& s,int rate,bool deferred=false):Export(s,File(),false,rate,32,0,deferred),proposed(s){}
  virtual void observe(int){}
  std::function<Song(const Song&)> insertPlan;
  int insertStem=-1;
  bool insertSolo=false;
  bool cacheStereo=false;
  bool nativeChanged=false;
  std::shared_ptr<AnalysisAudio> renders;
  double renderMs=0,meterMs=0;
  Buffer beforeOutput;
  bool checkOutput=false;
  float progressStart=-1,progressSpan=.5f;
  bool measure(const Song& proposedMix,Loudness& stats,int pass){
    std::unique_ptr<Song> applied;
    if(insertPlan){
      applied=std::make_unique<Song>(insertPlan(proposedMix));
      graph.channels[insertStem]->lane.rack=applied->lanes[insertStem].rack;
      graph.timing();
    }
    const Song& mix=applied?*applied:proposedMix;
    graph.reset=true;graph.comp=mix.comp;graph.crown=mix.crown;
    for(size_t i=0;i<mix.lanes.size();i++){
      auto& c=*graph.channels[i];c.meter={};auto& t=c.lane;auto& s=mix.lanes[i];
      if(nativeChanged&&t.rack!=s.rack){t.rack=s.rack;c.links.clear();MixGraph::linkParameters(c);}
      t.gain=s.gain;t.pan=s.pan;t.eq=s.eq;t.compression=s.compression;t.comp=s.comp;t.crown=s.crown;c.room.prepare(sr,t.crown.room);
    }
    if(nativeChanged)graph.timing();
    graph.masterEQ=mix.eq;graph.width=mix.width;graph.glue=mix.glue;
    if(graph.masterSpace)for(auto& slot:graph.masterSpace->lane.rack->slots){
      if(slot->plugin)slot->plugin->reset();
      else if(!slot->bypass){result="Relink the missing master insert before analysis.";return false;}
    }
    for(auto& c:graph.channels)for(auto& slot:c->lane.rack->slots){
      if(slot->plugin)slot->plugin->reset();
      else if(!slot->bypass){result="Missing plug-in. Relink before analysis.";return false;}
    }
    graph.setupGuard(mix,sr);
    ImperialMaster limiter;limiter.setup(insertPlan&&insertSolo?GuardSettings{}:mix.finalGuard(),sr);
    int delay=graph.pdc-(insertSolo?graph.masterDelay:0)+limiter.delay;
    const bool sampled=renders&&!renders->spans.empty();
    int64 total=int64(std::round(mix.end()*sr))+delay;
    if(sampled){
      total=0;
      for(auto& s:renders->spans)total+=s.frames+s.warm+delay;
    }
    // Only the gain and final limiter change on the correction pass. Keep the actual
    // stereo output of B, including all earlier inserts, before those two operations.
    bool replay=!nativeChanged&&checkOutput&&beforeOutput.getNumSamples()==total;
    bool retain=!nativeChanged&&pass==1&&!checkOutput&&renders&&!insertPlan&&graph.guardIndex<0&&total<=int64(48000)*100;
    if(retain)beforeOutput.setSize(2,int(total));
    graph.offline=renders&&!insertPlan&&!replay&&!nativeChanged?renders.get():nullptr;
    struct DetachCache{MixGraph& g;~DetachCache(){g.offline=nullptr;}} detach{graph};
    if(graph.offline)graph.offline->begin(graph,total,cacheStereo);
    Buffer b(2,512);
    int64 base=0;
    auto section=[&](AnalysisAudio::Span span){
      if(threadShouldExit())return false;
      if(sampled){
        graph.reset=true;graph.chase=true;limiter.clear();
        if(!replay){
          if(graph.masterSpace)for(auto& fx:graph.masterSpace->lane.rack->slots)if(fx->plugin)fx->plugin->reset();
          if(!graph.offline||!graph.offline->stereo.read)for(size_t ci=0;ci<graph.channels.size();ci++){
            auto& c=graph.channels[ci];
            if(graph.offline&&(graph.offline->source[ci].read||graph.offline->output[ci].read))continue;
            if(c->player)c->player->panic();
            for(auto& fx:c->lane.rack->slots)if(fx->plugin)fx->plugin->reset();
          }
        }
      }
      int64 size=span.frames+span.warm+delay;
      for(int64 local=0;local<size;local+=512){
      int64 i=base+local;
      if(threadShouldExit())return false;
      int n=int(jmin<int64>(512,size-local));
      if(graph.offline)graph.offline->offset=int(i);
      auto clock=Time::getMillisecondCounterHiRes();
      if(replay)for(int c=0;c<2;c++)b.copyFrom(c,0,beforeOutput,c,int(i),n);
      else{
        graph.render(b,double(span.start+local)/sr,sr,mix.bpm,n,true,-1,nullptr,nullptr,false,insertSolo?insertStem:-1);
        if(retain)for(int c=0;c<2;c++)beforeOutput.copyFrom(c,int(i),b,c,0,n);
      }
      auto mid=Time::getMillisecondCounterHiRes();renderMs+=mid-clock;
      if(graph.measure)observe(n);
      if(!insertSolo)b.applyGain(0,n,Decibels::decibelsToGain(mix.master,-60.f));
      for(int j=0;j<n;j++)limiter.tick(b.getWritePointer(0)[j],b.getWritePointer(1)[j]);
      int skip=int(jlimit<int64>(0,n,delay+span.warm-local));
      if(skip<n){Buffer portion(b.getArrayOfWritePointers(),2,skip,n-skip);stats.add(portion,n-skip);}
      meterMs+=Time::getMillisecondCounterHiRes()-mid;
      if((local&8191)==0)progress.store(jmax(progress.load(),(progressStart<0?pass*.5f:progressStart)+progressSpan*float(double(i)/total)));
    }
      base+=size;return true;
    };
    if(sampled){for(auto span:renders->spans)if(!section(span))return false;}
    else if(!section({0,total-delay,0}))return false;
    if(graph.offline)graph.offline->finish();
    stats.finish();return true;
  }
  void run()override{
    result="Analysis cancelled";
    if(graph.missing){result="Relink missing media before analysis.";return;}
    Loudness a(sr),b(sr);
    if(!measure(song,a,0))return;
    if(a.integrated<-70){result="No measurable program audio.";return;}
    String ref;
    double balances[][3]={{.26,.59,.15},{.23,.58,.19},{.20,.64,.16},{.38,.47,.15}};
    auto desired=balances[style];
    if(reference!=File()){
      std::unique_ptr<AudioFormatReader> reader(lib.formats.createReaderFor(reference));
      if(!reader||reader->sampleRate<8000){result="Reference file could not be decoded.";return;}
      Loudness track(reader->sampleRate);Buffer chunk(2,4096);
      for(int64 i=0;i<reader->lengthInSamples;i+=4096){
        if(threadShouldExit())return;
        int n=int(jmin<int64>(4096,reader->lengthInSamples-i));
        if(!reader->read(&chunk,0,n,i,true,true)){result="Reference read failed.";return;}
        if(reader->numChannels==1)chunk.copyFrom(1,0,chunk,0,0,n);
        track.add(chunk,n);
      }
      track.finish();if(track.integrated<-70){result="Silent reference.";return;}
      ref="Reference   "+track.summary();
      for(int i=0;i<3;i++)desired[i]=track.spectrum.share(i);
    }
    if(intensity>0){
      for(int i=0;i<3;i++){
        auto& band=proposed.eq.bands[i];
        if(!band.bypass&&!proposed.eq.bypass)band.db=jlimit(-18.,18.,band.db+intensity*jlimit(-3.,3.,10.*(desired[i]-a.spectrum.share(i))));
      }
      proposed.width=float(song.width+(width-song.width)*intensity);
      proposed.glue=jlimit(0.f,1.f,song.glue+float(intensity*jlimit(0.,.65,(a.dbtp()-a.integrated-(style==1?9.:12.))*.04)));
      auto& g=proposed.guard;g.enabled=true;g.ceiling=jmin(-1.f,g.ceiling);g.threshold=jmin(g.threshold,g.ceiling);
      g.input=jlimit(-18.f,18.f,g.input+float((target-a.integrated)*intensity));
    }
    if(!measure(proposed,b,1))return;
    match=a.integrated-b.integrated;
    result="Original   "+a.summary()+"Preview   "+b.summary()+ref+"Target "+String(target,1)+" LUFS   /   width "+String(proposed.width*100,0)+"%   /   dynamics "+String(proposed.glue*100,0)+"%\nLevel matching is for preview only.";
    ready=true;
  }
};
#include "ProductionPass.h"
