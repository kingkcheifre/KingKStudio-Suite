if(args=="--phase2-a"&&SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"){
  using namespace kks;
  int failures=0;
  auto log=kks::root().getChildFile("Performance.txt");log.getParentDirectory().createDirectory();log.replaceWithText("");
  auto check=[&](bool ok,String name){if(!ok)++failures;log.appendText(String(ok?"PASS ":"FAIL ")+name+"\n");};
  for(int program:{-3,-4,-5}){
    Strings v(program);bool bass=program==-4;
    for(int size=0;size<3;++size){
      v.rows=(bass?4:6)+size;v.perf.values[v.rows-1]=-2;
      int low=v.lowest();check(v.stringFor(low)==v.rows-1,"lowest "+String(program)+" "+String(size));v.perf={};
    }
    for(int art=1;art<=19;++art){
      v.panic();v.artDefault=art;v.perf.preset(art%6);v.event(MidiMessage::noteOn(1,bass?35:47,(uint8)104),24,1.);
      float buf[256];double cfg[]={0,0,2,1400,85,240};double energy=0,right=0,difference=0;
      for(int i=0;i<160;i++){v.render(buf,128,44100,cfg,0);for(int j=0;j<128;j++){energy+=buf[j]*buf[j];right+=buf[128+j]*buf[128+j];difference+=std::abs(buf[j]-buf[j+128]);}}
      check(energy>0&&std::isfinite(energy)&&right>0&&(!v.doubled||difference>0)&&
        ((art!=16&&art!=17&&art!=8)||v.voices[0].pulse>0),"render "+String(program)+" art "+String(art));
    }
    v.panic();v.perf={};v.artDefault=4;v.strum=5;
    for(int note:{40,45,50})v.event(MidiMessage::noteOn(1,note,(uint8)70),24,1.);
    check(v.voices[0].row!=v.voices[v.doubled?2:1].row,"voicing");
  }
  Strings rr(-3);rr.artDefault=4;
  for(int vel:{70,70,112})rr.event(MidiMessage::noteOn(1,36,(uint8)vel),24,1.);
  check(rr.voices[0].region&&rr.voices[0].region!=rr.voices[1].region&&rr.voices[2].region&&rr.voices[2].region->minVel>70,"velocity and round robin");
  check(rr.voices[1].up&&!rr.voices[0].up,"alternate strokes");
  rr.event(MidiMessage::pitchWheel(1,12288),24,1.);check(rr.bend==1,"bend");
  auto& first=rr.voices[0];
  check((Luthier::light(rr,first)>>23)==133,"visual pitch wheel +1");
  rr.event(MidiMessage::controllerEvent(1,64,127),24,1.);
  rr.event(MidiMessage::noteOff(1,36),24,1.);
  check(first.held&&!first.released&&(Luthier::light(rr,first)&255)==37,"visual sustain");
  rr.event(MidiMessage::controllerEvent(1,64,0),24,1.);
  check(first.released,"visual pedal release");
  for(int technique:{1,2,3,9,13}){
    Strings player(-3);player.artDefault=technique;
    player.event(MidiMessage::noteOn(1,47,(uint8)90),24,1.);
    float samples[256];double params[]={0,0,2,1400,85,240};
    for(int j=0;j<8;j++)player.render(samples,128,44100,params,0);
    int state=Luthier::light(player,player.voices[0]);
    check(((state>>8)&31)==technique&&((state>>13)&1023)>0,"visual articulation and age "+String(technique));
  }
  Performance x,y;x.preset(4);x.values[1]=-3;XmlElement xml("Test");x.save(xml);y.read(xml);
  check(y.values==x.values,"custom state");
  setApplicationReturnValue(failures);quit();return;
}
