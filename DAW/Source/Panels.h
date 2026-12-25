int page = 0, bankStart = 0;
Rectangle<int> insertDropBounds;
int insertDragChannel=-2,insertDragRow=-1;
String insertDragToken;
Insert mixerInsert(int channel,int row)const{
  if(channel<0){int i=song.rowIndex(row);return i<0?Insert{}:song.masterSpace->slots[i];}
  if(!isPositiveAndBelow(channel,int(song.lanes.size())))return {};
  auto rack=song.lanes[channel].rack;int i=rack->mixerIndex(row);
  return i<0?Insert{}:rack->slots[i];
}
std::pair<std::pair<int,int>,Rectangle<int>> insertTargetAt(Point<int> pt){
  auto* hit=getComponentAt(pt);
  if(hit&&windows[1].isParentOf(hit))for(auto* c=hit;c&&c!=this;c=c->getParentComponent()){
    auto tag=c->getComponentID();int channel=-2,row=-1;
    if(tag.startsWith("console:")){
      auto parts=StringArray::fromTokens(tag,":","");
      if(parts.size()==3){channel=parts[1].getIntValue();row=parts[2].getIntValue();}
    }else if(tag.startsWith("insert:")){
      channel=masterSelected?-1:chosen;row=tag.substring(7).getIntValue();
    }
    if(channel>=-1&&row>=0)return {{channel,row},getLocalArea(c,c->getLocalBounds())};
  }
  return {{-2,-1},{}};
}
void reorderInsert(int channel,int from,int to,bool wheel,String token){
  int limit=channel<0&&song.rowIndex(9)>=0?10:9;
  if(job||recording()||from==to||!isPositiveAndBelow(from,limit)||!isPositiveAndBelow(to,limit))return;
  if(channel>=0&&!isPositiveAndBelow(channel,int(song.lanes.size())))return;
  auto old=channel<0?song.masterSpace:song.lanes[channel].rack;
  std::vector<Insert> rows(limit);
  for(int i=0;i<int(old->slots.size());++i){
    int row=channel<0?song.masterRow(i):old->mixerRow(i);
    if(!isPositiveAndBelow(row,limit)||rows[row])return;
    rows[row]=old->slots[i];
  }
  if(!rows[from]||rows[from]->token!=token||rows[from]->desc.isInstrument)return;
  // Instrument generators stay at the head of their rack.
  if(rows[to]&&rows[to]->desc.isInstrument)return;
  auto moving=rows[from];
  if(wheel||!rows[to]){rows[from]=rows[to];rows[to]=moving;}
  else {
    rows[from].reset();
    int free=to;while(free<limit&&rows[free])++free;
    if(free<limit){
      for(int i=free;i>to;--i)rows[i]=rows[i-1];
    }else{
      // The source is the only vacancy above the destination.
      for(int i=from;i<to;++i)rows[i]=rows[i+1];
    }
    rows[to]=moving;
  }
  auto next=std::make_shared<Rack>();next->id=old->id;next->split=old->split;next->rate=old->rate;
  std::map<String,int> masterPositions;
  for(int row=0;row<limit;++row)if(rows[row]){
    next->slots.push_back(rows[row]);next->mixerRows[rows[row]->token]=row;
    masterPositions[rows[row]->token]=row;
  }
  remember();
  if(channel<0){song.masterSpace=next;song.masterRows=std::move(masterPositions);}
  else song.lanes[channel].rack=next;
  changed();refreshPage();
}
int beatFitCount=-1;
Session bank;
PatternEditor beat{bank, [this] { changed(); }, [this](ValueTree p) { place(p); }};
#include "ProjectAudioPanel.h"
OwnedArray<Component> controls;
TextButton tabs[6], cancelJob{"Cancel render"};
std::unique_ptr<Export> job;
std::vector<ProductionJobSettings> productionQueue;
bool runningProductionQueue=false, cancelProductionQueue=false;
String productionReport;
bool productionMonitor=false;
int productionMonitorStrip=-1;
double productionPosition=0;
void restoreProductionTransport(){
  engine.setExportMonitor(nullptr);engine.resume();setup(false);
  engine.seek(productionPosition);engine.monitorStrip=productionMonitorStrip;
  engine.monitor=productionMonitor&&outputReady();
}
void nextProductionJob(){
  if(productionQueue.empty())return;
  auto report=DependencyReport::inspect(productionQueue.front().source,[this](auto& d){return blocked(d);});
  if(report.failed()&&!productionQueue.front().plan.incomplete){
    AlertWindow::showAsync(MessageBoxOptions().withTitle("Export dependencies")
      .withMessage(report.text()).withButton("Export incomplete").withButton("Cancel"),
      [p=SafePointer<Desk>(this)](int n){
        if(!p)return;
        if(n==1&&!p->productionQueue.empty()){p->productionQueue.front().plan.incomplete=true;p->nextProductionJob();}
        else{p->runningProductionQueue=false;p->restoreProductionTransport();}
      });return;
  }
  auto s=std::move(productionQueue.front());productionQueue.erase(productionQueue.begin());
  auto folder=s.parent.getNonexistentChildFile(s.name,"");
  job=std::make_unique<Export>(s.source,folder,false,s.rate,s.bits,s.tail,false,&s.plan);
  job->filename=s.name;job->begin=s.begin;job->finish=s.end;
  if(s.plan.monitor)engine.setExportMonitor(&job->monitorRing);
  startRender();
}
void runProductionQueue(){
  if(job||recording()||productionQueue.empty())return;
  productionMonitor=engine.monitor.load();productionMonitorStrip=engine.monitorStrip.load();
  productionPosition=engine.cursor.load();
  silenceNow();engine.play(false);engine.suspend();engine.monitor=false;
  runningProductionQueue=true;cancelProductionQueue=false;productionReport.clear();
  nextProductionJob();
}
struct RenderProgress final : DialogWindow {
  Desk& desk;
  double since=Time::getMillisecondCounterHiRes(),fraction=0;
  Component body;
  ProgressBar bar{fraction};
  Label status;
  TextButton stopRender{"Cancel"},stopAll{"Cancel queue"};
  int visiblePaints=0;
  void paintOverChildren(Graphics& g)override{
    DialogWindow::paintOverChildren(g);
    if(suiteProbe&&isShowing()&&getPeer()&&bar.isShowing()&&stopRender.isShowing())++visiblePaints;
  }
  RenderProgress(Desk& d):DialogWindow("Rendering audio",d.panel,true,false),desk(d){
    body.setSize(380,122);
    body.addAndMakeVisible(bar);body.addAndMakeVisible(status);body.addAndMakeVisible(stopRender);body.addAndMakeVisible(stopAll);stopAll.setVisible(d.runningProductionQueue);
    status.setColour(Label::textColourId,d.ink);bar.setColour(ProgressBar::foregroundColourId,d.skin.accent);
    status.setBounds(14,6,350,28);bar.setBounds(18,39,344,22);stopRender.setBounds(d.runningProductionQueue?70:134,76,112,30);stopAll.setBounds(194,76,112,30);
        stopRender.onClick=[this]{closeButtonPressed();};
    stopAll.onClick=[this]{desk.productionQueue.clear();desk.cancelProductionQueue=true;closeButtonPressed();stopAll.setEnabled(false);};
    setContentNonOwned(&body,true);setResizable(false,false);setDraggable(true);centreAroundComponent(&d,getWidth(),getHeight());
    tick();
  }
  ~RenderProgress()override{clearContentComponent();}
  void closeButtonPressed()override{
    if(desk.job)desk.job->signalThreadShouldExit();
    stopRender.setEnabled(false);stopRender.setButtonText("Cancelling...");
  }
  void tick(){
    fraction=desk.job->progress.load();
    auto eta=fraction>.001?String(int((Time::getMillisecondCounterHiRes()-since)*.001*(1-fraction)/fraction))+" s":String("estimating...");
    status.setText((desk.job?desk.job->filename+"  /  ":String())+String(int(fraction*100))+"%      ETA  "+eta,dontSendNotification);
  }
};
std::unique_ptr<RenderProgress> rendering;
void startRender(){
  rendering=std::make_unique<RenderProgress>(*this);
  addAndMakeVisible(*rendering);
  rendering->setCentrePosition(getLocalBounds().getCentre());
  rendering->toFront(true);
  rendering->enterModalState(true,nullptr,false);
  rendering->repaint();
  if(auto* peer=rendering->getPeer())peer->performAnyPendingRepaintsNow();
  if(!job->startThread())job->result="Cannot start the render thread.";
}
std::unique_ptr<Scan> scan;
std::vector<PluginDescription> catalog;
Lane &lane() { return song.lanes[chosen]; }
void showPersistentMenu(PopupMenu &m, std::function<void(int)> fn) {
  // Controls are recreated by drawPage. Anchor to the stable desk and screen
  // coordinates, so a repaint or a rebuilt button cannot invalidate the menu.
  auto p=Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
  const int heading=headingOpening, generation=heading>=0?headingGeneration:0;
  auto area=heading>=0?menubar[heading].getScreenBounds():Rectangle<int>(p.x,p.y,1,1);
  auto options=PopupMenu::Options().withParentComponent(this).withTargetScreenArea(area);
  m.showMenuAsync(options,[w=SafePointer<Desk>(this),fn,generation](int n){
    if(!w)return;
    if(generation&&generation==w->headingGeneration){
      w->activeHeading=-1;w->blockedHeading=w->headingAtMouse();
      w->hoverHeading=-1;w->repaint();
    }
    if(n&&!w->recording()&&!w->job)fn(n);
  });
}
void menu(PopupMenu &m, std::function<void(int)> fn) {
  showPersistentMenu(m,[w=SafePointer<Desk>(this),fn](int n){
    if(w){fn(n);if(w)w->refreshPage();}
  });
}
void refreshPage() {
  MessageManager::callAsync([w = SafePointer<Desk>(this)] {
    if (w && !w->job)
      w->drawPage();
  });
}
void initPages() {
  prefs09.load();
  addChildComponent(beat);
  StringArray titles{"Arrange", "Mixer", "Beat Rack", "+ Track", "Clips", "Export"};
  for (int j = 0; j < 6; j++) {
    auto &b = tabs[j];
    b.setButtonText(titles[j]);
    btn(b, {216 + j * 96, 152, 91, 31}, titles[j], [this, j] {
      if (recording() || job)
        return;
      if (j == 3)
        newTrack();
      else if (j == 4)
        clipMenu();
      else if (j == 5)
        renderMenu();
      else {
        openView(j);
        bankStart = jmax(0, chosen / 6 * 6);
        drawPage();
      }
    });
  }
  btn(cancelJob, {476, 380, 280, 42}, "Stop export", [this] {
    if (job)
      job->signalThreadShouldExit();
  });
  cancelJob.setVisible(false);
  if(!suiteProbe && File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Expand.md").existsAsFile()){
    auto managed=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory();
    auto marker=root().getChildFile("Factory-Index-1.1.0.txt");
    if(!marker.existsAsFile()){
      for(auto path:{"VST2/Kars-vst.dll","VST3/KingKStudio Extras/mda-vst3.vst3"}){
        auto file=managed.getChildFile(path);if(!file.exists())continue;
        std::vector<PluginDescription> descriptors;
        isolate(file,&descriptors);
        for(auto& item:descriptors)
          item.createXml()->writeTo(sub("Catalog").getChildFile("Managed-"+String(item.uniqueId)+".xml"));
      }
      marker.replaceWithText("1.1.0");
    }
  }
  // Read only bundled modules on a fresh profile. Respect exclusions, even on restart.
  auto managedRoot=suiteProbe?File::getCurrentWorkingDirectory():File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory();
  for(auto name:{"CrownGuitar","CrownBass","KingKVox","KingKGuitar","KingKBass","KingKDrums","Crown Compressor"}){
    auto file=managedRoot.getChildFile("VST3/"+String(name)+".vst3");
    if(!file.exists()||prefs09.failed.contains(file.getFullPathName(),true))continue;
    auto index=sub("Catalog").getChildFile("Bundled-"+String(name)+".xml");
    if(auto old=parseXML(index)){
      PluginDescription cached;
      if(cached.loadFromXml(*old)&&cached.fileOrIdentifier==file.getFullPathName()&&cached.name==name)continue;
    }
    auto found=isolate(file);
    if(found.name==name&&found.fileOrIdentifier==file.getFullPathName()&&!prefs09.removed.contains(Preferences09::key(found)))
      found.createXml()->writeTo(index);
  }
  for (auto f : sub("Catalog").findChildFiles(File::findFiles, false, "*.xml"))
    if (auto x = parseXML(f)) {
      PluginDescription d;
      if (d.loadFromXml(*x) && !prefs09.removed.contains(Preferences09::key(d)) && std::none_of(catalog.begin(), catalog.end(), [&](auto &a) {
            return a.uniqueId == d.uniqueId && a.fileOrIdentifier == d.fileOrIdentifier;
          }))
        catalog.push_back(d);
    }
}
int bound = -1;
void bind() {
  if (song.patterns.getParent() != bank.root) {
    bank.root.removeChild(bank.root.getChildWithName("Patterns"), nullptr);
    bank.root.addChild(song.patterns, -1, nullptr);
    bank.undo.clearUndoHistory();
  }
  if (bound != chosen && projectLoaded() && lane().pattern.isNotEmpty()) {
    auto pat = song.patterns.getChildWithProperty("id", lane().pattern);
    if (pat.isValid() && pat != beat.pattern)
      beat.choose(pat);
  }
  bound = chosen;
  beat.ensure();
}
void assign(Lane &t, ValueTree p) {
  t.pattern = p["id"].toString();
  t.trim = int(p["steps"]) * 15. / song.bpm;
  t.start = engine.cursor;
}
void place(ValueTree p) {
  remember();
  stamp(p, 0, patternMode ? 0. : engine.cursor.load());
  openView(0);
  setMode(false);
  changed();
}
void activate(Lane &t) {
  for (auto f : t.rack->slots) {
    if(f->plugin)continue;
    for(auto n:{"KingKDrums","KingKGuitar","KingKVox"})if(f->desc.name==n&&f->desc.fileOrIdentifier.containsIgnoreCase("\\KingKStudio\\PrivateRC")&&standard(n).exists())f->desc.fileOrIdentifier=standard(n).getFullPathName();
    if(SpaceFX::matches(f->desc)){f->load(engine.sr);continue;}
    if(CrownInsert::matches(f->desc)){
      auto unit=std::make_unique<CrownInsert>(f->desc.name=="Crown Master");
      if(f->state.getSize())unit->setStateInformation(f->state.getData(),int(f->state.getSize()));
      unit->prepareToPlay(engine.sr,512);f->plugin=std::move(unit);continue;
    }
    if(f->crownStrings()||f->desc.name=="Crown Compressor"){
      auto current=standard(f->desc.name);
      if(current.exists()&&current.getParentDirectory().getParentDirectory()==(suiteProbe?File::getCurrentWorkingDirectory():File::getSpecialLocation(File::currentExecutableFile).getParentDirectory().getParentDirectory()))
        f->desc.fileOrIdentifier=current.getFullPathName();
    }
    bool trusted = prefs09.removed.contains(Preferences09::key(f->desc));
    for (auto n : {"KingKDrums", "KingKGuitar", "KingKBass", "KingKVox","CrownGuitar","CrownBass","Crown Compressor"})
      trusted |= standard(n).getFullPathName() == f->desc.fileOrIdentifier;
    for (auto &d : catalog)
      trusted |= d.fileOrIdentifier == f->desc.fileOrIdentifier;
    if (blocked(f->desc)) {
      message = "Disabled or failed plug-in, saved state retained / " + f->desc.name;
      continue;
    }
    if (!trusted || !f->load(engine.sr, t.rack->split && f->desc.isInstrument,t.keySource.isNotEmpty()))
      message = "Missing or unscanned plug-in / " + f->desc.name;
  }
}
#include "RackPresets.h"
void cloneRack(Lane &t) {
  engine.suspend();
  XmlElement x("Rack");
  t.rack->serialize(x);
  engine.resume(); // Only reading the old processor state requires suspension.
  t.rack = std::make_shared<Rack>();
  t.rack->restore(x);
  t.rack->id = Uuid().toString();
  activate(t);
}
void insertFx(PluginDescription d) {
  if (blocked(d)) {
    message = "Plug-in disabled or quarantined";
    return;
  }
  if (d.name.isEmpty()) {
    message = "Plug-in not found. Check installation or scan its folder.";
    return;
  }
  auto f = std::make_shared<Slot>();
  f->desc = d;
  if (!f->load(engine.sr)) {
    message = f->error;
    return;
  }
  if (d.isInstrument) {
    if(d.name=="KingKDrums")f->save();
    bind();
    releaseKeys();ensureStrips(64);int next=int(song.lanes.size());if(next>=512){message="Mixer full";return;}
    auto p = beat.pattern.isValid()?beat.pattern:bank.addPattern(d.name);
    beat.choose(p);
    bound = -1;
    beat.addChannel({});
    beat.piano = false;
    beat.mode.setButtonText("Piano roll");
    roll.low = 30;
    Lane t;
    t.kind = "instrument";t.hiddenInstrument=true;
    t.autoLabel=t.name=d.name;
    beat.active().setProperty("instrument", t.rack->id, nullptr);
    beat.active().setProperty("output", "", nullptr);
    beat.active().setProperty("name", d.name, nullptr);
    song.lanes.push_back(std::move(t));
    chosen=bound=next;masterSelected=true;sync();
  }
  if (!projectLoaded())
    return;
  engine.suspend();
  forkRack();
  lane().rack->slots.push_back(f);
  libraryUsed(Preferences09::key(d));
  changed();
  engine.resume();
  openView(1);
  bankStart = d.isInstrument ? 0 : mixerPosition(chosen) / 6 * 6;
  if(d.isInstrument){beat.row0=jmax(0,beat.selected-beat.rows()+1);routeKey.clear();syncRoll();}
  if (hardware||f->crownStrings())
    openEditor(f);
  message = "Loaded " + d.name + " / select the insert to open its editor.";
}
String displayInstrument(String s)const{return s=="CrownGuitar"?"Crown Guitar":s=="CrownBass"?"Crown Bass":s;}
std::vector<PluginDescription> rackInstruments(){
  std::vector<PluginDescription> plugins;
  std::set<String> listed;
  for(auto& d:catalog)if(d.isInstrument&&!blocked(d)&&d.name!="CrownBass"&&d.name!="CrownGuitar"&&
      listed.insert(d.pluginFormatName+"|"+d.manufacturerName+"|"+d.name+"|"+String(d.uniqueId)).second)
    plugins.push_back(d);
  return plugins;
}
void rackMenu() {
  if (job || recording() || settings) return;
  PopupMenu m, samples, instruments, hosted;
  m.addSectionHeader("Add Instrument");
  m.addItem(1,"Browse samples...");

  Array<File> files;
  auto folders=factoryRoot().findChildFiles(File::findDirectories,false);
  folders.sort();
  for (auto folder:folders) {
    auto group=folder.findChildFiles(File::findFiles,true,"*.wav;*.flac;*.aif;*.aiff;*.ogg");
    group.sort();
    PopupMenu sub;
    for (auto file:group) {
      files.add(file);
      sub.addItem(100+files.size(),file.getFileNameWithoutExtension());
    }
    if (!group.isEmpty()) samples.addSubMenu(folder.getFileName(),sub);
  }
  if (!files.isEmpty()) m.addSubMenu("Factory samples",samples);
  for(int i=0;i<patchCount;++i){
    if(patches[i].program==-5)continue;
    if(patches[i].program<=-3)m.addItem(i==patchCount-3?5:i==patchCount-2?6:10+i,patches[i].name);
    else instruments.addItem(10+i,String(patches[i].family)+" / "+patches[i].name);
  }
  m.addSubMenu("Factory instruments",instruments);
  auto plugins=rackInstruments();
  int id=100+files.size();
  for(auto& d:plugins)hosted.addItem(++id,d.name+" / "+d.pluginFormatName);
  if(!plugins.empty())m.addSubMenu("Installed instruments",hosted);

  m.addItem(3,"MIDI channel");
  m.addItem(4,"Layer");
  auto fonts=File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("KingKStudio/Content/SoundFonts").findChildFiles(File::findFiles,false,"*.sf2");
  if(!fonts.isEmpty()){
    fonts.sort();
    PopupMenu choices;
    for(int j=0;j<fonts.size();++j)choices.addItem(1000000+j,fonts[j].getFileNameWithoutExtension());
    m.addSubMenu("SoundFonts",choices);
  }
  menu(m,[this,files,plugins,fonts](int n){
    if(!isPositiveAndBelow(n-1000000,fonts.size())){rackPick(n,files,plugins);return;}
    auto path=fonts[n-1000000].getFullPathName();
    auto font=Sound::openBank(path);
    if(!font||!font->presetNum){message="Incompatible SoundFont";return;}
    PopupMenu presets;
    for(int i=0;i<font->presetNum;++i)presets.addItem(i+1,String(i+1)+" / "+String::fromUTF8(tsf_get_presetname(font.get(),i)));
    menu(presets,[this,path,font](int id){
      if(id>0&&id<=font->presetNum&&!recording()&&!job)addFactory(0,false,font,path,id-1);
    });
  });
}
void rackPick(int n,const Array<File>& files,const std::vector<PluginDescription>& plugins){
    if(n==5||n==6){
      auto c=beat.active();
      addFactory(patchCount-(n==5?3:2),c.isValid()&&!isLayer(c)&&c["path"].toString().isEmpty()&&
                 c.getChildWithName("Note").isValid()&&!number(c["instrument"].toString()));return;
    }
    if(n==1)beat.add.triggerClick();
    else if(n==3)beat.addChannel({});
    else if(n==4){addLayer();layerMenu(beat.active());}
    else if(isPositiveAndBelow(n-10,patchCount))addFactory(n-10);
    else if(isPositiveAndBelow(n-101,files.size()))beat.addChannel(files[n-101]);
    else if(isPositiveAndBelow(n-101-files.size(),int(plugins.size()))){
      remember();insertFx(plugins[n-101-files.size()]);
    }
    if(n>=10){beat.row0=jmax(0,beat.selected-jmax(1,beat.rows()-1)+1);syncRoll();grabKeyboardFocus();}
}
void newTrack() {
  PopupMenu m;
  int i = 0;
  for (auto s : {"Record Vocals + KingKVox", "Record Guitar + KingKGuitar", "Record Bass + KingKGuitar",
                 "Add Audio Track", "Add instrument...", "Group or send bus",
                 "Manage Plugins", "Show quarantine", "Recovery projects"})
    m.addItem(++i, s);
  m.addItem(10, "Add numbered mixer strip");
  m.addSeparator();
  PopupMenu fx;
  i = 100;
  for (auto &d : catalog)
    if (blocked(d)||d.isInstrument)
      ++i;
    else
      fx
          .addItem(i++, d.name + "   v" + d.version +
                            (std::count_if(catalog.begin(), catalog.end(),
                                           [&](auto &other) { return other.name == d.name; }) > 1
                                 ? "   [duplicate] "
                                 : "   ") +
                            d.pluginFormatName);

  m.addSubMenu("Effects on selection", fx, projectLoaded());
  menu(m, [this](int n) {
    if (n == 9) {
      sub("Recovery").revealToUser();
      return;
    }
    if (n == 8) {
      sub("Quarantine").revealToUser();
      return;
    }
    if (n == 7) {
      managePlugins();
      return;
    }
    if(n==5){rackMenu();return;}
    remember();
    if (n == 10) {
      ensureStrips(int(song.lanes.size()) + 1);
      selectLast();
      bankStart = mixerPosition(chosen);
      changed();
      openView(1);
      return;
    }
    if(n>=30000){addFactory(n-30000);return;}
    if (n >= 100) {
      insertFx(catalog[n - 100]);
      return;
    }

    Lane l;
    if (n == 6) {
      l.kind = "bus";
      l.name = "Bus " + String(song.lanes.size() + 1);
    } else {
      guide = true;
      kind.setSelectedId(n, sendNotificationSync);
      l.name = kind.getText();
    }
    song.lanes.push_back(l);
    selectLast();
    changed();
    openView(1);
    bankStart = mixerPosition(chosen) / 6 * 6;
    if (n != 6) {
      engine.armed = chosen;
      engine.monitor = false;
      if (n <= 3)
        insertFx(description(standard(n == 1 ? "KingKVox" : "KingKGuitar")));
    }
  });
}
int pendingSlot = -1;
#include "MasterRack.h"
String pendingRack;
void fxScan(int j, bool single) {
  if (scan) {
    message = "Scan already in progress";
    return;
  }
  auto id = insertTarget(j);
  chooser = std::make_unique<FileChooser>(
      single ? "Select a trusted x64 effect" : "Scan or rescan a trusted folder",
      standard("KingKVox").getParentDirectory(), single ? "*.vst3;*.dll" : "*");
  chooser->launchAsync(
      FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories |
          (single ? FileBrowserComponent::canSelectFiles : 0),
      [this, j, id, single](auto &fc) {
        auto f = fc.getResult();
        if (!f.exists())
          return;
        if (single &&
            f.getParentDirectory().getParentDirectory().getParentDirectory().hasFileExtension("vst3"))
          f = f.getParentDirectory().getParentDirectory().getParentDirectory();
        if (single && !f.hasFileExtension("vst3;dll")) {
          message = "Choose a VST3 bundle or x64 VST2 DLL";
          return;
        }
        if (scan)
          return;
        scan = std::make_unique<Scan>();
        if (single) {
          scan->list.add(f);
          pendingRack = id;
          pendingSlot = j;
        } else
          scan->roots.add(f);
        scan->startThread();
      });
}
void detach(Insert fx) {
  for (auto &e : editors)
    if (e->effect == fx)
      e->hide();
  std::erase_if(editors, [&](auto &e) { return e->effect == fx; });
}
bool installEffect(int j, PluginDescription desc,int destination=-2) {
  if(blocked(desc)){message="Plug-in disabled or quarantined";return false;}
  const int ix=destination==-2?chosen:destination;
  bool master=j<=-100,existing=isPositiveAndBelow(ix,int(song.lanes.size()));
  if((!master&&(!existing&&(destination==-2||ix<0||ix>=consoleCount())))||recording()||job||desc.isInstrument||desc.name.isEmpty()){
    message="Choose an audio effect. Instruments belong in the Beat Rack.";return false;
  }
  auto f=std::make_shared<Slot>();f->desc=desc;
  if(!f->load(engine.sr,false,!master&&existing&&song.lanes[ix].keySource.isNotEmpty())){
    message=f->error;return false;
  }
  if(master){
    if(f->plugin->getTotalNumInputChannels()!=2||f->plugin->getTotalNumOutputChannels()!=2){
      message="Choose a stereo master insert";return false;
    }
    editMaster(-100-j,-1,f);openEditor(f);return true;
  }
  bool replace=existing&&isPositiveAndBelow(j,int(song.lanes[ix].rack->slots.size()));
  if(replace&&song.lanes[ix].rack->slots[j]->desc.isInstrument)return false;
  remember();
  if(destination!=-2){touchStrip(ix);chosen=ix;masterSelected=false;}
  if(replace)detach(lane().rack->slots[j]);
  forkRack();
  auto& chain=lane().rack->slots;
  if(replace)chain[j]=f;else chain.push_back(f);
  libraryUsed(Preferences09::key(desc));
  changed();refreshPage();openEditor(f);return true;
}
void installCrown(int j,bool master){
  if(!projectLoaded()||recording()||job)return;
  auto& original=lane().rack->slots;
  bool replace=isPositiveAndBelow(j,int(original.size()));
  if(replace&&original[j]->desc.isInstrument)return;
  auto f=CrownInsert::make(master,engine.sr,{});
  remember();if(replace)detach(original[j]);forkRack();
  auto& rack=lane().rack->slots;
  if(replace)rack[j]=f;else{j=int(rack.size());rack.push_back(f);}
  changed();refreshPage();openStudio(master,j);
}
void browseFX(int j, String filter = {}) {
  auto id=insertTarget(j);if(id.isEmpty())return;
  PopupMenu m;
  std::vector<PluginDescription> options;
  std::map<String, PopupMenu> groups;
  for (auto &d : catalog) {
    if (d.isInstrument || blocked(d)||nativeOf(d)>=0)
      continue;
    auto category = d.category.isEmpty() ? String("Other effects") : d.category;
    auto label = d.name + "    " + d.manufacturerName + "    v" + d.version;
    if (!(label + " " + category + " " + prefs09.get(d).tags + " " + prefs09.get(d).category + " " +
          d.fileOrIdentifier)
             .containsIgnoreCase(filter) &&
        filter.isNotEmpty())
      continue;
    int cmd = 100 + int(options.size());
    options.push_back(d);
    groups[category].addItem(cmd,label+"    "+d.pluginFormatName);
  }
  m.addSectionHeader(filter.isEmpty() ? "VST3 effects" : "Results for " + filter);
  nativeMenus(m,j<=-100,filter);

  m.addItem(1, "Search effects...");
  m.addItem(2, "Add from VST3 file...");
  m.addItem(3, "Manage Plugins...");
  if (filter.isNotEmpty())
    m.addItem(4, "All effects");
  m.addSeparator();
  for (auto &entry : groups)
    m.addSubMenu(entry.first, entry.second);
  if (options.empty())
    m.addSectionHeader(filter.isEmpty() ? "Scan a folder for more effects"
                                        : "No matching scanned effects");
  m.showMenuAsync(PopupMenu::Options(), [w = SafePointer<Desk>(this), id, j, options, filter](int n) {
    if (!w || !n || w->recording() || w->job || w->insertTarget(j)!=id)
      return;
    if (n == 1) {
      auto a = new AlertWindow("Find VST3 effects", "Search by name, manufacturer, category or path",
                               MessageBoxIconType::NoIcon, w.getComponent());
      a->addTextEditor("query", filter);
      a->addButton("Search", 1, KeyPress(KeyPress::returnKey));
      a->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
      a->enterModalState(true, ModalCallbackFunction::create([w, j, id, a](int result) {
                           if (result && w && w->insertTarget(j)==id)
                             w->browseFX(j, a->getTextEditorContents("query").trim());
                         }),
                         true);
      return;
    }
    if (n == 3) {
      w->managePlugins();
      return;
    }
    if (n == 2) {
      w->fxScan(j, n == 2);
      return;
    }
    if (n == 4) {
      w->browseFX(j);
      return;
    }

    if(n>=7000&&n<7000+int(std::size(nativeList))){w->loadNative(n-7000,j);return;}
    if (isPositiveAndBelow(n - 100, int(options.size())))
      w->installEffect(j, options[n - 100]);
  });
}
void slotMenu(int j,int channel=-2) {
  int row=j;
  if(!projectLoaded()||recording()||job)return;
  int ix=channel==-2?chosen:channel;
  if(!isPositiveAndBelow(ix,int(song.lanes.size())))return;
  auto rack=song.lanes[ix].rack;
  auto& chain=rack->slots;
  j=rack->mixerIndex(row);
  if(j<0){
    PopupMenu m;m.addSectionHeader("Insert "+String(row+1));m.addItem(1,"Add effect...");
    showPersistentMenu(m,[this,rack](int){
      for(int k=0;k<int(song.lanes.size());++k)if(song.lanes[k].rack->id==rack->id){
        selectMixerStrip(k);browseFX(-1);return;
      }
    });
    return;
  }
  auto f=chain[j];bool inst=f->desc.isInstrument;
  PopupMenu m;
  m.addSectionHeader(f->desc.name+"   "+f->desc.version);
  m.addItem(1,"Open editor");
  if(CrownInsert::matches(f->desc))m.addItem(8,f->desc.name=="Crown Master"?"Master the stereo mix...":"Mix all channels...");
  m.addItem(2,"Replace...",!inst);
  m.addItem(3,"Bypass",true,f->bypass);
  m.addItem(4,"Move up",!inst&&j>0&&!chain[j-1]->desc.isInstrument);
  m.addItem(5,"Move down",!inst&&j+1<int(chain.size()));
  m.addItem(6,inst?"Remove instrument...":"Remove");
  if(inst&&f->desc.name=="KingKDrums")m.addItem(7,"Split KKD to Mixer",!rack->split);
  showPersistentMenu(m,[this,rack,f,j,inst](int n){
    if(!projectLoaded())return;
    int k=-1;
    for(int i=0;i<int(song.lanes.size());++i)if(song.lanes[i].rack->id==rack->id){k=i;break;}
    if(k<0)return;
    auto& old=song.lanes[k].rack->slots;
    if(!isPositiveAndBelow(j,int(old.size()))||old[j]!=f)return;
    selectMixerStrip(k);
    if(n==8){openStudio(f->desc.name=="Crown Master");return;}
    if(n==1){
      if(CrownInsert::matches(f->desc))openStudio(f->desc.name=="Crown Master",j);
      else openEditor(f);
      return;
    }
    if(n==2){browseFX(j);return;}
    if(n==7){chooseDrumOutputs();return;}
    if(n==6&&inst){requestRemoval(k);return;}
    if(n==3){
      const ScopedLock guard(engine.devices.getAudioCallbackLock());f->bypass=!f->bypass;
    }else{
      remember();forkRack();auto& s=lane().rack->slots;
      if(n==6){detach(f);s.erase(s.begin()+j);}
      else std::swap(s[j],s[j+(n==4?-1:1)]);
    }
    changed();refreshPage();
  });
}
void masterSpaceAction(int n){
  if(job||recording())return;
  if(n==6||n==7){
    int row=freeMasterRow();if(row>=0)installEffect(-100-row,SpaceFX::describe(n==7));
  }else if(n>=100){
    int i=(n-100)/2;
    if(!isPositiveAndBelow(i,int(song.masterSpace->slots.size())))return;
    if(n%2==0)openEditor(song.masterSpace->slots[i]);else editMaster(song.masterRow(i),-1);
  }
}
void inserts() {
  if (!projectLoaded())
    return;
  PopupMenu m;
  auto &s = lane().rack->slots;
  presetItems(m);m.addItem(1, "Add effect...");
  nativeMenus(m,false);
  int j = 0;
  for (auto &f : s) {
    m.addItem(j + 10, String(j + 1) + "   " + f->desc.name + (f->bypass ? "   OFF" : ""));
    ++j;
  }
  menu(m, [this](int n) {
    if(n>=8101){rackPreset(n,false);return;}
    if(n>=7000){loadNative(n-7000,-1);return;}
    if (n == 1)
      browseFX(-1);
    else
      slotMenu(lane().rack->mixerRow(n - 10));
  });
}
bool reaches(int from, int target, std::set<int> &seen) {
  if (from == target)
    return true;
  if (!seen.insert(from).second)
    return false;
  auto &l = song.lanes[from];
  for (int i = 0; i < int(song.lanes.size()); i++) {
    auto &t = song.lanes[i];
    if ((l.bus == t.rack->id || l.send == t.rack->id || t.parent == l.rack->id || t.keySource == l.rack->id) &&
        reaches(i, target, seen))
      return true;
  }
  return false;
}
void routeMenu() {
  PopupMenu m;
  auto origin=lane().rack->id;
  m.addSectionHeader(lane().name + "  /  Output + post-fader send");
  if(lane().kind=="return"&&lane().parent.isNotEmpty()&&lane().bus!=lane().parent)
    m.addItem(5,"Output to parent drum bus");
  else if(lane().kind=="return"&&lane().bus==lane().parent)m.addSectionHeader("Output to parent drum bus");
  else m.addItem(1, "Output to Master", true, lane().bus.isEmpty());
  m.addItem(2, "Disable send");
  m.addItem(3, "Create bus and route exclusively");
  m.addItem(4, "Create auxiliary send");
  PopupMenu out, aux, exclusive;
  for (int i = 0; i < int(song.lanes.size()); i++) {
    auto &t = song.lanes[i];
    if (t.bus == lane().rack->id || t.send == lane().rack->id)
      m.addSectionHeader("Receive from " + t.name);
    std::set<int> seen;
    if ((t.kind != "bus" && t.kind != "strip" && t.kind != "audio") || reaches(i, chosen, seen))
      continue;
    auto name = String(i + 1) + "   " + t.name;
    out.addItem(10 + i * 3, name, t.rack->id != lane().send, t.rack->id == lane().bus);
    aux.addItem(11 + i * 3, name, t.rack->id != lane().bus, t.rack->id == lane().send);
    exclusive.addItem(12 + i * 3, name);
  }
  m.addSubMenu("Output", out);
  m.addSubMenu("Send", aux);
  m.addSubMenu("Exclusive", exclusive);
  menu(m, [this,origin](int n) {
    if (!projectLoaded() || lane().rack->id!=origin)
      return;
    remember();
    if (n == 3 || n == 4) {
      Lane t;
      t.kind = "bus";
      t.name = String(n == 3 ? "Bus " : "Aux ") + String(song.lanes.size() + 1);
      song.lanes.push_back(t);
      n = 10 + 3 * (int(song.lanes.size()) - 1) + (n == 3 ? 2 : 1);
    }
    if(n>=10){int ix=(n-10)/3;std::set<int> seen;
      if(ix>=int(song.lanes.size())||reaches(ix,chosen,seen)){message="Routing loop prevented";return;}}
    String id = n==5?lane().parent:n < 10 ? String() : song.lanes.at((n - 10) / 3).rack->id;
    if (n == 2 || (n >= 10 && (n - 10) % 3 == 1)) {
      lane().send = id;
      lane().wet = .3f;
    } else {
      lane().bus = id;
      for(auto pat:song.patterns)for(auto channel:pat.getChildWithName("Channels"))
        if(channel["instrument"].toString()==origin)
          channel.setProperty("output",id.isEmpty()?String("self"):id,nullptr);
      if (n >= 10 && (n - 10) % 3 == 2)
        lane().send.clear();
    }
    changed();
    refreshPage();
  });
}
void inputMenu() {
  if (recording())
    return;
  refreshDevice();
  PopupMenu m;
  m.addSectionHeader("Dry input / " + deviceName);
  for (int j = 0; j < inputs.size(); j++)
    m.addItem(j + 1, "Mono  " + inputs[j], true, source.getSelectedId() == j + 1);
  if (inputs.size() > 1)
    m.addItem(30, "Stereo  " + inputs[0] + " + " + inputs[1], true, source.getSelectedId() == 30);
  m.addItem(99, "Audio Setup...");
  menu(m, [this](int n) {
    if (n == 99) {
      setup(true);
      return;
    }
    engine.monitor = false;
    source.setSelectedId(n, sendNotificationSync);
    engine.monitorStrip = chosen;
    refreshPage();
  });
}

