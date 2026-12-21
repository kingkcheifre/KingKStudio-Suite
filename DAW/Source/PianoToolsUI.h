// Included in PatternEditor. The callout owns its controls and never edits the
// session until Apply. Closing it discards the preview.
struct ToolPanel : Component {
  SafePointer<PatternEditor> editor;
  ValueTree channel;
  Array<ValueTree> originals, snapshots, result;
  PianoToolSettings settings;
  Label title;
  ComboBox direction;
  TextButton apply{"Apply"},cancel{"Cancel"},reset{"Reset"};
  OwnedArray<Slider> sliders;
  OwnedArray<Label> labels;
  bool committed=false,initializing=false;
  ToolPanel(PatternEditor& e,PianoToolSettings::Mode mode)
      :editor(&e),channel(e.active()){
    settings.mode=mode;
    static const char* names[]={"Quantize","Randomize","Arpeggiate","Legato","Chop"};
    title.setText(names[int(mode)],dontSendNotification);
    title.setFont(FontOptions(19.f,Font::bold));title.setColour(Label::textColourId,Colour(0xffe5bb70));
    addAndMakeVisible(title);
    if(e.group.isEmpty()){
      for(auto n:channel)if(n.hasType("Note"))originals.add(n);
    }else for(auto n:e.group)if(n.getParent()==channel)originals.add(n);
    for(auto n:originals)snapshots.add(n.createCopy());
    if(mode==PianoToolSettings::quantize){
      field("Grid (beats)",.03125,1,.03125,.25);
      field("Timing strength (%)",0,100,1,100);
    }else if(mode==PianoToolSettings::randomize){
      field("Velocity range",0,64,1,15);
      field("Timing range (beats)",0,.25,.005,.025);
      field("Pitch range (semitones)",0,12,1,0);
      field("Duration variation (%)",0,95,1,12);
    }else if(mode==PianoToolSettings::arpeggiate){
      direction.addItemList({"Up","Down","Up / down"},1);direction.setSelectedId(1);
      direction.onChange=[this]{refresh();};addAndMakeVisible(direction);
      field("Rate (beats)",.03125,1,.03125,.25);
      field("Octaves",1,5,1,1);field("Gate (%)",1,100,1,80);
    }else if(mode==PianoToolSettings::legato){
      field("Gap (beats)",0,1,.01,0);field("Overlap (beats)",0,1,.01,0);
    }else{
      field("Subdivisions",1,32,1,2);field("Gate (%)",1,100,1,80);
    }
    for(auto* b:{&apply,&cancel,&reset})addAndMakeVisible(b);
    apply.onClick=[this]{
      if(!editor||editor->active()!=channel)return;
      for(int i=0;i<originals.size();++i)
        if(originals[i].getParent()!=channel||!originals[i].isEquivalentTo(snapshots[i]))return;
      committed=true;
      editor->previewHidden.clear();editor->previewNotes.clear();
      editor->group=originals;editor->applyNotes(result);
      if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();
    };
    cancel.onClick=[this]{if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();};
    reset.onClick=[this]{
      initializing=true;
      for(auto* s:sliders)s->setValue(s->getDoubleClickReturnValue(),dontSendNotification);
      direction.setSelectedId(1,dontSendNotification);initializing=false;refresh();
    };
    setSize(330,83+sliders.size()*45+(mode==PianoToolSettings::arpeggiate?32:0));
    refresh();
  }
  ~ToolPanel() override {
    if(editor){editor->previewHidden.clear();editor->previewNotes.clear();editor->repaint();}
  }
  void field(String name,double lo,double hi,double step,double value){
    auto* l=labels.add(new Label);l->setText(name,dontSendNotification);addAndMakeVisible(l);
    auto* s=sliders.add(new Slider(Slider::LinearHorizontal,Slider::TextBoxRight));
    s->setTextBoxStyle(Slider::TextBoxRight,false,65,20);
    s->setRange(lo,hi,step);s->setValue(value,dontSendNotification);
    s->setDoubleClickReturnValue(true,value);
    s->onValueChange=[this]{refresh();};addAndMakeVisible(s);
  }
  void refresh(){
    if(initializing||!editor)return;
    auto v=[this](int i){return sliders[i]->getValue();};
    switch(settings.mode){
      case PianoToolSettings::quantize:settings.grid=v(0);settings.strength=v(1)*.01;break;
      case PianoToolSettings::randomize:settings.velocity=v(0);settings.timing=v(1);settings.pitch=v(2);settings.duration=v(3)*.01;break;
      case PianoToolSettings::arpeggiate:settings.grid=v(0);settings.octaves=int(v(1));settings.gate=v(2)*.01;settings.direction=direction.getSelectedId()-1;break;
      case PianoToolSettings::legato:settings.gap=v(0);settings.overlap=v(1);break;
      case PianoToolSettings::chop:settings.subdivisions=int(v(0));settings.gate=v(1)*.01;break;
    }
    result=transformPianoNotes(snapshots,settings);
    editor->previewHidden=originals;editor->previewNotes=result;editor->repaint();
    apply.setEnabled(!result.isEmpty());
  }
  void resized() override {
    auto r=getLocalBounds().reduced(10);
    title.setBounds(r.removeFromTop(26));
    if(settings.mode==PianoToolSettings::arpeggiate)direction.setBounds(r.removeFromTop(32).reduced(2));
    for(int i=0;i<sliders.size();++i){
      auto row=r.removeFromTop(45);labels[i]->setBounds(row.removeFromTop(18));sliders[i]->setBounds(row);
    }
    auto row=r.removeFromBottom(30);
    for(auto* b:{&apply,&cancel,&reset})b->setBounds(row.removeFromLeft(96).reduced(2));
  }
};
void showTools(){
  PopupMenu menu;
  int id=1;for(auto name:{"Quantize","Randomize","Arpeggiate","Legato","Chop"})menu.addItem(id++,name);
  menu.addSeparator();
  Path book;book.startNewSubPath(2,3);book.lineTo(7,4);book.lineTo(10,6);
  book.lineTo(13,4);book.lineTo(18,3);book.lineTo(18,15);
  book.lineTo(13,16);book.lineTo(10,18);book.lineTo(7,16);book.lineTo(2,15);book.closeSubPath();
  book.startNewSubPath(10,6);book.lineTo(10,18);
  auto icon=std::make_unique<DrawablePath>();icon->setPath(book);
  icon->setStrokeFill(Colour(0xffe5bb70));icon->setStrokeThickness(1.6f);
  menu.addItem(PopupMenu::Item("Learn more").setID(6).setEnabled(bool(learnTool)).setImage(std::move(icon)));
  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&toolsButton),
    [s=SafePointer<PatternEditor>(this)](int choice){
      if(!s||!choice)return;
      if(choice==6){if(s->learnTool)s->learnTool("Advanced Piano Roll Tools");return;}
      auto panel=std::make_unique<ToolPanel>(*s,PianoToolSettings::Mode(choice-1));
      CallOutBox::launchAsynchronously(std::move(panel),s->toolsButton.getScreenBounds(),nullptr);
    });
}
