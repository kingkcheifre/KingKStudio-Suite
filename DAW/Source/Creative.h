// Non-destructive preview uses copies. Commit is one note undo transaction.
struct Recipe { int intensity=100,velocity=0,dynamics=15,time=10,length=12,pitch=0,order=1,rate=3,octaves=1,gate=80; };
Array<ValueTree> generate(const Array<ValueTree>& notes,bool arp,Recipe r,int64 seed){
  Array<ValueTree> result;if(notes.isEmpty())return result;
  juce::Random rng(seed);
  auto unit=[&](){return (2*rng.nextDouble()-1.)*r.intensity*.01;};
  double start=1.e10,end=0;
  std::vector<ValueTree> chord;
  for(auto v:notes){
    double t=v["beat"],d=v["length"];
    if(!arp){
      auto w=v.createCopy();
      w.setProperty("velocity",jlimit(1,127,int(v["velocity"])+roundToInt(unit()*r.dynamics)),nullptr);
      w.setProperty("beat",jmax(0.,t+unit()*r.time*.01),nullptr);
      w.setProperty("length",jmax(.001,d*(1.+unit()*r.length*.01)),nullptr);
      if(r.pitch)w.setProperty("pitch",tone(jlimit(0,127,int(v["pitch"])+roundToInt(unit()*r.pitch))),nullptr);
      result.add(w);continue;
    }
    start=jmin(start,t);end=jmax(end,t+d);
    for(int oct=0;oct<r.octaves;oct++){
      int pitch=int(v["pitch"])+12*oct;if(pitch>127)break;
      auto n=v.createCopy();n.setProperty("pitch",pitch,nullptr);chord.push_back(n);
    }
  }
  if(!arp||chord.empty())return result;
  std::stable_sort(chord.begin(),chord.end(),[](auto a,auto b){return int(a["pitch"])<int(b["pitch"]);});
  int count=int(chord.size());double step=1./(1<<(r.rate-1));
  end=jmax(end,start+step*count);
  if((end-start)/step>65536)return {};
  for(int k=0;start+k*step<end-1.e-8;++k){
    int i=k%count;
    if(r.order==2)i=count-1-i;
    if(r.order==3&&count>1){i=k%(count*2-2);if(i>=count)i=count*2-2-i;}
    if(r.order==4)i=rng.nextInt(count);
    auto v=chord[i].createCopy();if(r.velocity)v.setProperty("velocity",r.velocity,nullptr);v.setProperty("beat",start+k*step,nullptr);
    v.setProperty("length",step*r.gate*.01,nullptr);result.add(v);
  }
  return result;
}
void creative(bool arp,Recipe r,int64 seed){
  auto ch=active();
  group.removeIf([&](auto v){return v.getParent()!=ch;});if(group.isEmpty())return;
  auto* w=new AlertWindow(arp?"Arpeggiator":"Randomize notes","Preview keeps the original notes until Apply.",MessageBoxIconType::NoIcon);
  auto number=[&](String id,int value,String title){w->addTextEditor(id,String(value),title);w->getTextEditor(id)->setInputRestrictions(3,"0123456789");};
  if(arp){
    w->addComboBox("order",{"Up","Down","Up / Down","Random"},"Direction");w->getComboBoxComponent("order")->setSelectedId(r.order);
    w->addComboBox("rate",{"1/4","1/8","1/16","1/32","1/64"},"Note rate");w->getComboBoxComponent("rate")->setSelectedId(r.rate);
    number("v",r.velocity,"Velocity (0 = original, 1–127)");number("o",r.octaves,"Octaves (1–5)");number("g",r.gate,"Gate (1–100%)");
  }else{
    number("i",r.intensity,"Intensity %");number("v",r.dynamics,"Velocity range (0–126)");number("t",r.time,"Timing range (0–100 hundredths of a beat)");
    number("d",r.length,"Duration range (0–99%)");number("p",r.pitch,"Pitch range (0–24 semitones, follows scale lock)");
  }
  w->addButton("Preview",2);w->addButton("Apply",1,KeyPress(KeyPress::returnKey));w->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
  w->enterModalState(true,ModalCallbackFunction::create([self=SafePointer<PatternEditor>(this),w,ch,arp,r,seed](int action)mutable{
    if(!self||self->active()!=ch)return;
    self->previewNotes.clear();self->repaint();if(!action)return;
    auto input=[&](String id,int lo,int hi){return jlimit(lo,hi,w->getTextEditorContents(id).getIntValue());};
    if(arp){r.velocity=input("v",0,127);r.order=w->getComboBoxComponent("order")->getSelectedId();r.rate=w->getComboBoxComponent("rate")->getSelectedId();r.octaves=input("o",1,5);r.gate=input("g",1,100);}
    else {r.intensity=input("i",0,100);r.dynamics=input("v",0,126);r.time=input("t",0,100);r.length=input("d",0,99);r.pitch=input("p",0,24);}
    auto notes=self->generate(self->group,arp,r,seed);
    if(notes.isEmpty())return;
    if(action==2){
      self->previewNotes=notes;
      auto* p=new AlertWindow("Preview",String(notes.size())+" notes   /   first "+String(int(notes[0]["pitch"]))+"   velocity "+String(int(notes[0]["velocity"]))+"   duration "+String(double(notes[0]["length"]),3)+" beats",MessageBoxIconType::NoIcon);
      p->addButton("Edit",1);p->addButton("Apply",2);p->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
      p->enterModalState(true,ModalCallbackFunction::create([self,ch,arp,r,seed,notes](int n){if(!self)return;self->previewNotes.clear();self->repaint();if(self->active()!=ch)return;if(n==1)self->creative(arp,r,seed);if(n==2)self->applyNotes(notes);}),true);return;
    }
    self->applyNotes(notes);
  }),true);
}
Array<ValueTree> previewNotes;
void applyNotes(Array<ValueTree> notes){
  if(notes.isEmpty())return;
  auto& undo=session.undo;undo.beginNewTransaction("Transform notes");auto c=active();
  for(auto v:group)if(v.getParent()==c)c.removeChild(v,&undo);
  int size=steps();for(auto v:notes){c.addChild(v,-1,&undo);size=jmax(size,int(std::ceil(4*(double(v["beat"])+double(v["length"])))));}
  pattern.setProperty("steps",size,&undo);group=notes;undo.beginNewTransaction();changed();repaint();
}