void clipMenu() {
  if (!projectLoaded())
    return;
  PopupMenu m;
  int i = 0;
  for (auto s : {"Move to cursor", "Trim end at cursor", "Split audio at cursor", "Duplicate after clip",
                 "Reverse audio", "Fade both edges (50 ms)", "Clip gain +1 dB", "Clip gain -1 dB",
                 "Extend pattern x2", "Move track up", "Move track down", "Reset trim and fades"})
    m.addItem(++i, s);
  menu(m, [this](int n) {
    if (!projectLoaded())
      return;
    remember();
    auto &t = lane();
    double at = engine.cursor, cut = at - t.start;
    if (n == 1)
      t.start = at;
    if (n == 2 && cut > 0 && cut < t.length())
      t.trim = cut;
    if (n == 3 && t.data && cut > 0 && cut < t.length() && !t.reverse) {
      Lane b = t;
      b.start = at;
      b.trim = t.length() - cut;
      b.offset += cut * t.ratio();
      b.cutHead+=cut;b.fadeLead+=cut;t.cutTail+=b.trim;t.fadeTrail+=b.trim;
      t.trim = cut;
      copyAudioRack(b);
      song.lanes.push_back(b);
    }
    if (n == 4 && !t.rack->split && t.kind != "bus") {
      Lane b = t;
      b.start += b.length();
      copyAudioRack(b);
      song.lanes.push_back(b);
    }
    if (n == 5)
      t.reverse = !t.reverse;
    if (n == 6)
      t.fadeIn = t.fadeOut = .05;
    if (n == 7 || n == 8)
      t.clipGain = jlimit(-60.f, 12.f, t.clipGain + (n == 7 ? 1 : -1));
    if (n == 9 && t.pattern.isNotEmpty())
      t.trim = jmin(7200., 2 * t.trim);
    if (n == 10 || n == 11) {
      int k = chosen + (n == 10 ? -1 : 1);
      if (isPositiveAndBelow(k, int(song.lanes.size()))) {
        std::swap(t, song.lanes[k]);
        chosen = k;
        engine.armed = -1;
      }
    }
    if (n == 12 && t.data)
      t.offset = t.trim = t.fadeIn = t.fadeOut = 0;
    sync();
    dirty = true;
  });
}
#include "ProductionWorkspace.h"
void renderMenu(const Song* selection=nullptr,bool clickOnly=false){
  if(job||recording()||(selection?selection->end():song.end())<=0){message="Add audio or patterns before export";return;}
  releaseKeys();
  DialogWindow::LaunchOptions o;o.dialogTitle="Export Audio";o.dialogBackgroundColour=panel;o.resizable=false;
  o.content.setOwned(new RenderOptions(*this,selection,clickOnly));o.componentToCentreAround=this;
  o.resizable=true;if(auto* w=o.launchAsync())w->setResizeLimits(820,710,1800,1300);
}
#include "Recovery.h"
#include "ProductionReliability.h"
void poll() { drainHear();publishMatches();recoveryTick();
  if (scan && !scan->isThreadRunning()) {
    for (auto d : scan->found) {
      if(prefs09.removed.contains(Preferences09::key(d)))continue;
      auto &info=prefs09.custom[Preferences09::key(d)];
      if(std::none_of(catalog.begin(),catalog.end(),[&](auto &old){return Preferences09::key(old)==Preferences09::key(d);}))info.fresh=true;
      info.date=Time::getCurrentTime().toISO8601(true);
      auto x = d.createXml();
      x->writeTo(sub("Catalog").getChildFile(
          String::toHexString((d.fileOrIdentifier + d.createIdentifierString()).hashCode64()) + ".xml"));
      std::erase_if(catalog, [&](auto &a) {
        return a.fileOrIdentifier == d.fileOrIdentifier && a.uniqueId == d.uniqueId;
      });
      catalog.push_back(d);
    }
    for (auto f : scan->checked)
      prefs09.failed.removeString(f, true);
    prefs09.failed.addArray(scan->failed);
    prefs09.save();
    managerStatus = "Last scan   " + String(scan->current.load()) + " probed   " +
                    String(scan->found.size()) + " detected   " + String(scan->failed.size()) +
                    " failed";
    if (manager)
      manager->refresh();
    tree();
    message = "Scanned " + String(scan->current.load()) + " / available " + String(scan->found.size());
    auto target = pendingRack;
    pendingRack.clear();
    auto found = scan->found;
    scan.reset();
    if (target.isNotEmpty() && insertTarget(pendingSlot)==target) {
      std::erase_if(found, [](auto &d) { return d.isInstrument; });
      if (found.size() == 1)
        installEffect(pendingSlot, found.front());
      else if (found.empty())
        message = "No compatible effect. Use + Track for instruments or check quarantine.";
      else
        browseFX(pendingSlot, found.front().fileOrIdentifier);
    }
  } else if (scan)
    message = "Scanning VST3   " + String(scan->current.load()) + " / " + String(scan->total.load());
  if (job && !job->isThreadRunning()) {
    if(rendering&&Time::getMillisecondCounterHiRes()-rendering->since<450)return;
    rendering.reset();
    if(job->one>=0){printDone();return;}

    if(runningProductionQueue){
      bool ok=job->progress.load()>=1;
      productionReport+=job->result+"\n";
      engine.setExportMonitor(nullptr);
      job.reset();
      if(ok&&!cancelProductionQueue&&!productionQueue.empty()){nextProductionJob();return;}
      runningProductionQueue=false;
      message=productionReport;
      if(!ok&&!productionQueue.empty())message+="\nRemaining jobs are available in the queue.";
      auto report=message;
      AlertWindow::showAsync(MessageBoxOptions().withTitle("Export queue").withMessage(report).withButton("OK"),nullptr);
      engine.graph.prepare(engine.sr);engine.graph.reset=true;restoreProductionTransport();return;
    }
    message = job->result;
    auto dir=job->dir;
    AlertWindow::showAsync(MessageBoxOptions().withTitle("Export Audio").withMessage(message).withButton("OK").withButton("Open Folder"),[dir](int r){if(r==0&&dir.isDirectory())dir.startAsProcess();});
    job.reset();
    engine.graph.prepare(engine.sr);
    engine.graph.reset = true;
    engine.resume();
    setup(false);
  }
}
bool browser = true, guide = false;
int bw = 206, splitter = 0, scroll = 0, tool = 0;
int browserHover=-1;
TextEditor search;
TextButton nav[4], hideRecording{"Hide >"};
void toggleRecordingPanel() {
  if (job || settings) return;
  guide = !guide;
  drawPage();
  repaint();
}
struct PatternName : Label {
  std::function<void(int)> cycle;
  void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w) override {
    if(!isBeingEdited()&&cycle&&w.deltaY!=0&&!w.isInertial)cycle(w.deltaY<0?1:-1);
  }
} patName;
struct Entry {
  File f;
  int depth;
  String group;
  int plugin = -1, factory = -1, native=-1;
};
int draggingFactory = -1;
int draggingPlugin = -1;
std::vector<Entry> entries;
StringArray expanded, stars, recent,pluginHistory;
// Keep pre-2.0.25 favourites/history keys and numeric project IDs stable.
String nativeKey(int ix)const{return "native:"+String(patches[ix].program==-3?"Virtual Guitar":patches[ix].program==-4?"Virtual Bass":patches[ix].name);}
bool legacyStrings(const PluginDescription& d)const{
  return d.isInstrument&&((d.name=="CrownBass"&&d.uniqueId==-1211434636)||(d.name=="CrownGuitar"&&d.uniqueId==-1211434631));
}
void libraryUsed(String id){
  pluginHistory.removeString(id);pluginHistory.insert(0,id);
  while(pluginHistory.size()>32)pluginHistory.remove(32);
  root().getChildFile("RecentPlugins.txt").replaceWithText(pluginHistory.joinIntoString("\n"));
  if(expanded.contains("Plugin Library")){int at=scroll;tree();scroll=jlimit(0,browserEnd(),at);}
}
#include "NativeBrowser.h"
void pluginLibrary(){
  String title="Plugin Library";
  entries.push_back({{},0,title});
  if(!expanded.contains(title))return;
  String query=search.getText().trim();
  std::map<String,Entry> available;
  for(int i=0;i<patchCount;++i)
    if(query.isEmpty()||(String(patches[i].name)+" "+patches[i].family+" Native Instrument").containsIgnoreCase(query))
      available.emplace(nativeKey(i),Entry{{},2,"Native",-1,i});
  for(int i=0;i<int(catalog.size());++i){
    auto& desc=catalog[i];if(blocked(desc)||legacyStrings(desc))continue;
    auto info=prefs09.get(desc);
    if(query.isNotEmpty()&&!(desc.name+" "+desc.manufacturerName+" "+desc.category+" "+info.category+" "+info.tags+(desc.isInstrument?" Instrument":" Effect")).containsIgnoreCase(query))continue;
    auto file=File(desc.fileOrIdentifier);
    available.emplace(Preferences09::key(desc),Entry{file,2,file.exists()?"Registered":"Missing",i});
  }
  if(pluginsPage)for(int f=0;f<3;f++)for(auto e:nativeEntries(f,query)){
    e.depth=2;available[nativeIdentity(e)]=e;
  }
  StringArray folders{"Recently used","Starred plugins","All instruments","All effects"};
  if(pluginsPage)folders.add("Third-Party Plugins");
  for(String folder:folders){
    entries.push_back({{},1,folder});
    if(!expanded.contains(folder))continue;
    auto before=entries.size();
    if(folder=="Recently used"){
      for(auto& id:pluginHistory)if(available.count(id))entries.push_back(available.at(id));
    }else{
      std::vector<Entry> items;
      for(auto& pair:available){
        auto& e=pair.second;
        if(e.native>=0){
          auto& p=nativeList[e.native];
          if(folder=="Starred plugins"?stars.contains(nativeIdentity(e,true)):folder!="Third-Party Plugins"&&p.instrument==(folder=="All instruments"))items.push_back(e);
          continue;
        }
        if(folder=="Third-Party Plugins"){if(e.plugin>=0&&nativeOf(catalog[e.plugin])<0)items.push_back(e);continue;}
        bool instrument=e.factory>=0||catalog[e.plugin].isInstrument;
        if(folder=="Starred plugins"?stars.contains(e.factory>=0?pair.first:e.f.getFullPathName()):instrument==(folder=="All instruments"))items.push_back(e);
      }
      auto name=[&](const Entry& e){return e.native>=0?String(nativeList[e.native].name):e.factory>=0?String(patches[e.factory].name):catalog[e.plugin].name;};
      std::sort(items.begin(),items.end(),[&](auto& a,auto& b){return name(a).compareNatural(name(b))<0;});
      entries.insert(entries.end(),items.begin(),items.end());
    }
    if(before==entries.size())entries.push_back({{},2,"No matching plugins"});
  }
}
File picked;
bool dragging = false;
int L() { return 0; }
int W() { return x1; }
Colour tintFor(int i) { return Colour::fromHSV(std::fmod(.455f + .137f * i, 1.f), .48f, .94f, 1.f); }
void listFiles(File f, int depth = 0) {
  if (depth > 8 || entries.size() > 5000)
    return;
  if(depth==1 && f.getParentDirectory()==packRoot() && search.getText().isEmpty()){
    auto name=f.getFileName();
    if(name=="Instruments"||name=="Drums"){
      for(int i=0;i<int(catalog.size());++i){
        auto& d=catalog[i];
        if(d.isInstrument&&!legacyStrings(d)&&!blocked(d)&&(name=="Instruments"||d.name.containsIgnoreCase("drum")))
          entries.push_back({File(d.fileOrIdentifier),depth,"Instrument",i});
      }
    }
    if(name=="Presets"||name=="Vocals"){
      for(int i=0;i<patchCount;++i)if(patches[i].program>-3&&(name=="Presets"||String(patches[i].name)=="Choir"))
        entries.push_back({{},depth,"Preset",-1,i});
    }
    auto include=[&](String subdir){
      auto dir=factoryRoot().getChildFile(subdir);
      if(dir.isDirectory()&&dir!=f)listFiles(dir,depth);
    };
    if(name=="Instruments"){include("Instrument One-shots");include("Synth One-shots");}
    else if(name=="Drums")include("Toms");
    else if(name!="Custom Packs"){include(name);if(name=="Sound FX")include("Risers");}
  }
  auto files = f.findChildFiles(File::findFilesAndDirectories | File::ignoreHiddenFiles, false, "*");
  files.sort();
  for (bool dir : {true, false})
    for (auto v : files)
      if (v.isDirectory() == dir && !v.isSymbolicLink()) {
        auto query = search.getText();
        if (!dir && !v.hasFileExtension("wav;aif;aiff;mp3;flac;ogg;kks;mid;midi;fxp;vstpreset"))
          continue;
        if (query.isEmpty() || v.getFileName().containsIgnoreCase(query))
          entries.push_back({v, depth});
        if (dir && (expanded.contains(v.getFullPathName()) || query.isNotEmpty())) {
          auto count = entries.size();
          listFiles(v, depth + 1);
          if (entries.size() == count && query.isEmpty())
            entries.push_back({File(), depth + 1});
        }
      }
}
File factoryRoot() const {
  auto qa=SystemStats::getEnvironmentVariable("KKS_QA_FACTORY","");
  if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1"&&File::isAbsolutePath(qa))
    return File(qa);
  return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("KKS Factory 01");
}
struct Matches {
  std::atomic<bool> cancelled{false},done{false};
  std::vector<Entry> files;
  void collect(File f,String query,int depth){
    if(depth>8||cancelled)return;
    for(auto &it:RangedDirectoryIterator(f,false,"*",File::findFilesAndDirectories|File::ignoreHiddenFiles)){
      if(cancelled||files.size()>=5000)return;
      auto v=it.getFile();
      if(v.isSymbolicLink())continue;
      bool dir=it.isDirectory();
      if((dir||v.hasFileExtension("wav;aif;aiff;mp3;flac;ogg;kks;mid;midi;fxp;vstpreset"))&&v.getFileName().containsIgnoreCase(query))files.push_back({v,depth});
      if(dir)collect(v,query,depth+1);
    }
  }
};
std::shared_ptr<Matches> matches;
ThreadPool indexing{1};
void publishMatches(){
  if(!matches||!matches->done)return;
  entries.insert(entries.end(),matches->files.begin(),matches->files.end());
  matches.reset();repaint();
}
StringArray externalFolders(){
  StringArray dirs;
  root().getChildFile("ContentFolders.txt").readLines(dirs);
  dirs.removeEmptyStrings();dirs.removeDuplicates(true);return dirs;
}
void folderMenu(File f){
  auto dirs=externalFolders();auto path=f.getFullPathName();
  PopupMenu m;
  m.addItem(1,"Open in Explorer");m.addItem(2,"Copy path");
  m.addItem(3,"Add content folder...");
  for(int i=0;i<dirs.size();++i)m.addItem(i+10,"Remove link  /  "+dirs[i]);
  menu(m,[this,f,path,dirs](int n)mutable{
    if(n==1)f.startAsProcess();
    if(n==2)SystemClipboard::copyTextToClipboard(path);
    if(n>=10){dirs.remove(n-10);root().getChildFile("ContentFolders.txt").replaceWithText(dirs.joinIntoString("\n"));tree();}
    if(n==3){
      chooser=std::make_unique<FileChooser>("Link content folder",f);
      chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,[this](auto& c){
        auto dir=c.getResult();if(!dir.isDirectory())return;
        auto list=externalFolders();list.addIfNotAlreadyThere(dir.getFullPathName(),true);
        root().getChildFile("ContentFolders.txt").replaceWithText(list.joinIntoString("\n"));tree();
      });
    }
  });
}
void tree(bool background=false) {
  browserHover=-1;
  if(matches){matches->cancelled=true;matches.reset();}
  entries.clear();
  scroll = 0;
  if(pluginsPage){nativeTree();repaint();return;}
  for(int i=0;i<patchCount;++i)if(patches[i].program!=-5&&patches[i].program<=-3&&(String("Crown Strings Instruments ")+patches[i].name+" "+nativeKey(i)+" "+String(patches[i].name).removeCharacters(" ")).containsIgnoreCase(search.getText().trim()))entries.push_back({{},0,{},-1,i});
  pluginLibrary();
  // Keep one visible choice even when history, stars and All instruments are expanded.
  std::set<int> shownStrings;
  std::erase_if(entries,[&](const Entry& item){return item.factory>=0&&patches[item.factory].program<=-3&&!shownStrings.insert(item.factory).second;});
  for (auto p : stars)
    if (File::isAbsolutePath(p) && !File(p).hasFileExtension("vst3;dll"))
      entries.push_back({File(p), 0});
  String queryText = search.getText().trim();
  String rootName = "Factory Instruments";
  entries.push_back({{}, 0, rootName});
  if (expanded.contains(rootName) || queryText.isNotEmpty()) {
    String family;
    for (int i = 0; i < patchCount; i++) {
      auto p = patches[i];
      if(p.program<=-3)continue;
      if (!(String(p.family) + " " + p.name + " " + rootName).containsIgnoreCase(queryText) &&
          queryText.isNotEmpty())
        continue;
      if (family != p.family) {
        family = p.family;
        entries.push_back({{}, 1, family});
      }
      if (expanded.contains(family) || queryText.isNotEmpty())
        entries.push_back({{}, 2, {}, -1, i});
    }
  }
  std::map<String, std::vector<int>> groups;
  for (int i = 0; i < int(catalog.size()); i++) {
    auto &d = catalog[i];
    if (blocked(d)||legacyStrings(d))
      continue;
    auto info = prefs09.get(d);
    auto tag = (d.category + " " + d.name).toLowerCase();
    String group = d.isInstrument           ? (tag.contains("drum")    ? "Drums"
                                               : tag.contains("synth") ? "Synthesizers"
                                                                       : "Instruments")
                   : tag.contains("reverb") ? "Reverb"
                   : tag.contains("delay")  ? "Delay"
                   : tag.contains("eq")     ? "Equalizers"
                   : tag.contains("compress") || tag.contains("dynamics") ? "Dynamics"
                   : tag.contains("modulation") || tag.contains("chorus") ? "Modulation"
                   : tag.contains("distort") || tag.contains("sat")       ? "Distortion and saturation"
                                                                          : "Utilities";
    if (queryText.isNotEmpty() && !(info.tags + " " + info.category + " " + group + " " + d.name + " " + displayInstrument(d.name)+" " +
                                    d.fileOrIdentifier + " " + d.manufacturerName)
                                       .containsIgnoreCase(queryText))
      continue;
    groups[group].push_back(i);
    if (info.category.isNotEmpty()) {
      groups["User Categories"].push_back(i);
      groups["User / " + info.category].push_back(i);
    }
    if (d.isInstrument && group != "Instruments")
      groups["Instruments"].push_back(i);
    if (!d.isInstrument) {
      groups["Mixing Effects"].push_back(i);
      if (tag.contains("guitar") || tag.contains("bass") || tag.contains("amp"))
        groups["Guitar/Bass"].push_back(i);
      if (tag.contains("vox") || tag.contains("vocal"))
        groups["Vocal Effects"].push_back(i);
    }
    if (d.name.startsWithIgnoreCase("KingK")||d.name.startsWith("Crown"))
      groups["KingKStudio Suite"].push_back(i);
    groups["User Plugins"].push_back(i);
    if (stars.contains(d.fileOrIdentifier))
      groups["Favorites"].push_back(i);
  }
  for (auto &[title, ids] : groups) {
    if(queryText.isEmpty()&&(title=="Instruments"||title=="Drums"))continue;
    entries.push_back({{}, 0, title});
    if (expanded.contains(title) || queryText.isNotEmpty())
      for (int i : ids)
        entries.push_back({File(catalog[i].fileOrIdentifier), 1, title, i});
  }
  auto factory = factoryRoot();auto external=externalFolders();
  if(background&&queryText.isNotEmpty()){
    matches=std::make_shared<Matches>();
    indexing.addJob([p=matches,queryText,factory,external,packs=packRoot()]{
      p->collect(factory,queryText,1);p->collect(packs,queryText,0);
      for(auto dir:external)if(File::isAbsolutePath(dir)&&File(dir).isDirectory())p->collect(File(dir),queryText,1);
      p->done=true;
    });
    repaint();return;
  }
  if (factory.isDirectory()&&queryText.isNotEmpty()) {
    auto query = search.getText();
    if (query.isEmpty() || factory.getFileName().containsIgnoreCase(query))
      entries.push_back({factory, 0});
    if (query.isNotEmpty() || expanded.contains(factory.getFullPathName()))
      listFiles(factory, 1);
  }
  for(auto path:external)if(File::isAbsolutePath(path)&&File(path).isDirectory()){
    File dir(path);
    if(queryText.isEmpty()||path.containsIgnoreCase(queryText))entries.push_back({dir,0});
    if(expanded.contains(path)||queryText.isNotEmpty())listFiles(dir,1);
  }
  listFiles(packRoot());
  for (auto p : recent)
    if (File::isAbsolutePath(p))
      entries.push_back({File(p), 0});
  repaint();
}
TextButton autoHear{"Auto"}, silence{"Stop"};
ValueControl levelHear;
int requestHear=0;
File waveFile;
std::vector<int> wave;
struct PreviewQueue { std::vector<int> wave; CriticalSection lock; Lane next; int ready=0; };
std::shared_ptr<PreviewQueue> queueHear=std::make_shared<PreviewQueue>();
ThreadPool loads{1};
void drainHear(){
  const ScopedLock lock(queueHear->lock);
  if(!queueHear->ready)return;
  bool current=requestHear==queueHear->ready;
  queueHear->ready=0;
  auto sample=std::move(queueHear->next);
  if(current && !job && !recording()){
    if(sample.data){waveFile=sample.file;wave=queueHear->wave;engine.hear(sample);}
    message=sample.data?"Preview   /   "+sample.file.getFileName():"Preview unavailable";
  }
}
void silenceNow(){ ++requestHear; engine.hear(Lane{}); }
void preview(File f) {
  if (recording() || job) return;
  silenceNow();
  auto id=requestHear;
  loads.removeAllJobs(false,0);
  loads.addJob([f,id,q=queueHear] {
    AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> r(fm.createReaderFor(f));
    Lane sample;
    if(r && r->sampleRate>=8000 && r->sampleRate<=192000 && r->lengthInSamples>0 && r->numChannels>0 && r->numChannels<=16){
      sample.rate=r->sampleRate;
      sample.data=std::make_shared<Buffer>(jmin(2,int(r->numChannels)),int(jmin<int64>(r->lengthInSamples,int64(sample.rate*2))));
      if(!r->read(sample.data.get(),0,sample.data->getNumSamples(),0,true,true))sample.data.reset();
    }
    sample.file=f;
    std::vector<int> peaks;
    if(sample.data){
      int n=sample.data->getNumSamples();
      for(int i=0;i<216;++i){
        int from=int(int64(i)*n/216),to=int(int64(i+1)*n/216);
        peaks.push_back(jlimit(0,13,int(13*jmin(1.f,sample.data->getMagnitude(0,from,to-from)))));
      }
    }
    const ScopedLock lock(q->lock);q->wave=std::move(peaks);
    q->next=std::move(sample);
    q->ready=id;
  });
}
void dock() {
  addAndMakeVisible(autoHear);addAndMakeVisible(silence);addAndMakeVisible(levelHear);
  autoHear.setClickingTogglesState(true);autoHear.setToggleState(true,dontSendNotification);
  autoHear.onClick=[this]{silenceNow();};
  silence.onClick=[this]{silenceNow();};
  levelHear.parameter("Preview volume"," %");levelHear.setDoubleClickReturnValue(true,35);levelHear.setRange(0,100,1);levelHear.setValue(35,dontSendNotification);
  levelHear.setTextBoxStyle(Slider::NoTextBox,false,0,0);
  levelHear.onValueChange=[this]{engine.auditionGain=float(levelHear.getValue()*.01);};
  addAndMakeVisible(search);
  search.setTextToShowWhenEmpty("Search plugins / packs", dim);
  search.onTextChange = [this] { tree(true); };
  pluginHistory=StringArray::fromLines(root().getChildFile("RecentPlugins.txt").loadFileAsString());
  stars = StringArray::fromLines(root().getChildFile("favorites.txt").loadFileAsString());
  recent = StringArray::fromLines(root().getChildFile("recent.txt").loadFileAsString());
  tree();
  beat.refresh = [this] {
    syncRoll();
    refreshPage();
  };
  beat.newSample=roll.newSample=[this](ValueTree c){allocateSample(c);};
  beat.assignment = [this](ValueTree c) {
    int i = number(c["instrument"].toString());
    if (!i)
      return number(c["dest"].toString());
    auto &l = song.lanes[i - 1];
    return l.bus.isNotEmpty()                                            ? number(l.bus)
           : c.hasProperty("output") && c["output"].toString().isEmpty() ? 0
                                                                         : i;
  };
  beat.displayAssignment = [this](ValueTree c) {
    return displayChannel(beat.assignment(c));
  };
  beat.adjust = [this](ValueTree c, int delta) {
    if(!isLayer(c))setAssignment(c, channelAt(jlimit(0,consoleCount(),beat.displayAssignment(c)+delta)));
  };
  beat.addFromRow = [this] { rackMenu(); };
  beat.action = [this](ValueTree c, int op) { channelAction(c, op); };
  beat.route = [this](ValueTree c) {
    showChannelPicker(beat.displayAssignment(c),[w=SafePointer<Desk>(this),c](int channel) mutable {
      if(w&&c.getParent().isValid()){w->setAssignment(c,w->channelAt(channel));w->refreshPage();}
    });
  };
  beat.preview = [this](File f) { preview(f); };
  beat.previewChannel=[this](ValueTree c){
    Lane l;l.file=File(c["path"].toString());
    if(lib.read(l)){applyBeatSample(c,l);l.trim=jmin(2.,l.length());engine.previewClip(l);}
  };
  beat.openChannel=[this](ValueTree c){
    if(c["path"].toString().isNotEmpty())showBeatSample(c);
    else channelAction(c,5);
  };
  beat.dragSample=[this](ValueTree c,const MouseEvent& e,bool end){
    auto pos=getLocalPoint(&beat,e.getPosition());
    if(!end){dragging=true;draggingAudio=true;picked=File(c["path"].toString());badge=pos;repaint();}
    else {if(audioTarget(pos)==0)placeBeatSample(c,pos);dragging=draggingAudio=false;repaint();}
  };
  patName.cycle=[this](int delta){cyclePattern(delta);};
  beat.openNotes=[this]{openView(3);}; // Row selection already synced the route.
  beat.cyclePattern=[this](int delta){cyclePattern(delta);};
  beat.resizePattern=[this](int n){
    if(n==beat.steps())return;
    beat.pattern.setProperty("steps",n,&bank.undo);
    for(auto& t:song.lanes)if(t.trim>0&&t.pattern==beat.pattern["id"].toString())t.trim=n*15./song.bpm;
    changed();
  };
  addChildComponent(patName);
  patName.setEditable(false, true);
  patName.onTextChange = [this] {
    beat.pattern.setProperty("name", patName.getText(), &bank.undo);
    changed();
  };
  tabs[0].setTooltip("Playlist (F5)");
  tabs[1].setTooltip("Mixer (F9)");
  tabs[2].setTooltip("Beat Rack (F6)");
  int j = 0;
  btn(hideRecording, {0,0,66,26}, "Collapse Recording panel", [this] { toggleRecordingPanel(); });
  for (auto title : {"Packs", "Recording", "Piano roll", "Settings"}) {
    auto &b = nav[j];
    b.setButtonText(title);
    btn(b, {10, 10, 70, 26}, title, [this, j] {
      if (j == 1) { toggleRecordingPanel(); return; }
      if (job || recording())
        return;
      if (j == 0) {
        browser = !browser;
        tree();
      }
      if (j == 2) {
        openView(3);
      }
      if (j == 3) unifiedOptions();
      refreshPage();
    });
    j++;
  }
}
void layout() {
  x1 = 1040;
  x0 = header;
  lanes = 487 / row;
  auto at = [](Component &c, int x, int y, int w, int h = 27) { c.setBounds(x, y, w, h); };
  int x = 223;
  for (auto b : {&fresh, &open, &save, &as, &undo, &redo, &example, &folder}) {
    b->setVisible(false);
    at(*b, x, 9, 58);
    x += 61;
  }
  int shift = getWidth() - 1280 - 96;
  at(nav[3], 720 + shift, 9, 76);
  nav[3].setVisible(false);
  at(palette, 1032 + shift, 9, 109);palette.setVisible(false);
  at(prefs, 1144 + shift, 9, 124);prefs.setVisible(false);
  at(typing,888,52,58,32);
  at(octDown,948,52,24,32);
  at(octUp,998,52,24,32);
  at(writeNotes,1024,52,88,32);
  shift+=96;
  for(int i=0;i<3;i++){caption[i].setBounds(getWidth()-103+i*32,8,30,28);caption[i].setVisible(true);caption[i].toFront(false);}
  at(magnet, 1176 + shift, 92, 94);
  // 1.5 times the original 37 x 36 bounds, rounded to whole pixels.
  at(pauseBtn,6,44,56,54);at(play,67,44,56,54);at(stop,128,44,56,54);at(record,189,44,60,54);
  at(songBtn,254,43,56,54);at(modeBtn,315,43,56,54);
  at(minus,534,52,26,32);at(tempo,562,52,65,32);at(plus,629,52,26,32);
  at(tap,657,52,39,32);at(metro,698,52,62,32);at(loop,762,52,62,32);
  at(signature,826,52,56,32);
  auto out=toolbarOutput();
  at(tabs[5],out.exportX,52,70,32);
  if(out.compact){
    at(master,out.groupX,66,out.groupW,20);
    if(!compactMaster){master.setTextBoxStyle(Slider::TextBoxRight,false,34,16);compactMaster=true;}
  }else{
    at(master,out.masterX,49,out.masterW,32);
    if(compactMaster){master.setTextBoxStyle(Slider::TextBoxRight,false,77,22);compactMaster=false;}
  }
  positionBar.setBounds(380,71,146,12);
  int k = 9;
  for (auto b : {&nav[0], &tabs[0], &tabs[2], &nav[2], &tabs[1]}) {
    b->setComponentID("workspace");
    at(*b,k,97,45,27);
    k+=52;
  }
  at(tabs[3],267,97,105,27);
  at(patternPick,378,97,150,27);
  at(nav[1],534,97,86,27);
  at(link,626,97,77,27);at(zout,709,97,34,27);at(fit,749,97,53,27);
  at(zin,808,97,34,27);at(force,848,97,115,27);at(pedal,969,97,64,27);
  tabs[4].setVisible(false);
  erase.setVisible(false);
  add.setVisible(false);
  patternPick.setButtonText((projectAudioMode?String("Project Audio"):beat.pattern["name"].toString()) + "    "+String::charToString(0x25be));
  nav[0].setButtonText(browser?"< Packs":"Packs >");nav[0].setTooltip("Collapse or restore USER PACKS");
  tabs[0].setTooltip("Playlist  F5");
  tabs[1].setTooltip("Mixer  F9");
  tabs[2].setTooltip("Beat Rack  F6");
  nav[2].setTooltip("Piano Roll  F7");
  toggle(nav[0], browser);
  nav[1].setButtonText(guide ? "Recording >" : "< Recording");
  nav[1].setTooltip(guide ? "Collapse Recording panel" : "Show Recording panel");
  hideRecording.setVisible(guide);
  at(hideRecording, getWidth() - 84, 132, 66, 26);
  toggle(nav[1], guide);
  toggle(nav[2], page == 3);
  for(Component* c:std::initializer_list<Component*>{&autoHear,&silence,&levelHear})c->setVisible(browser);
  int yHear=getHeight()-79;
  autoHear.setBounds(9,yHear,42,25);silence.setBounds(bw-45,yHear,43,25);
  levelHear.setBounds(51,yHear,jmax(18,bw-96),25);
  search.setVisible(browser);
  at(search, 13, 157, bw - 24);
  for (Component *c : std::initializer_list<Component *>{&kind, &source, &monitor, &count, &start, &gain,
                                                         &pan, &trackName})
    c->setVisible(guide);
  at(kind, 1046, 168, 217, 32);
  at(source, 1046, 235, 217, 32);
  at(monitor, 1046, 328, 105);
  at(count, 1155, 328, 108);
  at(start, 1046, 366, 217, 36);
  at(trackName, 1046, 467, 217);
  at(gain, 1062, 527, 80, 103);
  at(pan, 1166, 527, 80, 103);
  for (Component *c : std::initializer_list<Component *>{&kind, &source, &monitor, &count, &start, &gain,
                                                         &pan, &trackName})
    c->setTopLeftPosition(c->getX() + getWidth() - 1280, c->getY());
  patName.setVisible(false);
}
void browserClick(const MouseEvent &e) {
  if (e.y < 155) {
    if(e.x>=bw-63&&(e.mods.isRightButtonDown()||e.getNumberOfClicks()>1)){sortingMenu();return;}
    if(e.mods.isRightButtonDown()){folderMenu(packRoot());return;}
    pluginsPage=e.x>=bw-63;tree();
    return;
  }
  if (e.y < 190 || e.y>=getHeight()-79)
    return;
  int i = browserIndex(e.y);
  if (i >= int(entries.size()))
    return;
  auto ent = entries[i];
  if(pluginsPage){
    if(ent.group=="Expand Your Studio"){showStudioGuide();return;}
    if(ent.group=="Manage Plugins..."){managePlugins();return;}
    for(auto family:families)if(ent.group==family){
      if(e.mods.isRightButtonDown()){sortingMenu();return;}
      if(foldedNative.contains(family))foldedNative.removeString(family);else foldedNative.add(family);
      tree();return;
    }
    if(e.mods.isLeftButtonDown()&&e.getNumberOfClicks()==1&&ent.native>=0){
      if(ent.factory>=0){draggingFactory=ent.factory;dragging=true;}
      else if(!nativeList[ent.native].instrument){draggingNative=ent.native;dragging=true;}
      return;
    }
    if(ent.native>=0&&ent.factory<0){
      if(e.mods.isRightButtonDown()){
        auto id=nativeIdentity(ent,true);PopupMenu m;
        m.addItem(1,"Open");m.addItem(2,stars.contains(id)?"Remove favorite":"Add favorite");
        menu(m,[this,n=ent.native,id](int cmd){
          if(cmd==1){openNative(n);return;}
          if(stars.contains(id))stars.removeString(id);else stars.add(id);
          root().getChildFile("favorites.txt").replaceWithText(stars.joinIntoString("\n"));tree();
        });return;
      }
      if(e.getNumberOfClicks()>1){dragging=false;openNative(ent.native);return;}
      if(!nativeList[ent.native].instrument){
        draggingNative=ent.native;dragging=true;message="Double-click or drag to mixer";return;
      }
      if(ent.plugin<0){message="Double-click to open";return;}
    }
  }
  if(ent.group=="No matching plugins")return;
  if(ent.group=="Missing"){message="Missing plug-in / locate the file in Plugins and rescan";return;}
  if (ent.factory >= 0) {
    int ix = ent.factory;
    if (e.mods.isRightButtonDown()) {
      PopupMenu m;
      m.addItem(1, "Preview");
      m.addItem(2, "Add to Beat Rack");
      m.addItem(3, "Replace selected channel");
      m.addItem(4,stars.contains(nativeKey(ix))?"Remove favorite":"Add favorite");
      menu(m, [this, ix](int n) {
        if (n == 1)
          auditionPatch(ix);
        else if(n==4){
          auto key=nativeKey(ix);
          if(stars.contains(key))stars.removeString(key);else stars.add(key);
          root().getChildFile("favorites.txt").replaceWithText(stars.joinIntoString("\n"));tree();
        }else if (n)
          addFactory(ix, n == 3);
      });
    } else if (e.getNumberOfClicks() > 1)
      addFactory(ix);
    else {
      draggingFactory = ix;
      dragging = true;
      auditionPatch(ix);
    }
    return;
  }
  if (ent.group.isNotEmpty() && ent.plugin < 0) {
    if (expanded.contains(ent.group))
      expanded.removeString(ent.group);
    else
      expanded.add(ent.group);
    tree();
    return;
  }
  auto f = entries[i].f;
  auto path = f.getFullPathName();
  if (f == File())
    return;
  if(pluginsPage&&ent.plugin>=0&&ent.native<0&&thirdParty(catalog[ent.plugin])&&e.mods.isRightButtonDown()){
    auto d=catalog[ent.plugin];PopupMenu m;
    m.addItem(1,"Refresh Plugin Preview");
    m.addItem(2,stars.contains(path)?"Remove favorite":"Add favorite");
    menu(m,[this,d,path](int n){
      if(n==1)refreshThirdPreview(d);
      if(n==2){if(stars.contains(path))stars.removeString(path);else stars.add(path);
        root().getChildFile("favorites.txt").replaceWithText(stars.joinIntoString("\n"));tree();}
    });return;
  }
  if (ent.plugin >= 0 && !e.mods.isRightButtonDown()) {
    auto &d = catalog.at(ent.plugin);
    if(e.getNumberOfClicks()>1){dragging=false;if(!job&&!recording()){
      if(d.isInstrument){remember();insertFx(d);}
      else if(projectLoaded()&&!masterSelected&&lane().rack->slots.size()<9)installEffect(int(lane().rack->slots.size()),d);
      else message="Select a mixer channel with an available insert";
    }return;}
    message = d.name + "   v" + d.version;
    draggingPlugin = ent.plugin;
    dragging = true;
    picked = f;
    return;
  }
  if (e.mods.isRightButtonDown() && f.isDirectory() && ent.plugin < 0) {
    folderMenu(f);
    return;
  }
  if (e.mods.isRightButtonDown()) {
    if (stars.contains(path))
      stars.removeString(path);
    else
      stars.insert(0, path);
    root().getChildFile("favorites.txt").replaceWithText(stars.joinIntoString("\n"));
    tree();
    return;
  }
  if (f.isDirectory()) {
    if (expanded.contains(path))
      expanded.removeString(path);
    else
      expanded.add(path);
    int prev = scroll;
    tree();
    scroll = jmin(prev, browserEnd());
    return;
  }
  picked = f;
  dragging = true;
  if (f.hasFileExtension("kks")) {
    if (e.getNumberOfClicks() == 2)
      replace(false, f);
    return;
  }
  if (f.hasFileExtension("mid;midi"))
    return;
  if (!f.hasFileExtension("wav;aif;aiff;mp3;flac;ogg")) {
    f.revealToUser();
    dragging = false;
    return;
  }
  if (autoHear.getToggleState() || e.getNumberOfClicks() >= 2)
    preview(f);
  else
    message = f.getFileName() + "    /    Double-click to preview or drag to Playlist or Beat Rack";
}

