#include "CrownLuthier.h"
struct CrownStage final:Component, SettableTooltipClient {
  TextButton legend{"Keyswitches"};
  static String technique(int k){
    static const char* names[]={"Automatic","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead note","Soft pick","Tremolo","Slide in"};
    return names[k-12];
  }
  static String descriptionFor(int k){
    static const char* hints[]={"Velocity selects the attack","Short, heavily damped attack","Balanced palm damping","Let the muted string ring longer","Sustain without palm damping","Accentuate the pick attack","Short percussive hit","Light, rounded attack","Repeat while the note is held","Glide up into the target note"};
    return hints[k-12];
  }
  Colour keyColour(int k)const{
    if(sw(k))return Colour(k<16?0xfffa9179:k<19?0xffffd379:0xff74e0c1);
    if(!plays(k))return Colour(0xff444650);
    return Colour(bass?0xffb8e2de:0xffd5e1f7);
  }
  String keyHelp(int k)const{
    return note(k)+"   /   "+(sw(k)?technique(k)+"   -   "+descriptionFor(k):plays(k)?String("Playable note"):String("Outside playable range"));
  }
  void showKeys(){
    PopupMenu menu;menu.addSectionHeader("Keyswitches   /   select to apply");
    int available=0;
    for(int k=12;k<=21;k++)if(sw(k)){
      menu.addColouredItem(k,keyHelp(k),keyColour(k));++available;
    }
    if(!available)menu.addItem(1,"Low tuning occupies the switch range",false);
    menu.addSeparator();menu.addSectionHeader("Light keys play notes   /   Grey keys are out of range");
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&legend),[s=SafePointer<CrownStage>(this)](int key){
      if(s&&key>=12&&s->sw(key)&&s->trigger){s->stop();s->trigger(key,-1,true);s->trigger(key,-1,false);}
    });
  }
  Performance perf;
  bool bass=false;
  int n=6,drop=0,held=-1,selected=-1,hover=-1;
  Image artwork;
  Luthier::Hardware hardware;
  ComboBox count,bank;
  TextButton reset{"Standard"},save{"Save"},edit{"Edit"},strings[8],compose{"Piano Roll"},transfer{"Place"};
  std::vector<Performance> presets;
  std::function<void(int,Performance)> change;
  std::function<void(int,int,bool)> trigger;
  std::function<void(bool)> timeline;
  std::function<void(std::array<int,8>&)> read;
  Colour accent{0xffedb65c};
  String note(int key)const{return MidiMessage::getMidiNoteName(key,true,true,4);}
  int pitch(int i)const{return perf.pitch(i,n,drop,bass);}
  int lowest()const{int low=127;for(int i=0;i<n;i++)low=jmin(low,pitch(i));return low;}
  bool plays(int key)const{for(int i=0;i<n;i++)if(key>=pitch(i)&&key<=pitch(i)+24)return true;return false;}
  bool sw(int k)const{return k>=12&&k<=21&&k<lowest();}
  int bottom()const{return getHeight()-jlimit(48,68,getHeight()/8);}
  int artHeight()const{return jmax(40,bottom()-space-46);}
  int space=150;
  File folder()const{
    auto location=SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME","");
    auto home=File::isAbsolutePath(location)?File(location):File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("KingKStudio");
    return home.getChildFile("Tunings").getChildFile(String(bass?"Bass":"Guitar")+String(n));
  }
  void commit(Performance x,int rows){stop();if(change)change(rows,x);}
  Performance offsets()const{auto p=perf;p.values[n-1]-=drop;return p;}
  void standard(int rows){
    auto p=perf;std::fill_n(p.values.begin(),8,0);commit(p,rows);
  }
  void populate(){
    presets.clear();bank.clear(dontSendNotification);int match=0;
    auto add=[&](String name,Performance p){
      presets.push_back(p);bank.addItem(name,int(presets.size()));
      if(std::equal(p.values.begin(),p.values.begin()+n,offsets().values.begin()))match=int(presets.size());
    };
    for(int down=0;down<=3;down++)for(int lower:{0,2}){
      auto p=perf;std::fill_n(p.values.begin(),8,0);std::fill_n(p.values.begin(),n,-down);p.values[n-1]-=lower;
      add(String(lower?"Drop ":down?"Down ":"Standard ")+note(p.pitch(n-1,n,0,bass)),p);
    }
    if(!bass&&n==6){
      auto p=perf;p.values={-2,0,0,0,0,-2,0,0,50,50,0,0,0};add("Double drop D",p);
      p.values[1]=-2;add("DADGAD",p);
    }
    for(auto file:folder().findChildFiles(File::findFiles,false,"*.kktune")){
      if(auto xml=parseXML(file);xml&&xml->hasTagName("Tuning")){
        Performance p;p.read(*xml);add(file.getFileNameWithoutExtension(),p);
      }
    }
    if(match)bank.setSelectedId(match,dontSendNotification);else bank.setText("Custom",dontSendNotification);
  }
  void sync(bool b,int rows,int lower,const Performance& p){
    bool config=bass!=b||n!=rows||!count.getNumItems();
    bool update=config||lower!=drop||perf.values!=p.values;
    perf=p;n=rows;drop=lower;bass=b;
    if(config){
      artwork={};count.clear(dontSendNotification);
      for(int i=b?4:6;i<=(b?6:8);i++)count.addItem(String(i)+" str",i);
      count.setSelectedId(n,dontSendNotification);
    }
    if(update){
      populate();for(int i=0;i<8;i++){strings[i].setVisible(i<n);if(i<n)strings[i].setButtonText(note(pitch(i)));}
      resized();repaint();
    }
  }
  CrownStage(){
    addAndMakeVisible(legend);legend.onClick=[this]{showKeys();};
    legend.setTooltip("Show colour groups and select a technique for subsequent notes.");
    addAndMakeVisible(count);addAndMakeVisible(bank);addAndMakeVisible(reset);addAndMakeVisible(save);addAndMakeVisible(edit);
    addChildComponent(compose);addChildComponent(transfer);
    compose.onClick=[this]{if(timeline)timeline(false);};transfer.onClick=[this]{if(timeline)timeline(true);};
    count.onChange=[this]{if(count.getSelectedId())standard(count.getSelectedId());};
    reset.onClick=[this]{standard(n);};
    bank.onChange=[this]{
      int j=bank.getSelectedId()-1;if(!isPositiveAndBelow(j,int(presets.size())))return;
      auto p=perf;std::copy_n(presets[j].values.begin(),8,p.values.begin());commit(p,n);
    };
    edit.onClick=[this]{offsets().edit(n,[s=SafePointer<CrownStage>(this)](Performance p){if(s)s->commit(p,s->n);});};
    save.onClick=[this]{
      auto* w=new AlertWindow("Save tuning","Stored for this instrument and string count.",MessageBoxIconType::NoIcon);
      w->addTextEditor("name","","Tuning name");w->addButton("Save",1);w->addButton("Cancel",0);
      w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<CrownStage>(this),w](int ok){
        if(!ok||!s)return;
        auto title=File::createLegalFileName(w->getTextEditorContents("name").trim());if(title.isEmpty())return;
        auto root=s->folder();root.createDirectory();XmlElement x("Tuning");s->offsets().save(x);
        if(x.writeTo(root.getNonexistentChildFile(title,".kktune")))s->populate();
        else AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"Tuning","Cannot write to the tuning folder.");
      }),true);
    };
    for(int i=0;i<8;i++){
      addChildComponent(strings[i]);strings[i].setTooltip("String "+String(i+1)+"  /  high to low");
      strings[i].onClick=[this,i]{
        PopupMenu m;int base=Performance{}.pitch(i,n,0,bass);
        for(int j=-12;j<=12;j++)m.addItem(j+13,note(base+j)+"   "+(j>0?"+":"")+String(j),true,pitch(i)==base+j);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(&strings[i]).withMinimumNumColumns(2),[s=SafePointer<CrownStage>(this),i](int cmd){
          if(s&&cmd){auto p=s->offsets();p.values[i]=cmd-13;s->commit(p,s->n);}
        });
      };
    }
    for(auto* child:getChildren()){
      child->setWantsKeyboardFocus(child==&legend);
      child->getProperties().set("crownStage",true);
    }
  }
  void resized()override{
    auto top=getLocalBounds().removeFromTop(36).reduced(5,4);
    auto take=[&](Component& c,int width){c.setBounds(top.removeFromLeft(width).reduced(2,0));};
    take(count,78);take(bank,jlimit(110,193,getWidth()/5));take(edit,50);take(save,54);take(reset,78);
    for(int i=0;i<n;i++)take(strings[i],top.getWidth()/(n-i));
    compose.setVisible(bool(timeline));transfer.setVisible(bool(timeline));
    legend.setBounds(getWidth()-116,timeline?66:37,110,24);
    compose.setBounds(getWidth()-151,37,88,24);transfer.setBounds(getWidth()-60,37,54,24);
  }
  int startKey()const{return lowest()<12?0:12;}
  float keyWidth()const{return getWidth()/(startKey()?54.f:61.f);}
  Rectangle<float> keyRect(int k)const{
    int whites=0;for(int a=startKey();a<k;a++)if(!MidiMessage::isMidiNoteBlack(a))whites++;
    bool black=MidiMessage::isMidiNoteBlack(k);float w=keyWidth();
    return {(whites-(black?.31f:0.f))*w,float(bottom()),w*(black?.62f:1.f)-.6f,(getHeight()-bottom())*(black?.61f:1.f)};
  }
  int keyAt(Point<float> p)const{
    for(bool black:{true,false})for(int k=startKey();k<=103;k++)if(MidiMessage::isMidiNoteBlack(k)==black&&keyRect(k).contains(p))return k;
    return -1;
  }
  void stop(){if(held>=0&&trigger)trigger(held,selected,false);held=selected=-1;repaint();}
  void visibilityChanged()override{if(!isShowing())stop();}
  void mouseMove(const MouseEvent& e)override{
    int k=e.y>=bottom()?keyAt(e.position):-1;
    if(k!=hover){hover=k;setTooltip(k>=0?keyHelp(k):String());repaint();}
  }
  void mouseExit(const MouseEvent&)override{hover=-1;setTooltip({});repaint();}
  void mouseDown(const MouseEvent& e)override{mouseDrag(e);}
  void mouseUp(const MouseEvent&)override{stop();}
  AffineTransform frame()const{
    float ratio=jmin(getWidth()/1200.f,artHeight()/420.f);
    return AffineTransform::scale(ratio).translated((getWidth()-1200*ratio)*.5f,40+(artHeight()-420*ratio)*.5f);
  }
  void mouseDrag(const MouseEvent& e)override{
    int k=-1,i=-1;
    if(e.y>=bottom())k=keyAt(e.position);
    else if(e.y>=40&&e.y<40+artHeight()){
      Luthier l{n,bass};auto point=e.position.transformedBy(frame().inverted());float x=point.x;i=l.row(x,point.y);
      if(i>=0)k=pitch(i)+l.finger(x);
    }
    if(k==held&&i==selected)return;
    stop();if(k<0||(!plays(k)&&!sw(k)))return;
    held=k;selected=i;if(trigger)trigger(k,i,true);repaint();
  }
  void paint(Graphics& g)override{
    Luthier l{n,bass};std::array<int,8> ringing{},lights{};if(read)read(lights);
    for(int i=0;i<8;i++)ringing[i]=(lights[i]&255)-1;
    if(!artwork.isValid()){
      artwork=Image(Image::ARGB,2400,840,true);Graphics cache(artwork);
      cache.addTransform(AffineTransform::scale(2.f));hardware=l.draw(cache);
    }
    {
      Graphics::ScopedSaveState scope(g);
      g.reduceClipRegion(0,40,getWidth(),artHeight());
      g.addTransform(frame());
      g.setImageResamplingQuality(Graphics::highResamplingQuality);
      g.drawImage(artwork,0,0,1200,420,0,0,2400,840);
      for(int i=0;i<n;i++)if(ringing[i]>=0){
        int f=ringing[i]-pitch(i);if(f<0||f>24)continue;
        l.animate(g,i,lights[i],f,accent);
      }
    }
    g.setFont(FontOptions(12.f,Font::bold));g.setColour(accent);g.drawText(String(bass?"CROWN BASS":"CROWN GUITAR")+"   /   "+String(n)+" STRINGS",10,40,218,17,Justification::centredLeft);
    int inspect=held>=0?held:hover;
    if(inspect>=0){
      auto hint=getLocalBounds().removeFromTop(63).removeFromBottom(23).withSizeKeepingCentre(jmin(430,getWidth()-310),23);
      g.setColour(Colour(0xee090910));g.fillRoundedRectangle(hint.toFloat(),5);
      g.setColour(sw(inspect)?keyColour(inspect):accent);
      g.drawFittedText(keyHelp(inspect),hint.reduced(4,0),Justification::centred,1);
    }
    for(bool black:{false,true})for(int k=startKey();k<=103;k++)if(MidiMessage::isMidiNoteBlack(k)==black){
      auto r=keyRect(k);bool on=k==held||std::find(ringing.begin(),ringing.end(),k)!=ringing.end();
      auto c=on?accent:keyColour(k);
      if(k==hover&&!on)c=c.brighter(.32f);
      if(black&&!on)c=c.darker(sw(k)?.55f:3.f);
      g.setGradientFill(ColourGradient(c.darker(.65f),0,r.getY(),c,0,r.getBottom(),false));
      g.fillRoundedRectangle(r,2.f);
      if(sw(k)||plays(k)){
        g.setColour(sw(k)?keyColour(k):accent.withAlpha(.78f));
        g.fillRect(r.removeFromBottom(sw(k)?4.f:2.f));
      }
      if(k%12==0||sw(k)){
        static const char* tags[]={"A","T","M","L","O","!","X","S","Tr","/"};
        g.setColour(black?Colours::white:Colours::black);g.setFont(10.f);
        g.drawFittedText(sw(k)?String(tags[k-12]):note(k),r.toNearestInt().removeFromBottom(15),Justification::centred,1);
      }
    }
  }
};
