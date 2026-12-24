TextButton pauseBtn{"Pause"}, modeBtn{"Pattern"}, songBtn{"Song"}, magnet{"Snap"}, newStrip{"+ Strip"};
bool patternMode = false, paused = false, started = false;
double returnPoint = 0, songCursor = 0, patternCursor = 0;
bool stopArmed = false;
int selectedClip = -1, dragClip = -1;
int number(String id) const {
  for (int i = 0; i < int(song.lanes.size()); i++)
    if (song.lanes[i].rack->id == id)
      return i + 1;
  return 0;
}
void ensureStrips(int count) {
  while (int(song.lanes.size()) < count) {
    Lane t;
    t.kind = "strip";
    t.name = emptyLabel(int(song.lanes.size()));
    song.lanes.push_back(t);
  }
}
#include "Transport207.h"
Song patternCue(){
  Song cue=song;
  cue.clips.clear();cue.playlist.clear();
  std::erase_if(cue.envelopes,[](auto& envelope){return envelope.kind==5;});
  for(auto& l:cue.lanes){l.start=l.trim=0;l.file=File();l.data.reset();l.pattern.clear();}
  cue.clips.push_back({beat.pattern["id"].toString(),0,0,0,false});
  if(auditionSteps>beat.steps()){
    cue.patterns=song.patterns.createCopy();
    cue.patterns.getChildWithProperty("id",beat.pattern["id"]).setProperty("steps",auditionSteps,nullptr);
  }
  cue.inPoint=double(beat.pattern["fromBeat"])*60./song.bpm;
  cue.outPoint=double(beat.pattern["toBeat"])*60./song.bpm;
  cue.rangeOnly=cue.outPoint>cue.inPoint;
  cue.loop=cue.rangeOnly?song.loop:!bool(beat.pattern["rangeOnce"]);
  return cue;
}
// Playback is a cursor change. Only rebuild when the published source or
// timing has changed. Edits still publish immediately through changed().
struct TransportSource {
  uint64 graph=0,revision=0;
  bool pattern=false,loop=false,once=false;
  double from=0,to=0;
  int extension=0;
  ValueTree sequence;
};
TransportSource publishedSource;
TransportSource transportSource(){
  TransportSource key;
  key.graph=engine.publishedGraph;key.revision=projectRevision;
  key.pattern=patternMode&&!recording()&&beat.pattern.isValid();
  key.loop=song.loop;
  if(key.pattern){
    key.sequence=beat.pattern;key.extension=auditionSteps;
    key.once=beat.pattern["rangeOnce"];
    key.from=beat.pattern["fromBeat"];key.to=beat.pattern["toBeat"];
  }else{
    key.from=song.inPoint;key.to=song.outPoint;
  }
  return key;
}
bool transportReady(){
  auto k=transportSource();auto& last=publishedSource;
  return k.graph!=0&&k.graph==last.graph&&k.revision==last.revision&&
    k.pattern==last.pattern&&k.sequence==last.sequence&&k.extension==last.extension&&
    k.loop==last.loop&&k.once==last.once&&k.from==last.from&&k.to==last.to&&
    !engine.graph.latencyChanged();
}
void publish() {
  updateExtent();
  if (!patternMode || recording() || !beat.pattern.isValid()) {
    song.rangeOnly=song.outPoint>song.inPoint;
    engine.publish(song);
    publishedSource=transportSource();
    if(mixerPreview&&!recording()&&!patternMode&&
       (!studio||!studio->comparing||studio->draftRevision==projectRevision)&&
       (!otherStudio||!otherStudio->comparing||otherStudio->draftRevision==projectRevision))restoreComparison(false);
    return;
  }
  engine.compareLevel=1;engine.publish(patternCue());
  publishedSource=transportSource();
}
void activatePattern(ValueTree p,bool selectionOnly=false) {
  if (!p.isValid())
    return;
  projectAudioMode=false;beat.setProjectView(false);
  audioSource.clear();automationSource=-1;placement={};
  blankAnchor=-1;auditionSteps=0;
  beat.choose(p);
  song.active = p["id"].toString();
  bound = chosen;
  syncRoll();
  // Song playback follows placed clips, not the editor selection.
  if(!selectionOnly||patternMode)publish();
  refreshPage();
}
void setMode(bool b) {
  if (recording())
    return;
  engine.play(false);
  if(patternMode)patternCursor=returnPoint;
  else songCursor=returnPoint;
  stopArmed=false;
  paused = started = false;
  patternMode = b;auditionSteps=0;blankAnchor=-1;
  toggle(modeBtn,b);
  toggle(songBtn,!b);
  publish();
  engine.seek(b ? patternCursor : songCursor);
  returnPoint = engine.cursor;
  syncPosition();
}
void pauseNow() {
  if (recording())
    return;
  if (engine.playing) {
    engine.play(false);
    paused = true;
    syncPosition();
  }
}
bool hasPlaybackRange()const{
  if(patternMode)return double(beat.pattern["toBeat"])>double(beat.pattern["fromBeat"]);
  return song.outPoint>song.inPoint&&song.outPoint<=song.end()+1.e-6;
}
double transportStart()const{
  if(!hasPlaybackRange())return 0.;
  return patternMode?double(beat.pattern["fromBeat"])*60./song.bpm:song.inPoint;
}
void playNow() {
  if (recording()) {
    halt();
    return;
  }
  if (engine.playing)
    return;
  if (hardware && !outCount) {
    setup(true);
    return;
  }
  if(!paused){
    if(patternMode)bind();
    if(!transportReady())publish();
  }
  if (!patternMode && song.end() == 0 && !song.click) {
    message = "Choose Pattern to audition the current sequence.";
    return;
  }
  stopArmed=false;
  if(!paused&&hasPlaybackRange())engine.seek(transportStart());
  if (!paused)
    returnPoint = engine.cursor >= engine.end && engine.end > 0 ? engine.loopIn : engine.cursor.load();
  started = true;
  paused = false;
  engine.play(true);
  syncPosition();
}
void stopButton(){
  if(stopArmed&&!engine.playing&&!paused&&!recording()){
    returnPoint=0;
    if(patternMode)patternCursor=0;else songCursor=0;
    engine.seek(0);syncPosition();repaint();return;
  }
  halt();
}
void run() {
  if(recording())halt();
  else if(engine.playing)halt();
  else
    playNow();
}
TextButton menubar[7];
int activeHeading=-1,hoverHeading=-1,blockedHeading=-1,headingOpening=-1,headingGeneration=0;
uint32 headingSince=0;
int headingAtMouse() const {
  auto p=Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
  for(int i=0;i<7;++i)if(menubar[i].isShowing()&&menubar[i].getScreenBounds().contains(p))return i;
  return -1;
}
void openHeading(int i){
  if(i<0||i>=7||job||settings||recording())return;
  ++headingGeneration;
  if(activeHeading>=0)PopupMenu::dismissAllActiveMenus();
  activeHeading=i;headingOpening=i;
  appMenu(i);
  headingOpening=-1;
}
void pollHeadings(){
  int h=headingAtMouse();
  if(h!=blockedHeading)blockedHeading=-1;
  if(h!=hoverHeading){hoverHeading=h;headingSince=Time::getMillisecondCounter();}
  if(h<0||h==blockedHeading||job||settings||recording())return;
  if(activeHeading>=0){if(h!=activeHeading)openHeading(h);return;}
  auto* under=Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
  if(under!=&menubar[h]||Component::getCurrentlyModalComponent())return;
  if(Time::getMillisecondCounter()-headingSince>=200)openHeading(h);
}
#include "DeletePattern.h"
struct PatternPicker : TextButton {
  std::function<void()> context;
  void mouseDown(const MouseEvent& e)override{if(!e.mods.isPopupMenu())TextButton::mouseDown(e);}
  void mouseUp(const MouseEvent& e)override{
    if(e.mods.isPopupMenu()){if(context)context();return;}
    TextButton::mouseUp(e);
  }
  std::function<void(int)> cycle;
  void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w) override {
    if(cycle&&w.deltaY!=0&&!w.isInertial)cycle(w.deltaY<0?1:-1);
  }
} patternPick;
void cyclePattern(int direction){
  if(job||settings||recording()||!song.patterns.getNumChildren())return;
  int i=song.patterns.indexOf(beat.pattern);
  int next=jlimit(0,song.patterns.getNumChildren()-1,i+direction);
  if(next!=i)activatePattern(song.patterns.getChild(next));
}
void unifiedOptions(){
  PopupMenu rootMenu, midiMenu, resolutionMenu, themeMenu, startupMenu, generalMenu;
  rootMenu.addItem(1,"Audio Setup");
  auto midi=MidiInput::getAvailableDevices();
  for(int i=0;i<midi.size();++i)
    midiMenu.addItem(1000+i,midi[i].name,true,engine.devices.isMidiInputDeviceEnabled(midi[i].identifier));
  if(midi.isEmpty())midiMenu.addItem(999,"No MIDI inputs available",false);
  rootMenu.addSubMenu("MIDI Settings",midiMenu);
  int selected=0;auto file=root().getChildFile("display-resolution.txt");
  if(file.existsAsFile())selected=file.loadFileAsString().getIntValue();
  resolutionMenu.addItem(2000,"Fit display",true,selected==0);
  auto sizes=availableResolutions?availableResolutions():Array<int>{};
  for(int h:sizes)resolutionMenu.addItem(2000+h,String(h)+"p",true,selected==h);
  rootMenu.addSubMenu("Display Resolution",resolutionMenu);
  for(int i=0;i<Suite::themes().size();++i)
    themeMenu.addItem(3000+i,Suite::themes()[i],true,palette.getSelectedItemIndex()==i);
  rootMenu.addSubMenu("Color Themes",themeMenu);
  startupMenu.addItem(4000,"Startup & Layout...");
  startupMenu.addItem(4001,"Save Layout");
  startupMenu.addItem(4002,"Restore Factory Layout");
  rootMenu.addSubMenu("Startup & Layout",startupMenu);
  generalMenu.addItem(5000,"Production",true,browser&&!guide);
  generalMenu.addItem(5001,"Guided recording",true,guide);
  generalMenu.addItem(5002,"Full width",true,!browser&&!guide);
  generalMenu.addItem(5003,"Snap windows",true,snapping);
  generalMenu.addItem(5004,"Typing keyboard",true,typing.getToggleState());
  generalMenu.addItem(5005,"Refresh browser");
  generalMenu.addItem(5006,"Manage Plugins");
  generalMenu.addItem(5007,"Recovery projects");
  rootMenu.addSubMenu("General Preferences",generalMenu);
  menu(rootMenu,[this,midi,file](int n){
    if(n==1){setup(true);return;}
    if(n>=1000&&n<1000+midi.size()){
      auto id=midi[n-1000].identifier;
      engine.devices.setMidiInputDeviceEnabled(id,!engine.devices.isMidiInputDeviceEnabled(id));return;
    }
    if(n>=2000&&n<3000){
      if(applyResolution&&applyResolution(n-2000)){
        file.getParentDirectory().createDirectory();file.replaceWithText(String(n-2000));
      }else message="Display size is unavailable on this monitor";
      return;
    }
    if(n>=3000&&n<3000+palette.getNumItems()){palette.setSelectedItemIndex(n-3000,sendNotificationSync);return;}
    if(n==4000){workspaceOptions();return;}
    if(n==4001){saveLayout();saveLayout(userWorkspace());message="Layout saved";return;}
    if(n==4002){resetLayout();saveLayout();drawPage();return;}
    if(n>=5000&&n<=5002){browser=n==5000;guide=n==5001;return;}
    if(n==5003){magnet.triggerClick();return;}
    if(n==5004){typing.triggerClick();return;}
    if(n==5005){tree();return;}
    if(n==5006){managePlugins();return;}
    if(n==5007){auto f=sub("Recovery");f.revealToUser();}
  });
}

