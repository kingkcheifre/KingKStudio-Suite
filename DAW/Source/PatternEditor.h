#pragma once
#include <JuceHeader.h>
#include "Session.h"
#include "ValueControl.h"
#include <bitset>
namespace kks {
#include "Highlight.h"
#include "PianoToolTransforms.h"
class PatternEditor : public juce::Component, private juce::Timer, private juce::ValueTree::Listener, private juce::ScrollBar::Listener, private juce::ChangeListener, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget {
public:
  struct AudioRow {
    String name,path;
    float volume=1,pan=0;
    bool mute=false,solo=false;
    int fx=0;
  };
  bool projectView=false;
  int patternRow=0,patternScroll=0;
  std::function<int()> projectCount;
  std::function<AudioRow(int)> projectRow;
  // 0 begin edit, 1 volume, 2 pan, 3 mute, 4 solo, 5 route, 6 edit, 7 commit
  std::function<void(int,int,double)> projectAction;
  int channelFilter=0;
  bool matchesFilter(ValueTree c){
    if(!channelFilter)return true;
    bool sample=c["path"].toString().isNotEmpty();
    return channelFilter==1?sample:channelFilter==2?!sample:channelFilter==3?bool(c["mute"]):bool(c["solo"]);
  }
  int channelIndex(int visible){
    if(!channelFilter||projectView)return visible;
    for(int i=0;i<channels().getNumChildren();++i)if(matchesFilter(channels().getChild(i))&&visible--==0)return i;
    return -1;
  }
  int visibleIndex(int index){
    if(!channelFilter||projectView)return index;
    int v=0;for(int i=0;i<channels().getNumChildren();++i)if(matchesFilter(channels().getChild(i))){if(i==index)return v;++v;}
    return -1;
  }
  int rackRows(){
    if(projectView&&projectCount)return projectCount();
    if(!channelFilter)return channels().getNumChildren();
    int n=0;for(auto c:channels())if(matchesFilter(c))++n;return n;
  }
  void setProjectView(bool on){
    if(on==projectView)return;
    if(on){patternRow=selected;patternScroll=row0;selected=row0=0;}
    else {selected=patternRow;row0=patternScroll;}
    projectView=on;repaint();
  }
  std::set<int> lit;
  std::bitset<128> live;
  bool cursorRunning=false;
  std::function<void(double)> seekRuler;
  bool playingNote(ValueTree n) const {
    double t=playColumn*.25-double(n["beat"]);
    return cursorRunning&&playColumn>=0&&t>=0&&t<double(n["length"]);
  }
  std::function<void(ValueTree, int)> action;
  int playStep = -1;
  double playColumn=-1;
  Highlight highlight;
  bool autoFollow=true;
  static constexpr int maxSteps=1048576;
  int extent=0;
  double noteGrabBeat=0,noteGrabRow=0;
  static Point<float> liveDragPoint(Component& grid,const MouseEvent& e){
    // Drag messages may be queued behind painting. Sample in the grid's transformed space.
    if(e.eventComponent==&grid&&e.source.isMouse()&&e.source.isDragging())
      return grid.getLocalPoint(nullptr,e.source.getScreenPosition());
    return e.position;
  }
  double pointerBeat(double x){return .25*(first+(x-left())/double(width()));}
  double pointerPitch(double y){return low+rows()-1-(y-60)/double(rowHeight);}
  void growTo(double end){
    int needed=jmin(maxSteps,int(std::ceil(end*4.-1.e-7)));
    if(needed>steps())pattern.setProperty("steps",jmin(maxSteps,((needed+barSteps-1)/barSteps)*barSteps),&session.undo);
  }
  std::function<void(int)> rangeAction;
  double rulerBeat(int x){return jlimit(0.,steps()*.25,quant(.25*(first+(x-left())/double(width()))));}
  void saveHighlight(double a,double b){
    session.undo.beginNewTransaction("Piano roll range");
    if(b<=a+1.e-9){a=b=0;pattern.removeProperty("rangeOnce",&session.undo);}
    pattern.setProperty("fromBeat",a,&session.undo);pattern.setProperty("toBeat",b,&session.undo);
    changed();repaint();
  }
  juce::ScrollBar horizontal{false},vertical{true};
  void scrollBarMoved(juce::ScrollBar* bar,double start)override{
    if(!piano){
      if(bar==&horizontal)first=jlimit(0,jmax(0,rackExtent()-cols),roundToInt(start));
      else row0=jlimit(0,jmax(0,rackRows()+(projectView?0:1)-rows()),roundToInt(start));
    }else if(bar==&horizontal){first=roundToInt(start);ranges();}
    else low=jlimit(0,128-rows(),128-rows()-roundToInt(start));
    if(drag==-2)updateMarquee();
    repaint();
  }
  // Window dimensions are in logical UI pixels. JUCE applies display scaling.
  static constexpr int rackChannelWidth=249, rackRightPadding=18, rackFramePadding=4;
  static int rackWindowWidth(int cells,int cellWidth=20){
    return rackFramePadding+rackChannelWidth+rackRightPadding+cells*cellWidth;
  }
  double rackWheelCarry = 0;
  int rackExtent(){return jmax(cols,steps());}
  void rackScrollbars(){
    if(piano||!horizontal.getParentComponent())return;
    int count=rackRows()+(projectView?0:1);
    int extent=rackExtent();
    row0=jlimit(0,jmax(0,count-rows()),row0);
    horizontal.setBounds(left(),getHeight()-12,jmax(0,getWidth()-left()-14),12);
    vertical.setBounds(getWidth()-12,rowTop(),12,jmax(0,getHeight()-rowTop()-14));
    horizontal.setRangeLimits(0,extent,dontSendNotification);
    horizontal.setCurrentRange(first,cols,dontSendNotification);
    vertical.setRangeLimits(0,jmax(count,rows()),dontSendNotification);
    vertical.setCurrentRange(row0,rows(),dontSendNotification);
    horizontal.setVisible(extent>cols);
    vertical.setVisible(count>rows());
  }
  bool performance=false,drumMode=false;
  std::array<String,128> drumNames{};
  int laneHeight()const{return performance?37:drumMode?19:0;}
  void drumChoices(PopupMenu& menu){
    for(int k=0;k<128;++k)if(drumNames[k].isNotEmpty())
      menu.addItem(300+k,drumNames[k]+"   /   "+String(k),true,focus.isValid()&&int(focus["pitch"])==k);
  }
  void performanceMenu(bool picking){
    PopupMenu m;int i=picking?120:100;
    auto names=picking?StringArray{"Follow instrument","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"}:StringArray{"Auto","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft","Tremolo","Slide in","Hammer-on","Pull-off","Vibrato","Harmonic","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"};
    if(drumMode)drumChoices(m);else for(auto name:names)m.addItem(i++,name);
    m.showMenuAsync(PopupMenu::Options(),[s=SafePointer<PatternEditor>(this)](int cmd){if(s&&cmd)s->groupEdit(cmd);});
  }
  // UI-only note geometry. Keep overlapping sustains and off-screen keyboard lights.
  struct SpanNote { ValueTree note; double start,stop; int pitch; };
  std::vector<SpanNote> spans[2];
  std::vector<const SpanNote*> visibleNotes[2];
  int indexedChannel=-1, indexedFirst=-1, indexedWidth=0, indexedSize=0;
  void valueTreePropertyChanged(ValueTree&,const Identifier& key) override {
    if(key.toString()=="beat"||key.toString()=="length"||key.toString()=="pitch")indexedChannel=-1;
  }
  void valueTreeChildAdded(ValueTree&,ValueTree&) override {indexedChannel=-1;}
  void valueTreeChildRemoved(ValueTree&,ValueTree&,int) override {indexedChannel=-1;}
  void valueTreeChildOrderChanged(ValueTree&,int,int) override {indexedChannel=-1;}
  void valueTreeRedirected(ValueTree&) override {indexedChannel=-1;}
  void prepareRollNotes(){
    if(indexedChannel<0||indexedChannel!=selected){
      indexedChannel=selected;indexedFirst=-1;
      for(auto& list:spans)list.clear();
      auto current=active();
      for(auto ch:channels())for(auto n:ch){
        double t=n["beat"];
        spans[ch==current].push_back({n,t,t+double(n["length"]),int(n["pitch"])});
      }
    }
    if(first==indexedFirst&&width()==indexedWidth&&getWidth()==indexedSize)return;
    indexedFirst=first;indexedWidth=width();indexedSize=getWidth();
    for(int i=0;i<2;++i){
      visibleNotes[i].clear();
      for(auto& n:spans[i])if(px(n.stop)>left()&&px(n.start)<getWidth())visibleNotes[i].push_back(&n);
    }
  }
  void ranges(){
    if(!piano)return;
    first=jlimit(0,maxSteps-cols,first);
    int spare=jmax(cols,barSteps*2);
    extent=jmin(maxSteps,jmax(extent,jmax(steps()+spare,first+cols+spare)));
    low=jlimit(0,128-rows(),low);
    horizontal.setRangeLimits(0,extent,dontSendNotification);
    horizontal.setCurrentRange(first,cols,dontSendNotification);
    vertical.setRangeLimits(0,128,dontSendNotification);
    vertical.setCurrentRange(128-rows()-low,rows(),dontSendNotification);
  }
  void follow(double step,bool running=true){
    running=running&&step>=0;
    if(step==playColumn&&cursorRunning==running)return;
    cursorRunning=running;playColumn=step;
    if(running&&autoFollow&&drag==0&&!highlight.editing&&step>=0&&(step<first||step>=first+cols))
      first=jlimit(0,maxSteps-cols,int(step)/cols*cols);
    ranges();repaint();
  }
  std::function<int(ValueTree)> assignment;
  std::function<void(ValueTree, int)> adjust;
  juce::Rectangle<int> marquee;
  juce::Array<juce::ValueTree> group,clipboard;
  double pasteBeat=0;
#include "Creative.h"
  static void emitPerformance(juce::MidiMessageSequence& seq,int mc,ValueTree n,double t){
    int art=jlimit(0,19,int(n["technique"])),pick=jlimit(0,2,int(n["stroke"]));
    auto event=[&](MidiMessage m){m.setTimeStamp(t);seq.addEvent(m);};
    if(art||pick)event(MidiMessage::textMetaEvent(1,"KKS.Tech/"+String(mc)+"/"+String(int(n["pitch"]))+"/"+String(art)+"/"+String(pick)));
    event(MidiMessage::controllerEvent(mc,117,art));
    if(pick)event(MidiMessage::controllerEvent(mc,119,pick));
  }
  #include "Expression.h"
  void groupEdit(int cmd){
    if(cmd==59){legato();return;}
    if(cmd==60||cmd==61){expression(cmd==60);return;}
    if(cmd==57||cmd==58){creative(cmd==57,{},juce::Random::getSystemRandom().nextInt64());return;}
    session.undo.beginNewTransaction("Edit selected notes");
    auto dest=active();if(!dest.isValid())return;
    group.removeIf([&](auto& v){return v.getParent()!=dest;});
    if(drumMode&&cmd>=300&&cmd<428&&drumNames[cmd-300].isNotEmpty()){
      for(auto note:group)note.setProperty("pitch",cmd-300,&session.undo);
      low=jlimit(0,jmax(0,128-rows()),cmd-300-rows()/2);ranges();
    }
    if(cmd>=120&&cmd<=122)for(auto note:group)note.setProperty("stroke",cmd-120,&session.undo);
    if(cmd>=100&&cmd<=119)for(auto note:group)note.setProperty("technique",cmd-100,&session.undo);
    if(cmd==50) {group.clear();for(auto v:dest)group.add(v);}
    if(cmd==51||cmd==53){clipboard.clear();for(auto v:group)clipboard.add(v.createCopy());}
    if((cmd==52||cmd==53)&&clipboard.size()){
      double begin=steps()*.25,end=0;
      for(auto v:clipboard){begin=jmin(begin,double(v["beat"]));end=jmax(end,double(v["beat"])+double(v["length"]));}
      double delta=(cmd==53?end:pasteBeat)-begin;
      if(end+delta>262144.)return;
      if(end+delta>steps()*.25)pattern.setProperty("steps",int(std::ceil((end+delta)*4)),&session.undo);
      group.clear();
      for(auto v:clipboard){auto copy=v.createCopy();copy.setProperty("beat",double(v["beat"])+delta,nullptr);dest.addChild(copy,-1,&session.undo);group.add(copy);}
    }
    if(cmd==54||cmd==55)for(auto v:group)v.setProperty("pitch",jlimit(0,127,int(v["pitch"])+(cmd==54?1:-1)),&session.undo);
    if(cmd==56){for(auto v:group)dest.removeChild(v,&session.undo);group.clear();}
    changed();repaint();
  }
  int zoomCols=16,baseHeight=20;
  void fitDenseGrid(){
    if(piano&&zoomCols>=64){
      int pixels=jmax(1,getWidth()-left()-16);
      cols=pixels/jmax(1,pixels/zoomCols);
    }
  }
  int zoomReduction() const {return zoomCols<=16?0:zoomCols<=32?2:zoomCols<=64?4:zoomCols<=128?6:zoomCols<=256?8:10;}
  int rowHeight=20, sounding=-1, chord=0, scale=0;
  double quantum=.25;
  std::function<void(int,bool)> listen;
  void audition(int key){
    if(key==sounding) return;
    if(sounding>=0 && listen) listen(sounding,false);
    sounding=key;
    if(key>=0 && listen) listen(key,true);
    repaint();
  }
  bool scaleTone(int n) const {
    return !scale || (scale==1?0xab5:0x5ad) & (1<<(n%12));
  }
  int tone(int n) const { n=jlimit(0,127,n);return scaleTone(n)?n:n-1; }
  double quant(double t)const{
    double q=snapChoice==6?barSteps*.25:quantum;
    return snap&&q>0?std::round(t/q)*q:t;
  }
  int low = 36, velocity = 100, first = 0, row0 = 0;
  double length = .25;
  Session &session;
  juce::ValueTree pattern;
  bool piano = false;
  int selected = 0;
  juce::TextButton add{"Add sample"}, mode{"Piano roll"}, place{"Place pattern"}, midi{"Export MIDI"};
  juce::TextButton toolsButton{"Tools  >"};
  juce::TextButton snapButton{"Snap  >"};
  int snapChoice=1;
  void chooseSnap(int n){
    snapChoice=juce::jlimit(0,6,n);snap=snapChoice!=0;
    if(snap)quantum=snapBeats(snapChoice,barSteps*.25);
    snapButton.setButtonText(snapNames()[snapChoice]+"  >");repaint();
  }
  Array<ValueTree> previewHidden;
  std::function<void(String)> learnTool;
  std::unique_ptr<juce::FileChooser> chooser;
  std::function<void()> changed;
  std::function<void(juce::ValueTree)> placed;
  juce::ValueTree channels() { return pattern.getChildWithName("Channels"); }
  juce::Rectangle<int> grid() const { return getLocalBounds().withTrimmedTop(48).reduced(8); }
  void toggle(juce::ValueTree channel, int pitch, int step) {
    session.undo.beginNewTransaction("Edit pattern");
    for (auto n : channel)
      if (n.hasType("Note") && int(n["pitch"]) == pitch &&
          std::abs(double(n["beat"]) - step * .25) < .001) {
        channel.removeChild(n, &session.undo);
        repaint();
        changed();
        return;
      }
    session.addNote(channel, pitch, step * .25, length, velocity);
    repaint();
    changed();
  }

public:
  ~PatternEditor() override {stopTimer();pattern.removeListener(this);}
  PatternEditor(Session &s, std::function<void()> c, std::function<void(juce::ValueTree)> p)
      : session(s), changed(std::move(c)), placed(std::move(p)) {
    addAndMakeVisible(toolsButton);addAndMakeVisible(snapButton);
    snapButton.onClick=[this]{
      PopupMenu m;for(int j=0;j<7;++j)m.addItem(j+1,snapNames()[j],true,j==snapChoice);
      m.showMenuAsync(PopupMenu::Options().withTargetComponent(&snapButton),[s=SafePointer<PatternEditor>(this)](int n){if(s&&n)s->chooseSnap(n-1);});
    };
    toolsButton.onClick=[this]{
      if(piano){showTools();return;}
      PopupMenu m;m.addItem(1,"Piano Roll");m.addItem(2,"Place Pattern");m.addItem(3,"Export MIDI");
      m.showMenuAsync(PopupMenu::Options().withTargetComponent(&toolsButton),[s=SafePointer<PatternEditor>(this)](int n){
        if(!s||!n)return;
        if(n==1)s->mode.triggerClick();else if(n==2)s->place.triggerClick();else if(n==3)s->midi.triggerClick();
      });
    };
    pattern.addListener(this);
    for (auto *b : {&add, &mode, &place, &midi})
      addAndMakeVisible(b);
    add.onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Choose sample", packRoot(),
                                                    "*.wav;*.aiff;*.flac;*.ogg;*.mp3");
      chooser->launchAsync(
          juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
          [this](const juce::FileChooser &f) {
            if (!f.getResult().existsAsFile())
              return;
            addChannel(f.getResult());
          });
    };
    mode.onClick = [this] {
      if (refresh)
        refresh();
      piano = !piano;
      row0 = 0;
      mode.setButtonText(piano ? "Beat rack" : "Piano roll");
      resized();
      repaint();
    };
    place.onClick = [this] {
      ensure();
      placed(pattern);
    };
    midi.onClick = [this] {
      ensure();
      chooser = std::make_unique<juce::FileChooser>("Export MIDI", juce::File{}, "*.mid");
      chooser->launchAsync(juce::FileBrowserComponent::saveMode |
                               juce::FileBrowserComponent::canSelectFiles |
                               juce::FileBrowserComponent::warnAboutOverwriting,
                           [this](const juce::FileChooser &f) {
                             if (f.getResult() == juce::File{})
                               return;
                             juce::MidiMessageSequence seq;
                             int index = 0;
                             for (auto ch : channels()) {
                               int mc = juce::jlimit(1, 16, ++index);
                               bool tagged=false;
                               for(auto note:ch)if(int(note["technique"])||int(note["stroke"])){tagged=true;break;}
                               for (auto n : ch) {
                                 double t = double(n["beat"]) * 960;
                                 if(tagged)emitPerformance(seq,mc,n,t);
                                 auto on = juce::MidiMessage::noteOn(mc, int(n["pitch"]),
                                                                     juce::uint8(int(n["velocity"])));
                                 on.setTimeStamp(t);
                                 seq.addEvent(on);
                                 auto off = juce::MidiMessage::noteOff(mc, int(n["pitch"]));
                                 off.setTimeStamp(t + double(n["length"]) * 960);
                                 seq.addEvent(off);
                               }
                             }
                             seq.updateMatchedPairs();
                             juce::MidiFile mf;
                             mf.setTicksPerQuarterNote(960);
                             mf.addTrack(seq);
                             auto target = f.getResult().withFileExtension("mid");
                             if (target.existsAsFile() && f.getResult() != target)
                               return;
                             TemporaryFile temp(target);
                             auto out = temp.getFile().createOutputStream();
                             if (out) {
                               out->setPosition(0);
                               out->truncate();
                               if (mf.writeTo(*out)) {
                                 out.reset();
                                 temp.overwriteTargetFileWithTemporary();
                               }
                             }
                           });
    };
  }
  void ensure() {
    auto list = session.root.getChildWithName("Patterns");
    if (pattern.getParent() != list) {
      pattern = list.getChild(0);
      if (!pattern.isValid())
        pattern = session.addPattern("Pattern 1");
      if (!channels().isValid())
        pattern.addChild(juce::ValueTree("Channels"), -1, nullptr);
      selected = 0;
    }
  }

  bool isInterestedInFileDrag(const StringArray &files) override {
    for (auto f : files)
      if (File(f).hasFileExtension("mid;midi"))
        return false;
    return isEnabled() && isShowing();
  }
  std::function<void()> addFromRow;
  std::function<void(ValueTree)> newSample;
  std::function<int(ValueTree)> displayAssignment;
  std::unique_ptr<MouseEvent> pendingClick;
  bool panning=false,dispatchClick=false;
  int initialRow=0,initialColumn=0;
  void addChannel(File f) {
    ensure();
    ValueTree ch("Channel");
    ch.setProperty("path", f.getFullPathName(), nullptr);
    ch.setProperty("name", f == File() ? "MIDI" : f.getFileNameWithoutExtension(), nullptr);
    channels().addChild(ch, -1, &session.undo);
    selected = channels().getNumChildren() - 1;
    if(f!=File()&&newSample)newSample(ch);
    changed();
    repaint();
  }
  void filesDropped(const StringArray &files, int, int) override {
    for (auto f : files)
      addChannel(File(f));
  }
  void choose(ValueTree pat) {
    pattern = pat;
    if (!channels().isValid())
      pattern.addChild(ValueTree("Channels"), -1, nullptr);
    extent=0;selected = row0 = first = 0;
    repaint();
  }

  int barSteps = 16;
  int rackWidth = 20;
  std::function<void()> rackGeometryChanged;
  std::function<void()> openNotes;
  std::function<void(int)> cyclePattern;
  std::function<void(int)> resizePattern;
  struct PreviewCache {
    AudioFormatManager formats;
    AudioThumbnailCache cache{48};
    std::map<String,std::unique_ptr<AudioThumbnail>> waves;
    PreviewCache(){formats.registerBasicFormats();}
  };
  std::unique_ptr<PreviewCache> previews;
  void changeListenerCallback(ChangeBroadcaster*)override{repaint();}
  void wave(Graphics& g,String path,int y,Colour colour){
    if(!File::isAbsolutePath(path))return;
    if(!previews)previews=std::make_unique<PreviewCache>();
    auto& waves=previews->waves;
    if(waves.size()>128)waves.clear();
    auto& thumb=waves[path];
    if(!thumb){
      thumb=std::make_unique<AudioThumbnail>(128,previews->formats,previews->cache);
      thumb->addChangeListener(this);
      thumb->setSource(new FileInputSource(File(path)));
    }
    if(thumb->getTotalLength()>0){
      g.setColour(colour.withAlpha(.9f));
      thumb->drawChannel(g,{141,y+21,95,10},0.,thumb->getTotalLength(),0,1.f);
    }
  }
  static int stepPitch(ValueTree ch){return ch["path"].toString().isEmpty()?36:60;}
  bool notesView(ValueTree ch){
    const int pitch=stepPitch(ch);
    for(auto n:ch)
      if(n.hasType("Note")&&int(n["pitch"])!=pitch)return true;
    return false;
  }
  int rackCellWidth() const {return rackWidth;}
  int gridEdge(int i){return left()+i*rackCellWidth();}
  int gridColumn(int x){return x<left()?-1:(x-left())/rackCellWidth();}
  void rackGrid(){
    const int cell = rackCellWidth();
    const int fit = jmax(1,(getWidth()-left()-rackRightPadding)/cell);
    cols=jmin(32,fit);
    first=jlimit(0,jmax(0,rackExtent()-cols),first);
    rackScrollbars();
  }
  void notePreview(Graphics& g,ValueTree ch,int y,Colour tint){
    Graphics::ScopedSaveState lock(g);
    g.reduceClipRegion(left(),y+1,getWidth()-left()-6,30);
    int lo=127,hi=0;
    for(auto n:ch)if(n.hasType("Note")){lo=jmin(lo,int(n["pitch"]));hi=jmax(hi,int(n["pitch"]));}
    for(int i=0;i<cols;++i)if((first+i)%4==0){
      g.setColour(Colours::white.withAlpha((first+i)%barSteps==0?.28f:.10f));
      g.drawVerticalLine(gridEdge(i),y+2.f,y+30.f);
    }
    float scale=float(rackCellWidth());
    g.setColour(tint);
    for(auto n:ch)if(n.hasType("Note")){
      float x=left()+float(double(n["beat"])*4-first)*scale;
      float py=y+15.f+(float(hi+lo)*.5f-int(n["pitch"]))*23.f/jmax(6,hi-lo);
      g.fillRoundedRectangle(x,py,jmax(1.f,float(double(n["length"])*4)*scale-.7f),2.7f,1.f);
    }
    if(playStep>=first&&playStep<first+cols){g.setColour(KksTheme::workspace(Colours::white));g.drawVerticalLine(gridEdge(playStep-first),y+1.f,y+31.f);}
  }
  int cols = 16, drag = 0, anchor = 0, baseKey = 0;
  double initial = 0;
  ValueTree focus;
  bool snap = true;
  std::function<void(File)> preview;
  std::function<void(ValueTree)> previewChannel;
  std::function<void(ValueTree)> openChannel;
  std::function<void(ValueTree,const MouseEvent&,bool)> dragSample;
  ValueTree sampleDrag;
  bool sampleDragging=false;
  std::function<void()> refresh;
  std::function<void(ValueTree)> route;
  int steps() { return jlimit(1, 1048576, int(pattern["steps"])); }
  void resized() override {
    if(!piano)rackGrid();
    if(!horizontal.getParentComponent()){
      for(auto* b:{&horizontal,&vertical}){addAndMakeVisible(b);b->setAutoHide(false);b->setSingleStepSize(1);b->addListener(this);}
    }
    if(piano){
      horizontal.setVisible(true);vertical.setVisible(true);
      fitDenseGrid();
      vertical.setBounds(getWidth()-13,60,13,jmax(0,getHeight()-75));
      horizontal.setBounds(left(),getHeight()-13,jmax(0,getWidth()-left()-15),13);
      ranges();
    }else rackScrollbars();
    auto r = getLocalBounds().removeFromTop(34);
    // The panel owns the Piano Roll toolbar in the parent window.
    // Its child editor starts below that toolbar.
    toolsButton.setVisible(false);
    snapButton.setVisible(false);

    for(auto* b:{&add,&mode,&place}){
      b->setVisible(false);

    }
    midi.setVisible(false);
  }
  int left() { return piano ? 76 : rackChannelWidth; }
  int width() { return piano ? jmax(1, (getWidth() - left() - 16) / cols) : rackCellWidth(); }
  int velocitySize=68,velocityOrigin=0;
  bool sizingVelocity=false;
  int velocityPixels()const{return jlimit(4,jmax(4,getHeight()-92-rowHeight-laneHeight()),velocitySize-laneHeight());}
  int divider()const{return getHeight()-21-laneHeight()-velocityPixels();}
  int rowTop() const {return piano?60:53;}
  int rows() { return jmax(1, piano ? jmin(128,(divider()-62) / rowHeight) : (getHeight() - rowTop() - (steps()>cols?14:2)) / 33); }
  int px(double t) { return left() + int((t * 4 - first) * width()); }
  int py(int pitch) { return 60 + rowHeight * (low + rows() - 1 - pitch); }
  ValueTree active() { return channels().getChild(selected); }

  void paint(Graphics &g) override {
    if (!pattern.isValid())
      return;
    if(piano)ranges();
    if (!piano)
      rackGrid();
    auto a = findColour(Slider::trackColourId);
    auto w = width();
    int end = rowTop() + rows() * (piano ? rowHeight : 33);
    auto label = [&](String s, int x, int y, int wid, int h, Colour c) {
      g.setColour(c);
      g.setFont(getLookAndFeel()
                    .getTextButtonFont(add, piano ? 16 : 25)
                    .withHeight(piano ? jlimit(9.f,13.f,float(h)) : h<=18?13.f:17.f)
                    .boldened());
      g.drawText(s, x, y, wid, h, Justification::centred);
    };
    g.setColour(KksTheme::workspace(Colour(0x87101117)));
    int headerY=36;
    g.fillRect(0,headerY,getWidth(),getHeight()-headerY);
    if (piano)
      label(highlight.editing||double(pattern["toBeat"])>double(pattern["fromBeat"])?"":"KEYS", 0, 36, left(), 23, Colours::silver);
    else {
      label("M   S", 2, headerY, 47, 17, Colours::silver);
      label("V    P", 50, headerY, 54, 17, Colours::silver);
      label("FX", 107, headerY, 32, 17, a);
      label("CHANNEL", 141, headerY, 98, 17, Colours::silver);
    }
    for (int i = 0; i < cols; i++) {
      int x = piano?left()+w*i:gridEdge(i);
      int pos=(first+i)%barSteps;
      if(!piano){
        if(pos%4==0){int limit=gridEdge(jmin(cols,i+4));label(String(1+(first+i)/barSteps)+"."+String(1+pos/4),x,headerY,limit-x,17,a);}
      }else if ((!pos && ((first+i)/barSteps)%jmax(1,(42+w*barSteps-1)/(w*barSteps))==0) || (pos%4==0&&w>=12&&barSteps-pos>=4))
        label(String(1+(first+i)/barSteps)+(pos?"."+String(1+pos/4):String()),x,36,jmax(32,w*3),23,a);
    }
    if (!piano) {
      g.setColour(a.withAlpha(.65f));
      g.fillRoundedRectangle(float(getWidth()-15),38.f,11.f,14.f,2.f);
      g.setColour(KksTheme::workspace(Colour(0xff20232b)));
      g.drawVerticalLine(getWidth()-11,41.f,49.f);g.drawVerticalLine(getWidth()-8,41.f,49.f);
      for (int j = 0; j < rows(); j++) {
        int v=j+row0,k=projectView?v:channelIndex(v),y=rowTop()+j*33;
        auto ch = projectView ? ValueTree{} : channels().getChild(k);
        if (v>=rackRows() || (!projectView&&!ch.isValid())) {
          if (!projectView&&v == rackRows())
            label("+   Drop samples here", 8, y, 220, 30, Colours::silver);
          break;
        }
        AudioRow row;
        if(projectView&&projectRow)row=projectRow(k);
        else {
          row.name=ch["name"].toString();row.path=ch["path"].toString();
          row.volume=float(ch.getProperty("volume",1.));row.pan=float(ch.getProperty("pan",0.));
          row.mute=bool(ch["mute"]);row.solo=bool(ch["solo"]);
          row.fx=displayAssignment?displayAssignment(ch):assignment(ch);
        }
        auto c = !projectView&&ch.hasProperty("colour")
                     ? Colour(uint32(int(ch["colour"])))
                     : Colour::fromHSV(std::fmod(.42f + .139f * k, 1.f), .43f, .96f, 1.f);
        g.setColour(selected == k ? KksTheme::workspace(Colour(0xff383943)) : KksTheme::workspace(Colour(0xff242530)));
        g.fillRect(0, y, getWidth(), 32);
        if (selected == k) {
          g.setColour(a);
          g.fillRoundedRectangle(1, y + 3, 3, 26, 1);
          g.fillRoundedRectangle(left() - 7, y + 4, 4, 24, 1);
        }
        for (int b = 0; b < 2; b++) {
          g.setColour((b?row.solo:row.mute) ? (b ? a : Colours::salmon) : KksTheme::workspace(Colour(0xff545564)));
          g.fillEllipse(7 + 21 * b, y + 9, 14, 14);
          float v = b ? (row.pan + 1) / 2 : row.volume / 1.5f;
          getLookAndFeel().drawRotarySlider(g, 50 + b * 26, y + 3, 26, 26, v, 3.9f, 8.66f, dummy);
        }
        auto fxRect=Rectangle<float>(107.f,float(y+4),31.f,24.f);
        auto nameRect=Rectangle<float>(140.f,float(y+4),98.f,row.path.isEmpty()?24.f:17.f);
        auto well=KksTheme::workspace(Colour(0xff252831));
        KksUi::finish(g,fxRect,well.interpolatedWith(c,.12f),5);
        KksUi::finish(g,nameRect,well.interpolatedWith(c,selected==k?.20f:.08f),5);
        g.setColour(c);g.fillRoundedRectangle(108.f,float(y+8),2.f,16.f,1.f);
        if(channelHover==Rectangle<int>(107,y+4,31,24)||channelHover==nameRect.toNearestInt())
          KksUi::outline(g,channelHover.toFloat(),a.withAlpha(.56f),4);
        if (assignment||projectView)
          label(String(row.fx), 109, y + 2, 28, 27, Colours::white);
        label((!projectView&&ch.hasProperty("layer") ? "+ " : "") + row.name, 139, y + 2, 98, row.path.isEmpty()?27:19, c);
        wave(g,row.path,y,c);
        if(projectView)continue;
        if(notesView(ch)){notePreview(g,ch,y,c);continue;}
        for (int i = 0; i < cols && first + i < rackExtent(); i++) {
          int x=gridEdge(i),w=gridEdge(i+1)-x;
          int vel = 0;
          for (auto n : ch)
            if (int(double(n["beat"]) * 4 + .001) == first + i)
              vel = int(n["velocity"]);
          auto tint = first + i >= steps() ? KksTheme::workspace(Colour((first+i)/4%2?0xff383a40:0xff303238))
                      : vel                ? c
                                           : Colour((first + i) / 4 % 2 ? 0xff635052 : 0xff444959);
          if(KksTheme::workspaceIndex()==12&&first+i<steps()){
            tint=vel?KksTheme::note(12,c).darker(.65f):Colour((first+i)/4%2?0xff47525a:0xff394750);
          }
          int pad=jmax(2,w-3);
          if((first+i)%4==0){g.setColour(a.withAlpha((first+i)%barSteps==0?.65f:.25f));g.drawVerticalLine(x-1,y+1.f,y+31.f);}
          KksUi::finish(g,Rectangle<float>(x+1,y+5,pad,22),tint,3,vel!=0);
          if(stepHover==Rectangle<int>(x+1,y+5,pad,22))
            KksUi::outline(g,stepHover.toFloat(),a.withAlpha(.56f),4);
          if (playStep == first + i) {
            g.setColour(a);
            g.fillRect(x + 1, y + 28, w - 3, 2);
          }
          if (vel) {
            g.setColour(KksTheme::workspace(Colour(0xff232631)));
            g.fillRect(x + 3, y + 21, jmax(1, (w - 9) * vel / 127), 3);
          }
        }
      }
      return;
    }
    std::bitset<128> lights=live;
    prepareRollNotes();
    if(cursorRunning)for(auto& n:spans[1])if(playColumn*.25>=n.start&&playColumn*.25<n.stop)lights.set(jlimit(0,127,n.pitch));
    low=jlimit(0,128-rows(),low);
    for (int j = 0; j < rows(); j++) {
      int key = low + rows() - 1 - j, y = 60 + j * rowHeight;
      bool black = MidiMessage::isMidiNoteBlack(key);
      g.setColour(!scaleTone(key)?KksTheme::workspace(Colour(0xff15161a)):black ? KksTheme::workspace(Colour(0xff1e202b)) : KksTheme::workspace(Colour(0xff292d39)));
      g.fillRect(0, y, getWidth(), rowHeight-1);
      bool struck=lights[key]||lit.count(key)||key==sounding;
      g.setColour(struck ? a
                  : black         ? KksTheme::workspace(Colour(0xff101117))
                  : key % 12 == 0 ? a.interpolatedWith(Colour(0xffc9ced8),.65f)
                                  : Colour(0xffc9ced8));
      g.fillRect(0, y, black ? 53 : 73, rowHeight-1);
      label(drumMode&&isPositiveAndBelow(key,128)&&drumNames[key].isNotEmpty()?drumNames[key]:MidiMessage::getMidiNoteName(key, true, true, 4), 4, y, black?46:66, rowHeight-1,
            struck?a.contrasting():black ? Colours::white : Colours::black);
    }
    g.setColour(a.withAlpha(.6f));g.drawHorizontalLine(divider(),0.f,float(getWidth()-14));
    g.fillRoundedRectangle(float(getWidth()/2-22),float(divider()-2),44.f,4.f,2.f);
    if(velocityPixels()>=18)label("Velocity", 0, divider()+1, 74, 20, a);
    if(drumMode)label("Piece",0,getHeight()-34,74,18,a);
    if(performance){
      label("Technique",0,getHeight()-52,74,18,a);label("Picking",0,getHeight()-34,74,18,a);
    }
    // Grid display density is independent of the actual snap quantum.
    int barStride=barSteps*jmax(1,int(std::ceil(10./jmax(1,w*barSteps))));
    int stride=w>=8?1:w*4>=8?4:barStride;
    int begin=((first+stride-1)/stride)*stride;
    for(int step=begin;step<=first+cols;step+=stride){
      bool bar=step%barSteps==0,beat=step%4==0;
      g.setColour(KksTheme::workspace(Colour(bar?0xff777986:beat?0xff505360:0xff343742)));
      g.drawVerticalLine(left()+(step-first)*w,60,getHeight());
    }
    for (int pass = 0; pass < 2; pass++)
          for (auto* item : visibleNotes[pass]) {
            auto& n=item->note;
            if(previewHidden.contains(n))continue;
            int x=px(item->start),y=py(item->pitch),r=px(item->stop);
            if (r <= left() || x >= getWidth())
              continue;
            Colour c = pass ? (focus == n || group.contains(n) ? a : KksTheme::note(KksTheme::workspaceIndex(),Colour(0xff73d6bf))) : KksTheme::workspace(Colour(0xff565968));
            if(pass&&KksTheme::workspaceIndex()==12)c=KksTheme::note(12,c).interpolatedWith(a,(focus==n||group.contains(n))?.25f:0.f);
            if (y >= 60 && y < end) {
              if(pass&&playingNote(n)){
                c=a;
                g.setColour(a.brighter(.9f));
                g.fillRoundedRectangle(float(jmax(x,left())),float(y),float(jmax(3,r-jmax(x,left()))),float(rowHeight),2);
              }
              g.setColour(c);
              if(r-jmax(x,left())<5)g.fillRect(jmax(x,left()),y+1,jmax(1,r-jmax(x,left())),rowHeight-2);
              else g.fillRoundedRectangle(jmax(x, left()) + 1, y + 1, jmax(2, r - jmax(x, left()) - 2), rowHeight-2,
                                     2);
              if(pass&&int(n["delta"])){
                Graphics::ScopedSaveState saved(g);g.reduceClipRegion(left(),60,getWidth()-left(),end-60);
                int dx=jmin(r,px(double(n["beat"])+double(n["span"])));
                int dy=py(int(n["pitch"])+int(n["delta"]))+rowHeight/2;
                g.setColour(Colours::gold);
                g.drawArrow(Line<float>(float(x),float(y+rowHeight/2),float(dx),float(dy)),1.6f,6,6);
                label(bool(n["slide"])?"S":"B",x,y,12,rowHeight,Colours::black);
              }
              else if(pass&&int(n["technique"])>0&&r-x>12){static const char* tags[]={"","T","M","L","O","A","X","S","TR","/","H","P","V","AH","D","U","G","C","SC","FN"};label(tags[jlimit(0,19,int(n["technique"]))],jmax(left(),x),y,18,14,Colours::black);}
              else if (pass && r - x > 38)
                label(MidiMessage::getMidiNoteName(n["pitch"], true, true, 4), jmax(left(), x), y, 38,
                      14, Colours::black);
            }
            if (pass && x >= left()) {
              if(performance){
                static const char* names[]={"Auto","Tight","Mid","Loose","Open","Hard","Dead","Soft","Trem","Slide","H-on","Pull","Vib","Harm","Down","Up","Gallop","Chug","Scrape","Fret"};
                int len=jlimit(14,55,r-x);
                label(names[jlimit(0,19,int(n["technique"]))],x,getHeight()-52,len,18,c);
                label(int(n["stroke"])==1?"D":int(n["stroke"])==2?"U":"-",x,getHeight()-34,len,18,c);
              }
              if(drumMode){
                int key=jlimit(0,127,int(n["pitch"]));
                label(drumNames[key].isEmpty()?String(key):drumNames[key],x,getHeight()-34,jlimit(16,68,r-x),18,c);
              }
              int h = int(n["velocity"]) * velocityPixels() / 127;
              g.setColour(c);
              g.fillRect(x + 2, getHeight() - 15 - laneHeight() - h, 3, h);
              g.fillEllipse(x, getHeight() - 18 - laneHeight() - h, 7, 7);
            }
          }
    for(auto v:previewNotes){
      int x=px(v["beat"]),y=py(v["pitch"]);
      if(y>=60&&y<end){g.setColour(Colours::gold.withAlpha(.8f));g.fillRoundedRectangle(float(x),float(y+1),float(jmax(2,px(double(v["beat"])+double(v["length"]))-x)),float(rowHeight-2),2.f);}
    }
    double start=highlight.editing?highlight.from:double(pattern["fromBeat"]);
    double stop=highlight.editing?highlight.to:double(pattern["toBeat"]);
    if(piano&&stop>start){
      int x=jmax(left(),px(start)),r=jmin(getWidth(),px(stop));
      if(r>x){g.setColour(a.withAlpha(.14f));g.fillRect(x,36,r-x,end-36);g.setColour(a);g.fillRect(x,36,r-x,3);}
      label(String(start,3)+" - "+String(stop,3),0,36,left(),23,a);
    }
    if(playColumn>=first&&playColumn<first+cols){
      float x=left()+float((playColumn-first)*w);
      g.setColour(Colours::black.withAlpha(.65f));g.drawLine(x+1,54,x+1,getHeight()-14,3);
      g.setColour(a);g.drawLine(x,54,x,getHeight()-14,2);
      Path head;head.addTriangle(x-5,48,x+5,48,x,57);g.fillPath(head);
    }
    if(drag==-2){Graphics::ScopedSaveState clip(g);g.reduceClipRegion(left(),60,getWidth()-left(),end-60);g.setColour(a.withAlpha(.2f));g.fillRect(marquee);g.setColour(a);g.drawRect(marquee,1);}
  }
  Slider dummy;
  #include "PianoToolsUI.h"
  LiveValue beatTip;
  void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &m) override {
    setStepHover({});
    // Only the step grid owns plain wheel input. Channel controls and
    // modified-wheel gestures keep their existing handlers.
    if (!piano && !projectView && e.x>=left() && e.x<getWidth()-14
        && e.y>=rowTop() && e.y<getHeight()-(horizontal.isVisible()?12:0)
        && !e.mods.isCtrlDown() && !e.mods.isShiftDown() && !e.mods.isAltDown()
        && m.deltaY!=0) {
      rackGrid();
      const int limit=jmax(0,steps()-cols);
      if (!limit) { rackWheelCarry=0; return; }
      const double delta=-double(m.deltaY)*(m.isReversed?-1.:1.)*20.;
      if (rackWheelCarry*delta<0) rackWheelCarry=0;
      rackWheelCarry+=delta;
      const int move=int(rackWheelCarry);
      rackWheelCarry-=move;
      const int next=jlimit(0,limit,first+move);
      if (next==0 || next==limit) rackWheelCarry=0;
      if (next!=first) { first=next; rackScrollbars(); repaint(); }
      return;
    }
    int d = m.deltaY > 0 ? 1 : -1;
    if(projectView&&m.deltaY!=0){
      int k=row0+(e.y-rowTop())/33, y=(e.y-rowTop())%33;
      if(e.y>=rowTop()&&e.x>=50&&e.x<104&&y>=3&&y<29&&k<rackRows()&&projectRow&&projectAction){
        bool vol=e.x<78;auto row=projectRow(k);projectAction(k,0,0);
        projectAction(k,vol?1:2,jlimit(vol?0.:-1.,vol?1.5:1.,double(vol?row.volume:row.pan)+d*.01));
        projectAction(k,7,0);repaint();return;
      }
      row0=jlimit(0,jmax(0,rackRows()-rows()),row0-d);repaint();return;
    }
    if(!piano&&m.deltaY!=0&&e.x>=50&&e.x<104&&e.y>=rowTop()){
      int y=(e.y-rowTop())%33;
      auto ch=channels().getChild(channelIndex(row0+(e.y-rowTop())/33));
      if(ch.isValid()&&y>=3&&y<29){
        bool volume=e.x<77;const char* key=volume?"volume":"pan";
        double old=ch.getProperty(key,volume?1.:0.);
        double value=jlimit(volume?0.:-1.,volume?1.5:1.,old+d*.01);
        if(value!=old){
          session.undo.beginNewTransaction(volume?"Beat Rack volume":"Beat Rack pan");
          ch.setProperty(key,value,&session.undo);changed();repaint();
        }
        return; // The knob owns this wheel event, including at its limit.
      }
    }
    if(!piano&&e.y<34&&e.x>=436&&cyclePattern&&m.deltaY!=0){cyclePattern(-d);return;}
    if (!piano && e.x >= 106 && e.x < 139 && e.y >= rowTop() && adjust) {
      auto c = channels().getChild(channelIndex(row0 + (e.y - rowTop()) / 33));
      if (c.isValid())
        adjust(c, d);
      return;
    }
    if(piano&&drag==-2&&m.deltaY){
      low=jlimit(0,128-rows(),low+3*d);ranges();updateMarquee();return;
    }
    const bool ruler=piano&&e.x>=left()&&e.y>=36&&e.y<60&&m.deltaY!=0;
    if (e.mods.isCtrlDown() && !piano)
      { int next=jlimit(13,32,rackWidth+d);
        if(next!=rackWidth){rackWidth=next;if(rackGeometryChanged)rackGeometryChanged();} }
    else if (piano && !ruler && e.mods.isAltDown()){
      int y=jmax(0,e.y-60), k=low+rows()-1-y/rowHeight;
      rowHeight=jlimit(10,40,rowHeight+2*d);
      baseHeight=rowHeight+zoomReduction();
      low=jlimit(0,128-rows(),k-rows()+1+y/rowHeight);
    } else if (ruler||e.mods.isCtrlDown()){
      int x=jmax(0,e.x-left());
      double at=first+double(x)/width();
      int y=ruler?(rows()*rowHeight)/2:jlimit(0,rows()*rowHeight-1,e.y-60);
      int key=low+rows()-1-y/rowHeight;
      if(cols<64||zoomCols<64)zoomCols=cols;
      zoomCols=jlimit(4,512,d>0?zoomCols/2:zoomCols*2);
      cols=zoomCols;fitDenseGrid();
      rowHeight=jlimit(10,40,baseHeight-zoomReduction());
      low=jlimit(0,128-rows(),key-rows()+1+y/rowHeight);
      first=jlimit(0,maxSteps-cols,roundToInt(at-double(x)/width()));
    }
    else if (e.mods.isShiftDown())
      first = jlimit(0, jmax(0, (piano?maxSteps:rackExtent()) - cols), first - 4 * d);
    else if (piano)
      low = jlimit(0, 128 - rows(), low + 3 * d);
    else
      row0 = jlimit(0, jmax(0, rackRows() + (projectView?0:1) - rows()), row0 - d);
    ranges();if(drag==-2)updateMarquee();repaint();
  }
  int paintFrom = 0;
  std::set<int> touched;
  bool brush(int s,bool toggle=false) {
    if(s<0||s>=steps())return false;
    if (!touched.insert(s).second)
      return false;
    auto ch = active();
    if (!ch.isValid())
      return false;
    bool found = false;
    for (int j = ch.getNumChildren(); --j >= 0;) {
      auto n = ch.getChild(j);
      if (n.hasType("Note") && int(double(n["beat"]) * 4 + .001) == s) {
        found = true;
        if (drag == 7 || toggle)
          ch.removeChild(j, &session.undo);
      }
    }
    if (!found && drag == 6)
      session.addNote(ch, stepPitch(ch), s * .25, length, velocity);
    return toggle || found == (drag == 7);
  }
  double edgeTime=0,edgeCarry=0;
  bool draggingNote=false, rulerDragged=false, pendingEdit=false;
  double marqueeBeat=0,marqueePitch=0;
  Point<int> marqueePointer;
  void anchorMarquee(const MouseEvent& e){
    marqueeBeat=.25*(first+(e.x-left())/double(width()));
    marqueePitch=low+rows()-(e.y-60)/double(rowHeight);
    marquee={};
  }
  void updateMarquee(){
    Point<int> origin{left()+roundToInt((4*marqueeBeat-first)*width()),
                      60+roundToInt((low+rows()-marqueePitch)*rowHeight)};
    marquee=Rectangle<int>(origin,Point<int>{jlimit(left(),left()+cols*width(),marqueePointer.x),jlimit(60,60+rows()*rowHeight,marqueePointer.y)});
    prepareRollNotes();
    group.clear();
    // Include notes that scrolled off screen between the anchor and the pointer.
    for(auto& n:spans[1]){
      int x=px(n.start);
      if(marquee.intersects(Rectangle<int>(x,py(n.pitch),jmax(1,px(n.stop)-x),rowHeight)))
        group.add(n.note);
    }
    repaint();
  }
  void timerCallback() override {
    if(drag!=-2){stopTimer();return;}
    scrollMarquee(Time::getMillisecondCounterHiRes());
  }
  double pitchCarry=0;
  void scrollMarquee(double now){scrollGrid(marqueePointer,now);}
  void scrollGrid(Point<int> pointer,double now){
    int prior=first,priorLow=low;
    double dt=jlimit(0.,.08,(now-edgeTime)*.001);
    int zone=jmin(38,rows()*rowHeight/3);
    int y=pointer.y;
    int dy=jlimit(60+zone,60+rows()*rowHeight-zone,y)-y;
    if(!dy||dy*pitchCarry<0)pitchCarry=0;
    pitchCarry+=dt*jlimit(-48.,48.,dy*1.1);
    low=jlimit(0,128-rows(),low+int(pitchCarry));
    pitchCarry-=int(pitchCarry);
    edgeScroll(pointer.x,now);
    if(first!=prior||low!=priorLow){ranges();if(drag==-2)updateMarquee();else repaint();}
  }
  void dragRuler(int x,double now){
    edgeScroll(x,now);

    highlight.move(rulerBeat(jlimit(left(),left()+cols*width(),x)));
    repaint();
  }
  void edgeScroll(int x,double now){
    double dt=jlimit(0.,.08,(now-edgeTime)*.001);edgeTime=now;
    int zone=jmin(42,cols*width()/4);
    int dx=x-jlimit(left()+zone,left()+cols*width()-zone,x);
    if(!dx||dx*edgeCarry<0)edgeCarry=0;
    if(!dx)return;
    edgeCarry+=dt*jlimit(-48.,48.,dx*0.38);
    int move=int(edgeCarry);edgeCarry-=move;
    if(move){
      int limit=highlight.editing?jmax(first,steps()-cols):maxSteps-cols;
      first=jlimit(0,limit,first+move);ranges();
    }
  }
  void moveNote(Point<float> point){
    double raw=pointerBeat(jlimit(double(left()),double(left()+cols*width()),double(point.x)))-noteGrabBeat;
    double at=std::abs(raw-initial)<1.e-9?initial:quant(raw);
    // Project an outside pointer onto the same grab point of the newly exposed row.
    double y=point.y;
    if(y<60)y=60-noteGrabRow*rowHeight;
    if(y>=60+rows()*rowHeight)y=60+(rows()-1-noteGrabRow)*rowHeight;
    int key=roundToInt(pointerPitch(y)-noteGrabRow);
    if(group.size()>1&&group.contains(focus)){
      double dt=at-double(focus["beat"]);
      int dp=key-int(focus["pitch"]);
      for(auto v:group){dt=jlimit(-double(v["beat"]),maxSteps*.25-double(v["length"])-double(v["beat"]),dt);dp=jlimit(-int(v["pitch"]),127-int(v["pitch"]),dp);}
      if(!dp&&std::abs(dt)<1.e-9)return;
      for(auto v:group){
        v.setProperty("beat",double(v["beat"])+dt,&session.undo);
        v.setProperty("pitch",int(v["pitch"])+dp,&session.undo);
        growTo(double(v["beat"])+double(v["length"]));
      }
    }else{
      at=jlimit(0.,maxSteps*.25-double(focus["length"]),at);
      key=key==baseKey?baseKey:tone(key);
      if(std::abs(at-double(focus["beat"]))<1.e-9&&key==int(focus["pitch"]))return;
      focus.setProperty("beat",at,&session.undo);
      focus.setProperty("pitch",key,&session.undo);
      growTo(at+double(focus["length"]));
    }
    pendingEdit=true;repaint();
  }
  void resizeEnd(int x){
    // Scrolling is driven by drag ticks, independently of the resize quantiser.
    double end=(first+jlimit(0.,double(cols),(x-left())/double(width())))*.25;
    length=jmax(.0625,quant(end-initial));
    int needed=int(std::ceil((initial+length)*4));
    if(needed>steps())pattern.setProperty("steps",needed,&session.undo);
    focus.setProperty("length",length,&session.undo);
    ranges();repaint();
  }
  void mouseUp(const MouseEvent &e) override {
    if(drag==20){drag=0;session.undo.beginNewTransaction();repaint();return;}
    if(projectView&&(drag==1||drag==2)){
      if(projectAction)projectAction(selected,7,0);
      drag=0;repaint();return;
    }
    if(sampleDrag.isValid()){
      auto ch=sampleDrag;sampleDrag={};
      if(sampleDragging&&dragSample)dragSample(ch,e,true);
      sampleDragging=false;return;
    }
    if(sizingVelocity){sizingVelocity=false;return;}
    beatTip.tip.reset();
    if(drag==-2){
      stopTimer();
      if(marqueePointer!=e.getPosition()&&!marquee.isEmpty()){marqueePointer=e.getPosition();updateMarquee();}
    }
    if(highlight.editing){
      beginDragAutoRepeat(0);
      highlight.editing=false;
      if(!rulerDragged&&e.getDistanceFromDragStart()<3&&seekRuler)
        seekRuler(jlimit(0.,maxSteps*.25,.25*(first+(e.x-left())/double(width()))));
      else {saveHighlight(highlight.from,highlight.to);if(rangeAction&&highlight.to>highlight.from)rangeAction(5);}
      return;
    }
    if(pendingClick){
      auto down=std::move(pendingClick);
      if(!panning&&e.getDistanceFromDragStart()<4){dispatchClick=true;mouseDown(*down);dispatchClick=false;}
      panning=false;
    }
    if(drag==3&&draggingNote&&focus.isValid())moveNote(e.position);
    if(drag==3||drag==4){beginDragAutoRepeat(0);if(focus.isValid()&&!group.contains(focus)){group.clear();group.add(focus);}}
    audition(-1);
    if (drag >= 6)
      session.undo.beginNewTransaction();
    drag = 0;
    if(pendingEdit){pendingEdit=false;changed();}
    touched.clear();repaint();
  }
  Rectangle<int> stepHover,channelHover;
  void setStepHover(Rectangle<int> r){
    if(r==stepHover)return;
    auto old=stepHover;stepHover=r;
    if(!old.isEmpty())repaint(old.expanded(2));
    if(!r.isEmpty())repaint(r.expanded(2));
  }
  void mouseExit(const MouseEvent&)override{setStepHover({});if(!channelHover.isEmpty()){channelHover={};repaint();}}
  int patternDragStart=0,patternDragSteps=0;
  void mouseMove(const MouseEvent& e)override{
    Rectangle<int> control;
    if(!piano&&e.y>=rowTop()){
      int j=(e.y-rowTop())/33,k=channelIndex(row0+j);
      if(j<rows()&&(projectView?row0+j<rackRows():channels().getChild(k).isValid())){
        int y=rowTop()+4+j*33;
        Rectangle<int> fx(107,y,31,24),name(140,y,98,24);
        if(fx.contains(e.getPosition()))control=fx;
        else if(name.contains(e.getPosition()))control=name;
      }
    }
    if(control!=channelHover){auto old=channelHover;channelHover=control;
      if(!old.isEmpty())repaint(old.expanded(2));
      if(!control.isEmpty())repaint(control.expanded(2));}
    Rectangle<int> hit;
    if(!piano&&!projectView&&e.x>=left()&&e.x<getWidth()-18&&e.y>=rowTop()){
      int j=(e.y-rowTop())/33,i=gridColumn(e.x),k=channelIndex(row0+j);
      auto ch=channels().getChild(k);
      if(j<rows()&&i>=0&&i<cols&&first+i<steps()&&ch.isValid()&&!notesView(ch)){
        int x=gridEdge(i),w=gridEdge(i+1)-x;
        Rectangle<int> cell(x+1,rowTop()+5+j*33,jmax(2,w-3),22);
        if(cell.contains(e.getPosition()))hit=cell;
      }
    }
    setStepHover(hit);
    setMouseCursor(!piano&&e.y>=36&&e.y<rowTop()&&e.x>=getWidth()-20?MouseCursor::LeftRightResizeCursor:piano&&std::abs(e.y-divider())<=5?MouseCursor::UpDownResizeCursor:MouseCursor::NormalCursor);
  }
  void mouseDown(const MouseEvent &e) override {
    if(!piano&&e.mods.isLeftButtonDown()&&e.y>=36&&e.y<rowTop()&&e.x>=getWidth()-20){
      session.undo.beginNewTransaction("Pattern length");patternDragStart=e.x;patternDragSteps=steps();drag=20;return;
    }
    if(piano&&e.mods.isLeftButtonDown()&&std::abs(e.y-divider())<=5){
      sizingVelocity=true;velocityOrigin=velocityPixels()+laneHeight();return;
    }
    audition(-1);
    drag = 0;
    ensure();
    int x = e.x, y = e.y;
    if(piano&&y>=36&&y<60&&x>=left()){
      if(e.mods.isPopupMenu()){
        if(double(pattern["toBeat"])>double(pattern["fromBeat"]))Highlight::menu(this,[s=SafePointer<PatternEditor>(this)](int cmd){
          if(s&&cmd&&s->rangeAction)s->rangeAction(cmd);
        });
      }else if(e.mods.isLeftButtonDown()){
        rulerDragged=false;edgeCarry=0;edgeTime=Time::getMillisecondCounterHiRes();
        highlight.begin(rulerBeat(x),pattern["fromBeat"],pattern["toBeat"],1.5/width());
      }
      return;
    }
    if (y < rowTop())
      return;
    if(e.mods.isMiddleButtonDown()&&!dispatchClick){pendingClick=std::make_unique<MouseEvent>(e);initialRow=piano?low:row0;initialColumn=first;return;}
    int step=first+(piano?(x-left())/width():gridColumn(x));
    if(projectView&&!piano){
      int k=row0+(y-rowTop())/33;
      if(k<0||k>=rackRows()||!projectRow||!projectAction)return;
      selected=k;auto row=projectRow(k);
      if(e.mods.isPopupMenu()&&x>=139&&x<left()){projectAction(k,8,0);return;}
      if(x<50)projectAction(k,x<26?3:4,0);
      else if(x<106){
        drag=x<78?1:2;initial=drag==1?row.volume:row.pan;
        projectAction(k,0,0);
      }else if(x<139)projectAction(k,5,0);
      else if(x<left())projectAction(k,6,0);
      repaint();return;
    }
    session.undo.beginNewTransaction();
    if (!piano) {
      int k = row0 + (y - rowTop()) / 33;
      if (k == rackRows() && k < row0 + rows() && x>=8 && x<229 && e.mods.isLeftButtonDown() && addFromRow) {
        addFromRow();
        return;
      }
      k=channelIndex(k);
      auto ch = channels().getChild(k);
      if (!ch.isValid())
        return;
      selected = k;
      if (refresh)
        refresh();
      if(e.mods.isPopupMenu() && x>=139 && x<left()){
        if(action)action(ch,1);
        return;
      }
      if(x>=left()&&notesView(ch)){
        if(e.mods.isLeftButtonDown()&&openNotes)openNotes();
        else if(action)action(ch,1);
        return;
      }
      // Channel names own sample audition, editing and drag gestures.
      if(x>=139&&x<left()&&e.mods.isLeftButtonDown()){
        if(e.getNumberOfClicks()>1){
          sampleDrag={};sampleDragging=false;
          if(openChannel)openChannel(ch);return;
        }
        if(ch["path"].toString().isNotEmpty()){
          sampleDrag=ch;sampleDragging=false;
          if(previewChannel)previewChannel(ch);
          return;
        }
      }
      if(x>=106&&x<139&&e.mods.isLeftButtonDown()&&!e.mods.isShiftDown()&&route){
        route(ch);return;
      }
      if (action && x < left() && x >= 106) {
        action(ch, e.mods.isMiddleButtonDown()  ? 1
                   : e.mods.isRightButtonDown() ? 1
                   : x < 139                    ? (e.getNumberOfClicks() > 1 ? 4
                                                   : e.mods.isShiftDown()    ? 6
                                                                             : 11)
                   : e.getNumberOfClicks() > 1  ? 5
                                                : 0);
        return;
      }
      if (x < 50) {
        auto id = x < 26 ? "mute" : "solo";
        ch.setProperty(id, !bool(ch[id]), &session.undo);
      } else if (x < 106) {
        drag = x < 78 ? 1 : 2;
        initial = ch.getProperty(drag == 1 ? "volume" : "pan", drag == 1 ? 1. : 0.);
        bool volume=drag==1;
        if(e.getNumberOfClicks()==2){
          drag=0;
          ParameterEntry::open(*this,volume?"Channel volume":"Pan",100*initial," %",volume?0:-100,volume?150:100,
            [s=SafePointer<PatternEditor>(this),ch,volume](double v)mutable{
              if(!s||ch.getParent()!=s->channels())return;
              s->session.undo.beginNewTransaction();
              ch.setProperty(volume?"volume":"pan",v*.01,&s->session.undo);s->changed();s->repaint();
            });
        }
      } else if (x < left()) {
        if (x < 139 && route) {
          route(ch);
          return;
        }
        if(e.mods.isLeftButtonDown()&&e.getNumberOfClicks()>1){
          sampleDrag={};sampleDragging=false;if(openChannel)openChannel(ch);return;
        }
        if(e.mods.isLeftButtonDown()&&ch["path"].toString().isNotEmpty()){
          sampleDrag=ch;sampleDragging=false;
        }
        auto file = ch["path"].toString();
        if(previewChannel&&File::isAbsolutePath(file))previewChannel(ch);
        else if (preview && File::isAbsolutePath(file))preview(File(file));
      } else if (step>=0 && step<steps() && step < first + cols) {
        drag = e.mods.isRightButtonDown() ? 7 : 6;
        touched.clear();
        paintFrom = step;
        brush(step,e.mods.isLeftButtonDown());
      }
    } else {
      if(e.mods.isCtrlDown()&&e.mods.isLeftButtonDown()&&x>=left()){
        anchorMarquee(e);drag=-2;group.clear();focus={};return;
      }
      if (e.mods.isMiddleButtonDown()) {
        pasteBeat=jlimit(0.,maxSteps*.25-length,quant(.25*(first+jmax(0,x-left())/double(width()))));
        PopupMenu m,selection;
        int cmd=50;
        for(auto name:StringArray{"Select all","Copy","Paste here","Duplicate","Up one semitone","Down one semitone","Delete selected","Arpeggiator...","Randomize...","Legato  Ctrl+L","Slide notes...","Pitch bend..."}){
          selection.addItem(cmd,name,cmd==50||(cmd==52?!clipboard.isEmpty():!group.isEmpty()));++cmd;
        }
        if(drumMode&&!group.isEmpty()){
          PopupMenu kit;drumChoices(kit);m.addSubMenu("KingKDrums / selected hits",kit);
        }
        if(performance&&!group.isEmpty()){
          PopupMenu techniques;int index=100;
          for(auto text:StringArray{"Auto / velocity","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead","Soft pick","Tremolo","Slide in","Hammer-on","Pull-off","Vibrato","Harmonic","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"})techniques.addItem(index++,text);
          m.addSubMenu("Crown Strings / selected notes",techniques);
        }
        m.addSubMenu("Selection  /  Ctrl-drag",selection);
        m.addItem(1, "Snap to grid", true, snap);
        m.addItem(2,"Follow playback",true,autoFollow);
        m.addItem(2, "Beat Rack");
        PopupMenu stamps, keys, grid;
        int i=0;
        for(auto name:StringArray{"Single","Major","Minor","Dominant 7","Major 7","Minor 7","Major 9","Minor 9"}){
          stamps.addItem(10+i,name,true,chord==i);++i;
        }
        keys.addItem(20,"Chromatic",true,!scale);
        keys.addItem(21,"C major",true,scale==1);
        keys.addItem(22,"C minor",true,scale==2);
        for(int j=0;j<7;++j)grid.addItem(30+j,snapNames()[j],true,snapChoice==j);
        m.addSubMenu("Stamp",stamps);m.addSubMenu("Scale lock",keys);m.addSubMenu("Grid",grid);
        m.addItem(40,"Quantize channel");m.addItem(41,"Transpose +1");m.addItem(42,"Transpose -1");
        m.addItem(43,"Humanize velocity");m.addItem(44,"Strum chords");
        m.showMenuAsync(PopupMenu::Options().withParentComponent(this),
                        [s = SafePointer<PatternEditor>(this)](int n) {
                          if(!s||!n)return;
                          if(n==2){s->autoFollow=!s->autoFollow;return;}
                          if(n>=10&&n<20)s->chord=n-10;
                          if(n>=20&&n<30)s->scale=n-20;
                          if(n>=30&&n<37)s->chooseSnap(n-30);
                          if(n>=50){s->groupEdit(n);return;}
                          if(n>=40){
                            auto& u=s->session.undo;u.beginNewTransaction("Piano roll");
                            auto c=s->active().createCopy();
                            int index=0;
                            for(auto v:s->active()){
                              double t=v["beat"];int k=v["pitch"];
                              if(n==40)v.setProperty("beat",jmin(s->steps()*.25-s->quantum,std::round(t/s->quantum)*s->quantum),&u);
                              if(n==41||n==42)v.setProperty("pitch",jlimit(0,127,k+(n==41?1:-1)),&u);
                              if(n==43)v.setProperty("velocity",jlimit(1,127,int(v["velocity"])+((index++*13+k*7)%15)-7),&u);
                              if(n==44){int count=0;for(auto a:c)if(std::abs(double(a["beat"])-t)<.001&&int(a["pitch"])<k)++count;
                                v.setProperty("beat",jmin(s->steps()*.25-.001,t+count*.025),&u);}
                            }s->changed();
                          }
                          s->repaint();
                          if (s && n == 1)
                            s->snap = !s->snap;
                          if (s && n == 2)
                            s->mode.triggerClick();
                        });
        return;
      }
      if(!active().isValid())return;
      int key = low + rows() - 1 - (y - 60) / rowHeight;
      if(x<left()){
        if(key>=low && !e.mods.isRightButtonDown()){drag=-1;audition(jlimit(0,127,key));}
        return;
      }

      bool vel = key < low;
      focus = {};
      for (auto n : active())
        if ((vel || int(n["pitch"]) == key) && x >= px(n["beat"]) &&
            x < jmax(px(n["beat"])+1,px(double(n["beat"]) + double(n["length"])) + (vel?1:width()<8?0:3))) {
          focus = n;
          break;
        }
      pasteBeat=jmax(0.,quant(.25*(first+(x-left())/double(width()))));
      if(!focus.isValid()&&!vel&&e.mods.isLeftButtonDown()&&!dispatchClick){anchorMarquee(e);pendingClick=std::make_unique<MouseEvent>(e);group.clear();return;}
      if(!focus.isValid()&&e.mods.isRightButtonDown()&&!vel){
        group.clear();
        if(double(pattern["toBeat"])>double(pattern["fromBeat"]))saveHighlight(0,0);
        repaint();return;
      }
      if(!focus.isValid()&&step>=maxSteps)return;
      if(!group.contains(focus)){group.clear();if(focus.isValid())group.add(focus);}
      if((performance||drumMode)&&vel&&y>=getHeight()-15-laneHeight()){
        if(focus.isValid())performanceMenu(y>=getHeight()-34);
        return;
      }
      if (focus.isValid() && e.mods.isRightButtonDown()) {
        active().removeChild(focus, &session.undo);
        focus = {};
      } else if (e.mods.isRightButtonDown())
        return;
      else if (vel) {
        drag = 5;
        mouseDrag(e);return;
      } else if (!focus.isValid()) {
        key=tone(key);
        auto at=jlimit(0.,maxSteps*.25-length,quant((first+(x-left())/double(width()))*.25));
        growTo(at+length);
        static constexpr int stamps[][4]={{},{4,7},{3,7},{4,7,10},{4,7,11},{3,7,10},{4,7,11,14},{3,7,10,14}};
        for(int delta:stamps[chord])if(delta && key+delta<128)
          session.addNote(active(),key+delta,at,length,velocity);
        active().setProperty("pianoNotes",true,&session.undo);
        session.addNote(active(), key, at, length, velocity);
        focus = active().getChild(active().getNumChildren() - 1);
        drag = 4;
      } else
        drag = x >= jmin(left()+cols*width(),px(double(focus["beat"])+double(focus["length"]))) - jmin(7,int(double(focus["length"])*width()*2)) ? 4 : 3;
      if (focus.isValid()) {
        noteGrabBeat=pointerBeat(e.position.x)-double(focus["beat"]);
        noteGrabRow=pointerPitch(e.position.y)-int(focus["pitch"]);
        draggingNote=false;edgeTime=Time::getMillisecondCounterHiRes();edgeCarry=pitchCarry=0;
        if((drag==3||drag==4)&&!dispatchClick)beginDragAutoRepeat(16);
        initial = focus["beat"];
        baseKey = focus["pitch"];
        if(!vel)audition(baseKey);
        if(!dispatchClick){repaint();return;}
      }
    }
    changed();
    repaint();
  }
  void mouseDrag(const MouseEvent &e) override {
    if(drag==20){
      int delta=roundToInt(double(e.x-patternDragStart)/jmax(1,width()*4))*4;
      int n=jlimit(4,jmax(256,patternDragSteps),patternDragSteps+delta);
      // Keep existing notes within the visible pattern when shortening.
      for(auto ch:channels())for(auto note:ch)if(note.hasType("Note"))n=jmax(n,4*int(std::ceil((double(note["beat"])+double(note["length"]))*1.)));
      if(n!=steps()&&resizePattern)resizePattern(n);return;
    }
    if(projectView&&(drag==1||drag==2)){
      if(projectAction)projectAction(selected,drag,float(jlimit(drag==1?0.:-1.,drag==1?1.5:1.,initial-e.getDistanceFromDragStartY()*.01)));
      repaint();return;
    }
    if(sampleDrag.isValid()){
      if(e.getDistanceFromDragStart()>5)sampleDragging=true;
      if(sampleDragging&&dragSample)dragSample(sampleDrag,e,false);
      return;
    }
    if(sizingVelocity){
      velocitySize=jlimit(4+laneHeight(),jmax(4+laneHeight(),getHeight()-92-rowHeight),velocityOrigin-e.getDistanceFromDragStartY());
      ranges();repaint();return;
    }
    if(highlight.editing){
      if(!rulerDragged){
        if(e.getDistanceFromDragStart()<3)return;
        rulerDragged=true;beginDragAutoRepeat(16);
      }
      dragRuler(e.x,Time::getMillisecondCounterHiRes());return;
    }
    if(pendingClick){
      if(!panning&&e.getDistanceFromDragStart()<4)return;
      panning=true;
      if(pendingClick->mods.isMiddleButtonDown()){
        first=jlimit(0,jmax(0,(piano?maxSteps:rackExtent())-cols),initialColumn-e.getDistanceFromDragStartX()/width());
        if(piano){low=jlimit(0,128-rows(),initialRow+e.getDistanceFromDragStartY()/rowHeight);ranges();}
        else row0=jlimit(0,jmax(0,rackRows()+1-rows()),initialRow-e.getDistanceFromDragStartY()/33);
        repaint();return;
      }
      drag=-2;
    }
    if(drag==-2){
      marqueePointer=e.getPosition();
      if(!isTimerRunning()){edgeTime=Time::getMillisecondCounterHiRes();edgeCarry=pitchCarry=0;startTimer(16);}
      updateMarquee();return;
    }
    if(drag==-1){audition(jlimit(0,127,low+rows()-1-jmax(0,e.y-60)/rowHeight));return;}
    if (drag >= 6) {
      int target =
          jlimit(first, jmax(first, jmin(first + cols, steps()) - 1), first + gridColumn(e.x));
      bool update = false;
      while (paintFrom != target) {
        paintFrom += target > paintFrom ? 1 : -1;
        update |= brush(paintFrom);
      }
      if (update) {
        repaint();
        changed();
      }
      return;
    }
    if (drag == 1 || drag == 2){
      active().setProperty(drag == 1 ? "volume" : "pan",
                           jlimit(drag == 1 ? 0. : -1., drag == 1 ? 1.5 : 1.,
                                  initial - e.getDistanceFromDragStartY() * .01),
                           &session.undo);
      double v=active()[drag==1?"volume":"pan"];
      beatTip.show(*this,e,drag==1?"Volume  "+ParameterEntry::number(v*100)+"% / "+(v>0?String(20*std::log10(v),1):String("-inf"))+" dB":"Pan  "+ParameterEntry::describe("Pan",v*100," %"));
    }else if (focus.isValid() && drag >= 3) {
      auto point=drag==3?liveDragPoint(*this,e):e.position;
      if(drag==3||drag==4){
        if(!draggingNote&&e.getDistanceFromDragStart()<3)return;
        auto now=Time::getMillisecondCounterHiRes();
        if(!draggingNote)edgeTime=now;
        draggingNote=true;
        if(drag==3)scrollGrid(point.roundToInt(),now);
        else edgeScroll(e.x,now);
      }
      double prior=focus["beat"],duration=focus["length"];int pitch=focus["pitch"];
      if(drag==3){
        moveNote(point);
        audition(int(focus["pitch"]));
      }
      if(drag==4)resizeEnd(e.x);
      if((drag==3||drag==4)&&prior==double(focus["beat"])&&duration==double(focus["length"])&&pitch==int(focus["pitch"]))return;
      if (drag == 5)
        focus.setProperty("velocity", jlimit(1, 127, (getHeight() - 15 - laneHeight() - e.y) * 127 / velocityPixels()), &session.undo);
    } else
      return;
    if(piano&&drag>=3&&drag<=5)pendingEdit=true;
    else changed();
    repaint();
  }
};
} // namespace kks

