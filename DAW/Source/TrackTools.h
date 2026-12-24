// Freeze files contain pre-fader audio with 24.08 dB storage headroom.
// Source audio, instrument, automation and insert state stay in the original lane.
void trackPrint(int i,bool freeze,bool range,bool consolidate=false){
  if(job||recording()||song.end()<=0||!isPositiveAndBelow(i,int(song.lanes.size())))return;
  auto& l=song.lanes[i];
  if(freeze&&l.printed){remember();l.printed.reset();l.printPath=File();changed();message="Live processing restored";return;}
  if(freeze&&l.rack->split){message="Freeze individual returns or render the multi-output source";return;}
  if(range&&song.outPoint<=song.inPoint){message="Select a timeline region first";return;}
  auto copy=song;
  copy.master=freeze?-24.0824f:0;
  if(freeze){
    auto& track=copy.lanes[i];track.mute=false;track.pan=track.ramp=0;track.gain=-24.0824f;
    for(auto& t:copy.lanes)t.solo=false;
    std::erase_if(copy.envelopes,[&](auto& a){return a.rack==l.rack->id&&a.kind<2;});
  }
  silenceNow();engine.play(false);engine.suspend();closeEditors();
  auto folder=sub(freeze?"Freeze":"Renders").getChildFile(Uuid().toString());
    ProductionPlan plan;plan.enabled=true;plan.master=false;
  plan.sources.push_back({i,"00 Stereo mix",{}});
  job=std::make_unique<Export>(copy,folder,false,roundToInt(engine.sr),32,0.,false,&plan);
  job->printFile=folder.getChildFile("00 Stereo mix.wav");
  job->one=i;job->cache=freeze;job->consolidated=consolidate;
  if(range){job->begin=song.inPoint;job->finish=song.outPoint;}
  startRender();
}
void printDone(){
  auto& task=*job;int i=task.one;Lane audio;audio.file=task.printFile;
  if(task.progress.load()==1&&audio.file.existsAsFile()&&lib.read(audio)&&task.peak<=1&&isPositiveAndBelow(i,int(song.lanes.size()))&&song.lanes[i].rack->id==task.song.lanes[i].rack->id){
    remember();
    if(task.cache){
      auto& l=song.lanes[i];l.printPath=audio.file;l.printed=audio.data;l.printRate=audio.rate;message="Frozen   /   "+l.name;
    }else{
      audio.start=task.begin;audio.mute=true;audio.name=song.lanes[i].name+(task.consolidated?" (consolidated)":" (render)");audio.playlistRow=song.nextRow();
      song.lanes.push_back(std::move(audio));message="Rendered to a new muted lane";
    }
    changed();
  }else message=task.peak>1?"Overload. Reduce levels before rendering. Original kept.":task.result;
  job.reset();engine.graph.prepare(engine.sr);engine.graph.reset=true;engine.resume();setup(false);sync();
}
void detectHits(int i){
  auto& l=song.lanes[i];if(!l.data)return;
  int hop=jmax(1,roundToInt(l.rate*.005));double avg=0,last=-1;int count=0;
  auto first=jlimit(0,l.data->getNumSamples(),roundToInt(l.offset*l.rate));
  auto end=jmin(double(l.data->getNumSamples()),first+l.length()*l.rate*l.ratio());
  for(int j=first;j+hop<=end;j+=hop){
    double value=l.data->getMagnitude(j,hop),t=(j-first)/l.rate/l.ratio();
    if(value>jmax(.015,avg*2.5)&&t-last>.055){
      if(!count)remember();last=t;
      song.markers.push_back(l.start+(l.reverse?l.length()-t:t));if(++count>=2048)break;
    }
    avg+=.16*(value-avg);
  }
  if(count)changed();message=String(count)+" transient markers";
}
void alignment(int i){
  auto& l=song.lanes[i];auto id=l.rack->id;
  auto w=new AlertWindow("Phase alignment",l.name+"   /   Delay the earlier channel to line up microphones.",MessageBoxIconType::NoIcon);
  w->addTextEditor("samples",String(l.alignSamples),"Delay in samples (0 to 8192)");
  w->addComboBox("phase",{"Normal","Invert polarity"},"Polarity");w->getComboBoxComponent("phase")->setSelectedId(l.crown.flip?2:1);
  w->addButton("Apply",1);w->addButton("Cancel",0);
  w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<Desk>(this),w,id](int cmd){
    if(!s||!cmd||!s->number(id))return;
    auto& t=s->song.lanes[s->number(id)-1];s->remember();
    t.alignSamples=jlimit(0,8192,w->getTextEditorContents("samples").getIntValue());t.crown.flip=w->getComboBoxComponent("phase")->getSelectedId()==2;s->changed();
  }),true);
}