void appMenu(int i) {
  if(i==5){unifiedOptions();return;}
  PopupMenu m;
  StringArray list;
  const char *groups[] = {"New|Open|Save|Save as|Demo|Export|Takes",
                          "Undo|Redo|Clip operations|Remove track",
                          "Track or plug-in|Audio file|Mixer strip",
                          "New pattern|Duplicate pattern|Rename active pattern|Pattern / Song",
                          "Playlist|Beat Rack|Piano Roll|Mixer|Browser|Reset layout",
                          "Audio setup|Snap windows|Typing keyboard|Refresh browser|Manage Plugins|Recovery projects",
                          "Keyboard shortcuts|Recording guide|Check for updates|About KingKStudio|Expand Your Studio|Learning Center|Content status"};
  list.addTokens(groups[i], "|", "");
  if(i==0){
    PopupMenu types;
    types.addItem(1,"(Default)");types.addItem(90,"Empty");types.addItem(91,"User Layout");
    m.addSubMenu("New Project",types);
  }
  for (int j = i==0?1:0; j < list.size(); j++)
    m.addItem(j + 1, list[j]);
  if(i==5)m.addItem(7,"Startup & Layout");
  if(i==5){
    PopupMenu times;
    for(int mins:{0,1,2,5,10,15,30})times.addItem(100+mins,mins?String(mins)+" min":"Off",true,mins==autosaveMinutes);
    m.addSubMenu("Autosave interval",times);
  }
  if(i==0){
    PopupMenu projects;
    for(int j=0;j<recent.size();j++)if(File::isAbsolutePath(recent[j])){
      File f(recent[j]);projects.addItem(100+j,f.getFileNameWithoutExtension()+(f.existsAsFile()?String():" (missing)"),f.existsAsFile());
    }
    projects.addSeparator();projects.addItem(99,"Clear Recent Projects",recent.size()>0);
    m.addSubMenu("Open Recent",projects);
  }
  menu(m, [this, i](int n) {
    if(i==5&&n==7){workspaceOptions();return;}
    if(!i&&(n==90||n==91)){replace(false,{},n-89);return;}
    if(!i&&n==99){recent.clear();root().getChildFile("recent.txt").replaceWithText("");tree();return;}
    if(!i&&n>=100){if(n-100<recent.size())replace(false,File(recent[n-100]));return;}
    if (i == 0) {
      TextButton *b[] = {&fresh, &open, &save, &as, &example, &tabs[5], &folder};
      b[n - 1]->triggerClick();
    }
    if (i == 1) {
      TextButton *b[] = {&undo, &redo, &tabs[4], &erase};
      b[n - 1]->triggerClick();
    }
    if (i == 2) {
      if (n == 1)
        newTrack();
      if (n == 2)
        add.triggerClick();
      if (n == 3) {
        remember();
        ensureStrips(int(song.lanes.size()) + 1);
        selectLast();
        bankStart = mixerPosition(chosen);
        changed();
        openView(1);
      }
    }
    if (i == 3) {
      if (n <= 2) {
        remember();
        auto p = n == 1 ? bank.addPattern("Pattern " + String(song.patterns.getNumChildren() + 1))
                        : beat.pattern.createCopy();
        if (n == 2) {
          p.setProperty("id", Uuid().toString(), nullptr);
          p.setProperty("name", p["name"].toString() + " copy", nullptr);
          song.patterns.addChild(p, -1, nullptr);
        }
        activatePattern(p);
        changed();
        openView(2);
      }
      if (n == 3) {
        openView(2);
        renameActivePattern();
      }
      if (n == 4)
        setMode(!patternMode);
    }
    if (i == 4) {

      int ids[] = {0, 2, 3, 1};
      if (n <= 4)
        openView(ids[n - 1]);
      else if (n == 5)
        nav[0].triggerClick();
      else
        resetLayout();
    }
    if (i == 5) {
      if(n>=100){
        autosaveMinutes=n-100;autosaved=Time::getMillisecondCounter();
        root().getChildFile("autosave-minutes.txt").replaceWithText(String(autosaveMinutes));return;
      }
      if(n==6){
        PopupMenu files;files.addItem(1,"Unsaved project recovery folder");
        StringArray candidates;
        if(session!=File())candidates.add(session.getFullPathName());
        for(auto& path:recent)if(File::isAbsolutePath(path))candidates.addIfNotAlreadyThere(path);
        for(int j=0;j<candidates.size();++j){
          File original(candidates[j]);auto f=original.getSiblingFile("AUTOSV_"+original.getFileName());
          if(f.existsAsFile())files.addItem(j+2,f.getFullPathName());
        }
        menu(files,[this,candidates](int choice){
          if(choice==1){sub("Recovery").revealToUser();return;}
          File original(candidates[choice-2]);replace(false,original.getSiblingFile("AUTOSV_"+original.getFileName()));
        });return;
      }
      if (n == 1)
        prefs.triggerClick();
      if (n == 2)
        magnet.triggerClick();
      if (n == 3)
        typing.triggerClick();
      if (n == 4)
        tree();
      if (n == 5)
        managePlugins();
    }
    if (i == 6) {
      if(n==5||n==6){showStudioGuide(n==6);return;}
      if(n==7){
        auto report=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("KingKStudio/Content/Library.txt");
        if(!report.existsAsFile()||!report.startAsProcess())message="Content is being indexed. Please retry shortly.";
        return;
      }
      if (n == 4) {
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "About KingKStudio",
                                         "KingKStudio DAW\nv" JUCE_APPLICATION_VERSION_STRING);
        return;
      }
      if(n==3){
        auto helper=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory().getChildFile("CrownUpdates.exe");
        if(!helper.existsAsFile()||!helper.startAsProcess("--manual"))message="CrownUpdates.exe missing or unavailable.";
        return;
      }
      if (n == 1)
        message = "Space Play / Stop     F5 Playlist     F6 Rack     F7 Piano     F9 Mixer     "
                  "Middle-click tools";
      else
        nav[1].triggerClick();
    }
  });
}
void initSequence() {
  roll.seekRuler=[this](double beatTime){seekRoll(beatTime);};
  addAndMakeVisible(positionBar);
  positionBar.setBounds(380,71,146,12);
  positionBar.setTooltip("Song position  /  Click or drag to seek by measure");
  positionBar.setMouseCursor(MouseCursor::LeftRightResizeCursor);
  positionBar.jump=[this](double f){seekSong(f);};
  patternPick.context=[this]{patternContext(beat.pattern);};
  patternPick.cycle=[this](int delta){cyclePattern(delta);};
  btn(patternPick, {304, 91, 228, 27}, "Scroll to switch patterns. Click to select or create.", [this] {
    PopupMenu m;
    m.addItem(1, "New pattern");patternItems(m,2);
  });
  for (int i = 0; i < 7; i++) {
    auto title = StringArray{"File", "Edit", "Add", "Patterns", "View", "Options", "Help"}[i];
    menubar[i].setComponentID("menu");
    menubar[i].setButtonText(title);
    btn(menubar[i], {290 + 56 * i, 9, 55, 27}, title, [this, i] { openHeading(i); });
  }
  btn(pauseBtn,{6,44,56,54},"Pause and retain position",[this]{pauseNow();});
  pauseBtn.setComponentID("transport");
  btn(songBtn,{254,43,56,54},"Song arrangement",[this]{if(patternMode)setMode(false);});
  btn(modeBtn,{315,43,56,54},"Pattern sequencer",[this]{if(!patternMode)setMode(true);});
  songBtn.setComponentID("mode-icon");songBtn.getProperties().set("pattern",false);
  modeBtn.setComponentID("mode-icon");modeBtn.getProperties().set("pattern",true);
  toggle(songBtn,!patternMode);toggle(modeBtn,patternMode);
  btn(magnet, {1176, 92, 94, 27}, "Magnetic window alignment", [this] {
    snapping = !snapping;
    toggle(magnet, snapping);
  });
  toggle(magnet, snapping);
}
int findClip(int track, double t) const {
  for (int j = int(song.clips.size()) - 1; j >= 0; --j) {
    auto &c = song.clips[j];
    if (track == c.track && t >= c.start && t < c.start + song.length(c))
      return j;
  }
  return -1;
}
int arrangeSnap=1;
double snapTime(double t) {
  double s=snapBeats(arrangeSnap,4.*song.numerator/song.denominator)*60./song.bpm;
  return jmax(0.,s>0?std::round(t/s)*s:t);
}
double placementTime(double t)const{
  double s=snapBeats(arrangeSnap,4.*song.numerator/song.denominator)*60./song.bpm;
  return jmax(0.,s>0?std::floor(t/s+1.e-9)*s:t);
}
void stamp(ValueTree p, int track, double at) {
  if (!p.isValid())
    return;
  at = snapTime(at);
  auto id = p["id"].toString();
  song.clips.push_back({id, jlimit(0, 511, track), at, 0, false});
  selectedClip = int(song.clips.size()) - 1;
  paintUntil = at + song.period(id);
  song.active = id;
  changed();
}
void removeClip(int i) {
  if (!isPositiveAndBelow(i, int(song.clips.size())))
    return;
  remember();
  song.clips.erase(song.clips.begin() + i);
  selectedClip = dragClip = -1;
  changed();
}
void uniqueClip(int i) {
  if (!isPositiveAndBelow(i, int(song.clips.size())))
    return;
  auto p = song.patterns.getChildWithProperty("id", song.clips[i].pattern).createCopy();
  if(!p.isValid())return;
  remember();
  auto &c = song.clips[i];
  c.pattern = Uuid().toString();
  p.setProperty("id", c.pattern, nullptr);
  p.setProperty("name", p["name"].toString() + " variation", nullptr);
  song.patterns.addChild(p, -1, nullptr);
  activatePattern(p);
  changed();
}
// Audio clips own a rack. A pattern can drive several shared instrument racks.
// Keep the source generators and their inserts before the chosen bus.
std::vector<int> clipSources(bool audio,int i)const{
  if(audio)return {i};
  std::vector<int> sources;
  auto pat=song.patterns.getChildWithProperty("id",song.clips[i].pattern);
  for(auto c:pat.getChildWithName("Channels")){
    int id=number(c["instrument"].toString())-1;
    if(id>=0&&std::find(sources.begin(),sources.end(),id)==sources.end())sources.push_back(id);
  }
  return sources;
}
bool canAssignClip(const std::vector<int>& sources,int target){
  if(target==-1||target==int(song.lanes.size()))return target<512;
  if(!isPositiveAndBelow(target,int(song.lanes.size())))return false;
  auto& dst=song.lanes[target];
  if(dst.kind!="bus"&&dst.kind!="strip"&&dst.kind!="audio")return false;
  for(int i:sources){
    std::set<int> visited;
    if(reaches(target,i,visited)||song.lanes[i].send==dst.rack->id)return false;
  }
  return true;
}
void addClipRouting(PopupMenu& menu,bool audio,int i){
  auto sources=clipSources(audio,i);
  PopupMenu destinations;
  if(!audio&&!sources.empty())destinations.addSectionHeader("Routes shared instrument outputs");
  destinations.addItem(20000,"Master");
  destinations.addItem(20001,"New mixer track",song.lanes.size()<512);
  if(!audio)destinations.addItem(20002,"Use Beat Rack sample routing");
  for(int k=0;k<int(song.lanes.size());++k){
    if(!canAssignClip(sources,k))continue;
    auto& l=song.lanes[k];
    destinations.addItem(20100+k,String(k+1)+"   "+l.name,true,
      (audio?song.lanes[i].bus:song.clips[i].output)==l.rack->id);
  }
  menu.addSubMenu("Mixer track",destinations);
}
void assignClip(bool audio,int i,int cmd){
  if(recording()||job||!isPositiveAndBelow(i,audio?int(song.lanes.size()):int(song.clips.size())))return;
  if(!audio&&cmd==20002){remember();song.clips[i].output.clear();placement=song.clips[i];changed();return;}
  int target=cmd==20000?-1:cmd==20001?int(song.lanes.size()):cmd-20100;
  auto sources=clipSources(audio,i);
  if(!canAssignClip(sources,target)){message="Invalid destination or routing loop";return;}
  remember();ensureStrips(target+1);
  String id=target<0?String():song.lanes[target].rack->id;
  for(int src:sources)song.lanes[src].bus=id;
  if(!audio){
    auto& c=song.clips[i];c.output=target<0?String("MASTER"):id;
    auto pat=song.patterns.getChildWithProperty("id",c.pattern);
    for(auto ch:pat.getChildWithName("Channels"))
      if(number(ch["instrument"].toString()))ch.setProperty("output",id,nullptr);
    placement=c;audioSource.clear();
  }
  if(target>=0)bankStart=mixerPosition(target)/6*6;
  changed();refreshPage();
}
void instanceMenu(int i) {
  PopupMenu m;
  m.addItem(1, "Duplicate");
  m.addItem(2, "Make Unique");
  m.addItem(3, "Rename pattern");
  m.addItem(4, "Remove instance");
  m.addItem(5,"Open piano roll");
  m.addItem(6,"Open Beat Rack");
  m.addItem(7,"Mute",true,song.clips[i].muted);
  chopMenu(m);addClipRouting(m,false,i);
  m.addItem(8,"Export MIDI");editActions(m,0,i);
  clipAutomationMenu(m,false,i);
  m.addItem(9,"Quantize pattern to 1/16");
  m.addItem(16,"Transpose pattern +1");
  m.addItem(17,"Transpose pattern -1");
  for (int j = 0; j < 6; j++)
    m.addColouredItem(10 + j, "Color " + String(j + 1), tintFor(j));
  menu(m, [this, i](int n) {
    if(n>=31000&&n<32000){createClipAutomation(false,i,n-31000,true);return;}
    if(n>=30000){createClipAutomation(false,i,n-30000);return;}
    if(n==31){createClipAutomation(false,i);return;}
    if(n>=20000){assignClip(false,i,n);return;}
    if(n>=700){arrangeCommand(n);return;}
    if (!n||!isPositiveAndBelow(i, int(song.clips.size())))
      return;
    if(n>=600&&n<604){chop(false,i,n-600);return;}
    auto c = song.clips[i];
    auto p = song.patterns.getChildWithProperty("id", c.pattern);
    activatePattern(p,n==5);
    if (n == 1) {
      remember();
      c.start += song.length(c);
      song.clips.push_back(c);
      changed();
    }
    if (n == 2)
      requestUnique(false,i);
    if (n == 3) {
      openView(2);
      renameActivePattern();
    }
    if (n == 4)
      removeClip(i);
    if(n==5) openView(3);
    if(n==6) openView(2);
    if(n==7){remember();song.clips[i].muted=!c.muted;changed();}
    if(n==8)beat.midi.triggerClick();
    if(n==9||n==16||n==17){
      remember();
      for(auto ch:p.getChildWithName("Channels"))for(auto v:ch){
        if(n==9)v.setProperty("beat",jmin(beat.steps()*.25-.001,std::round(double(v["beat"])*4)*.25),nullptr);
        else v.setProperty("pitch",jlimit(0,127,int(v["pitch"])+(n==16?1:-1)),nullptr);
      }
      changed();
    }
    if (n >= 10 && n < 16) {
      remember();
      p.setProperty("colour", n - 10, nullptr);
      changed();
    }
  });
}
void drawInstances(Graphics &g, int track, int y, int rh) {
  for (int i = 0; i < int(song.clips.size()); i++) {
    auto &c = song.clips[i];
    if (c.track != track)
      continue;
    auto p = song.patterns.getChildWithProperty("id", c.pattern);
    auto col = c.muted ? dim : tintFor(int(p.getProperty("colour", 2)));
    double scale = (x1 - x0) / span();
    float x = float(x0 + (c.start - origin) * scale), width = float(song.length(c) * scale);
    if (x + width < x0 || x > x1)
      continue;
    Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(x0, y, x1 - x0, rh);
    g.setColour(col.darker(2.f));
    g.fillRoundedRectangle(x, y + 1, width - 1, rh - 3, 3);
    g.setColour(col.darker(.9f));
    g.fillRect(x, float(y + 2), width - 1, 16.f);
    g.setColour(ink);
    g.setFont(skin.font(12, true));
    if(width>=22)g.fillPath(clipArrow(int(x),y));
    g.drawText(p["name"].toString(), int(x) + 18, y + 2, jmax(1, int(width) - 19), 16,
               Justification::centredLeft);
    g.setColour(col);
    int ci = 0;
    for (auto ch : p.getChildWithName("Channels")) {
      for (auto n : ch) {
        double beatSeconds=60./song.bpm, period=song.period(c.pattern);
        double start=(double(n["beat"])-c.phaseBeats)*beatSeconds;
        double len=double(n["length"])*beatSeconds;
        if(period<=0)continue;
        start+=jmax(0.,std::floor((jmax(0.,origin-c.start)-start-len)/period))*period;
        for(;start<song.length(c)&&c.start+start<origin+span();start+=period){
          if(start+len<=0)continue;
          float xx=x+float(jmax(0.,start)*scale);
          float to=x+float(jmin(song.length(c),start+len)*scale);
          if(to>xx)g.fillRect(xx,float(y+20+((127-int(n["pitch"])+ci*4)%jmax(1,rh-25))),to-xx,2.f);
        }
      }
      ci++;
    }
    g.setColour(i == selectedClip ? ink : col);
    g.drawRoundedRectangle(x, y + 1, width - 1, rh - 3, 3, 1);
  }
}