int strip = 56, visible = 8, density = 1;
static constexpr int defaultEQWidth=440,minimumEQWidth=360;
int eqPanelWidth=defaultEQWidth;
enum class MixerLayout { minimum,windowed,console };
MixerLayout mixerLayoutMode=MixerLayout::windowed;
bool eqWidthLoaded=false,mixerReflowPending=false,consoleReflowScheduled=false;
double consoleCandidateSince=0;
bool expandedMixer() const {return mixerLayoutMode==MixerLayout::console;}
bool minimumMixer() const {return mixerLayoutMode==MixerLayout::minimum;}
File eqWidthFile() const {
  auto root=suiteProbe?File::getCurrentWorkingDirectory().getChildFile("preview-settings"):
    File::getSpecialLocation(File::userApplicationDataDirectory);
  return root.getChildFile("KingKStudio Crown 2").getChildFile("mixer-eq-width.txt");
}
void loadEQWidth(){
  if(eqWidthLoaded)return;
  eqWidthLoaded=true;
  auto f=eqWidthFile();
  if(f.existsAsFile())eqPanelWidth=jlimit(minimumEQWidth,4096,f.loadFileAsString().getIntValue());
}
void updateMixerLayout(){
  auto& w=windows[1];
  int threshold=int(std::ceil(jmax(1,workspace.getHeight())*.60));
  int height=w.getHeight();
  if(height<threshold){
    consoleCandidateSince=0;
    mixerLayoutMode=height<=w.minHeight()+2?MixerLayout::minimum:MixerLayout::windowed;
    return;
  }
  if(w.maxim||mixerLayoutMode==MixerLayout::console||height>=threshold+8){
    consoleCandidateSince=0;mixerLayoutMode=MixerLayout::console;return;
  }
  // Require a stable crossing before entering. Leaving is immediate so the
  // console can never remain active below the 60 percent boundary.
  double now=Time::getMillisecondCounterHiRes();
  if(consoleCandidateSince==0)consoleCandidateSince=now;
  if(now-consoleCandidateSince>=120){
    consoleCandidateSince=0;mixerLayoutMode=MixerLayout::console;return;
  }
  if(!consoleReflowScheduled){
    consoleReflowScheduled=true;
    Timer::callAfterDelay(125,[p=SafePointer<Desk>(this)]{
      if(p){p->consoleReflowScheduled=false;p->queueMixerReflow();}
    });
  }
}
void queueMixerReflow(){
  if(mixerReflowPending)return;
  mixerReflowPending=true;
  MessageManager::callAsync([w=SafePointer<Desk>(this)]{
    if(w){w->mixerReflowPending=false;if(!w->job)w->drawPage();}
  });
}
struct MixerDivider final:Component{
  Desk& d;
  int startWidth=0,startX=0;
  MixerDivider(Desk& owner):d(owner){setMouseCursor(MouseCursor::LeftRightResizeCursor);}
  void paint(Graphics& g)override{
    auto c=d.skin.accent;
    g.setColour(c.withAlpha(isMouseOverOrDragging()?.85f:.32f));
    g.fillRect(getWidth()/2,0,1,getHeight());
  }
  void mouseEnter(const MouseEvent&)override{repaint();}
  void mouseExit(const MouseEvent&)override{repaint();}
  void mouseDown(const MouseEvent& e)override{
    startWidth=d.windows[1].body.getWidth()-getBounds().getCentreX();
    startX=e.getEventRelativeTo(getParentComponent()).x;
  }
  void mouseDrag(const MouseEvent& e)override{
    int x=e.getEventRelativeTo(getParentComponent()).x;
    int maxWidth=jmin(defaultEQWidth+2*d.strip,jmax(minimumEQWidth,d.windows[1].body.getWidth()-2*d.strip-2));
    int next=jlimit(minimumEQWidth,maxWidth,startWidth+startX-x);
    if(next!=d.eqPanelWidth){d.eqPanelWidth=next;d.queueMixerReflow();}
  }
  void save(){auto f=d.eqWidthFile();f.getParentDirectory().createDirectory();f.replaceWithText(String(d.eqPanelWidth));}
  void mouseUp(const MouseEvent&)override{save();}
  void mouseDoubleClick(const MouseEvent&)override{d.eqPanelWidth=defaultEQWidth;save();d.queueMixerReflow();}
};
std::unique_ptr<MixerDivider> mixerDivider;
int masterSlotCount()const{return song.guardRow()==9||song.rowIndex(9)>=0?10:9;}
int consoleRows() const {
  int rows=9;
  for(auto& l:song.lanes)if(l.rack)rows=jmax(rows,int(l.rack->slots.size()));
  int masterRows=masterSlotCount();
  int native=(song.suite.engineerRow>=0?1:0)+(song.suite.studioRow>=0?1:0);
  return jmax(rows,masterRows+native);
}
int consoleRowHeight() const {
  int bottom=jmax(671,windows[1].body.getHeight());
  return jlimit(20,64,(bottom-247-96-95-220)/consoleRows());
}
int consoleStart() const {return 247+consoleRows()*consoleRowHeight();}
int consoleY(int y) const {
  if(!expandedMixer()||y<225)return y;
  int bottom=jmax(671,windows[1].body.getHeight()),start=consoleStart(),extra=bottom-671;
  int faderTop=start+96,faderBottom=jmax(faderTop+12,bottom-95);
  if(y<=309)return start+roundToInt((y-225)*96./84);
  if(y<=551+extra)return faderTop+roundToInt(double(y-309)*(faderBottom-faderTop)/(242+extra));
  return faderBottom+roundToInt(double(y-551-extra)*(bottom-faderBottom)/120);
}
R consoleRect(R r) const {
  int y=consoleY(r.getY());return {r.getX(),y,r.getWidth(),jmax(1,consoleY(r.getBottom())-y)};
}
void consoleInserts(int i,int x,int width,const KksTheme::Channel& colours) {
  if(!expandedMixer())return;
  auto add=[&](String label,int y,int h,std::function<void()> fn,String id,bool on){
    auto* b=new Secondary(label);controls.add(b);btn(*b,{x,y,width,h},label,fn);
    if(y!=223)b->mixerFill=on?colours.enabled:colours.bypassed;
    b->setTooltip(label);b->setComponentID(id);toggle(*b,on);return b;
  };
  add("INSERTS",223,17,[]{},"",false)->setEnabled(false);
  int rowHeight=consoleRowHeight();
  for(int row=0;row<consoleRows();++row){
    int y=242+row*rowHeight;
    int slot=row;
    if(i<0&&slot>=masterSlotCount()){
      int n=slot-masterSlotCount();
      if(song.suite.engineerRow>=0){
        if(n==0){bool on=song.suite.engineerOn;add(on?"Crown Engineer":"Crown Engineer off",y,rowHeight-1,
          [this]{selectMixerStrip(-1);suiteMenu(false);},"",on);continue;}--n;
      }
      if(song.suite.studioRow>=0&&n==0){bool on=song.suite.studioOn;add(on?"Crown Master":"Crown Master off",y,rowHeight-1,
        [this]{selectMixerStrip(-1);suiteMenu(true);},"",on);}
      continue;
    }
    if(slot<0)continue;
    if(i<0&&slot>=10)continue;
    if(i>=0&&slot>=jmax(9,i<int(song.lanes.size())?int(song.lanes[i].rack->slots.size()):0))continue;
    Insert f;bool guard=i<0&&song.guardRow()==slot;
    if(i<0){int at=song.rowIndex(slot);if(at>=0)f=song.masterSpace->slots[at];}
    else f=mixerInsert(i,slot);
    bool used=guard||bool(f),on=guard?song.guard.enabled:f&&!f->bypass;
    String title=String(slot+1)+"  "+(guard?String("Imperial Limiter"):f?f->desc.name:String("Empty"));
    auto* b=new Secondary(title);controls.add(b);
    btn(*b,{x+(used?17:0),y,width-(used?17:0),rowHeight-1},title,[this,i,slot]{focusInsert(i,slot);});
    toggle(*b,insertFocused(i,slot));
    wireInsert(b,i,slot);
    b->setTooltip(title+(used&&!on?" / bypassed":""));b->setComponentID("console:"+String(i)+":"+String(slot));
    b->mixerFill=!used?colours.empty:on?colours.enabled:colours.bypassed;
    b->secondary=[this,i,slot](bool right){if(right){if(i<0)masterSlotMenu(slot);else slotMenu(slot,i);}};
    if(used){auto* p=new Secondary(on?"•":"○");controls.add(p);btn(*p,{x,y,16,rowHeight-1},on?"•":"○",[this,f,guard]{if(guard||f)powerInsert(f);});
      p->mixerFill=b->mixerFill;p->setTooltip(on?"Bypass insert":"Enable insert");toggle(*p,on);}
  }
}
// Map the existing panel layout onto the space between the last strip and
// the right edge. Strip widths and their hit targets remain unchanged.
R mixerPanelRect(R r,int width,int count,int stripWidth)const{
  bool expanded=expandedMixer();
  int left=expanded?width-jlimit(minimumEQWidth,jmax(minimumEQWidth,width-2*stripWidth-2),eqPanelWidth)
                   :jmin(width-282,(count+1)*stripWidth+2);
  int available=width-left;
  auto mapX=[&](int x){return left+roundToInt((x-(width-282))*available/282.0);};
  auto mapY=[&](int y){
    if(!expanded||y<382)return y;
    if(y<468)return y-216;
    int bottom=jmax(671,windows[1].body.getHeight());
    return 252+roundToInt(double(y-468)*(bottom-252)/(bottom-468));
  };
  int x=mapX(r.getX()),right=mapX(r.getRight()),y=mapY(r.getY());
  return {x,y,jmax(0,right-x),jmax(0,mapY(r.getBottom())-y)};
}
int consoleCount() const { return jmax(64, int(std::count_if(song.lanes.begin(),song.lanes.end(),[](const Lane& l){return !l.hiddenInstrument;}))); }
void scrollConsole(const MouseWheelDetails &w) {
  if (job || recording())
    return;
  float amount = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
  if(amount!=0)bankStart = jlimit(0, jmax(0, consoleCount() - visible), bankStart + (amount > 0 ? -1 : 1));
  refreshPage();
}
void touchStrip(int i) {
  if (i >= int(song.lanes.size())) {
    ensureStrips(i + 1);
    dirty = true;
  }
}
struct ConsoleSlider : ValueControl {
  std::function<void()> automate;
  void mouseDown(const MouseEvent& e) override {
    if(isVertical()&&e.mods.isLeftButtonDown()&&e.getNumberOfClicks()==2){
      ignored=true;firstClick=false;setValue(getDoubleClickReturnValue(),sendNotificationSync);return;
    }
    if(e.mods.isRightButtonDown()&&automate){ignored=true;automate();return;}
    ValueControl::mouseDown(e);
  }
  std::function<void(const MouseWheelDetails &)> scroll;
  void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) override {
    if (w.deltaX || e.mods.isShiftDown())
      scroll(w);
    else
      Slider::mouseWheelMove(e, w);
  }
};
#include "Workspace.h"
#include "Manager.h"
#include "Sequence.h"
std::weak_ptr<Slot> selectedInsert,lastInsertClick;
uint32 lastInsertTime=0;
Point<int> lastInsertPoint;
std::vector<std::pair<Component::SafePointer<Secondary>,std::weak_ptr<Slot>>> insertButtons;
void updateInsertHighlights(){
  auto selected=selectedInsert.lock();
  for(auto& [button,slot]:insertButtons)
    if(button)button->setToggleState(selected&&slot.lock()==selected,dontSendNotification);
}
void clearInsertSelection(){
  if(selectedInsert.expired())return;
  selectedInsert.reset();updateInsertHighlights();
}
void selectInsert(const Insert& f,Point<int> point){
  if(!f)return;
  auto now=Time::getMillisecondCounter();
  bool twice=lastInsertClick.lock()==f&&now-lastInsertTime<=uint32(MouseEvent::getDoubleClickTimeout())
             &&point.getDistanceFrom(lastInsertPoint)<=6;
  selectedInsert=f;updateInsertHighlights();
  lastInsertClick=f;lastInsertTime=now;lastInsertPoint=point;
  if(twice){
    lastInsertClick.reset();
    MessageManager::callAsync([w=SafePointer<Desk>(this),f]{if(w)w->openEditor(f);});
  }
}
void stepSelectedInsert(int direction){
  auto f=selectedInsert.lock();if(!f)return;
  for(int channel=-1;channel<int(song.lanes.size());++channel){
    auto rack=channel<0?song.masterSpace:song.lanes[channel].rack;
    for(int i=0;i<int(rack->slots.size());++i)if(rack->slots[i]==f){
      int row=channel<0?song.masterRow(i):rack->mixerRow(i);
      reorderInsert(channel,row,row+direction,true,f->token);
      return;
    }
  }
  clearInsertSelection();
}
struct ChannelPicker final : Component, private ListBoxModel {
  StringArray names;
  ListBox list;
  TextEditor entry;
  TextButton go{"Go"};
  std::function<void(int)> choose;
  ChannelPicker(StringArray n,int selected,std::function<void(int)> fn):names(std::move(n)),choose(std::move(fn)){
    addAndMakeVisible(list);list.setModel(this);list.setRowHeight(26);
    addAndMakeVisible(entry);entry.setTextToShowWhenEmpty("Channel number",Colours::grey);
    entry.setInputRestrictions(3,"0123456789");entry.onReturnKey=[this]{pick(entry.getText().getIntValue());};
    addAndMakeVisible(go);go.onClick=[this]{pick(entry.getText().getIntValue());};
    setSize(260,360);list.selectRow(jlimit(0,names.size()-1,selected));list.scrollToEnsureRowIsOnscreen(selected);
  }
  ~ChannelPicker() override {list.setModel(nullptr);}
  int getNumRows() override{return names.size();}
  void paintListBoxItem(int row,Graphics& g,int width,int height,bool selected) override{
    if(!isPositiveAndBelow(row,names.size()))return;
    if(selected){g.setColour(Colour(0xff526477));g.fillRect(0,0,width,height);}
    g.setColour(Colours::white);g.setFont(14.f);g.drawText(names[row],8,0,width-12,height,Justification::centredLeft,true);
  }
  void listBoxItemClicked(int row,const MouseEvent& e) override{if(!e.mods.isPopupMenu())pick(row);}
  void returnKeyPressed(int row) override{pick(row);}
  void pick(int row){
    if(!isPositiveAndBelow(row,names.size()))return;
    auto fn=choose;if(auto* box=findParentComponentOfClass<CallOutBox>())box->dismiss();
    if(fn)fn(row);
  }
  void resized() override{
    auto r=getLocalBounds().reduced(8);auto bottom=r.removeFromBottom(28);
    go.setBounds(bottom.removeFromRight(48));entry.setBounds(bottom.reduced(2,0));
    list.setBounds(r);
  }
};
void showChannelPicker(int selected,std::function<void(int)> fn){
  StringArray names;names.add("0   Master");
  auto layout=mixerLayout(true);
  for(int n=1;n<=consoleCount();++n){
    int i=mixerIndexAt(n-1,layout);
    String name=i<int(song.lanes.size())&&!genericStrip(i)?song.lanes[i].name:String();
    names.add(String(n)+(name.isNotEmpty()?"   "+name:String()));
  }
  auto p=Desktop::getInstance().getMousePosition();
  CallOutBox::launchAsynchronously(std::make_unique<ChannelPicker>(std::move(names),selected,std::move(fn)),R(p.x,p.y,1,1),nullptr);
}
void openInsertSlot(int channel,int row){
  if(!projectLoaded()||job||recording())return;
  if(channel>=0&&channel>=int(song.lanes.size()))touchStrip(channel);
  selectMixerStrip(channel);
  if(channel<0&&song.guardRow()==row){
    CallOutBox::launchAsynchronously(std::make_unique<GuardEditor>(*this),R(1,1).withPosition(getMouseXYRelative()),this);return;
  }
  auto f=mixerInsert(channel,row);
  if(!f){browseFX(channel<0?-100-row:-1);return;}
  if(CrownInsert::matches(f->desc)){
    if(channel<0)openStudio(true,int(std::find(song.masterSpace->slots.begin(),song.masterSpace->slots.end(),f)-song.masterSpace->slots.begin()),true);
    else openStudio(f->desc.name=="Crown Master",song.lanes[channel].rack->mixerIndex(row));
  }else openEditor(f);
}
void wireInsert(Secondary* button,int channel,int row){
  if(!button)return;
  button->onClick=[w=SafePointer<Desk>(this),channel,row]{if(w)w->openInsertSlot(channel,row);};
  auto f=mixerInsert(channel,row);
  if(!f)return;
  insertButtons.emplace_back(button,f);
  button->insertSelect=[this,f](Point<int> p){selectInsert(f,p);};
  if(f->desc.isInstrument)return;
  auto token=f->token;
  button->insertDrag=[this,channel,row,token](Point<int> screen,bool end){
    auto target=insertTargetAt(getLocalPoint(nullptr,screen));
    bool valid=target.first.first==channel&&target.first.second!=row;
    insertDropBounds=valid&&!end?target.second:Rectangle<int>{};repaint();
    if(end){
      int dest=target.first.second;
      if(valid)MessageManager::callAsync([w=SafePointer<Desk>(this),channel,row,dest,token]{
        if(w)w->reorderInsert(channel,row,dest,false,token);
      });
    }
  };
}
bool beatManualSize=false;
bool beatFactoryWidth=true;
bool insertFocused(int channel,int slot) const {
  auto f=selectedInsert.lock();return f&&mixerInsert(channel,slot)==f;
}
void focusInsert(int channel,int slot){
  if(channel>=0&&!isPositiveAndBelow(channel,int(song.lanes.size())))return;
  if(auto f=mixerInsert(channel,slot);f&&selectedInsert.lock()!=f){
    selectedInsert=f;updateInsertHighlights();
  }
  selectMixerStrip(channel);
}

