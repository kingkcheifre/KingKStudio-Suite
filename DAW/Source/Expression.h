// Included in PatternEditor. Properties live on the original Note nodes.
void legato(){
  auto ch=active();session.undo.beginNewTransaction("Legato");
  std::set<double> times;
  for(auto v:group)if(v.getParent()==ch)times.insert(double(v["beat"]));
  for(auto v:group)if(v.getParent()==ch){
    double t=v["beat"];auto next=times.upper_bound(t+.000001);
    if(next!=times.end())v.setProperty("length",*next-t,&session.undo);
  }
  changed();repaint();
}
void expression(bool slide){
  if(group.isEmpty())return;
  auto n=group[0],ch=active();
  auto* w=new AlertWindow(slide?"Slide notes":"Pitch bend","Native instruments use per-key pitch. External instruments share the channel bend range.",MessageBoxIconType::NoIcon);
  w->addTextEditor("to",String(slide?int(n["pitch"])+int(n["delta"]):int(n["delta"])),slide?"Destination MIDI note (0–127)":"Target semitones");
  w->addTextEditor("span",String(double(n.getProperty("span",double(n["length"]))),4),"Transition length (beats)");
  w->addTextEditor("limit",String(int(n.getProperty("bendLimit",slide?24:2))),"Bend range (1–24 semitones)");
  w->addComboBox("curve",{"Linear","Smooth","Ease in","Ease out"},"Interpolation");
  w->getComboBoxComponent("curve")->setSelectedItemIndex(int(n["shape"]));
  w->addButton("Apply",1);w->addButton("Clear",2);w->addButton("Cancel",0);
  w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<PatternEditor>(this),w,ch,slide,notes=group](int action){
    if(!s||!action||ch!=s->active())return;
    auto& undo=s->session.undo;undo.beginNewTransaction("Note expression");
    int range=jlimit(1,24,w->getTextEditorContents("limit").getIntValue());
    for(auto v:notes)if(v.getParent()==ch){
      int d=w->getTextEditorContents("to").getIntValue(),key=v["pitch"];
      d=slide?jlimit(0,127,d)-key:d;
      v.setProperty("delta",action==2?0:jlimit(-range,range,d),&undo);
      v.setProperty("bendLimit",range,&undo);
      v.setProperty("span",jlimit(.001,262144.,w->getTextEditorContents("span").getDoubleValue()),&undo);
      v.setProperty("shape",w->getComboBoxComponent("curve")->getSelectedItemIndex(),&undo);
      v.setProperty("slide",slide,&undo);
    }
    s->changed();s->repaint();
  }),true);
}
