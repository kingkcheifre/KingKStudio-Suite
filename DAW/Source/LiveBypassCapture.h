#pragma once
// Explicit diagnostic mode only. The callback copies into preallocated memory.
// Files are written after the audio device has stopped.
struct LiveBypassCapture {
  std::unique_ptr<Buffer> audio;
  File folder;
  double rate=0;
  int frames=0;
  struct Marker {int frame,channel;bool bypass;};
  std::vector<Marker> markers;
  void start(const File& dir,double sr){
    if(!dir.isDirectory()||!dir.getFullPathName().startsWithIgnoreCase("C:\\")||sr<=0)return;
    folder=dir.getNonexistentChildFile("FX-live-check","",false);
    if(folder.createDirectory().failed())return;
    rate=sr;audio=std::make_unique<Buffer>(2,roundToInt(sr*90));frames=0;
  }
  void mark(int channel,bool bypass){
    if(audio)markers.push_back({frames,channel,bypass});
  }
  void push(float* const* out,int count,int n,bool playing){
    if(!audio||!playing||count<1||!out[0])return;
    int take=jmin(n,audio->getNumSamples()-frames);
    if(take<=0)return;
    audio->copyFrom(0,frames,out[0],take);
    audio->copyFrom(1,frames,count>1&&out[1]?out[1]:out[0],take);
    frames+=take;
  }
  void finish(){
    if(!audio||frames<=0)return;
    auto stream=folder.getChildFile("output.wav").createOutputStream();
    if(stream){
      std::unique_ptr<AudioFormatWriter> writer(WavAudioFormat().createWriterFor(stream.get(),rate,2,24,{},0));
      if(writer){stream.release();writer->writeFromAudioSampleBuffer(*audio,0,frames);}
    }
    String log="rate,frame,channel,bypass\n";
    for(auto& m:markers)log+=String(rate,0)+","+String(m.frame)+","+String(m.channel)+","+String(int(m.bypass))+"\n";
    folder.getChildFile("markers.csv").replaceWithText(log);
  }
};
