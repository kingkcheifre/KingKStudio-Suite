namespace kks {
inline int royalCheck(){
  auto log=root().getChildFile("Royal39.txt");log.replaceWithText("");int failures=0;
  auto check=[&](bool ok,String label){if(!ok)++failures;log.appendText(String(ok?"PASS ":"FAIL ")+label+"\n");};
  constexpr int sr=44100,n=512;
  MidiBuffer midi;
  for(int k=0;k<RoyalFX::total;++k){
    Slot slot;slot.desc=RoyalFX::describe(k);String name=slot.desc.name;
    bool loaded=slot.load(sr);check(loaded,name+" host load");if(!loaded)continue;
    auto* p=dynamic_cast<RoyalFX*>(slot.plugin.get());check(p!=nullptr,name+" native type");if(!p)continue;
    check(p->getNumPrograms()==3&&p->getProgramName(1).isNotEmpty(),name+" preset navigation");
    p->setCurrentProgram(1);MemoryBlock preset;p->getStateInformation(preset);
    p->setCurrentProgram(2);p->setStateInformation(preset.getData(),int(preset.getSize()));
    check(p->getCurrentProgram()==1,name+" preset recall");
    auto set=[&](int i,float v){auto* q=p->p[i];q->setValueNotifyingHost(q->convertTo0to1(v));};
    if(k==RoyalFX::tiara)set(1,6);
    if(k==RoyalFX::sceptre)set(0,18);
    if(k==RoyalFX::gate){set(0,-14);set(1,-60);}
    if(k==RoyalFX::regalia){set(2,-42);set(3,18);}
    if(k==RoyalFX::monarch){set(3,100);set(4,0);}
    if(k==RoyalFX::majesty)set(0,-9);
    if(k==RoyalFX::sovereign){set(0,100);set(4,1);}
    if(k==RoyalFX::imperial)set(0,12);
    MemoryBlock state;p->getStateInformation(state);
    auto before=p->val(0);set(0,p->specs[k][0].lo);p->setStateInformation(state.getData(),int(state.getSize()));
    check(std::abs(before-p->val(0))<.02f,name+" state restoration");
    check(p->getLatencySamples()==(k==RoyalFX::imperial?int(sr*.010):k==RoyalFX::monarch?int(sr*.025):0),name+" latency");
    p->reset();Buffer b(2,n);double diff=0,power=0;bool finite=true;
    for(int block=0;block<100;++block){
      Buffer original(2,n);
      for(int i=0;i<n;++i){double t=double(block*n+i)/sr;
        for(int c=0;c<2;++c){float x=float(.12*std::sin(6.283185307*450*t)+.04*std::sin(6.283185307*7000*t+c));
          b.setSample(c,i,x);original.setSample(c,i,x);}}
      p->processBlock(b,midi);
      for(int c=0;c<2;++c)for(int i=0;i<n;++i){float x=b.getSample(c,i);finite&=std::isfinite(x);power+=x*x;
        int delay=p->getLatencySamples();if(!delay)diff+=std::abs(x-original.getSample(c,i));
        else if(block>3)diff+=std::abs(x-float(.12*std::sin(6.283185307*450*(double(block*n+i-delay)/sr))+.04*std::sin(6.283185307*7000*(double(block*n+i-delay)/sr)+c)));}
    }
    check(finite&&power>1.e-7&&diff>1.,name+" signal change "+String(diff,2));
    if(k==RoyalFX::imperial){
      for(int block=0;block<50;++block){
        for(int i=0;i<n;++i)for(int c=0;c<2;++c)
          b.setSample(c,i,float(.12*std::sin(6.283185307*450*(double(block*n+i)/sr))));
        p->processBlock(b,midi);
      }
      check(p->lufs.load()>-70&&p->lufs.load()<0,name+" gated loudness "+String(p->lufs.load(),1));
      check(p->truePeakDb.load()<=p->val(1)+.5f,name+" output true peak "+String(p->truePeakDb.load(),2));
    }
    auto* bypass=p->getBypassParameter();bypass->setValueNotifyingHost(1);p->reset();
    float err=0;int delay=p->getLatencySamples();
    for(int block=0;block<5;++block){b.clear();if(!block)b.setSample(0,0,.5f);p->processBlock(b,midi);
      for(int i=0;i<n;++i){float expected=block*n+i==delay?.5f:0;err=jmax(err,std::abs(b.getSample(0,i)-expected));}}
    check(err<1.e-5f,name+" latency-aligned bypass");bypass->setValueNotifyingHost(0);
    {std::unique_ptr<AudioProcessorEditor> ed(p->createEditorIfNeeded());check(ed&&ed->getWidth()>=520,name+" editor");}
    Rack rack;rack.slots.push_back(std::make_shared<Slot>());auto& src=rack.slots.back();src->desc=slot.desc;
    src->state=state;XmlElement xml("Rack");rack.serialize(xml);Rack copy;copy.restore(xml);
    bool restored=copy.slots.size()==1&&copy.slots[0]->load(sr);
    check(restored&&dynamic_cast<RoyalFX*>(copy.slots[0]->plugin.get()),name+" rack recall");
  }
  {
    Lane l;l.rate=44100;l.data=std::make_shared<Buffer>(1,44100);
    ValueTree c("Channel");c.setProperty("sampleEdited",true,nullptr);
    c.setProperty("sampleStart",.25,nullptr);c.setProperty("sampleEnd",1.,nullptr);
    c.setProperty("sampleStretch",2.,nullptr);c.setProperty("sampleLfo",.5,nullptr);
    c.setProperty("sampleLfoDestination",1,nullptr);c.setProperty("sampleDeclick",2,nullptr);c.setProperty("sampleRateStretch",true,nullptr);
    applyBeatSample(c,l);
    check(std::abs(l.trim-1.5)<1.e-6&&l.fadeIn==.005&&l.edit.autoPan==.5&&l.edit.trem==0&&l.edit.rateStretch,
          "sample stretch, declick and LFO routing");
  }
  log.appendText("Failures: "+String(failures)+"\n");return failures;
}
}
