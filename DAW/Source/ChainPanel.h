TextButton compressorButton{"Compressor"},chainButton{"Presets"};
std::unique_ptr<CompView> compEditor;
Comp& compression(){return master()?draft.comp:draft.lanes[index].comp;}
void editComp(){
  if(d.job||work)return;
  checkpoint();listen(true);
  auto& panel=*(compEditor=std::make_unique<CompView>(compression(),crownLogo()));
  auto engineComp=[this](auto edit){
    const ScopedLock lock(d.engine.devices.getAudioCallbackLock());auto& graph=d.engine.graph;
    if(master())edit(graph.comp,graph.compressor);
    else if(index<int(graph.channels.size()))edit(graph.channels[index]->lane.comp,graph.channels[index]->compressor);
  };
  panel.apply=[this,engineComp](const Comp& c){compression()=c;engineComp([&](auto& x,auto&){x=c;});modified();};
  panel.compare=[engineComp](bool b){engineComp([&](auto&,auto& dsp){dsp.audition=b;});};
  panel.meter=[engineComp]{CompStats r;engineComp([&](auto&,auto& dsp){r=dsp.stats;});return r;};
  panel.transport=[this]{if(d.engine.playing)d.engine.play(false);else listen(true);};
  panel.close=[this]{
    compEditor->compare(false);compEditor->stopTimer();compEditor->exitModalState(0);compEditor->setVisible(false);refresh();
    if(dirty)run(false);
  };
  if(!panel.current.v[Comp::On]){panel.checkpoint();panel.current.v[Comp::On]=1;panel.send();}
  addAndMakeVisible(panel);panel.centreWithSize(panel.W,panel.H);panel.enterModalState(true);
}
String product()const{return master()?"Master":"Engineer";}
bool storeChain(String name,File destination={}){
  XmlElement x("CrownPreset");eq().save(x);bands().save(x);compression().save(x);
  if(master()){
    auto g=draft.guard;x.setAttribute("enabled",g.enabled);x.setAttribute("input",g.input);
    x.setAttribute("threshold",g.threshold);x.setAttribute("ceiling",g.ceiling);x.setAttribute("attack",g.attack);
    x.setAttribute("release",g.release);x.setAttribute("glue",draft.glue);x.setAttribute("width",draft.width);
  }else{
    auto& l=draft.lanes[index];x.setAttribute("gain",l.gain);x.setAttribute("pan",l.pan);x.setAttribute("compress",l.compression);
  }
  if(destination!=File()){
    x.setAttribute("product",product());TemporaryFile temp(destination);
    return x.writeTo(temp.getFile())&&temp.overwriteTargetFileWithTemporary();
  }
  return CrownStore::save(product(),name,x);
}
bool recallChain(File f){
  auto x=XmlDocument::parse(f);
  if(!x||!x->hasTagName("CrownPreset")||x->getStringAttribute("product")!=product()){status="Incompatible preset";return false;}
  checkpoint();eq().read(*x);bands().read(*x);compression().read(*x);
  auto value=[&](String key,float lo,float hi,float def){auto v=float(x->getDoubleAttribute(key,def));return std::isfinite(v)?jlimit(lo,hi,v):def;};
  if(master()){
    draft.guard={draft.guard.enabled&&x->getBoolAttribute("enabled"),value("input",-18,18,0),value("threshold",-24,0,-1),value("ceiling",-12,0,-1),value("attack",.1f,4,.6f),value("release",10,1000,110)};
    draft.glue=value("glue",0,1,0);draft.width=value("width",0,2,1);
  }else{
    auto& l=draft.lanes[index];l.gain=value("gain",-60,12,0);l.pan=value("pan",-1,1,0);l.compression=value("compress",0,1,0);
  }
  modified();refresh();return true;
}
void presets(){
  if(master()){browseMaster();return;}
  PopupMenu m;m.addItem(1,master()?"Save mastering chain...":"Save channel chain...");
  auto files=CrownStore::files(product());
  for(int i=0;i<files.size();i++)m.addItem(i+2,files[i].getFileNameWithoutExtension());
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(chainButton),[s=SafePointer<Studio>(this),files](int n){
    if(!s||!n)return;
    if(n==1)CrownStore::ask(s.getComponent(),[s](String name){if(s)s->status=s->storeChain(name)?"Chain saved":"Could not save chain";});
    else s->recallChain(files[n-2]);
  });
}