// Strip positions are presentation only. Engine, MIDI and automation retain their rack IDs.
std::vector<int> mixerLayout(bool fill=false) const {
  std::vector<int> slots;
  bool hidden=std::any_of(song.lanes.begin(),song.lanes.end(),[](const Lane& l){return l.hiddenInstrument;});
  if(song.mixerOrder.isEmpty()&&!hidden){
    if(!fill)return slots;
    for(int i=0;i<int(song.lanes.size());++i)slots.push_back(i);
    return slots;
  }
  for(auto& id:song.mixerOrder){
    int i=number(id)-1;
    if(i>=0&&!song.lanes[i].hiddenInstrument && std::find(slots.begin(),slots.end(),i)==slots.end()) slots.push_back(i);
  }
  for(int i=0;i<int(song.lanes.size());++i)
    if(!song.lanes[i].hiddenInstrument&&std::find(slots.begin(),slots.end(),i)==slots.end()) slots.push_back(i);
  return slots;
}
int mixerPosition(int i) const {
  if(song.mixerOrder.isEmpty()&&!std::any_of(song.lanes.begin(),song.lanes.end(),[](const Lane& l){return l.hiddenInstrument;}))return i;
  auto order=mixerLayout();
  auto it=std::find(order.begin(),order.end(),i);
  return it==order.end()?i:int(it-order.begin());
}
void moveMixer(int i,int delta){
  int pos=mixerPosition(i),to=pos+delta;
  if(!isPositiveAndBelow(to,consoleCount()))return;
  remember();touchStrip(jmax(pos,to));
  auto slots=mixerLayout(true);
  std::swap(slots[pos],slots[to]);
  song.mixerOrder.clear();
  for(auto slot:slots)song.mixerOrder.add(song.lanes[slot].rack->id);
  bankStart=jlimit(jmax(0,to-visible+1),to,bankStart);
  chosen=i;dirty=true;refreshPage();repaint();
}
void nameMixer(int i){
  if(recording()||job)return;
  touchStrip(i);
  auto id=song.lanes[i].rack->id;
  auto a=new AlertWindow("Rename channel","",MessageBoxIconType::NoIcon,this);
  a->addTextEditor("name",song.lanes[i].name);
  a->addButton("Rename",1,KeyPress(KeyPress::returnKey));
  a->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
  a->enterModalState(true,ModalCallbackFunction::create([w=SafePointer<Desk>(this),a,id](int result){
    if(!result||!w||w->job||w->recording())return;
    int ix=w->number(id)-1;
    auto label=a->getTextEditorContents("name").trim();
    if(ix<0||label.isEmpty())return;
    w->remember();auto& l=w->song.lanes[ix];l.autoLabel.clear();l.name=label;
    w->dirty=true;w->sync();
  }),true);
}
void resetMixer(int i){
  remember();chosen=i;closeEditors();engine.suspend();forkRack();
  auto& l=lane();
  l.compression=l.gain=l.pan=l.wet=0;l.mute=l.solo=false;l.eq=ChannelEQ{};
  l.comp={};l.alignSamples=0;l.keySource.clear();l.crown={};l.bus.clear();l.send.clear();l.mixerColour=-1;l.mixerTint=0;
  std::erase_if(l.rack->slots,[](auto& slot){return !slot->desc.isInstrument;});
  for(auto p:song.patterns)for(auto c:p.getChildWithName("Channels"))
    if(c["instrument"].toString()==l.rack->id)c.removeProperty("output",nullptr);
  changed();engine.resume();sync();
}
struct StripColourPicker : Component {
  Image field{Image::RGB,190,130,true},hues{Image::RGB,190,16,true};
  Colour selected;
  float hue=0,saturation=0,value=1;
  std::function<void(Colour)> accept;
  std::function<void()> automatic;
  TextButton apply{"Apply"},autoButton{"Automatic"},cancel{"Cancel"};
  Rectangle<int> area{12,10,190,130},hueArea{12,149,190,16};
  void rebuild(){
    for(int y=0;y<field.getHeight();++y)for(int x=0;x<field.getWidth();++x)
      field.setPixelAt(x,y,Colour::fromHSV(hue,x/189.f,1.f-y/129.f,1.f));
  }
  StripColourPicker(Colour initial,std::function<void(Colour)> a,std::function<void()> reset)
      :selected(initial),accept(std::move(a)),automatic(std::move(reset)){
    hue=initial.getHue();saturation=initial.getSaturation();value=initial.getBrightness();
    rebuild();
    for(int x=0;x<190;++x)for(int y=0;y<16;++y)hues.setPixelAt(x,y,Colour::fromHSV(x/190.f,1,1,1));
    setSize(214,246);
    for(auto* b:{&apply,&autoButton,&cancel})addAndMakeVisible(b);
    apply.setBounds(8,211,62,27);autoButton.setBounds(75,211,76,27);cancel.setBounds(156,211,56,27);
    auto close=[this]{if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();};
    apply.onClick=[this,close]{auto fn=accept;auto c=selected;close();if(fn)fn(c);};
    autoButton.onClick=[this,close]{auto fn=automatic;close();if(fn)fn();};
    cancel.onClick=close;
  }
  void chooseAt(Point<int> p){
    if(area.contains(p)){
      saturation=(p.x-area.getX())/189.f;value=1.f-(p.y-area.getY())/129.f;
    }else if(hueArea.contains(p)){
      hue=(p.x-hueArea.getX())/190.f;rebuild();
    }else return;
    selected=Colour::fromHSV(hue,saturation,value,1);repaint();
  }
  Rectangle<int> draggingArea;
  void mouseDown(const MouseEvent& e)override{
    auto p=e.getPosition();draggingArea=area.contains(p)?area:hueArea.contains(p)?hueArea:Rectangle<int>{};chooseAt(p);
  }
  void mouseDrag(const MouseEvent& e)override{
    if(!draggingArea.isEmpty())chooseAt(draggingArea.getConstrainedPoint(e.getPosition()));
  }
  void mouseUp(const MouseEvent&)override{draggingArea={};}
  void paint(Graphics& g)override{
    // Paint the colour field directly so popup opacity cannot hide cached images.
    auto r=area.toFloat();
    g.setGradientFill(ColourGradient(Colours::white,r.getX(),0,Colour::fromHSV(hue,1,1,1),r.getRight(),0,false));
    g.fillRect(r);
    g.setGradientFill(ColourGradient(Colours::transparentBlack,0,r.getY(),Colours::black,0,r.getBottom(),false));
    g.fillRect(r);
    for(int j=0;j<6;++j){
      float x=hueArea.getX()+j*hueArea.getWidth()/6.f, right=hueArea.getX()+(j+1)*hueArea.getWidth()/6.f;
      g.setGradientFill(ColourGradient(Colour::fromHSV(j/6.f,1,1,1),x,0,Colour::fromHSV((j+1)%6/6.f,1,1,1),right,0,false));
      g.fillRect(x,float(hueArea.getY()),right-x+1,float(hueArea.getHeight()));
    }
    float x=area.getX()+saturation*189,y=area.getY()+(1-value)*129;
    g.setColour(Colours::black);g.drawEllipse(x-5,y-5,10,10,3);
    g.setColour(KksTheme::workspace(Colours::white));g.drawEllipse(x-5,y-5,10,10,1.5f);
    g.drawVerticalLine(hueArea.getX()+roundToInt(hue*189),146,168);
    g.setColour(selected);g.fillRoundedRectangle(12,177,190,23,3);
  }
};
void setMixerTint(const String& id,uint32_t colour){
  if(recording()||job)return;
  int ix=id.isEmpty()?-1:number(id)-1;if(id.isNotEmpty()&&ix<0)return;
  remember();
  if(ix<0)song.masterMixerTint=colour;
  else {song.lanes[ix].mixerTint=colour;if(!colour)song.lanes[ix].mixerColour=-1;}
  dirty=true;repaint();refreshPage();
}
KksTheme::Channel stripPalette(int i,int position){
  auto* lanePtr=i>=0&&i<int(song.lanes.size())?&song.lanes[i]:nullptr;
  auto tint=i<0?song.masterMixerTint:lanePtr?lanePtr->mixerTint:0;
  // The legacy automatic colour was derived from the index at paint time.
  Colour assigned(tint);
  if(!tint&&lanePtr&&lanePtr->mixerColour>=0)assigned=tintFor(lanePtr->mixerColour);
  return KksTheme::channel(KksTheme::workspaceIndex(),i<0?-1:position,assigned);
}
void openMixerColour(int i){
  if(recording()||job||i>=int(song.lanes.size()))return;
  String id=i>=0?song.lanes[i].rack->id:String();
  Colour initial=stripPalette(i,mixerPosition(i)).enabled;
  uint32_t tint=i<0?song.masterMixerTint:song.lanes[i].mixerTint;
  if(tint)initial=Colour(tint);
  auto set=[w=SafePointer<Desk>(this),id](uint32_t colour){if(w)w->setMixerTint(id,colour);};
  auto content=std::make_unique<StripColourPicker>(initial,[set](Colour c){set(c.getARGB());},[set]{set(0);});
  auto p=Desktop::getInstance().getMousePosition();
  CallOutBox::launchAsynchronously(std::move(content),Rectangle<int>(p.x,p.y,1,1),nullptr);
}
void masterStripMenu(){
  if(recording()||job)return;
  PopupMenu m;m.addSectionHeader("Master");m.addItem(1,"Channel color...");
  m.addItem(2,"Create automation clip");
  menu(m,[this](int n){if(n==1)openMixerColour(-1);else if(n==2)makeCurve(-1,0);});
}
int mixerStripAt(Point<int> p){
  if(p.y<159||p.y>=jmax(670,int(windows[1].body.getHeight()))||p.x<L()||p.x>=L()+(visible+1)*strip)return -2;
  int k=(p.x-L())/strip;if(!k)return -1;
  const int pos=bankStart+k-1;
  return isPositiveAndBelow(pos,consoleCount())?mixerIndexAt(pos,mixerLayout(true)):-2;
}
void selectMixerStrip(int i){
  masterSelected=i<0;
  if(i>=0){touchStrip(i);chosen=i;targetInstrument(song.lanes[i].rack->id);}
  sync();
}
void mixerMenu(int i){
  if(recording()||job)return;
  touchStrip(i);chosen=i;masterSelected=false;
  auto id=lane().rack->id;
  sync();
  PopupMenu m,properties,routing,processing,automation,render,organize,reset;
  m.addSectionHeader(lane().name);m.addItem(1,"Rename");m.addItem(10,"Channel Color...");m.addSeparator();presetItems(m);

  routing.addItem(4,"Output and sends...");routing.addItem(9,"Sidechain input...");
  processing.addItem(8,"Crown Compressor...",true,lane().comp.v[Comp::On]!=0);
  processing.addItem(7,"Channel compression   "+String(100*lane().compression,0)+"%...");
  automation.addItem(25,"Create automation clip...");automation.addItem(26,"Write automation...");
  render.addItem(20,lane().printed?"Unfreeze channel":"Freeze channel");
  render.addItem(21,"Render channel to audio");render.addItem(22,"Render selected region to audio",song.outPoint>song.inPoint);
  render.addItem(23,"Mark transients",bool(lane().data));render.addItem(24,"Phase alignment...");
  organize.addItem(2,"Move left",mixerPosition(i)>0);organize.addItem(3,"Move right",mixerPosition(i)+1<consoleCount());
  reset.addItem(5,"Reset channel...");reset.addItem(6,"Delete channel...");
  m.addSubMenu("Channel properties",properties);m.addSubMenu("Routing and sends",routing);
  m.addSubMenu("Processing and sidechain",processing);m.addSubMenu("Automation",automation);
  m.addSubMenu("Render and freeze",render);m.addSubMenu("Channel organization",organize);m.addSubMenu("Reset and delete",reset);
  menu(m,[this,id](int n){
    int ix=number(id)-1;if(ix<0)return;
    chosen=ix;masterSelected=false;
    if(n>=8101){rackPreset(n,false);return;}
    if(n==1)nameMixer(ix);
    else if(n==2||n==3)moveMixer(ix,n==2?-1:1);
    else if(n==4)routeMenu();
    else if(n==8)openCompressor(ix);
    else if(n==9)chooseKey(ix);
    else if(n>=20&&n<=22)trackPrint(ix,n==20,n==22);
    else if(n==23)detectHits(ix);
    else if(n==24)alignment(ix);
    else if(n==25||n==26)automationMenu(ix,n==26);
    else if(n==7){
      auto* w=new AlertWindow("Channel compression",lane().name+"   /   Stereo linked, -18 dBFS threshold",MessageBoxIconType::NoIcon);
      w->addTextEditor("amt",String(lane().compression*100,1),"Amount % (0 = off)");
      w->addButton("Apply",1);w->addButton("Cancel",0);
      w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<Desk>(this),id,w](int cmd){
        if(!s||!cmd||!s->number(id))return;
        s->remember();s->song.lanes[s->number(id)-1].compression=jlimit(0.f,1.f,w->getTextEditorContents("amt").getFloatValue()*.01f);s->changed();
      }),true);
    }
    else if(n==5)AlertWindow::showAsync(MessageBoxOptions().withTitle("Reset "+lane().name+"?")
      .withMessage("Remove effects and reset levels, EQ, color, output and send? Keep the instrument, media and automation.")
      .withButton("Reset").withButton("Cancel").withAssociatedComponent(this),
      [w=SafePointer<Desk>(this),id](int answer){
        if(w&&answer==1&&!w->job&&!w->recording()&&w->number(id))w->resetMixer(w->number(id)-1);
      });
    else if(n==6)requestRemoval(ix);
    else if(n==10)openMixerColour(ix);
  });
}
void requestRemoval(int i, bool confirmed = false) {
  if (!isPositiveAndBelow(i, int(song.lanes.size())) || recording() || job)
    return;
  auto id = song.lanes[i].rack->id;
  auto eraseRack = [w = SafePointer<Desk>(this), id](int answer) {
    if (!w || answer != 1 || w->recording() || w->job || !w->number(id))
      return;
    w->remember();
    w->releaseKeys();
    w->closeEditors();
    w->engine.armed = -1;
    StringArray ids{id};
    for (auto &l : w->song.lanes)
      if (l.parent == id)
        ids.add(l.rack->id);
    for (auto p : w->song.patterns)
      for (int j = p.getChildWithName("Channels").getNumChildren(); --j >= 0;) {
        auto channels = p.getChildWithName("Channels");
        auto c = channels.getChild(j);
        if (ids.contains(c["instrument"].toString()))
          channels.removeChild(j, nullptr);
        else if (ids.contains(c["dest"].toString()))
          c.removeProperty("dest", nullptr);
      }
    for (auto &l : w->song.lanes) {
      if (ids.contains(l.bus))
        l.bus.clear();
      if(ids.contains(l.keySource))l.keySource.clear();
      if (ids.contains(l.send))
        l.send.clear();
    }
    std::erase_if(w->song.envelopes,[&](auto& a){return ids.contains(a.rack);});
    for(auto& key:ids)w->song.mixerOrder.removeString(key);
    std::erase_if(w->song.lanes, [&](auto &l) { return ids.contains(l.rack->id); });
    w->beat.selected = 0;
    w->engine.midiTarget = -1;
    w->sync();
    w->changed();
  };
  if (confirmed) {
    eraseRack(1);
    return;
  }
  AlertWindow::showAsync(MessageBoxOptions()
                             .withTitle("Remove " + song.lanes[i].name + "?")
                             .withMessage(song.lanes[i].kind!="instrument" ? "Remove this channel, its effects, automation and associated clips? Source files stay on disk." : "This removes the instrument, its output returns and linked "
                                          "notes in all patterns. The installed plug-in stays on disk.")
                             .withButton("Remove")
                             .withButton("Cancel")
                             .withAssociatedComponent(this),
                         eraseRack);
}
String emptyLabel(int i)const{return "(Insert "+String(i+1)+")";}
bool genericStrip(int i)const{
  auto& t=song.lanes[i];return t.kind=="strip"&&(t.name==emptyLabel(i)||t.name=="Insert "+String(i+1)||t.name.isEmpty());
}
int owners(int i,ValueTree* only=nullptr)const{
  auto id=song.lanes[i].rack->id;int n=0;
  for(auto pat:song.patterns)for(auto c:pat.getChildWithName("Channels"))
    if(c["instrument"].toString()==id||c["dest"].toString()==id||c["sourceStrip"].toString()==id){++n;if(only)*only=c;}
  for(auto& clip:song.clips)if(clip.output==id)++n;
  for(auto& t:song.lanes)if(t.bus==id||t.send==id||t.parent==id||t.keySource==id)++n;
  return n;
}
bool vacant(int i)const{
  auto& t=song.lanes[i];
  if(t.keySource.isNotEmpty()||t.comp.v[Comp::On]||t.alignSamples||t.printed||!genericStrip(i)||t.data||t.sound.valid()||t.rack->split||!t.rack->slots.empty()||t.bus.isNotEmpty()||t.parent.isNotEmpty()||
    t.send.isNotEmpty()||t.pattern.isNotEmpty()||t.gain||t.pan||t.wet||t.mute||t.solo||t.colour||t.mixerColour>=0||t.mixerTint||t.eq.bypass||owners(i)||engine.armed==i)return false;
  ChannelEQ defaults;
  for(int j=0;j<3;j++){auto b=t.eq.bands[j];if(b.db||b.q!=1||b.bypass||b.hz!=defaults.bands[j].hz)return false;}
  for(auto& a:song.envelopes)if(a.rack==t.rack->id)return false;
  return true;
}
int availableStrip(){
  int n=int(song.lanes.size());for(int i=0;i<n;++i)if(vacant(i))return i;
  if(n>=512)return -1;ensureStrips(n+1);return n;
}
void refreshNames(){
  for(int i=0;i<int(song.lanes.size());++i){
    auto& t=song.lanes[i];if(t.kind!="strip"&&t.kind!="instrument")continue;
    if(t.name!=t.autoLabel&&!genericStrip(i))continue;
    ValueTree src;int n=owners(i,&src);
    if(n==1&&src.isValid()){t.autoLabel=src["name"].toString();t.name=t.autoLabel;}
    else if(!n&&t.kind=="strip"){t.name=emptyLabel(i);t.autoLabel.clear();}
  }
}
void allocateSample(ValueTree c){
  // New samples go directly to Master until explicitly assigned.
  c.removeProperty("dest",nullptr);
}
// Public strip numbers follow the visible mixer order. Routing remains keyed
// by rack UUID, including projects with a previously reordered mixer.
int displayChannel(int raw)const{if(raw>0&&raw<=int(song.lanes.size())&&song.lanes[raw-1].hiddenInstrument)return 0;return raw>0&&raw<=int(song.lanes.size())?mixerPosition(raw-1)+1:raw;}
// A virtual strip is appended after the existing lanes, including hidden instruments.
int mixerIndexAt(int position,const std::vector<int>& layout)const{
  if(position<int(layout.size()))return layout[position];
  return int(song.lanes.size())+position-int(layout.size());
}
int channelAt(int display)const{
  if(display==0)return 0;
  if(display<0||display>consoleCount())return -1;
  return mixerIndexAt(display-1,mixerLayout(true))+1;
}
void setAssignment(ValueTree c, int i,bool reroute=false) {
  if (!c.getParent().isValid() || i < 0)
    return;
  int ins = number(c["instrument"].toString());
  int from=(ins?ins:number(c["sourceStrip"].toString())?number(c["sourceStrip"].toString()):number(c["dest"].toString()))-1;
  int to=i-1;
  if(!ins&&i==number(c["dest"].toString()))return;
  if(ins&&to>=0&&to!=from&&to<int(song.lanes.size())){std::set<int> seen;if(reaches(to,from,seen)){message="Routing loop prevented";return;}}
  if(!reroute&&!ins&&from>=0&&to!=from){

    bool dedicated=owners(from)==1&&(song.lanes[from].kind=="strip"||song.lanes[from].kind=="instrument")&&engine.armed!=from;
    if(dedicated){
      if(to>=0&&to<int(song.lanes.size())){
        std::set<int> seen;if(reaches(to,from,seen)){message="Routing loop prevented";return;}
      }
      // Keep the owned processing on its original strip and feed the new
      // destination after it. Never overwrite the destination's insert rack.
      releaseKeys();remember();ensureStrips(i);
      song.lanes[from].bus=i?song.lanes[to].rack->id:String();
      c.setProperty("sourceStrip",song.lanes[from].rack->id,nullptr);
      c.setProperty("dest",i?song.lanes[to].rack->id:String(),nullptr);
      c.removeProperty("routeTarget",nullptr);
      chosen=bound=to<0?from:to;masterSelected=to<0;
      bankStart=jmax(0,mixerPosition(jmax(0,chosen))+1-visible);sync();changed();return;
    }
    if(!dedicated&&!reroute){
      // Shared strips cannot be moved without affecting the other sources.
      reroute=true;
    }
  }
  if(!ins&&c.hasProperty("sourceStrip")&&to==from&&from>=0){
    releaseKeys();remember();song.lanes[from].bus.clear();c.removeProperty("sourceStrip",nullptr);
    c.setProperty("dest",song.lanes[from].rack->id,nullptr);
    sync();changed();return;
  }
  if (!ins && i && i <= int(song.lanes.size()) && song.lanes[i - 1].kind == "instrument") {
    message = "Select a sample mixer strip or bus.";
    return;
  }
  if (ins && i && i <= int(song.lanes.size()) && i != ins && song.lanes[i - 1].kind != "strip" &&
      song.lanes[i - 1].kind != "bus") {
    message = "Select a numbered insert or bus.";
    return;
  }
  releaseKeys();remember();
  ensureStrips(i);
  auto id = i ? song.lanes[i - 1].rack->id : String();
  if (ins) {
    song.lanes[ins - 1].bus = i == ins ? String() : id;
    c.setProperty("output", i == ins ? String("self") : id, nullptr);
  } else
    {c.setProperty("dest", id, nullptr);c.removeProperty("routeTarget",nullptr);c.removeProperty("sourceStrip",nullptr);}
  if (i) {
    chosen = i - 1;
    bankStart = jmax(0, mixerPosition(i-1)+1 - visible);
    bound = chosen;
  }
  sync();
  changed();
}
ValueTree noteClipboard;
void openChannelColour(ValueTree c){
  auto set=[w=SafePointer<Desk>(this),c](uint32_t col) mutable {
    if(!w||c.getParent()!=w->beat.channels())return;
    w->remember();
    if(col)c.setProperty("colour",int(col),nullptr);else c.removeProperty("colour",nullptr);
    w->changed();w->beat.repaint();
  };
  Colour initial=Colour(uint32_t(int(c.getProperty("colour",int(tintFor(0).getARGB())))));
  auto picker=std::make_unique<StripColourPicker>(initial,[set](Colour col)mutable{set(col.getARGB());},[set]()mutable{set(0);});
  auto p=Desktop::getInstance().getMousePosition();
  CallOutBox::launchAsynchronously(std::move(picker),Rectangle<int>(p.x,p.y,1,1),nullptr);
}
void channelEdit(ValueTree c, int n) {
  if(n==46){openChannelColour(c);return;}
  if(n==47||n==48){
    auto channels=beat.channels();int from=channels.indexOf(c),to=from+(n==47?-1:1);
    if(from>=0&&to>=0&&to<channels.getNumChildren()){
      remember();channels.moveChild(from,to,&bank.undo);beat.selected=to;changed();
    }
    return;
  }
  if (!c.isValid() || c.getParent() != beat.channels())
    return;
  if (n == 20 || n == 21) {
    noteClipboard = c.createCopy();
    if (n == 20)
      return;
  }
  if (n == 24) {
    auto clone = c.createCopy();
    clone.removeProperty("layerOwner",nullptr);
    int ins = number(c["instrument"].toString());
    remember();
    if (ins) {
      auto l = song.lanes[ins - 1];
      if (l.rack->split) {
        message = "Clone before splitting instrument outputs.";
        return;
      }
      int target=availableStrip();if(target<0)return;
      cloneRack(l);
      l.name += " copy";l.autoLabel=l.name;
      clone.setProperty("instrument", l.rack->id, nullptr);
      song.lanes[target]=l;
    }else if(c["path"].toString().isNotEmpty()){
      int target=availableStrip();if(target<0)return;
      clone.setProperty("dest",song.lanes[target].rack->id,nullptr);
    }
    clone.setProperty("name", c["name"].toString() + " copy", nullptr);
    beat.channels().addChild(clone, -1, nullptr);
    beat.selected = beat.channels().getNumChildren() - 1;
    beat.row0 = jmax(0, beat.selected - beat.rows() + 1);
    sync();
    changed();
    return;
  }
  auto &u = bank.undo;
  u.beginNewTransaction("Channel edit");
  if (n >= 40 && n < 46)
    c.setProperty("colour", int(tintFor(n - 40).getARGB()), &u);
  else if (n == 26)
    c.removeProperty("layer", &u);
  else {
    if (n == 22 && !noteClipboard.isValid())
      return;
    for (int j = c.getNumChildren(); --j >= 0;)
      if (c.getChild(j).hasType("Note"))
        c.removeChild(j, &u);
    if (n == 22) {
      for (auto a : noteClipboard)
        if (a.hasType("Note") && double(a["beat"]) * 4 < beat.steps())
          c.addChild(a.createCopy(), -1, &u);
    }
    if (n == 32 || n == 34 || n == 38)
      for (int j = 0; j < beat.steps(); j += n - 30)
        bank.addNote(c, c["path"].toString().isEmpty() ? 36 : 60, j * .25, beat.length, beat.velocity);
  }
  u.beginNewTransaction();
  changed();
  beat.repaint();
  roll.repaint();
}
void addLayer(){
  remember();releaseKeys();
  beat.addChannel({});
  auto source=beat.active();
  source.setProperty("layerID",Uuid().toString(),nullptr);
  source.setProperty("name","Layer",nullptr);
  beat.row0=jmax(0,beat.selected-beat.rows()+1);
  changed();beat.repaint();
}
bool linkChild(ValueTree layer,ValueTree c,bool add){
  if(!isLayer(layer)||!playableChild(c)||c.getParent()!=layer.getParent())return false;
  auto owner=c["layerOwner"].toString();
  auto id=layer["layerID"].toString();
  auto list=layerChildren(layer,false);
  if(add){
    if(owner.isNotEmpty())return false;
    for(auto other:list)if(c["instrument"].toString().isNotEmpty()&&other["instrument"]==c["instrument"])return false;
    remember();c.setProperty("layerOwner",id,nullptr);
    c.setProperty("layerOrder",list.empty()?0:int(list.back()["layerOrder"])+1,nullptr);
  }else{
    if(owner!=id)return false;
    remember();
    for(auto key:{"layerOwner","layerOrder","layerMute","layerSolo","layerTune","layerVelocity"})c.removeProperty(key,nullptr);
  }
  changed();return true;
}
void moveChild(ValueTree source,int pos,int delta){
  auto list=layerChildren(source,false);
  if(!isPositiveAndBelow(pos,int(list.size()))||!isPositiveAndBelow(pos+delta,int(list.size())))return;
  remember();std::swap(list[pos],list[pos+delta]);
  int ix=0;for(auto c:list)c.setProperty("layerOrder",ix++,nullptr);
  changed();
}
void childLevels(ValueTree c){
  int ix=number(c["instrument"].toString())-1;
  auto* a=new AlertWindow(c["name"].toString(),ix<0?"Sample controls":"Instrument mixer controls",MessageBoxIconType::NoIcon,this);
  a->addTextEditor("gain",String(ix<0?float(c.getProperty("volume",1.))*100:song.lanes[ix].gain,2),ix<0?"Volume (%)":"Gain (dB)");
  a->addTextEditor("pan",String((ix<0?float(c["pan"]):song.lanes[ix].pan)*100,1),"Pan (-100 to 100)");
  a->addTextEditor("tune",String(int(c["layerTune"])),"Layer tuning (semitones)");
  a->addTextEditor("velocity",String(int(c.getProperty("layerVelocity",100))),"Layer velocity (%)");
  a->addButton("Apply",1,KeyPress(KeyPress::returnKey));a->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
  a->enterModalState(true,ModalCallbackFunction::create([w=SafePointer<Desk>(this),a,c](int ok)mutable{
    if(!w||!ok||w->job||w->recording()||c.getParent()!=w->beat.channels())return;
    w->remember();
    auto value=[a](String key){return a->getTextEditorContents(key).getFloatValue();};
    auto gain=value("gain"),pan=jlimit(-1.f,1.f,value("pan")*.01f);
    int i=w->number(c["instrument"].toString())-1;
    if(i>=0){w->song.lanes[i].gain=jlimit(-60.f,12.f,gain);w->song.lanes[i].pan=pan;}
    else {c.setProperty("volume",jlimit(0.f,2.f,gain*.01f),nullptr);c.setProperty("pan",pan,nullptr);}
    c.setProperty("layerTune",jlimit(-48,48,roundToInt(value("tune"))),nullptr);
    c.setProperty("layerVelocity",jlimit(0,200,roundToInt(value("velocity"))),nullptr);
    w->changed();w->refreshPage();
  }),true);
}
void layerMenu(ValueTree source){
  PopupMenu m,add;
  auto list=layerChildren(source,false);
  std::vector<ValueTree> options;
  for(auto c:beat.channels())if(playableChild(c)&&c["layerOwner"].toString().isEmpty()){
    options.push_back(c);add.addItem(10000+int(options.size()),c["name"].toString());
  }
  m.addSectionHeader(source["name"].toString()+" / Children");
  m.addSubMenu("Add Beat Rack child",add,!options.empty());
  if(options.empty())m.addSectionHeader("Add a sample or instrument to the rack first");
  int i=0;
  for(auto c:list){
    PopupMenu sub;int base=100+i*10;
    sub.addItem(base,"Volume / pan / tuning / velocity...");
    sub.addItem(base+1,"Mute",true,bool(c["layerMute"]));
    sub.addItem(base+2,"Solo",true,bool(c["layerSolo"]));
    sub.addItem(base+3,"Mixer assignment...",true);
    sub.addItem(base+4,"Move up",i>0);
    sub.addItem(base+5,"Move down",i+1<int(list.size()));
    sub.addItem(base+6,"Remove from Layer");
    m.addSubMenu(String(++i)+"   "+c["name"].toString()+"   /   FX "+String(beat.assignment(c)),sub);
  }
  m.addSeparator();m.addItem(8,"Piano Roll");m.addItem(7,"Rename");m.addItem(2,"Remove Layer only");
  menu(m,[this,source,list,options](int n){
    if(source.getParent()!=beat.channels())return;
    if(n>10000){linkChild(source,options.at(n-10001),true);return;}
    if(n<100){if(n==8)openView(3);else channelAction(source,n);return;}
    int pos=(n-100)/10;auto c=list.at(pos);
    if(c.getParent()!=beat.channels())return;
    switch(n%10){
      case 0:childLevels(c);break;
      case 1:case 2:{auto id=n%10==1?"layerMute":"layerSolo";remember();c.setProperty(id,!bool(c[id]),nullptr);changed();break;}
      case 3:channelAction(c,6);break;
      case 4:case 5:moveChild(source,pos,n%10==4?-1:1);break;
      case 6:linkChild(source,c,false);break;
    }
  });
}
void channelAction(ValueTree c, int op) {
  if(isLayer(c)&&op!=2&&op!=7){
    if(op==5)openView(3);else if(op!=0)layerMenu(c);
    return;
  }
  int ins = number(c["instrument"].toString()), ix = beat.assignment(c);
  syncRoll();
  if (op == 2) {
    if (ins)
      requestRemoval(ins - 1);
    else {
      remember();
      if(isLayer(c))for(auto child:layerChildren(c,false)){
        for(auto key:{"layerOwner","layerOrder","layerMute","layerSolo","layerTune","layerVelocity"})child.removeProperty(key,nullptr);
      }
      beat.channels().removeChild(c, nullptr);
      beat.selected = 0;
      changed();
    }
    return;
  }
  if (op == 11) {
    message = "Mixer assignment   /   Wheel to change    Shift-click to enter    Double-click to focus";
    if (ix) {
      chosen = ix - 1;
      bound = chosen;
      bankStart = jmax(0, mixerPosition(ix-1)+1 - visible);
      sync();
    }
    return;
  }
  if (op == 3) {
    beat.route(c);
    return;
  }
  if (op == 4 || op == 0) {
    if (ix) {
      chosen = ix - 1;
      bound = chosen;
      bankStart = jmax(0, mixerPosition(ix-1)+1 - visible);
      sync();
    }
    if (op == 4)
      openView(1);
    else if (!ins && beat.preview)
      beat.preview(File(c["path"].toString()));
    return;
  }
  if (op == 5) {
    if(c["path"].toString().isNotEmpty()){showBeatSample(c);return;}
    if (ins && song.lanes[ins - 1].sound.valid()) {
      showInstrument(ins - 1);
      return;
    }
    if (ins && !song.lanes[ins - 1].rack->slots.empty())
      openEditor(song.lanes[ins - 1].rack->slots.front());
    else
      openView(3);
    return;
  }
  if (op == 6 || op == 7) {
    auto a = new AlertWindow(op == 6 ? "Mixer assignment" : "Channel name",
                             op == 6 ? String("0 = Master, 1 to ")+String(consoleCount()) : String(), MessageBoxIconType::NoIcon, this);
  a->addTextEditor("value", op == 6 ? String(beat.displayAssignment?beat.displayAssignment(c):ix) : c["name"].toString());
    if (op == 6)
      a->getTextEditor("value")->setInputRestrictions(String(consoleCount()).length(), "0123456789");
    a->addButton("Apply", 1, KeyPress(KeyPress::returnKey));
    a->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    a->enterModalState(
        true, ModalCallbackFunction::create([s = SafePointer<Desk>(this), a, c, op](int n) mutable {
          if (!s || !n)
            return;
          auto v = a->getTextEditorContents("value").trim();
          if (v.isEmpty())
            return;
          if (op == 6)
            s->setAssignment(c, s->channelAt(v.getIntValue()));
          else {
            s->remember();
            c.setProperty("name", v, nullptr);
            int ix = s->number(c["instrument"].toString());
            if(ix&&s->song.lanes[ix-1].name==s->song.lanes[ix-1].autoLabel)s->refreshNames();
            s->changed();
          }
        }),
        true);
    return;
  }
  PopupMenu m;
  m.addItem(5, ins ? "Open instrument" : "Sample settings");
  m.addItem(8, "Piano Roll");
  m.addItem(7, "Rename");
  m.addItem(6, "Mixer number");
  m.addItem(3, "Routing list");
  m.addItem(4, "Focus mixer");
  m.addItem(9, "Replace sample", !ins);
  m.addItem(10, "Split KKD to Mixer", ins > 0 && !song.lanes[ins - 1].sound.valid());
  PopupMenu notes, fill;
  m.addItem(46,"Channel color...");
  m.addItem(47,"Move channel up",beat.channels().indexOf(c)>0);
  m.addItem(48,"Move channel down",beat.channels().indexOf(c)+1<beat.channels().getNumChildren());
  m.addItem(24, "Clone channel", !ins || !song.lanes[ins - 1].rack->split);
  m.addItem(25, c.hasProperty("layer") ? "Replace sample layer" : "Add sample layer");
  if (c.hasProperty("layer"))
    m.addItem(26, "Remove layer");
  for (int j : {2, 4, 8})
    fill.addItem(30 + j, "Every " + String(j) + " steps");
  m.addSubMenu("Fill", fill);
  notes.addItem(20, "Copy notes");
  notes.addItem(21, "Cut notes");
  notes.addItem(22, "Paste notes", noteClipboard.isValid());
  notes.addItem(23, "Clear pattern notes");
  m.addSubMenu("Notes", notes);
  m.addSeparator();
  m.addItem(2, "Delete channel");
  if(!ins&&!isLayer(c)&&c["path"].toString().isEmpty()){
    m.addItem(18,"Play with Crown Guitar");m.addItem(19,"Play with Crown Bass");
  }
  if (ins) {
    PopupMenu options;
    options.addItem(18,"Crown Guitar");options.addItem(19,"Crown Bass");
    options.addItem(100, "KingKDrums / system installation");
    for (int j = 0; j < int(catalog.size()); j++)
      if (catalog[j].isInstrument && !legacyStrings(catalog[j]) && !blocked(catalog[j]))
        options.addItem(101 + j,
                        catalog[j].name + " " + catalog[j].version + " " + catalog[j].fileOrIdentifier);
    m.addSubMenu("Replace instrument", options);
  }
  menu(m, [this, c, ins](int n) mutable {
    if(n==18||n==19){
      if(!c.isValid()||c.getParent()!=beat.channels())return;
      beat.selected=beat.channels().indexOf(c);
      addFactory(patchCount-(n==18?3:2),true);
      return;
    }
    if (n >= 100 && ins) {
      auto f = std::make_shared<Slot>();
      f->desc = n == 100 ? description(standard("KingKDrums")) : catalog[n - 101];
      if (blocked(f->desc) || !f->desc.isInstrument || !f->load(engine.sr)) {
        message = "Cannot load replacement. Current instrument kept.";
        return;
      }
      chosen = ins - 1;
      if (lane().rack->split && !f->split()) {
        message = "Replacement needs matching output pairs.";
        return;
      }
      remember();
      releaseKeys();
      closeEditors();
      forkRack();
      if (lane().sound.valid()) {
        lane().sound = {};
        lane().rack->slots.insert(lane().rack->slots.begin(), f);
      } else if (lane().rack->slots.empty())
        lane().rack->slots.push_back(f);
      else
        lane().rack->slots.front() = f;
      lane().name = f->desc.name;
      c.setProperty("name", lane().name, nullptr);
      sync();
      changed();
      openEditor(f);
      return;
    }
    if (n >= 20 && n != 25) {
      channelEdit(c, n);
      return;
    }
    if (n == 5 && !ins) {
      channelAction(c, 0);
      return;
    }
    if (n == 8)
      openView(3);
    else if (n == 10 && ins) {
      chosen = ins - 1;
      chooseDrumOutputs();
    } else if (n == 9 || n == 25) {
      chooser = std::make_unique<FileChooser>(n == 25 ? "Layer a sample" : "Choose replacement audio",
                                              packRoot(), "*.wav;*.aif;*.aiff;*.flac");
      chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                           [this, c, n](auto &fc) mutable {
                             auto f = fc.getResult();
                             if (f.existsAsFile() && c.getParent() == beat.channels()) {
                               Lane sample;
                               sample.file = f;
                               if (!lib.read(sample)) {
                                 message = "Cannot read sample";
                                 return;
                               }
                               remember();
                               c.setProperty(n == 25 ? "layer" : "path", f.getFullPathName(), nullptr);
                               if(n==9)c.setProperty("name",f.getFileNameWithoutExtension(),nullptr);
                               changed();
                             }
                           });
    } else
      channelAction(c, n);
  });
}
struct Secondary : TextButton {
  std::function<void(int)> patternWheel;