Internal soundWindow;
struct AudioView : Component, SettableTooltipClient, private Timer {
  Desk &d;
  String identity;
  int bits = 0, channels = 0;
  TextButton play{"Preview"}, reset{"Reset"}, undo{"Undo"}, redo{"Redo"}, flags[6];
  struct Target : ComboBox, private Timer {
    std::function<void()> locate;
    void mouseDown(const MouseEvent &e) override {
      stopTimer();
      auto pt = e.getEventRelativeTo(this).getPosition();
      if (pt.x > getWidth() - 29) {
        showPopup();
        return;
      }
      if (e.getNumberOfClicks() > 1) {
        if (locate)
          locate();
      } else
        startTimer(MouseEvent::getDoubleClickTimeout() + 20);
    }
    void mouseUp(const MouseEvent &) override {}
    void timerCallback() override {
      stopTimer();
      if (isShowing() && isEnabled())
        showPopup();
    }
  } target;
  struct Locator : TextButton {
    void mouseDoubleClick(const MouseEvent &) override {
      if (onClick)
        onClick();
    }
  } locate;
  struct ClipKnob : ValueControl {
    void mouseDown(const MouseEvent &e) override {
      setMouseDragSensitivity(e.mods.isShiftDown() ? 2200 : 220);
      ValueControl::mouseDown(e);
    }
    void mouseUp(const MouseEvent &e) override {
      ValueControl::mouseUp(e);
      setMouseDragSensitivity(220);
    }
  } param[13];
  ValueControl zoom, scroll;
  bool adjusting = false;
  int marker = -1;
  StringArray names{"Gain",    "Pan",     "Width",    "Speed",   "Pitch",    "Stretch", "Start",
                    "End Cut", "Fade In", "Fade Out", "Tremolo", "Auto-pan", "Rate"};
  int index() { return identity.isEmpty() ? -1 : d.number(identity) - 1; }
  Lane *current() {
    int i = index();
    if (i < 0 || !d.song.lanes[i].data)
      return nullptr;
    return &d.song.lanes[i];
  }
  void stop() { d.engine.previewSeconds = -1; }
  void commit() {
    stop();
    d.changed();
    repaint();
  }
  void choose(int n) {
    int i = index();
    if (!current() || n < 0 || n > jmax(64, int(d.song.lanes.size())) || d.recording() || n == i + 1)
      return;
    if (n && n <= int(d.song.lanes.size())) {
      std::set<int> seen;
      auto &t = d.song.lanes[n - 1];
      if ((t.kind != "strip" && t.kind != "audio" && t.kind != "bus") || d.reaches(n - 1, i, seen)) {
        pull();
        return;
      }
    }
    d.remember();
    d.ensureStrips(n);
    auto &l = d.song.lanes[i];
    l.bus = n ? d.song.lanes[n - 1].rack->id : String();
    if (l.send == l.bus)
      l.send.clear();
    commit();
    pull();
    d.refreshPage();
  }
  void focusMixer() {
    if (auto *l = current()) {
      int n = d.number(l->bus);
      d.masterSelected = n == 0;
      if (n) {
        d.chosen = n - 1;
        d.bankStart = d.mixerPosition(n - 1);
      }
      d.sync();
      d.openView(1);
    }
  }
  AudioView(Desk &owner) : d(owner) {
    target.setTooltip("Choose an insert or double-click the channel name to locate it");
    for (auto b : {&play, &reset, &undo, &redo})
      addAndMakeVisible(b);
    addAndMakeVisible(locate);
    addAndMakeVisible(target);
    target.onChange = [this] {
      int n = target.getSelectedId();
      if (n > 0)
        choose(n - 1);
    };
    target.locate = locate.onClick = [this] { focusMixer(); };
    play.onClick = [this] {
      if (d.engine.previewSeconds >= 0)
        stop();
      else if (auto *l = current())
        d.engine.previewClip(*l);
    };
    undo.onClick = [this] {
      stop();
      d.history(false);
    };
    redo.onClick = [this] {
      stop();
      d.history(true);
    };
    reset.onClick = [this] {
      if (auto *l = current()) {
        d.remember();
        l->edit = {};
        l->clipGain = 0;
        l->mute = l->reverse = false;
        l->cutHead=l->cutTail=l->fadeLead=l->fadeTrail=0;
        l->trim = l->offset = l->fadeIn = l->fadeOut = 0;
        commit();
        pull();
      }
    };
    for (int j = 0; j < 6; j++) {
      auto &b = flags[j];
      addAndMakeVisible(b);
      b.setButtonText(StringArray{"Reverse", "Normalize", "Invert", "Mute", "Sync", "Bypass"}[j]);
      b.onClick = [this, j] {
        if (auto *l = current()) {
          d.remember();
          auto &a = l->edit;
          bool *list[] = {&l->reverse, &a.normal, &a.invert, &l->mute, &a.sync, &a.bypass};
          double end = l->length() * l->ratio();
          *list[j] = !*list[j];
          if (j == 5 && l->trim > 0)
            l->trim = end / l->ratio();
          commit();
          pull();
        }
      };
    }
    for (auto *s : {&zoom, &scroll}) {
      addAndMakeVisible(s);
      s->setSliderStyle(Slider::LinearHorizontal);
      s->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
      s->onValueChange = [this] { repaint(); };
    }
    zoom.parameter("Zoom"," x");scroll.parameter("Scroll","");zoom.setRange(1, 64, .1);
    zoom.setValue(1, dontSendNotification);
    zoom.setSkewFactorFromMidPoint(6);
    scroll.setRange(0, 1, .001);
    double lows[] = {-60, -100, 0, .25, -12, 50, 0, 0, 0, 0, 0, 0, .125},
           highs[] = {24, 100, 200, 4, 12, 200, 90000, 90000, 60, 60, 100, 100, 16},
           def[] = {0, 0, 100, 1, 0, 100, 0, 0, 0, 0, 0, 0, 4};
    for (int j = 0; j < 13; j++) {
      auto &s = param[j];
      addAndMakeVisible(s);
      s.setRange(lows[j], highs[j], j >= 6 ? .001 : .01);
      s.setDoubleClickReturnValue(true, def[j]);
      s.parameter(names[j],StringArray{" dB"," %"," %"," x"," st"," %"," s"," s"," s"," s"," %"," %"," Hz"}[j]);
      s.setTooltip(names[j] + "   /   Shift + drag for fine control   /   Double-click to enter a value");
      s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      s.setScrollWheelEnabled(true);
      s.setTextBoxStyle(Slider::TextBoxBelow, false, 91, 21);
      s.setTextValueSuffix(StringArray{" dB", " %", " %", " x", " st", " %", " s", " s", " s", " s",
                                       " %", " %", " Hz"}[j]);
      s.onDragStart = [this] {
        d.remember();
        adjusting = true;
      };
      s.onDragEnd = [this] {
        adjusting = false;
        pull();
      };
      s.onValueChange = [this, j] {
        if (auto *l = current()) {
          if (!adjusting)
            d.remember();
          auto &a = l->edit;
          double v = param[j].getValue(), dur = l->duration(),
                 end = jmin(dur, l->offset + l->length() * l->ratio());
          switch (j) {
          case 0:
            l->clipGain = float(v);
            break;
          case 1:
            a.balance = v / 100;
            break;
          case 2:
            a.width = v / 100;
            break;
          case 3:
            a.speed = v;
            break;
          case 4:
            a.pitch = v;
            break;
          case 5:
            a.stretch = v / 100;
            break;
          case 6:
            l->offset = jlimit(0., jmax(0., end - 1 / l->rate), v);
            break;
          case 7:
            end = jmin(dur, jmax(l->offset + 1 / l->rate, dur - v));
            break;
          case 8:
            l->fadeLead=0; l->fadeIn = v;
            break;
          case 9:
            l->fadeTrail=0; l->fadeOut = v;
            break;
          case 10:
            a.trem = v / 100;
            break;
          case 11:
            a.autoPan = v / 100;
            break;
          case 12:
            a.hz = v;
            break;
          }
          if (j == 3 || j == 5 || j == 6 || j == 7)
            l->trim = (end - l->offset) / l->ratio();
          commit();
          if (!adjusting)
            pull();
        }
      };
    }
  }
  void pull() {
    auto *l = current();
    if (!l) {
      if (d.soundWindow.isVisible())
        d.soundWindow.hide();
      return;
    }
    auto &a = l->edit;
    bool states[] = {l->reverse, a.normal, a.invert, l->mute, a.sync, a.bypass};
    for (int i = 0; i < 6; i++)
      d.toggle(flags[i], states[i]);
    double values[] = {l->clipGain,   a.balance * 100,
                       a.width * 100, a.speed,
                       a.pitch,       a.stretch * 100,
                       l->offset,     jmax(0., l->duration() - l->offset - l->length() * l->ratio()),
                       l->fadeIn,     l->fadeOut,
                       a.trem * 100,  a.autoPan * 100,
                       a.hz};
    param[12].setTextValueSuffix(a.sync ? " /beat" : " Hz");
    for (int j = 0; j < 13; j++) {
      if (j == 6 || j == 7)
        param[j].setRange(0, jmax(.001, l->duration()), .001);
      param[j].setValue(values[j], dontSendNotification);
    }
    param[2].setEnabled(l->data->getNumChannels() > 1);
    target.clear(dontSendNotification);
    target.addItem("0   Master", 1);
    int size = int(d.song.lanes.size());
    for (int j = 0; j < jmax(64, size); j++) {
      String name = "Insert " + String(j + 1);
      if (j < size) {
        auto &t = d.song.lanes[j];
        if (j == index() || (t.kind != "strip" && t.kind != "audio" && t.kind != "bus"))
          continue;
        name = t.name;
      }
      target.addItem(String(j + 1) + "   " + name, j + 2);
    }
    int n = d.number(l->bus);
    target.setSelectedId(n + 1, dontSendNotification);
    locate.setButtonText(n ? "FX " + String(n) : "Master");
    repaint();
  }
  void open(int i) {
    stop();
    auto &l = d.song.lanes[i];
    identity = l.rack->id;
    std::unique_ptr<AudioFormatReader> r(d.lib.formats.createReaderFor(l.file));
    bits = r ? int(r->bitsPerSample) : 0;
    channels = r ? int(r->numChannels) : l.data->getNumChannels();
    zoom.setValue(1, dontSendNotification);
    scroll.setValue(0, dontSendNotification);
    setTooltip(l.file.getFullPathName());
    pull();
    startTimerHz(20);
  }
  void timerCallback() override {
    if (!d.soundWindow.isVisible()) {
      stopTimer();
      return;
    }
    if (!current()) {
      d.soundWindow.hide();
      return;
    }
    if (!target.isPopupActive() && target.getSelectedId() != d.number(current()->bus) + 1)
      pull();
    setEnabled(!d.recording() && !d.job);
    play.setButtonText(d.engine.previewSeconds >= 0 ? "Stop" : "Preview");
    repaint();
  }
  bool stacked() const { return getWidth() < 1000; }
  int sectionHeight() const {
    return stacked() ? jlimit(105, 138, (getHeight() - 232) / 2) : jlimit(116, 160, getHeight() / 3);
  }
  int base() const { return getHeight() - 37 - sectionHeight() * (stacked() ? 2 : 1); }
  R section(int k) const {
    int cols = stacked() ? 7 : 13;
    int start[] = {0, 3, 6, 10, 13};
    int x = stacked() ? (k % 2 ? start[k] - start[k - 1] : 0) : start[k];
    int n = start[k + 1] - start[k];

    int span = getWidth() - 12;
    int total = stacked() && k < 2 ? 6 : cols;
    return {8 + x * span / total, base() + 31 + (stacked() ? k / 2 : 0) * sectionHeight(),
            (x + n) * span / total - x * span / total - 5, sectionHeight() - 4};
  }
  R cell(int j) const {
    int group = j < 3 ? 0 : j < 6 ? 1 : j < 10 ? 2 : 3;
    int count = group == 2 ? 4 : 3, slot = j - (group == 3 ? 10 : group * 3);
    auto r = section(group).reduced(3, 0);
    int width = r.getWidth() / count;
    return {r.getX() + slot * width, r.getY() + 22, width, r.getHeight() - 25};
  }
  void resized() override {
    int w = getWidth();
    play.setBounds(9, 6, 80, 26);
    target.setBounds(96, 6, w - 405, 26);
    locate.setBounds(w - 303, 6, 78, 26);
    undo.setBounds(w - 218, 6, 65, 26);
    redo.setBounds(w - 149, 6, 64, 26);
    reset.setBounds(w - 81, 6, 72, 26);
    zoom.setBounds(53, base() - 24, 110, 21);
    scroll.setBounds(220, base() - 24, w - 231, 21);
    for (int j = 0; j < 6; j++)
      flags[j].setBounds(8 + j * (w - 12) / 6, base(), (w - 12) / 6 - 4, 24);
    for (int j = 0; j < 13; j++)
      param[j].setBounds(cell(j).withTrimmedTop(17).reduced(2, 0));
  }
  double fraction(double f) {
    double z = zoom.getValue();
    return (f - scroll.getValue() * (1 - 1 / z)) * z;
  }
  void mouseWheelMove(const MouseEvent &, const MouseWheelDetails &m) override {
    scroll.setValue(scroll.getValue() - (m.deltaX + m.deltaY) * .15);
  }
  void mouseDown(const MouseEvent &e) override {
    marker = -1;
    auto *l = current();
    if (!l || e.y < 85 || e.y >= base() - 25)
      return;
    double at = (e.x - 10.) / (getWidth() - 20);
    for (int k : {6, 7})
      if (std::abs(at - fraction((k == 6 ? l->offset : l->offset + l->length() * l->ratio()) /
                                 l->duration())) < .02) {
        marker = k;
        d.remember();
        adjusting = true;
        break;
      }
  }
  void mouseDrag(const MouseEvent &e) override {
    if (auto *l = current(); l && marker >= 0) {
      double at = (e.x - 10.) / (getWidth() - 20) / zoom.getValue() +
                  scroll.getValue() * (1 - 1 / zoom.getValue());
      param[marker].setValue(l->duration() * (marker == 6 ? at : 1 - at), sendNotificationSync);
    }
  }
  void mouseUp(const MouseEvent &) override {
    if (marker >= 0) {
      marker = -1;
      adjusting = false;
      pull();
    }
  }
  void paint(Graphics &g) override {
    auto *l = current();
    if (!l)
      return;
    int w = getWidth(), y = base(), h = y - 113;
    auto gold = d.skin.accent;
    Suite::Style::finish(g,getLocalBounds().toFloat(),KksTheme::workspace(Colour(0xff191b24)),5);
    g.setFont(d.skin.font(13));
    g.setColour(KksTheme::workspace(Colours::white));
    auto write = [&](String s, int x, int top, int width) {
      g.drawText(s, x, top, width, 18, Justification::centredLeft);
    };
    write(l->name + "    /    " + l->file.getFileName(), 10, 35, w - 20);
    write(l->file.getFullPathName(), 10, 51, w - 20);
    double dur = l->duration(), end = l->offset + l->length() * l->ratio(), t = d.engine.previewSeconds;
    if (t < 0)
      t = d.engine.cursor.load() - l->start;
    write(String(l->rate, 0) + " Hz   /   " + String(bits) + " bit   /   " + String(channels) +
              " ch    •    Source " + String(dur, 3) + " s    •    Clip " + String(l->length(), 3) +
              " s    •    Position " + String(jlimit(0., l->length(), t), 3) + " s",
          10, 68, w - 20);
    write("Zoom", 10, y - 23, 45);
    write("Scroll", 171, y - 23, 48);
    for (int k = 0; k < 4; k++) {
      auto r = section(k);
      g.setColour(KksTheme::workspace(Colour(0xff101219)));
      g.fillRoundedRectangle(r.toFloat(), 5);
      auto top = r.removeFromTop(21);
      g.setColour(gold.withAlpha(.14f));
      g.fillRoundedRectangle(top.toFloat(), 4);
      g.setColour(gold);
      g.setFont(d.skin.font(13, true));
      g.drawText(StringArray{"LEVEL & STEREO", "PLAYBACK", "TRIM & FADES", "MODULATION"}[k],
                 top.reduced(9, 0), Justification::centredLeft);
    }
    g.setColour(KksTheme::workspace(Colours::white));
    g.setFont(d.skin.font(14, true));
    for (int j = 0; j < 13; j++)
      g.drawText(names[j], cell(j).removeFromTop(17), Justification::centred);
    g.setColour(KksTheme::workspace(Colour(0xff0d1016)));
    g.fillRect(10, 87, w - 20, h);
    if (h <= 0 || l->peaks.empty())
      return;
    auto xAt = [&](double v) { return float(10 + fraction(v / dur) * (w - 20)); };
    for (int i = 0; i < w - 20; i++) {
      double u = (i / double(w - 20)) / zoom.getValue() + scroll.getValue() * (1 - 1 / zoom.getValue());
      int n = int(l->peaks.size()), a = int(u * n),
          b = jmin(n, 1 + int((u + 1. / ((w - 20) * zoom.getValue())) * n));
      float peak = 0;
      for (int j = a; j < b; j++)
        peak = jmax(peak, l->peaks[j]);
      g.setColour(u * dur >= l->offset && u * dur <= end ? gold : KksTheme::workspace(Colour(0xff555868)));
      g.drawVerticalLine(10 + i, 87 + h * (.5f - .47f * peak), 88 + h * (.5f + .47f * peak));
    }
    auto line = [&](double v, Colour c) {
      float x = xAt(v);
      if (x >= 9 && x <= w - 9) {
        g.setColour(c);
        g.fillRect(x - 1, 87.f, 2.f, float(h));
      }
    };
    line(l->offset, Colours::aqua);
    line(end, Colours::orange);
    if (t >= 0 && t < l->length())
      line(l->reverse && !l->edit.bypass ? end - t * l->ratio() : l->offset + t * l->ratio(),
           Colours::white);
  }
} audioView{*this};
void placeBeatSample(ValueTree c,Point<int> pt){
  if(song.lanes.size()>=512||audioTarget(pt)!=0)return;
  Lane l;l.file=File(c["path"].toString());
  if(!lib.read(l)){message="Sample unavailable";return;}
  applyBeatSample(c,l);
  auto p=windows[0].body.getLocalPoint(this,pt);
  l.start=snapTime(secondsAt(p.x));l.playlistRow=laneAt(p.y);
  l.name=c["name"].toString();l.bus=c["sourceStrip"].toString().isNotEmpty()?c["sourceStrip"].toString():c["dest"].toString();
  l.clipGain=Decibels::gainToDecibels(float(c.getProperty("volume",1.)), -60.f);
  l.pan=float(c.getProperty("pan",0.));
  remember();song.lanes.push_back(std::move(l));chosen=int(song.lanes.size())-1;
  audioSource=song.lanes.back().rack->id;changed();openView(0);
}
#include "BeatSampleEditor.h"
void showAudio(int i){showPlaylistSample(i);}
Internal instrumentWindow;
struct InstrumentView : Component {
  Desk &d;
  String id;
  AudioView::ClipKnob knobs[16];
  bool adjusting = false;
  int stringsMode=0,held=-1;
  TextButton library{"Map"};
  std::unique_ptr<FileChooser> mapping;
  void stringMenu(){
    int i=d.number(id)-1;if(i<0||d.job||d.recording())return;
    auto cfg=d.song.lanes[i].sound;PopupMenu m;
    m.addSectionHeader(cfg.mapPath.isEmpty()?"Factory recordings":File(cfg.mapPath).getFileName());
    m.addItem(1,"Link WAV region map...");m.addItem(2,"Restore factory recordings",cfg.mapPath.isNotEmpty());
    m.addItem(3,"Velocity thresholds...");
    m.addItem(4,"WAV mapping instructions");m.addItem(5,"Strings, tuning and strum...");m.addItem(6,"Performance and pickups...");m.addItem(7,"Custom tuning and performance presets...");
    m.showMenuAsync(PopupMenu::Options(),[s=SafePointer<InstrumentView>(this),key=id,cfg](int choice){
      if(!s||!choice||s->id!=key)return;
      auto commit=[s,key](Sound x){
        if(!s||s->id!=key||s->d.job||s->d.recording())return;
        int lane=s->d.number(key)-1;if(lane<0)return;
        s->d.releaseKeys();s->d.remember();s->d.song.lanes[lane].sound=x;
        s->d.changed();s->pull();s->d.grabKeyboardFocus();
      };
      if(choice==7){
        cfg.performance.edit((s->stringsMode==4?4:6)+cfg.extra,[cfg,commit](Performance p){auto x=cfg;x.performance=p;commit(x);});
        return;
      }
      if(choice==6){
        bool bass=s->stringsMode==4;
        auto* w=new AlertWindow("Performance","Preferred string yields to playable notes and chords. Slap and pop require mapped samples for each pitch.",MessageBoxIconType::NoIcon);
        StringArray strings{"Auto"};
        for(int i=1;i<=(bass?4+cfg.extra:6+cfg.extra);++i)strings.add("String "+String(i)+(i==1?" (highest)":""));
        w->addComboBox("string",strings,"Preferred string");
        w->getComboBoxComponent("string")->setSelectedItemIndex(cfg.preferred<strings.size()?cfg.preferred:0);
        bool styles[5]{},pickups[17]{};
        if(cfg.custom)for(auto& r:cfg.custom->regions)if(!r.release){styles[r.style]=true;pickups[r.pickup]=true;}
        if(bass||styles[2]||styles[3]||styles[4]){
          w->addComboBox("attack",{"Picked"},"Attack");
          auto* a=w->getComboBoxComponent("attack");
          if(styles[2]||bass)a->addItem(styles[2]?"Finger (model for untagged regions)":"Finger (modeled)",2);
          if(styles[3]||bass)a->addItem(styles[3]?"Slap":"Slap (modeled)",3);
          if(styles[4])a->addItem("Pop",4);
          a->setSelectedId(a->indexOfItemId(cfg.attackStyle)>=0?cfg.attackStyle:1);
        }
        if(std::any_of(pickups+1,pickups+17,[](bool on){return on;})){
          w->addComboBox("pickup",{"Auto"},"Recorded pickup");
          auto* box=w->getComboBoxComponent("pickup");
          for(int n=1;n<=16;n++)if(pickups[n])box->addItem("Pickup "+String(n),n+1);
          box->setSelectedId(pickups[cfg.pickup]?cfg.pickup+1:1);
        }
        w->addButton("Apply",1);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([w,cfg,commit](int ok){
          if(!ok)return;auto x=cfg;
          x.preferred=w->getComboBoxComponent("string")->getSelectedItemIndex();
          auto* a=w->getComboBoxComponent("attack");auto* p=w->getComboBoxComponent("pickup");
          x.attackStyle=a?a->getSelectedId():1;x.pickup=p?p->getSelectedId()-1:0;commit(x);
        }),true);return;
      }
      if(choice==5){
        auto* w=new AlertWindow("Fretboard","Position favors the nearest playable fret. Strum spreads attacks from the lowest or highest string.",MessageBoxIconType::NoIcon);
        bool bass=s->stringsMode==4;
        w->addComboBox("rows",bass?StringArray{"4","5","6"}:StringArray{"6","7","8"},"String count");
        w->getComboBoxComponent("rows")->setSelectedItemIndex(cfg.extra);
        w->addTextEditor("drop",String(cfg.drop),"Lower bottom string by 0–5 semitones");
        w->addTextEditor("pos",String(cfg.position),"Preferred fret 0–17");
        w->addTextEditor("strum",String(cfg.strum),"Strum 0–35 ms per string");
        w->addTextEditor("span",String(cfg.fretSpan),"Max fret spread 1–12 (0 unrestricted, open strings exempt)");
        w->addButton("Apply",1);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([w,cfg,commit](int ok){
          if(!ok)return;auto x=cfg;x.extra=jmax(0,w->getComboBoxComponent("rows")->getSelectedItemIndex());
          x.position=jlimit(0,17,w->getTextEditorContents("pos").getIntValue());
          x.drop=jlimit(0,5,w->getTextEditorContents("drop").getIntValue());
          x.fretSpan=jlimit(0,12,w->getTextEditorContents("span").getIntValue());
          x.strum=jlimit(0,35,w->getTextEditorContents("strum").getIntValue());commit(x);
        }),true);return;
      }
      if(choice==4){AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Crown WAV library",
        "Create regions.txt next to your samples. Each line uses low note | high note | root | low velocity | high velocity | relative WAV path, without spaces around the bars. Example\n35|38|36|1|92|soft/Take1.wav\nRepeat the same range for different takes. Optional columns after WAV path: technique index 1–15, string number from highest, pick 1 down or 2 up, attack 1 pick / 2 finger / 3 slap / 4 pop, pickup 1–16, release flag 1 for note-off, take ID 1–1024. Use 0 for untagged fields. Match attack and release take IDs. Tagged techniques use recorded sound. Keep this folder available to your project.");return;}
      if(choice==2){auto x=cfg;x.mapPath.clear();x.custom.reset();x.attackStyle=1;x.pickup=0;commit(x);return;}
      if(choice==3){
        auto* w=new AlertWindow("Metal Rhythm","Upper velocity limits. Higher velocities use aggressive picking.",MessageBoxIconType::NoIcon);
        w->addComboBox("curve",{"Soft / original","Linear","Hard"},"Velocity response");
        w->getComboBoxComponent("curve")->setSelectedItemIndex(cfg.velocityCurve);
        for(int n=0;n<4;n++)w->addTextEditor(String(n),String(cfg.edges[n]),StringArray{"Tight","Medium","Loose","Open"}[n]);
        w->addButton("Apply",1);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([w,commit,cfg](int ok){
          if(!ok)return;auto x=cfg;x.velocityCurve=w->getComboBoxComponent("curve")->getSelectedItemIndex();for(int n=0;n<4;n++)x.edges[n]=jlimit(n?x.edges[n-1]+1:1,123+n,w->getTextEditorContents(String(n)).getIntValue());
          commit(x);
        }),true);return;
      }
      s->mapping=std::make_unique<FileChooser>("Link WAV regions",File{},"*.txt;*.kkmap");
      s->mapping->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[commit,cfg](const FileChooser& f){
        File map=f.getResult();if(!map.existsAsFile())return;
        auto source=std::make_shared<StringBank>(false,map);
        if(source->regions.empty()||source->missing){AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,"WAV region map","Invalid or missing recordings. Check the map, file paths and library size. The current sound was kept.");return;}
        auto x=cfg;x.mapPath=map.getFullPathName();x.custom=source;commit(x);
      });
    });
  }
  TextButton amp{"KKG Amp"},pair{"L / R"};
  void pairDialog(){
    int i=d.number(id)-1;if(i<0||d.recording()||d.job)return;
    auto cfg=d.song.lanes[i].sound;
    auto* w=new AlertWindow("Double-Tracked Guitar","Separate performances. Pan ranges from -100 to 100.",MessageBoxIconType::NoIcon);
    w->addTextEditor("l",String(cfg.panL),"Left pan");w->addTextEditor("r",String(cfg.panR),"Right pan");
    w->addTextEditor("a",String(cfg.levelL),"Left dB");w->addTextEditor("b",String(cfg.levelR),"Right dB");
    w->addTextEditor("time",String(cfg.lag),"Right delay 0–30 ms");
    w->addComboBox("style",{"Follow left","Direct DI","Glass clean","Valve crunch","Heavy drive","Bass grit"},"Right tone");
    w->addComboBox("pick",{"Follow left","Alternate","Down","Up"},"Right pick");
    w->getComboBoxComponent("style")->setSelectedId(cfg.rightTone+2);
    w->getComboBoxComponent("pick")->setSelectedId(cfg.rightPick+2);
    w->addButton("Apply",1);w->addButton("Cancel",0);
    w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<InstrumentView>(this),w,key=id](int ok){
      if(!s||!ok||s->id!=key)return;auto& desk=s->d;int ix=desk.number(key)-1;if(ix<0||desk.job||desk.recording())return;
      auto input=[w](String name,int lo,int hi){return jlimit(lo,hi,w->getTextEditorContents(name).getIntValue());};
      desk.remember();auto& cfg=desk.song.lanes[ix].sound;
      cfg.panL=input("l",-100,100);cfg.panR=input("r",-100,100);cfg.levelL=input("a",-60,12);cfg.levelR=input("b",-60,12);
      cfg.lag=input("time",0,30);cfg.rightTone=w->getComboBoxComponent("style")->getSelectedId()-2;cfg.rightPick=w->getComboBoxComponent("pick")->getSelectedId()-2;
      desk.changed();desk.grabKeyboardFocus();
    }),true);
  }
  ComboBox tone,technique;
  TextButton rhythm{"Metal Rhythm"},direction{"Alternate"};
  Performance tuning;int nStrings=6,lower=0;
  CrownStage stage;
  int neck()const{return stringsMode?34+stage.artHeight()+44:0;}
  int controlHeight()const{return stringsMode?stage.space/2:getHeight()/2;}
  void stopNote(){stage.stop();}
  void visibilityChanged()override{if(!isShowing())stopNote();}
  bool aim(){
    auto c=d.beat.channels().getChildWithProperty("instrument",id);if(!c.isValid())return false;
    d.beat.selected=d.beat.channels().indexOf(c);d.syncRoll();return true;
  }
  InstrumentView(Desk &parent) : d(parent) {
    addChildComponent(stage);
    stage.timeline=[this](bool place){
      if(!aim()||d.recording()||d.job)return;
      if(place)d.place(d.beat.pattern);else d.openView(3);
    };
    stage.change=[this](int rows,Performance p){
      int i=d.number(id)-1;if(i<0||d.job||d.recording())return;
      d.releaseKeys();d.remember();auto& cfg=d.song.lanes[i].sound;
      cfg.extra=rows-(stringsMode==4?4:6);cfg.drop=0;cfg.performance=p;
      if(cfg.preferred>rows)cfg.preferred=0;
      d.changed();pull();d.grabKeyboardFocus();
    };
    stage.trigger=[this](int key,int row,bool on){
      if(!on){d.releaseNote(key);return;}
      if(!aim())return;
      {const ScopedLock guard(d.engine.devices.getAudioCallbackLock());int j=d.engine.graph.index(id);
        if(j>=0)if(auto& player=d.engine.graph.channels[j]->player)if(auto& neck=player->strings){
          neck->hint=row;neck->hintNote=key;
        }
      }
      d.pressNote(key);
    };
    stage.read=[this](std::array<int,8>& active){
      const ScopedLock guard(d.engine.devices.getAudioCallbackLock());int j=d.engine.graph.index(id);
      if(j>=0)if(auto& player=d.engine.graph.channels[j]->player)if(auto& neck=player->strings)
        for(auto& v:neck->voices)if(v.region&&!v.released&&v.age>=0&&isPositiveAndBelow(v.row,nStrings))active[v.row]=Luthier::light(*neck,v);
    };
    addChildComponent(library);library.onClick=[this]{stringMenu();};
    library.setTooltip("Velocity zones and linked user WAV recordings");
    addChildComponent(amp);addChildComponent(pair);pair.onClick=[this]{pairDialog();};
    amp.setTooltip("Open KingKGuitar on this instrument. Use Direct DI for an uncolored input.");
    amp.onClick=[this]{
      int ix=d.number(id)-1;if(ix<0||d.job||d.recording())return;
      d.targetInstrument(id);
      String processor=stringsMode==4?"KingKBass":"KingKGuitar";
      for(auto f:d.song.lanes[ix].rack->slots)if(f->desc.name==processor){d.openEditor(f);return;}
      d.remember();d.chosen=d.bound=ix;d.sync();d.insertFx(description(standard(processor)));
    };
    addChildComponent(tone);addChildComponent(technique);
    tone.addItemList({"Direct DI","Glass clean","Valve crunch","Heavy drive","Bass grit"},1);
    technique.addItemList({"Auto velocity","Tight mute","Medium mute","Loose mute","Open","Aggressive","Dead note","Soft pick","Tremolo","Slide in","Hammer-on","Pull-off","Vibrato","Harmonic","Downstroke","Upstroke","Gallop","Chug","Scrape","Fret noise"},1);
    tone.setTooltip("Instrument tone. Choose Direct DI to feed a KingKGuitar insert.");
    technique.setTooltip("Default articulation. Individual Piano Roll techniques and keyswitches override it.");
    tone.onChange=technique.onChange=[this]{
      int i=d.number(id)-1;if(i<0||d.job||d.recording())return;
      d.remember();auto& cfg=d.song.lanes[i].sound;
      cfg.tone=tone.getSelectedId()-1;cfg.technique=technique.getSelectedId()-1;
      d.changed();d.grabKeyboardFocus();pull();
    };
    addChildComponent(rhythm);addChildComponent(direction);
    rhythm.onClick=[this]{int i=d.number(id)-1;if(i<0)return;d.remember();auto& cfg=d.song.lanes[i].sound;cfg.metal=!cfg.metal;d.changed();pull();};
    direction.onClick=[this]{int i=d.number(id)-1;if(i<0)return;d.remember();auto& cfg=d.song.lanes[i].sound;cfg.pickMode=(cfg.pickMode+1)%(stringsMode==4?5:4);d.changed();pull();};
    for (int i = 0; i < 16; i++) {
      auto &k = knobs[i];
      auto s = Sound::spec[i];
      addAndMakeVisible(k);
      k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      k.setRange(s.lo, s.hi, s.step);
      if (i == 8 || i == 9 || i == 2 || i == 5)
        k.setSkewFactor(.4);
      k.setTextBoxStyle(Slider::TextBoxBelow, false, 79, 21);
      k.parameter(s.name,s.unit);k.setTextValueSuffix(s.unit);
      k.setDoubleClickReturnValue(true, Sound{}.v[i]);
      k.onDragStart = [this] {
        d.remember();
        adjusting = true;
      };
      k.onDragEnd = [this] { adjusting = false; };
      k.onValueChange = [this, i] {
        int ix = d.number(id) - 1;
        if (ix < 0 || d.recording() || d.job)
          return;
        if (!adjusting)
          d.remember();
        auto &cfg = d.song.lanes[ix].sound;
        cfg.v[i] = knobs[i].getValue();
        d.dirty = true;
        const ScopedLock guard(d.engine.devices.getAudioCallbackLock());
        int pos = d.engine.graph.index(id);
        if (pos >= 0)
          if (auto &player = d.engine.graph.channels[pos]->player)
            player->sound = cfg;
      };
    }
  }
  void pull() {
    int ix = d.number(id) - 1;
    if (ix < 0 || !d.song.lanes[ix].sound.valid()) {
      d.instrumentWindow.hide();
      return;
    }
    auto &l = d.song.lanes[ix];
    int program=patches[l.sound.id].program;
    stringsMode=program<=-3?-program:0;
    nStrings=stringsMode==4?4+l.sound.extra:6+l.sound.extra;lower=l.sound.drop;tuning=l.sound.performance;
    stage.setVisible(stringsMode!=0);
    if(stringsMode){stage.accent=d.skin.accent;stage.sync(stringsMode==4,nStrings,lower,tuning);}
    library.setVisible(stringsMode!=0);
    library.setButtonText(l.sound.custom&&(l.sound.custom->missing||l.sound.custom->regions.empty())?"Relink":"Map");
    amp.setButtonText(stringsMode==4?"KKB Cab":"KKG Amp");
    amp.setTooltip(stringsMode==4?"Open KingKBass amp and cabinet":"Open KingKGuitar amp and cabinet");
    tone.setTooltip(stringsMode==4?"Choose Direct DI to feed KingKBass":"Choose Direct DI to feed KingKGuitar");
    amp.setVisible(stringsMode!=0);pair.setVisible(stringsMode==5);
    tone.setVisible(stringsMode!=0);technique.setVisible(stringsMode!=0);
    tone.setSelectedId(l.sound.tone+1,dontSendNotification);technique.setSelectedId(l.sound.technique+1,dontSendNotification);
    rhythm.setVisible(stringsMode!=0);direction.setVisible(stringsMode!=0);
    rhythm.setToggleState(l.sound.metal,dontSendNotification);
    direction.setButtonText(l.sound.pickMode==1?"Down":l.sound.pickMode==2?"Up":l.sound.pickMode==3?"Economy":l.sound.pickMode==4?"Slap":"Alternate");
    direction.setTooltip("Economy follows string crossings, alternates fast repeats and resets after half a beat. Untagged directions are modeled.");
    rhythm.setTooltip("Edit velocity thresholds in Map. Per-note techniques take priority.");
    resized();repaint();
    d.instrumentWindow.title = "Instrument    /    " + l.name;
    if (!adjusting)
      for (int i = 0; i < 16; i++)
        knobs[i].setValue(l.sound.v[i], dontSendNotification);
  }
  void resized() override {
    amp.setBounds(532,3,78,25);pair.setBounds(614,3,40,25);library.setBounds(658,3,50,25);
    tone.setBounds(242,3,133,25);technique.setBounds(381,3,145,25);
    rhythm.setBounds(8,3,118,25);direction.setBounds(134,3,102,25);
    stage.space=jlimit(146,196,getHeight()*28/100);
    stage.setBounds(0,31,getWidth(),jmax(1,getHeight()-31));
    int h=controlHeight();
    for(int i=0;i<16;i++){
      int caption=stringsMode?18:24;
      knobs[i].getProperties().set("crownStage",stringsMode!=0);
      knobs[i].setBounds(i%8*getWidth()/8+2,neck()+i/8*h+caption,getWidth()/8-4,h-caption-2);
      knobs[i].setVisible(!stringsMode||i!=13);
    }
  }
  void paint(Graphics &g) override {
    g.fillAll(KksTheme::workspace(Colour(0xff191a20)));
    g.setColour(d.skin.accent);
    if(stringsMode){
      if(getWidth()>790)g.drawText(stringsMode==4?"CROWN BASS":stringsMode==5?"DOUBLE":"CROWN GUITAR",712,3,getWidth()-716,25,Justification::centredLeft);
    }
    int h=controlHeight();
    g.drawHorizontalLine(neck()+h,5,float(getWidth()-5));
    if(stringsMode)g.setFont(d.skin.font(14.f).withExtraKerningFactor(.03f));
    for(int i=0;i<16;i++)if(!stringsMode||i!=13)
      g.drawText(Sound::spec[i].name,i%8*getWidth()/8,neck()+i/8*h,getWidth()/8,
                 stringsMode?19:25, Justification::centred);
  }
} instrument{*this};
void showInstrument(int i) {
  auto &w = instrumentWindow;
  bool firstOpen=!w.getParentComponent();
  if (firstOpen) {
    workspace.addChildComponent(w);
    w.id = 5;
    w.audioClip = true;
    wire(w);
    w.normal = {22, 32, 786, 308};
    w.body.addAndMakeVisible(instrument);
  }
  instrument.id = song.lanes[i].rack->id;
  instrument.pull();
  if(firstOpen){
    if(instrument.stringsMode)w.normal.setSize(934,572);
    w.normal.setSize(roundToInt(w.normal.getWidth()*2./3),roundToInt(w.normal.getHeight()*2./3));
  }
  w.show();
}
void auditionPatch(int index) {
  Sound config;
  config.id = index;
  Player voice(config);
  if(voice.strings&&voice.strings->bank.regions.empty()){message="Missing Crown Strings library";return;}
  if (!voice.strings&&!voice.synth.fontSamples) {
    message = "Missing FluidR3_GM.sf2";
    return;
  }
  Lane sample;
  sample.rate = 48000;
  auto buffer = std::make_shared<Buffer>(2, 72000);
  buffer->clear();
  MidiBuffer events;
  int key = patches[index].program==-4?35:index >= 23 && index <= 25 ? 36 : 60;
  events.addEvent(MidiMessage::noteOn(1, key, uint8(105)), 0);
  events.addEvent(MidiMessage::noteOff(1, key), 42000);
  voice.process(*buffer, events, 72000, 48000);
  sample.data = buffer;
  engine.hear(sample);
  message = patches[index].name;
}
void addFactory(int index, bool replace = false, std::shared_ptr<tsf> font={}, String path={}, int preset=0) {
  String instrumentName=font?String::fromUTF8(tsf_get_presetname(font.get(),preset)):String(patches[index].name);
  if(patches[index].program<=-3&&StringBank::get(patches[index].program==-4).regions.empty()){message="Missing Crown Strings library";return;}
  if (!font && patches[index].program >= 0 && !soundBank()) {
    message = "Missing FluidR3_GM.sf2";
    return;
  }
  bind();
  auto c = beat.active();
  int ix = replace ? number(c["instrument"].toString()) - 1 : -1;
  if (ix >= 0 && song.lanes[ix].rack->split) {
    message = "Unlink multiple outputs first";
    return;
  }
  releaseKeys();
  remember();
  engine.hear(Lane{});
  if (!replace || !c.isValid()) {
    c = ValueTree("Channel");
    beat.channels().addChild(c, -1, nullptr);
    beat.selected = beat.channels().getNumChildren() - 1;
  }
  if (ix < 0) {
    ensureStrips(64);ix=int(song.lanes.size());if(ix>=512){message="Mixer full";return;}
    song.lanes.emplace_back();song.lanes[ix].hiddenInstrument=true;
    song.lanes[ix].bus=c["dest"].toString();c.setProperty("output",song.lanes[ix].bus,nullptr);
    c.removeProperty("dest",nullptr);
  } else {
    chosen = ix;
    closeEditors();
    forkRack();
    auto &slots = lane().rack->slots;
    if (!slots.empty() && slots.front()->desc.isInstrument)
      slots.erase(slots.begin());
  }
  auto &l = song.lanes[ix];
  bool autoName=l.autoLabel==l.name||genericStrip(ix);
  l.kind = "instrument";
  if(autoName)l.autoLabel=l.name=instrumentName;
  l.sound = {};
  l.sound.sfPath=path;l.sound.external=font;l.sound.sfPreset=preset;
  l.sound.id = index;l.sound.metal=patches[index].program!=-4;
  c.removeProperty("path", nullptr);
  c.removeProperty("layer", nullptr);
  c.setProperty("instrument", l.rack->id, nullptr);
  c.setProperty("name", instrumentName, nullptr);
  if(l.hiddenInstrument){chosen=bound=ix;masterSelected=true;}
  else {chosen=bound=ix;masterSelected=false;}
  beat.row0 = jmax(0, beat.selected - beat.rows() + 1);
  sync();
  changed();
  openView(2);
  if(patches[index].program<=-3){roll.low=patches[index].program==-4?24:35;syncRoll();showInstrument(ix);if(isShowing())grabKeyboardFocus();}
  libraryUsed(nativeKey(index));
  message = "Ready    /    " + l.name;
}
bool masterSelected = false;
struct EQView : Component, private Timer {
  Desk &d;
  int band = 1;
  bool dragging = false,console=false;
  TextButton off{"EQ"}, reset{"Reset"}, select[3], enable[3];
  ValueControl values[3],rotary[3][3];
  std::array<float, 96> spectrum{};
  unsigned previous = 0;
  double rate = 48000;
  bool master() const { return d.masterSelected || !d.projectLoaded(); }
  const ChannelEQ& displayEq(){
    if(d.mixerPreview&&d.mixerPreview->lanes.size()==d.song.lanes.size())
      return master()?d.mixerPreview->eq:d.mixerPreview->lanes[d.chosen].eq;
    return settings();
  }
  ChannelEQ &settings() { return master() ? d.song.eq : d.lane().eq; }
  void send() {
    d.dirty = true;++d.projectRevision;d.song.suite.engineerApproved=false;
    auto &e = d.engine;
    const ScopedLock lock(e.devices.getAudioCallbackLock());
    if (master())
      e.graph.masterEQ = settings();
    else if (d.chosen < int(e.graph.channels.size()))
      e.graph.channels[d.chosen]->lane.eq = settings();
  }
  void sync() {
    auto &eq = displayEq();
    off.setButtonText(eq.bypass ? "EQ OFF" : "EQ ON");
    d.toggle(off, !eq.bypass);
    for (int i = 0; i < 3; i++) {
      d.toggle(select[i], band == i);
      d.toggle(enable[i], !eq.bands[i].bypass);
      enable[i].setButtonText(eq.bands[i].bypass ? "Off" : "On");
    }
    auto b = eq.bands[band];
    values[0].setValue(b.hz, dontSendNotification);
    values[1].setValue(b.db, dontSendNotification);
    values[2].setValue(b.q, dontSendNotification);
    for(int i=0;i<3;++i){
      auto& q=eq.bands[i];
      rotary[i][0].setValue(q.hz,dontSendNotification);
      rotary[i][1].setValue(q.db,dontSendNotification);
      rotary[i][2].setValue(q.q,dontSendNotification);
      rotary[i][0].setDoubleClickReturnValue(true,ChannelEQ{}.bands[i].hz);
    }
    values[0].setDoubleClickReturnValue(true, ChannelEQ{}.bands[band].hz);
    repaint();
  }
  EQView(Desk &desk) : d(desk),console(desk.expandedMixer()) {
    addAndMakeVisible(off);
    addAndMakeVisible(reset);
    off.onClick = [this] {
      d.remember();
      settings().bypass = !settings().bypass;
      send();
      sync();
    };
    reset.onClick = [this] {
      d.remember();
      settings() = {};
      send();
      sync();
    };
    for (int i = 0; i < 3; i++) {
      addAndMakeVisible(select[i]);
      addAndMakeVisible(enable[i]);
      select[i].setButtonText(StringArray{"Low", "Mid", "High"}[i]);
      select[i].onClick = [this, i] {
        band = i;
        sync();
      };
      enable[i].onClick = [this, i] {
        d.remember();
        auto &b = settings().bands[i];
        b.bypass = !b.bypass;
        send();
        sync();
      };
      auto &s = values[i];
      addAndMakeVisible(s);
      s.setSliderStyle(Slider::LinearHorizontal);
      s.setRange(i == 0   ? 20
                 : i == 1 ? -18
                          : .15,
                 i == 0   ? 20000
                 : i == 1 ? 18
                          : 12,
                 i == 0   ? 1
                 : i == 1 ? .1
                          : .01);
      s.setTextBoxStyle(Slider::TextBoxAbove, false, 86, 21);
      s.parameter(StringArray{"Frequency","EQ gain","Bandwidth"}[i],StringArray{" Hz"," dB"," Q"}[i]);s.setTextValueSuffix(s.unit);
      s.setDoubleClickReturnValue(true, i == 2 ? 1 : 0);
      if (i != 1)
        s.setSkewFactorFromMidPoint(i ? 1 : 1000);
      s.onDragStart = [this] { d.remember(); };
      s.onValueChange = [this, i] {
        auto &b = settings().bands[band];
        if (!values[i].isMouseButtonDown())
          d.remember();
        (i == 0 ? b.hz : i == 1 ? b.db : b.q) = values[i].getValue();
        send();
        repaint();
      };
    }
    for(int b=0;b<3;++b){
      select[b].setVisible(!console);
      for(int i=0;i<3;++i){
        auto& s=rotary[b][i];
        if(!console)continue;
        addAndMakeVisible(s);
        s.parameter(StringArray{"Frequency","Gain","Q"}[i],StringArray{" Hz"," dB"," Q"}[i]);
        s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        s.setRange(i==0?20:i==1?-18:.15,i==0?20000:i==1?18:12,i==0?1:i==1?.1:.01);
        if(i!=1)s.setSkewFactorFromMidPoint(i?1:1000);
        s.setTextBoxStyle(Slider::TextBoxBelow,false,78,15);
        s.setTextValueSuffix(s.unit);
        s.setDoubleClickReturnValue(true,i==0?ChannelEQ{}.bands[b].hz:i==1?0:1);
        s.onDragStart=[this]{d.remember();};
        s.onValueChange=[this,b,i]{
          auto& q=settings().bands[b];
          if(!rotary[b][i].isMouseButtonDown())d.remember();
          (i==0?q.hz:i==1?q.db:q.q)=rotary[b][i].getValue();
          send();repaint();
        };
      }
    }
    for(auto& s:values)s.setVisible(!console);
    sync();
    startTimerHz(20);
  }
  Rectangle<int> graphArea()const{
    int h=getHeight(),w=getWidth();
    if(!console)return {0,25,w,jmax(12,h-94)};
    int graphH=jmax(48,h-3*76-32);
    return {4,27,jmax(1,w-8),graphH};
  }
  int groupTop()const{return graphArea().getBottom()+4;}
  void resized() override {
    int w = getWidth() / 3, h = getHeight();
    off.setBounds(1, 0, 68, 23);
    reset.setBounds(getWidth() - 58, 0, 57, 23);
    if(console){
      int top=groupTop(),rh=jmax(1,(h-top)/3);
      for(int b=0;b<3;++b){
        int y=top+b*rh;
        enable[b].setBounds(getWidth()-40,y,36,18);
        for(int i=0;i<3;++i){
          int x=4+i*(getWidth()-8)/3, right=4+(i+1)*(getWidth()-8)/3;
          rotary[b][i].setBounds(x,y+30,right-x-2,jmax(1,rh-31));
        }
      }
      return;
    }
    for (int i = 0; i < 3; i++) {
      select[i].setBounds(w * i, h - 66, w - 36, 23);
      enable[i].setBounds(w * i + w - 35, h - 66, 33, 23);
      values[i].setBounds(w * i, h - 42, w - 2, 42);
    }
  }
  void timerCallback() override {
    if (!isShowing() || d.job)
      return;
    std::array<float, 2048> samples;
    unsigned head;
    {
      auto &e = d.engine;
      const ScopedLock lock(e.devices.getAudioCallbackLock());
      rate = e.sr;
      if (!master() && d.chosen >= int(e.graph.channels.size()))
        return;
      auto &f = master() ? e.graph.outputEQ : e.graph.channels[d.chosen]->filter;
      head = f.head;
      if (head != previous)
        samples = f.history;
    }
    for (auto &v : spectrum)
      v *= .86f;
    if (head != previous && rate > 0) {
      previous = head;
      for (int i = 0; i < 96; i++) {
        double hz = 20 * std::pow(1000., i / 95.), a = 2 * std::cos(6.283185307 * hz / rate), x = 0,
               y = 0;
        for (int j = 0; j < 2048; j++) {
          double u = (j - 1024) / 1024.;
          double z = samples[(head + j) % 2048] * (1 - std::abs(u)) + a * x - y;
          y = x;
          x = z;
        }
        double power = jmax(1.e-15, (x * x + y * y - a * x * y) / 262144.);
        spectrum[i] = jmax(spectrum[i], float(jlimit(0., 1., 1 + std::log10(power) / 8)));
      }
    }
    repaint();
  }
  float px(double hz) {
    auto r=graphArea();
    return r.getX()+9+float(std::log10(jmax(20.,hz)/20)/3)*(r.getWidth()-18);
  }
  float py(double db) {
    auto r=graphArea();
    return r.getY()+6+float((18-db)/36)*jmax(1,r.getHeight()-12);
  }
  void paint(Graphics &g) override {
    auto &eq=displayEq();
    auto accent=d.skin.accent;
    int w=getWidth(),h=getHeight();
    auto r=graphArea();
    g.fillAll(KksTheme::workspace(Colour(0xff11141c)));
    g.setFont(d.skin.font(14,true));
    g.setColour(KksTheme::workspace(Colours::white));
    g.drawText(master()?String("MASTER"):d.lane().name,71,0,jmax(1,w-132),23,Justification::centred);
    g.setColour(KksTheme::workspace(Colour(0xff171d27)));
    g.fillRect(r);
    {
      Graphics::ScopedSaveState clip(g);
      g.reduceClipRegion(r);
      for(int i=0;i<96;++i){
        g.setColour(accent.withAlpha(.22f));
        float x=px(20*std::pow(1000.,i/95.)),height=(r.getHeight()-12)*spectrum[i];
        g.fillRect(x,float(r.getBottom()-6)-height,3.f,height);
      }
      g.setColour(KksTheme::workspace(Colour(0xff454753)));
      for(int f:{100,1000,10000})g.drawVerticalLine(int(px(f)),float(r.getY()),float(r.getBottom()));
      g.drawHorizontalLine(int(py(0)),float(r.getX()),float(r.getRight()));
      StripFilter::Peak filters[3];
      for(int i=0;i<3;++i)filters[i].tune(eq.bands[i],rate);
      Path path;
      for(int x=0;x<=jmax(1,r.getWidth()-18);x+=2){
        double omega=6.283185307*20*std::pow(1000.,double(x)/jmax(1,r.getWidth()-18))/rate,db=0;
        for(int i=0;i<3;++i)if(!eq.bypass&&!eq.bands[i].bypass)db+=filters[i].gain(omega);
        float xx=float(r.getX()+9+x),yy=py(jlimit(-18.,18.,db));
        if(x)path.lineTo(xx,yy);else path.startNewSubPath(xx,yy);
      }
      g.setColour(accent);g.strokePath(path,PathStrokeType(2));
      for(int i=0;i<3;++i){
        auto b=eq.bands[i];
        g.setColour(eq.bypass||b.bypass?Colours::grey:i==band?Colours::white:accent);
        g.fillEllipse(px(b.hz)-6,py(b.db)-6,12,12);
      }
    }
    if(console){
      int top=groupTop(),rh=jmax(1,(h-top)/3);
      for(int b=0;b<3;++b){
        int y=top+b*rh;
        g.setColour(KksTheme::workspace(Colour(0xff262e3a)));
        g.fillRoundedRectangle(3.f,float(y),float(w-6),float(rh-2),4.f);
        g.setColour(accent);g.setFont(d.skin.font(14,true));
        g.drawText(StringArray{"Low","Mid","High"}[b],8,y,w-52,18,Justification::centredLeft);
        g.setColour(KksTheme::workspace(Colours::white));g.setFont(d.skin.font(11));
        for(int i=0;i<3;++i)
          g.drawText(StringArray{"Frequency","Gain","Q"}[i],4+i*(w-8)/3,y+18,(w-8)/3,12,Justification::centred);
      }
    }
  }
  void mouseDown(const MouseEvent &e) override {
    dragging = false;
    for (int i = 0; i < 3; i++) {
      auto b = settings().bands[i];
      if (std::hypot(px(b.hz) - e.x, py(b.db) - e.y) < 11) {
        band = i;
        dragging = true;
        d.remember();
        sync();
        return;
      }
    }
  }
  void mouseDrag(const MouseEvent &e) override {
    if (!dragging)
      return;
    auto &b = settings().bands[band];
    b.hz = std::round(20 * std::pow(1000., jlimit(0., 1., (e.x - graphArea().getX() - 9.) / jmax(1,graphArea().getWidth()-18))));
    b.db = jlimit(-18.,18.,18.-36.*(e.y-graphArea().getY()-6)/jmax(1,graphArea().getHeight()-12));
    send();
    sync();
  }
};
void buildPanel(int page,bool pianoPage=false) {
  if (settings || job)
    return;

  // The Piano Roll toolbar is drawn by this panel above the note-grid component.
  // Reserve its first 84 logical pixels before positioning the existing controls.
  auto pianoToolbar = [&](int& x,int& w){
    if(page!=2||!pianoPage)return;
    if(x<0){x=0;w=80;return;}
    double scale=double(jmax(1,W()-88))/(W()>=824?774:551);
    int right=84+roundToInt((x+w)*scale);
    x=84+roundToInt(x*scale);w=jmax(1,right-x);
  };
  auto key = [&](String title, int x, int y, int w, std::function<void()> fn, bool on = false) {
    pianoToolbar(x,w);
    const bool panelControl=page==1&&y>=155&&x>=x1-282;
    int h=panelControl&&y>=158&&y<382?23:26;
    if(panelControl){auto r=mixerPanelRect({x,y,w,h},x1,visible,strip);x=r.getX();y=r.getY();w=r.getWidth();h=r.getHeight();}
    auto b = new Secondary(title);
    controls.add(b);
    btn(*b, {x, y, w, h}, title, fn);
    toggle(*b, on);
    if (page == 1 && y >= 192 && !panelControl) {
      b->setComponentID("strip");
      if (title.length() == 1)
        b->setTooltip(title == "M" ? "Mute" : title == "S" ? "Solo" : "Arm for recording");
    }
    return b;
  };
  auto slide = [&](int x, int y, int w, double a, double b, double value, String unit,
                   std::function<void(float)> fn) {
    pianoToolbar(x,w);
    auto p = new ValueControl();
    p->parameter(unit==" vel"?"Velocity":unit==" len"?"Length":unit==" sw"?"Swing":"Send",unit==" sw"?" %":unit==" len"?" steps":unit);
    controls.add(p);
    addAndMakeVisible(p);
    auto bounds=R(x,y,w,31);
    if(page==1&&y>=155&&x>=x1-282)bounds=mixerPanelRect(bounds,x1,visible,strip);
    p->setBounds(bounds);
    p->setRange(a,b,unit==" vel"||unit==" len"?1.:.1);
    if(page==2 && w<120)
      p->setTextBoxStyle(Slider::TextBoxBelow, false, jmin(64,w), 14);
    else
      p->setTextBoxStyle(Slider::TextBoxRight, false, 61, 25);
    p->setTextValueSuffix(unit);
    p->setValue(value, dontSendNotification);
    p->onDragStart = [this] { remember(); };
    p->onValueChange = [this, p, fn] {
      if(!p->isMouseButtonDown())remember();
      fn(float(p->getValue()));
      changed();
    };
  };
  if (page == 2) {
    if(!pianoPage){
      int width=jmin(824,W());
      beat.setBounds(0,119,W(),jmax(90,windows[2].body.getHeight()-119));beat.setProjectView(projectAudioMode);
      patName.setText(beat.pattern["name"].toString(),dontSendNotification);
      const int nominal[]={110,70,86,104,82,80,88,56};
      int x=0,total=0;for(int v:nominal)total+=v;
      auto span=[&](int i){int left=x;x+=nominal[i];return Rectangle<int>(roundToInt(double(left)*width/total),126,roundToInt(double(x)*width/total)-roundToInt(double(left)*width/total)-3,28);};
      auto placeKey=[&](String title,Rectangle<int> r,std::function<void()> fn,bool on=false){return key(title,r.getX(),r.getY(),r.getWidth(),fn,on);};
      placeKey((projectAudioMode?String("Project Audio"):beat.pattern["name"].toString())+"  ▾",span(0),[this]{PopupMenu m;m.addItem(1,"New");m.addItem(2,"Duplicate");patternItems(m,3);})->patternWheel=[this](int d){cyclePattern(d);};
      auto inst=span(1);auto tools=span(2);auto sample=span(3);auto vel=span(4);auto len=span(5);auto sw=span(6);auto snap=span(7);
      if(projectAudioMode)return;
      placeKey("+ Inst",inst,[this]{rackMenu();});
      placeKey("Tools  >",tools,[this]{
        PopupMenu m,steps,filter; m.addItem(1,"Piano Roll");m.addItem(2,"Place Pattern");m.addItem(3,"Export MIDI");
        m.addItem(45,"Play pattern");
        for(int n=0;n<5;++n)filter.addItem(40+n,StringArray{"All channels","Samples","Instruments","Muted","Soloed"}[n],true,beat.channelFilter==n);
        m.addSubMenu("Filter channels",filter);
        for(int n:{8,16,32,64,128,256})steps.addItem(n,String(n),true,n==beat.steps());
        m.addSubMenu("Pattern length",steps);
        menu(m,[this](int n){
          if(n>=40&&n<45){beat.channelFilter=n-40;beat.row0=0;beat.repaint();refreshPage();return;}
          if(n==45){if(!engine.playing){setMode(true);playNow();}return;}
          if(n==1){syncRoll();openView(3);}else if(n==2)beat.place.triggerClick();else if(n==3)beat.midi.triggerClick();
          else if(n>=8){beat.pattern.setProperty("steps",n,nullptr);beat.first=0;
            for(auto& t:song.lanes)if(t.trim>0&&t.pattern==beat.pattern["id"].toString())t.trim=n*15./song.bpm;
            changed();}
        });
      });
      placeKey("Add Sample",sample,[this]{beat.add.triggerClick();});
      slide(vel.getX(),126,vel.getWidth(),1,127,beat.velocity," vel",[this](float v){beat.velocity=int(v);});
      slide(len.getX(),126,len.getWidth(),1,16,beat.length*4," len",[this](float v){beat.length=int(v)*.25;});
      slide(sw.getX(),126,sw.getWidth(),0,100,double(beat.pattern["swing"])," sw",[this](float v){beat.pattern.setProperty("swing",v,&bank.undo);});
      placeKey("Snap",snap,[this]{PopupMenu m;for(int j=0;j<7;++j)m.addItem(j+1,snapNames()[j],true,beat.snapChoice==j);
        menu(m,[this](int n){beat.chooseSnap(n-1);refreshPage();});},beat.snap);
      return;
    }
    beat.setBounds(0,160,824,507);
    beat.setProjectView(projectAudioMode);
    patName.setText(beat.pattern["name"].toString(), dontSendNotification);
    if(pianoPage)key("Tools  >",-1,126,80,[this]{roll.showTools();});
    key((projectAudioMode?String("Project Audio"):beat.pattern["name"].toString())+"  "+String::charToString(0x25be), L(), 126, 94, [this] {
      PopupMenu m;
      m.addItem(1, "New");
      m.addItem(2, "Duplicate");
      patternItems(m,3);
    })->patternWheel=[this](int d){cyclePattern(d);};
    if(projectAudioMode)return;
    key("+ Inst", L() + 98, 126, 66, [this] { rackMenu(); });
    if (W() >= 824) {
      slide(L() + 258, 124, 109, 1, 127, beat.velocity, " vel",
            [this](float v) { beat.velocity = int(v); });
      slide(L() + 371, 124, 108, 1, 16, beat.length * 4, " len",
            [this](float v) { beat.length = int(v) * .25; });
    }
    slide(L() + (W() >= 824 ? 483 : 258), 124, 113, 0, 100, double(beat.pattern["swing"]), " sw",
          [this](float v) { beat.pattern.setProperty("swing", v, &bank.undo); });
    key(
        "Snap", L() + (W() >= 824 ? 600 : 376), 126, 55,
        [this] {
          PopupMenu m;
          for(int j=0;j<7;++j)m.addItem(10+j,snapNames()[j],true,beat.snapChoice==j&&beat.snap==(j!=0));
          m.addItem(2, "Quantize channel to selected grid",beat.snap);
          menu(m, [this](int n) {
            if(n>=10&&n<17){beat.chooseSnap(n-10);refreshPage();return;}
            if(n==2) {
              double step=snapBeats(beat.snapChoice,4.*song.numerator/song.denominator);
              if(step<=0)return;
              bank.undo.beginNewTransaction();
              for (auto note : beat.active())
                note.setProperty(
                    "beat",
                    jlimit(0., jmax(0.,beat.steps()*.25-.0001), std::round(double(note["beat"])/step)*step),
                    &bank.undo);
              changed();
              beat.repaint();
            }
          });
        },
        beat.snap);
    if(pianoPage)key("Export MIDI",W()>=824?661:438,126,113,[this]{roll.midi.triggerClick();});
    return;
  }
  if (page == 0) {
    key("Tools  >",L()+8,158,135,[this]{playlistEngineeringMenu();});
    key("Region", L() + 525, 126, 78, [this] {
      PopupMenu m;
      int i = 0;
      for (auto t : {"Loop in here", "Loop out here", "Clear loop range", "Add marker", "Clear markers",
                     "Gain ramp to -12 dB", "Gain ramp to +3 dB", "Clear gain ramp"})
        m.addItem(++i, t);
      menu(m, [this](int n) {
        remember();
        if (n == 1)
          song.inPoint = engine.cursor;
        if (n == 2) {
          song.outPoint = engine.cursor;
          song.loop = true;
        }
        if (n == 3)
          song.outPoint = song.inPoint = 0;
        if (n == 4)
          song.markers.push_back(engine.cursor);
        if (n == 5)
          song.markers.clear();
        if (n >= 6 && projectLoaded())
          lane().ramp = n == 6 ? -12 : n == 7 ? 3 : 0;
        sync();
        changed();
      });
    });
    int n = 0;
    for (auto s : {"Select", "Draw", "Split", "Erase"}) {
      key(
          s, L() + n * 68, 126, 65,
          [this, n] {
            setTool(n);
            refreshPage();
          },
          tool == n);
      n++;
    }
    key(snapNames()[arrangeSnap], L() + 274, 126, 91, [this] {
      PopupMenu m;
      for(int j=0;j<7;++j)m.addItem(j+1,snapNames()[j],true,j==arrangeSnap);
      menu(m,[this](int n){arrangeSnap=n-1;refreshPage();});
    });
    key("Height -", L() + 370, 126, 74, [this] {
      row = jmax(36, row - 8);
      for (auto &[index, t] : song.playlist)
        if (t.height)
          t.height = jmax(36, t.height - 8);
      refreshPage();
    });
    key("Height +", L() + 448, 126, 74, [this] {
      row = jmin(130, row + 8);
      for (auto &[index, t] : song.playlist)
        if (t.height)
          t.height = jmin(220, t.height + 8);
      refreshPage();
    });
    return;
  }
  loadEQWidth();
  updateMixerLayout();
  if(expandedMixer()){
    int target=density==0?20:density==1?15:10;
    int minimum=density==0?52:density==1?64:80;
    strip=jmax(minimum,(W()-defaultEQWidth-2)/(target+1));
    int actual=jlimit(minimumEQWidth,jmax(minimumEQWidth,W()-2*strip-2),eqPanelWidth);
    visible=jlimit(1,target,(W()-actual-2)/strip-1);
    if(!mixerDivider)mixerDivider=std::make_unique<MixerDivider>(*this);
    auto& body=windows[1].body;
    if(mixerDivider->getParentComponent()!=&body)body.addAndMakeVisible(*mixerDivider);
    mixerDivider->setBounds(W()-actual-4,155,8,jmax(1,body.getHeight()-155));
    mixerDivider->setVisible(true);
    mixerDivider->toFront(false);
  }else{
    if(mixerDivider)mixerDivider->setVisible(false);
    int mode=minimumMixer()?0:density;
    strip = mode == 0 ? 68 : mode == 1 ? 88 : 112;
    visible = jmax(1, (W() - (minimumMixer()?2:284)) / strip - 1);
  }
  int extra = jmax(0, windows[1].body.getHeight() - 671);
  key(StringArray{"Compact", "Standard", "Wide"}[minimumMixer()?0:density], W() - 408, 126, 122, [this] {
    PopupMenu m;
    for (int j = 0; j < 3; j++)
      m.addItem(j + 1, StringArray{"Compact", "Standard", "Wide"}[j], true, j == density);
    menu(m, [this](int n) { density = n - 1; });
  })->setEnabled(!minimumMixer());
  bankStart = jlimit(0, jmax(0, consoleCount() - visible), bankStart);
  key("<", L(), 126, 34, [this] {
    bankStart -= 1;
    refreshPage();
  });
  key(">", L() + 38, 126, 34, [this] {
    bankStart += 1;
    refreshPage();
  });
  key("Insert rack", x1 - 277, 126, 133, [this] {
    if(masterSelected||!projectLoaded()){
      PopupMenu m;presetItems(m);nativeMenus(m,true);
      m.addItem(3,"Edit built-in master compressor...");m.addItem(4,"Master automation...");m.addItem(5,"Write master automation...");
      int id=100;
      for(auto& f:song.masterSpace->slots){
        PopupMenu sub;sub.addItem(id,"Open");sub.addItem(id+1,"Remove");
        m.addSubMenu(String(1+(id-100)/2)+"   "+f->desc.name,sub);id+=2;
      }
      menu(m,[this](int n){if(n>=8101){rackPreset(n,true);return;}if(n>=7000){openNative(n-7000);return;}if(n>=6)masterSpaceAction(n);if(n==3)openCompressor(-1);if(n==4||n==5)automationMenu(-1,n==5);});
    }else inserts();
  });
  const bool drums=projectLoaded()&&!masterSelected&&!lane().rack->slots.empty()&&lane().rack->slots.front()->desc.name=="KingKDrums";
  key(drums ? "Split KKD to Mixer" : "+ Strip", x1 - 141, 126,
      136, [this,drums] {
        if (drums)
          chooseDrumOutputs();
        else {
          remember();
          ensureStrips(int(song.lanes.size()) + 1);
          selectLast();
          bankStart = mixerPosition(chosen);
          changed();
        }
      });
  if(!minimumMixer()){
  auto selectedColours=stripPalette(masterSelected?-1:chosen,mixerPosition(chosen));
  struct Power final:TextButton {
    Colour fill;
    void paintButton(Graphics& g,bool hover,bool down)override{
      float x=getWidth()*.5f,y=getHeight()*.5f;
      g.fillAll(hover||down?fill.brighter(.12f):fill);
      g.setColour(KksTheme::inkOn(fill));
      Path arc;arc.addCentredArc(x,y,6,6,0,.65f,MathConstants<float>::twoPi-.65f,true);
      g.strokePath(arc,PathStrokeType(1.8f));g.drawLine(x,y-7,x,y,2);
    }
  };
  auto power=[&](int y,int height,bool on,std::function<void()> fn){
    auto* b=new Power();b->fill=on?selectedColours.enabled:selectedColours.bypassed;controls.add(b);b->setName(on?"Bypass insert":"Enable insert");
    btn(*b,mixerPanelRect({x1-269,y,26,height},x1,visible,strip),b->getName(),std::move(fn));toggle(*b,on);
  };
  if (projectLoaded() && !masterSelected) {
    String aux = "Route / Send";
    for (auto &t : song.lanes)
      if (t.rack->id == lane().send)
        aux = "Send > " + t.name;
    key(aux, x1 - 278, 412, 138, [this] { routeMenu(); });
    key("IN  " + (source.getText().isEmpty() ? String("Select") : source.getText()), x1 - 278, 382, 138,
        [this] { inputMenu(); });
    slide(x1 - 138, 410, 134, 0, 100, lane().wet * 100, " %",
          [this](float v) { lane().wet = v * .01f; });
    if(!expandedMixer())for (int j = 0; j < 9; j++) {
      auto &slots = lane().rack->slots;
      auto f=mixerInsert(chosen,j);
      bool used=bool(f), muted=used&&f->bypass;
      String title=used?String(j+1)+"    "+f->desc.name+(muted?"    BYPASS":""):"(Insert "+String(j+1)+")";
      if(used)power(158+25*j,23,!muted,[this,f]{powerInsert(f);});
      auto* slotButton=key(title,x1-241,158+25*j,221,[this,j]{focusInsert(chosen,j);},insertFocused(chosen,j));
      slotButton->mixerFill=!used?selectedColours.empty:muted?selectedColours.bypassed:selectedColours.enabled;
      slotButton->setTooltip(used?title:"Choose a mixer effect");
      slotButton->setComponentID("insert:"+String(j));
      wireInsert(dynamic_cast<Secondary*>(slotButton),chosen,j);
      slotButton->setSize(slotButton->getWidth(),23);
      slotButton->secondary = [this, j](bool right) { if(right)slotMenu(j); };
    }
    key(
        engine.armed == chosen ? (recording() ? "REC" : "Armed") : "Arm", x1 - 138, 382, 60,
        [this] {
          if (!recording()) {
            engine.armed = engine.armed == chosen ? -1 : chosen;
            refreshPage();
          }
        },
        engine.armed == chosen);
    key(
        "Monitor", x1 - 76, 382, 72,
        [this] {
          if (!outCount || inputs.isEmpty()) {
            setup(true);
            return;
          }
          bool enable=!engine.monitor.load()||engine.monitorStrip!=chosen;
          engine.monitorStrip=chosen;engine.monitor=enable;
          refreshPage();
        },
        engine.monitorStrip == chosen && engine.monitor)
        ->setEnabled(chosen>=0);
  }
  else if(!expandedMixer()) {
    int rows=song.guardRow()==9||song.rowIndex(9)>=0?10:9;
    int y=158;
    int nativeCount=(song.suite.engineerRow>=0?1:0)+(song.suite.studioRow>=0?1:0);
    int rowH=jmin(23,224/(rows+nativeCount));
    auto native=[&](bool master){
      bool on=master?song.suite.studioOn:song.suite.engineerOn;
      power(y,rowH-2,on,[this,master]{toggleSuite(master);});
      auto* b=key(String(master?"Crown Master":"Crown Engineer")+(on?"":"    BYPASS"),x1-241,y,221,[this,master]{openStudio(master);});
      b->mixerFill=on?selectedColours.enabled:selectedColours.bypassed;b->setSize(b->getWidth(),rowH-2);
      b->secondary=[this,master](bool){suiteMenu(master);};y+=rowH;
    };
    if(song.suite.engineerRow>=0)native(false);
    if(song.suite.studioRow>=0)native(true);
    for(int j=0;j<rows;++j){
      auto i=song.rowIndex(j);bool limiter=song.guardRow()==j;
      bool used=i>=0||limiter;
      bool muted=limiter?!song.guard.enabled:i>=0&&song.masterSpace->slots[i]->bypass;
      String label=limiter?String("Imperial Limiter"):i>=0?song.masterSpace->slots[i]->desc.name:String();
      String title=used?String(j+1)+"    "+label+(muted?"    BYPASS":""):"(Insert "+String(j+1)+")";
      if(used)power(y,rowH-2,!muted,[this,f=limiter?Insert{}:song.masterSpace->slots[i]]{powerInsert(f);});
      auto* b=key(title,x1-241,y,221,[this,j]{focusInsert(-1,j);},insertFocused(-1,j));
      b->setSize(b->getWidth(),rowH-2);b->setComponentID("insert:"+String(j));y+=rowH;
      wireInsert(dynamic_cast<Secondary*>(b),-1,j);
      b->mixerFill=!used?selectedColours.empty:muted?selectedColours.bypassed:selectedColours.enabled;
      b->setTooltip(used?title:"Choose a master effect");
      b->secondary=[this,j](bool right){if(right)masterSlotMenu(j);};
    }
  }
  auto eq = new EQView(*this);
  controls.add(eq);
  addAndMakeVisible(eq);
  auto eqBounds=mixerPanelRect({x1-278,468,274,198+extra},x1,visible,strip);
  eq->setBounds(eqBounds);
  }
  auto layout=mixerLayout(true);
  for (int k = 0; k <= visible; k++) {
    int pos=bankStart+k-1;
    int i=k==0?-1:mixerIndexAt(pos,layout);
    int x = L() + k * strip + 2, w = strip - 4;
    Lane reserve;
    reserve.name = emptyLabel(pos);
    reserve.kind = "strip";
    Lane *t = i < 0 ? nullptr : i < int(song.lanes.size()) ? &song.lanes[i] : &reserve;
    String stripName=i>=0&&i<int(song.lanes.size())&&!genericStrip(i)?song.lanes[i].name:String();
    auto* titleKey=key(
        t ? String(pos+1)+(stripName.isNotEmpty()?"   "+stripName:String()) : String("Master"), x, 192, w,
        [this, i] {selectMixerStrip(i);},
        masterSelected ? i < 0 : i == chosen);
    auto colours=stripPalette(i,pos);
    titleKey->mixerFill=titleKey->getToggleState()&&skin.visualTheme!=11?
        colours.header.interpolatedWith(skin.accent,.65f):colours.header;
    if(auto* header=dynamic_cast<Secondary*>(titleKey)){
      header->stripMaster=k==0;header->stripNumber=k==0?-1:pos+1;header->stripName=stripName;
    }
    titleKey->setTooltip(k==0?String("Master"):String(pos+1)+(stripName.isNotEmpty()?"   "+stripName:String()));
    if(i>=0)titleKey->renameMixer=[this,i]{nameMixer(i);};
    titleKey->secondary = [this, i](bool right) {
      if (i < 0){if(right)masterStripMenu();return;}
      if (right)
        mixerMenu(i);
      else {
        masterSelected = false;
        touchStrip(i);
        chosen = i;
        sync();
        inserts();
      }
    };
    auto slider = [&](bool vert) {
      auto s = new ConsoleSlider();
      s->parameter(vert?(i<0?"Master volume":"Volume"):"Pan",vert?" dB":" %");
      s->setTooltip("Right-click to create an automation clip");
      s->automate=[this,i,vert,s]{
        PopupMenu m;m.addItem(1,"Create Automation Clip");
        if(vert)m.addItem(2,"Enter volume in dB...");
        menu(m,[this,i,vert,ptr=Component::SafePointer<ConsoleSlider>(s)](int n){
          if(n==2&&ptr)ParameterEntry::open(*ptr,ptr->getName(),ptr->getValue(),ptr->unit,ptr->getMinimum(),ptr->getMaximum(),
            [ptr](double v){if(ptr)ptr->setValue(v,sendNotificationSync);});
          if(n==1){if(i>=0)touchStrip(i);makeCurve(i,vert?0:1);}});
      };
      s->scroll = [this](auto &wheel) { scrollConsole(wheel); };
      controls.add(s);
      addAndMakeVisible(s);
      if(!vert)s->getProperties().set("stripKnob",true);
      if(expandedMixer())s->getProperties().set("consoleStrip",true);
      s->setSliderStyle(vert ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
      int knobSize=jmin(58,w-8);
      if(expandedMixer()&&!vert)s->setBounds(x+(w-knobSize)/2,consoleStart()+2,knobSize,58);
      else s->setBounds(consoleRect({vert ? x+22 : x+(w-42)/2,vert?309:225,vert?strip-44:42,vert?242+extra:42}));
      s->setRange(vert ? -60. : -100., vert ? (t ? 12. : 6.) : 100., .1);
      s->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
      auto* preview=mixerPreview&&mixerPreview->lanes.size()==song.lanes.size()?mixerPreview.get():&song;
      auto* shown=i>=0&&i<int(preview->lanes.size())?&preview->lanes[i]:t;
      s->setValue(vert ? (shown ? shown->gain : preview->master) : shown->pan * 100, dontSendNotification);
      s->setDoubleClickReturnValue(true, t ? 0 : -3);
      s->onDragStart = [this] { auto before=projectRevision;remember();stripEdited(before); };
      auto v = new Label();
      controls.add(v);
      addAndMakeVisible(v);
      if(expandedMixer()&&!vert)v->setBounds(x,consoleStart()+58,w,18);
      else v->setBounds(consoleRect({x,vert?551+extra:272,w,22}));
      v->setJustificationType(Justification::centred);
      v->setColour(Label::textColourId,KksTheme::inkOn(colours.strip));
      v->setEditable(false, !vert);
      v->setBorderSize(BorderSize<int>(0));
      v->setFont(skin.font(13));
      v->setText(vert?ParameterEntry::percent(s->getValue()):String(s->getValue(),1),
                 dontSendNotification);
      v->onTextChange = [v, s] { s->setValue(v->getText().getDoubleValue(), sendNotificationSync); };
      s->onValueChange = [this, s, vert, i, v] {
        auto before=projectRevision;
        if(!s->isMouseButtonDown())remember();
        float val = float(s->getValue());
        v->setText(vert?ParameterEntry::percent(val):String(val,1), dontSendNotification);
        if (i < 0) {
          song.master = val;
          master.setValue(val, dontSendNotification);
        } else if (i >= 0) {
          touchStrip(i);
          if (vert)
            song.lanes[i].gain = val;
          else
            song.lanes[i].pan = val * .01f;
          if (i == chosen)
            (vert ? gain : pan).setValue(val, dontSendNotification);
        }
        changed();stripEdited(before);
      };
    };
    consoleInserts(i,x,w,colours);
    slider(true);
    if (!t)
      continue;
    slider(false);
    for (int b = 0; b < 3; b++) {
      auto* switchKey=key(
          StringArray{"M", "S", "R"}[b], x + b * w / 3, consoleY(579+extra), w / 3 - 1,
          [this, i, b] {
            remember();
            touchStrip(i);
            auto &l = song.lanes[i];
            if (b == 0)
              l.mute = !l.mute;
            if (b == 1)
              l.solo = !l.solo;
            if (b == 2 && !recording()) {
              engine.armed = engine.armed == i ? -1 : i;
            }
            changed();
            refreshPage();
          },
          b == 0   ? t->mute
          : b == 1 ? t->solo
                   : engine.armed == i);
      switchKey->getProperties().set("stripInk",int(KksTheme::inkOn(colours.strip).getARGB()));
    }
  }
}