  using TextButton::TextButton;
  std::function<void()> renameMixer;
  std::function<void(bool)> secondary;
  std::function<void(Point<int>,bool)> insertDrag;
  std::function<void(Point<int>)> insertSelect;
  bool insertDown=false,insertMoved=false;
  void mouseDrag(const MouseEvent& e) override {
    if(insertDown&&insertDrag&&e.mouseWasDraggedSinceMouseDown()){
      insertMoved=true;insertDrag(e.getScreenPosition(),false);return;
    }
    TextButton::mouseDrag(e);
  }
  void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w) override {
    if(patternWheel){if(w.deltaY!=0&&!w.isInertial)patternWheel(w.deltaY<0?1:-1);return;}
    TextButton::mouseWheelMove(e,w);
  }
  Colour mixerFill;
  void paintButton(Graphics& g,bool over,bool down)override{
    if(!mixerFill.isTransparent()){
      auto fill=down?mixerFill.darker(.15f):over?mixerFill.brighter(.1f):mixerFill;
      g.setColour(fill);
      g.fillRoundedRectangle(getLocalBounds().toFloat(),2.f);
      g.setColour(KksTheme::inkOn(fill));
      if(getToggleState())g.drawRect(getLocalBounds(),1);
      g.setFont(getLookAndFeel().getTextButtonFont(*this,getHeight()));
      g.drawFittedText(getButtonText(),getLocalBounds().reduced(2,1),Justification::centred,1,.7f);
      return;
    }
    TextButton::paintButton(g,over,down);
  }
  bool contextDown=false;
  void mouseDown(const MouseEvent &e) override {
    if(insertSelect&&e.mods.isLeftButtonDown())insertSelect(e.getScreenPosition());
    if(renameMixer&&e.mods.isLeftButtonDown()&&e.getNumberOfClicks()==2){renameMixer();return;}
    if(secondary&&e.mods.isRightButtonDown()){contextDown=true;return;}
    if(secondary&&e.mods.isMiddleButtonDown()){secondary(false);return;}
    insertDown=bool(insertDrag)&&e.mods.isLeftButtonDown();insertMoved=false;
    TextButton::mouseDown(e);
  }
  void mouseUp(const MouseEvent& e) override {
    if(insertDown){
      insertDown=false;
      if(insertMoved){insertMoved=false;setState(Button::buttonNormal);
        if(insertDrag)insertDrag(e.getScreenPosition(),true);return;}
    }
    if(contextDown){
      contextDown=false;
      if(secondary&&!e.mouseWasDraggedSinceMouseDown())secondary(true);
      return;
    }
    TextButton::mouseUp(e);
  }
};
void forkRack() {
  auto old = lane().rack;
  auto freshRack = std::make_shared<Rack>();
  freshRack->id = old->id;
  freshRack->split = old->split;
  freshRack->slots = old->slots;
  freshRack->mixerRows = old->mixerRows;
  freshRack->rate = old->rate;
  lane().rack = freshRack;
}
// Channel numbers are lane indices, independent of the optional visual mixer order.
bool freeDrumStrip(int i)const{
  if(!isPositiveAndBelow(i,512)||i==chosen)return false;
  if(i>=int(song.lanes.size()))return true;
  const auto& l=song.lanes[i];
  if(!vacant(i)||l.file!=File()||l.printPath!=File()||l.compression||l.ramp||
     l.comp.v!=Comp{}.v||song.suite.moves.count(l.rack->id))return false;
  // Also protect configured native processing, even when bypassed.
  XmlElement current("Strip"),defaults("Strip");
  l.crown.save(current);CrownBands{}.save(defaults);
  return current.isEquivalentTo(&defaults,false);
}
void routeToFreeStrip(ValueTree c){
  for(int i=1;i<512;++i)if(freeDrumStrip(i)){
    setAssignment(c,i+1);return;
  }
  message="No free Mixer track available";
}
std::vector<int> drumBlock()const{
  // Resolve displayed destinations to stable lane IDs without moving existing strips.
  auto layout=mixerLayout(true);
  int parentIndex=chosen;
  if(chosen>=0&&chosen<int(song.lanes.size())){
    const auto& instrument=song.lanes[chosen];
    if(instrument.hiddenInstrument&&instrument.bus.isNotEmpty())parentIndex=number(instrument.bus)-1;
    else if(instrument.hiddenInstrument)return {};
  }
  auto parent=std::find(layout.begin(),layout.end(),parentIndex);
  if(parent==layout.end())return {};
  int position=int(parent-layout.begin())+1;
  std::vector<int> targets;
  for(int j=0;j<12;++j){
    int index=mixerIndexAt(position+j,layout);
    if(!freeDrumStrip(index))return {};
    targets.push_back(index);
  }
  return targets;
}
bool drumTarget(int i)const{
  if(!isPositiveAndBelow(i,512)||i==chosen)return false;
  if(i>=int(song.lanes.size()))return i<512;
  auto& l=song.lanes[i];
  return vacant(i)||(genericStrip(i)&&!owners(i)&&!l.data&&!l.sound.valid()&&!l.rack->split&&
    l.bus.isEmpty()&&l.send.isEmpty()&&l.parent.isEmpty()&&l.pattern.isEmpty()&&engine.armed!=i&&
    std::none_of(l.rack->slots.begin(),l.rack->slots.end(),[](auto& s){return s->desc.isInstrument;}));
}
struct DrumRoutes : Component {
  ComboBox boxes[12];
  Label labels[12];
  Label hint;
  TextButton confirm{"Confirm"},cancel{"Cancel"};
  DrumRoutes(Desk& desk,Insert fx){
    setSize(526,302);
    StringArray names;
    const auto defaults=desk.drumBlock();
    std::vector<int> eligible;
    for(int i=0;i<jmin(512,int(desk.song.lanes.size())+12);++i)
      if(desk.freeDrumStrip(i)){
        names.add("Insert "+String(i+1)+(i<int(desk.song.lanes.size())&&!desk.song.lanes[i].rack->slots.empty()?" + FX":""));
        eligible.push_back(i);
      }
    for(int j=0;j<12;++j){
      int x=6+260*(j/6),y=8+36*(j%6);
      auto& box=boxes[j];auto& label=labels[j];
      addAndMakeVisible(label);addAndMakeVisible(box);
      label.setBounds(x,y,116,28);box.setBounds(x+116,y,136,28);
      label.setText(fx->plugin->getBus(false,j+1)->getName(),dontSendNotification);
      for(int k=0;k<names.size();++k)box.addItem(names[k],eligible[k]+1);
      if(defaults.size()==12)box.setSelectedId(defaults[j]+1,dontSendNotification);
      box.onChange=[this]{validate();};
    }
    addAndMakeVisible(hint);hint.setBounds(6,225,512,30);
    addAndMakeVisible(confirm);addAndMakeVisible(cancel);
    confirm.setBounds(282,264,110,30);cancel.setBounds(400,264,116,30);
    validate();

    cancel.onClick=[this]{if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();};
    confirm.onClick=[this,owner=SafePointer<Desk>(&desk),fx]{
      if(!owner||!owner->projectLoaded()||owner->job||owner->recording()||owner->lane().rack->slots.empty()||
         owner->lane().rack->slots.front()!=fx)return;
      std::vector<int> targets;
      for(auto& box:boxes){
        int id=box.getSelectedId()-1;
        if(id<0||!owner->freeDrumStrip(id)){hint.setText("Routing changed. Reopen to refresh.",dontSendNotification);return;}
        targets.push_back(id);
      }
      if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();
      owner->splitDrums(targets);
    };
  }
  void validate(){
    std::set<int> ids;for(auto& box:boxes)if(box.getSelectedId())ids.insert(box.getSelectedId());
    confirm.setEnabled(ids.size()==12);
    hint.setText(ids.size()==12?"KKD / 12 returns through the original drum bus. Existing FX stay in place.":"Choose a different insert for every output.",dontSendNotification);
  }
};
void chooseDrumOutputs(){
  if(!projectLoaded()||lane().rack->slots.empty()||lane().rack->split||recording()||job)return;
  auto f=lane().rack->slots.front();
  if(!f->plugin||f->desc.name!="KingKDrums"||f->plugin->getBusCount(false)!=13){
    message="Select a compatible KingKDrums instrument.";return;
  }
  if(lane().hiddenInstrument&&number(lane().bus)==0){message="Assign KKD to a numbered mixer channel before splitting.";return;}
  if(drumBlock().size()!=12){message="KKD needs 12 empty mixer channels immediately after its parent.";return;}
  CallOutBox::launchAsynchronously(std::make_unique<DrumRoutes>(*this,f),getScreenBounds().withSizeKeepingCentre(1,1),nullptr);
}
void splitDrums(std::vector<int> targets={}) {
  if (!projectLoaded() || lane().rack->split || lane().rack->slots.empty())
    return;
  for(auto& t:song.lanes)if(t.kind=="return"&&t.parent==lane().rack->id){
    message="This kit already has mixer returns.";return;
  }
  if(targets.empty()){
    targets=drumBlock();
    if(targets.size()!=12){message="KKD needs 12 empty mixer channels immediately after its parent.";return;}
  }
  if(targets.size()!=12||std::set<int>(targets.begin(),targets.end()).size()!=12||
     !std::all_of(targets.begin(),targets.end(),[this](int i){return freeDrumStrip(i);})){
    message="Routing changed. Choose twelve available inserts.";return;
  }
  remember();
  forkRack();
  auto rack = lane().rack;
  auto &s = rack->slots;
  engine.suspend();
  auto f = s.front();
  if (f->plugin && f->split()) {
    rack->split = true;
    // Keep the instrument lane and its existing mixer assignment unchanged.
    ensureStrips(*std::max_element(targets.begin(),targets.end())+1);
    for (int j = 1; j < f->plugin->getBusCount(false); j++) {
      Lane t;
      t.name = f->kit04
                   ? StringArray{"Master",     "Kick",    "Snare",     "Toms", "Hi-Hat",
                                 "Crashes",    "Room",    "Overheads", "Ride", "China + Splash",
                                 "Percussion", "Group A", "Group B"}[j]
                   : StringArray{"Main",   "Kick R",  "Kick L",  "Snare", "Hats", "Rack 1", "Rack 2",
                                 "Rack 3", "Floor 1", "Floor 2", "Crash", "Ride", "China"}[j];
      t.kind = "return";
      t.parent = rack->id;
      if(f->desc.name=="KingKDrums")t.bus=t.parent;
      t.pair = j;
      auto& dst=song.lanes[targets[j-1]];
      dst.kind=t.kind;dst.name=t.name;dst.parent=t.parent;dst.pair=j;dst.bus=t.bus;
    }
  } else
    message = "Select a compatible KingKDrums instrument.";
  if (f->plugin)
    f->plugin->prepareToPlay(engine.sr, 512);
  changed();
  engine.resume();
  if(rack->split){
    bankStart=mixerPosition(targets.front());
    message="KKD / 12 separate mixer returns";
  }
  openView(1);
}

int selectedRow = 0;
int mediaAt(int rowNumber, double at) const {
  for (int j = int(song.lanes.size()); --j >= 0;) {
    auto &l = song.lanes[j];
    if (l.playlistRow == rowNumber && at >= l.start && at < l.start + l.length())
      return j;
  }
  return -1;
}
void trackOptions(int i) {
  PopupMenu m;
  m.addItem(1, "Rename track");
  m.addItem(2, "Reset track");
  for (int n = 0; n < 6; n++)
    m.addColouredItem(10 + n, "Color " + String(n + 1), tintFor(n));
  menu(m, [this, i](int n) {
    if (n != 1) {
      remember();
      if (n == 2)
        song.playlist.erase(i);
      else
        song.playlist[i].colour = n - 10;
      dirty = true;
      repaint();
      return;
    }
    auto a = new AlertWindow("Playlist track " + String(i + 1), "Leave blank to restore numbering",
                             MessageBoxIconType::NoIcon, this);
    auto it = song.playlist.find(i);
    a->addTextEditor("name", it == song.playlist.end() ? String() : it->second.name);
    a->addButton("Apply", 1, KeyPress(KeyPress::returnKey));
    a->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    a->enterModalState(true,
                       ModalCallbackFunction::create([w = SafePointer<Desk>(this), a, i](int result) {
                         if (!w || !result)
                           return;
                         w->remember();
                         w->song.playlist[i].name = a->getTextEditorContents("name").trim();
                         w->dirty = true;
                         w->repaint();
                       }),
                       true);
  });
}
