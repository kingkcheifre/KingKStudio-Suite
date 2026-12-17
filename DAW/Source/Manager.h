#pragma once
struct Preferences09 {
  struct Info {
    String category, tags;
    bool blocked = false, fresh=false;
    String date;
  };
  StringArray dirs, off, failed, removed;
  std::map<String, Info> custom;
  static String key(const PluginDescription &d) {
    return d.fileOrIdentifier.toLowerCase() + "#" + String(d.uniqueId);
  }
  bool blocked(const PluginDescription &d) const {
    auto it = custom.find(key(d));
    return it != custom.end() && it->second.blocked;
  }
  Info get(const PluginDescription &d) const {
    auto it = custom.find(key(d));
    return it == custom.end() ? Info{} : it->second;
  }
  File file() const { return root().getChildFile("PluginManager.xml"); }
  void add(File f) {
    if (f != File() && !dirs.contains(f.getFullPathName(), true))
      dirs.add(f.getFullPathName());
  }
  void load() {
    dirs.clear();
    off.clear();
    custom.clear();
    failed.clear();removed.clear();
    if (auto doc = parseXML(file())) {
      for (auto *e : doc->getChildIterator()) {
        auto path = e->getStringAttribute("path");
        if (e->hasTagName("directory") && File::isAbsolutePath(path)) {
          add(File(path));
          if (e->getBoolAttribute("off"))
            off.add(path);
        }
        if(e->hasTagName("removed"))removed.add(path);
        if (e->hasTagName("failed"))
          failed.add(path);
        if (e->hasTagName("plugin"))
          custom[path] = {e->getStringAttribute("category"), e->getStringAttribute("tags"),
                          e->getBoolAttribute("off"),e->getBoolAttribute("new"),e->getStringAttribute("scan")};
      }
      return;
    }
    add(standard("KingKDrums").getParentDirectory());
    if(!suiteProbe)add(standard("KingKDrums").getParentDirectory().getParentDirectory().getChildFile("VST2"));
    auto pf=File::getSpecialLocation(File::globalApplicationsDirectory);
    for(auto sub:{"VstPlugins","Steinberg/VstPlugins","Common Files/VST2"})
      if(pf.getChildFile(sub).isDirectory())add(pf.getChildFile(sub));
    for (auto env : {"CommonProgramW6432", "CommonProgramFiles", "LOCALAPPDATA"}) {
      auto path = SystemStats::getEnvironmentVariable(env, "");
      if (File::isAbsolutePath(path))
        add(File(path).getChildFile(String(env) == "LOCALAPPDATA" ? "Programs/Common/VST3" : "VST3"));
    }
  }
  bool save() {
    XmlElement doc("Manager");
    for (auto path : dirs) {
      auto *e = doc.createNewChildElement("directory");
      e->setAttribute("path", path);
      e->setAttribute("off", off.contains(path, true));
    }
    for(auto path:removed)doc.createNewChildElement("removed")->setAttribute("path",path);
    for (auto path : failed)
      doc.createNewChildElement("failed")->setAttribute("path", path);
    for (auto &[id, info] : custom) {
      auto *e = doc.createNewChildElement("plugin");
      e->setAttribute("path", id);
      e->setAttribute("off", info.blocked);
      e->setAttribute("new",info.fresh);e->setAttribute("scan",info.date);
      e->setAttribute("category", info.category);
      e->setAttribute("tags", info.tags);
    }
    return doc.writeTo(file());
  }
} prefs09;
Internal managerWindow;
struct Manager09 : Component, TableListBoxModel, private Timer {
  Desk &d;
  Preferences09 &prefs;
  Point<int> panOrigin;
  void mouseDown(const MouseEvent& e)override{if(e.mods.isMiddleButtonDown())panOrigin=table.getViewport()->getViewPosition();}
  void mouseDrag(const MouseEvent& e)override{
    if(e.mods.isMiddleButtonDown()&&e.getDistanceFromDragStart()>=4)table.getViewport()->setViewPosition(panOrigin-e.getOffsetFromDragStart());
  }
  TableListBox table{"Plugins", this};
  ComboBox paths;
  TextEditor query, category, tags, path;
  Label progress,details;
  TextButton removePlugin{"Remove plugin"},catalogButton{"Expand Studio"},addFileButton{"Add plugin"},exclude{"Exclude"},reviewed{"Mark reviewed"},location{"Show file"},reload{"Refresh"};
  ComboBox filter;
  void cellDoubleClicked(int i,int,const MouseEvent&) override {
    if(d.job||d.recording()||!isPositiveAndBelow(i,int(rows.size()))||rows[i].failed)return;
    auto desc=rows[i].desc;
    if(d.blocked(desc))return;
    d.insertFx(desc);
  }
  TextButton add{"+ Folder"}, remove{"Remove folder"}, toggle{"Disable folder"}, folder{"Scan folder"},
      all{"Scan all"}, fresh{"Scan new"}, one{"Rescan selected"}, enable{"Disable"}, star{"Favorite"},
      save{"Apply tags"}, cancel{"Stop"};
  struct Row {
    PluginDescription desc;
    StringArray values;
    bool failed = false;
  };
  std::vector<Row> rows;
  int sort = 1;
  bool asc = true;
  std::unique_ptr<FileChooser> picker;
  Manager09(Desk &desk) : d(desk), prefs(d.prefs09) {
    for (auto *b : {&add, &remove, &toggle, &folder, &all, &fresh, &one, &enable, &star, &save, &cancel})
      addAndMakeVisible(b);
    addAndMakeVisible(table);
    for(Component* c:std::initializer_list<Component*>{&removePlugin,&catalogButton,&addFileButton,&exclude,&details,&reviewed,&location,&reload,&filter})addAndMakeVisible(c);
    table.addMouseListener(this,true);
    table.setMultipleSelectionEnabled(true);
    exclude.setTooltip("Exclude selected plug-ins from use without deleting files. Select disabled rows and Enable to restore.");
    removePlugin.onClick=[this]{
      auto batch=table.getSelectedRows();
      for(int j=0;j<batch.size();++j)if(isPositiveAndBelow(batch[j],int(rows.size()))){
        auto& r=rows[batch[j]];
        prefs.failed.removeString(r.desc.fileOrIdentifier,true);
        prefs.removed.addIfNotAlreadyThere(Preferences09::key(r.desc));
      }
      std::erase_if(d.catalog,[this](auto& p){return prefs.removed.contains(Preferences09::key(p));});
      d.draggingPlugin=-1;table.deselectAllRows();persist();
    };
    exclude.onClick=[this]{
      auto batch=table.getSelectedRows();
      for(int j=0;j<batch.size();++j)if(isPositiveAndBelow(batch[j],int(rows.size()))&&!rows[batch[j]].failed)
        prefs.custom[Preferences09::key(rows[batch[j]].desc)].blocked=true;
      persist();
    };
    catalogButton.setTooltip("Expand Your Studio / Cabinet IRs, kits, plugins and developer resources");
    catalogButton.onClick=[this]{
      auto file=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Catalog.html");
      if(file.existsAsFile())file.startAsProcess();else d.message="Catalog.html missing from DAW installation";
    };
    addFileButton.onClick=[this]{
      if(d.scan||d.job)return;
      picker=std::make_unique<FileChooser>("Choose a trusted x64 VST2 DLL or VST3 bundle",File{},"*.dll;*.vst3");
      picker->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectDirectories,[this](auto& dialog){
        File f=dialog.getResult();if(!f.exists()||d.scan)return;
        auto bundle=f.getParentDirectory().getParentDirectory().getParentDirectory();
        if(bundle.hasFileExtension("vst3"))f=bundle;
        if(!f.hasFileExtension("vst3;dll")){d.managerStatus="Choose a VST3 bundle or x64 VST2 DLL";return;}
        for(int i=prefs.removed.size();--i>=0;)if(prefs.removed[i].startsWith(f.getFullPathName().toLowerCase()+"#"))prefs.removed.remove(i);
        prefs.save();
        auto job=std::make_unique<Scan>();job->list.add(f);d.scan=std::move(job);d.scan->startThread();
      });
    };
    filter.addItemList({"All formats","Instruments","Effects","Favorites","New","Selected folder"},1);
    filter.setSelectedId(1,dontSendNotification);
    filter.onChange=[this]{refresh();};
    reload.onClick=[this]{refresh();};
    reviewed.onClick=[this]{if(auto*r=selected()){prefs.custom[Preferences09::key(r->desc)].fresh=false;persist();}};
    location.onClick=[this]{if(auto*r=selected())File(r->desc.fileOrIdentifier).revealToUser();};
    addAndMakeVisible(paths);
    addAndMakeVisible(query);
    addAndMakeVisible(path);
    addAndMakeVisible(category);
    addAndMakeVisible(tags);
    addAndMakeVisible(progress);
    path.setReadOnly(true);
    path.setMultiLine(false);
    path.setScrollbarsShown(true);
    query.setTextToShowWhenEmpty("Search name, path, developer, type or tags", Colours::grey);
    category.setTextToShowWhenEmpty("User category", Colours::grey);
    tags.setTextToShowWhenEmpty("Tags", Colours::grey);
    int widths[] = {166, 134, 90, 64, 80, 104, 150, 145, 390}, i = 0;
    for (auto s : {"Name", "Developer", "Type", "Format", "Version", "Discovery", "Category", "Tags",
                   "Installation path"}) {
      table.getHeader().addColumn(s, i + 1, widths[i]);
      i++;
    }
    table.setRowHeight(25);
    table.setColour(ListBox::backgroundColourId, Colour(0xff15161d));
    query.onTextChange = [this] { refresh(); };
    paths.onChange = [this] { updatePath(); if(filter.getSelectedId()==6)refresh(); };
    add.onClick = [this] {
      picker = std::make_unique<FileChooser>("Choose trusted x64 plug-in folder");
      picker->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                          [this](auto &c) {
                            auto f = c.getResult();
                            if (f.isDirectory()) {
                              prefs.add(f);
                              directory(f.getFullPathName());
                            }
                          });
    };
    remove.onClick = [this] {
      int idx=paths.getSelectedItemIndex();if(!isPositiveAndBelow(idx,prefs.dirs.size()))return;
      auto p=prefs.dirs[idx];
      prefs.off.removeString(p);
      prefs.dirs.removeString(p);
      directory({});
    };
    toggle.onClick = [this] {
      auto p = paths.getText();
      if (prefs.off.contains(p))
        prefs.off.removeString(p);
      else
        prefs.off.add(p);
      directory(p);
    };
    all.onClick = [this] { scan(0); };
    fresh.onClick = [this] { scan(1); };
    folder.onClick = [this] { scan(2); };
    one.onClick = [this] { scan(3); };
    cancel.onClick = [this] {
      if (d.scan)
        d.scan->signalThreadShouldExit();
    };
    enable.onClick = [this] {
      if (auto *r = selected()) {
        auto &info = prefs.custom[Preferences09::key(r->desc)];
        info.blocked = !info.blocked;
        persist();
      }
    };
    star.onClick = [this] {
      if (auto *r = selected()) {
        auto p = r->desc.fileOrIdentifier;
        if (d.stars.contains(p))
          d.stars.removeString(p);
        else
          d.stars.add(p);
        root().getChildFile("favorites.txt").replaceWithText(d.stars.joinIntoString("\n"));
        persist();
      }
    };
    save.onClick = [this] {
      if (auto *r = selected()) {
        auto &info = prefs.custom[Preferences09::key(r->desc)];
        info.category = category.getText().trim();
        info.tags = tags.getText().trim();
        persist();
      }
    };
    startTimerHz(5);
  }
  Row *selected() {
    int i = table.getSelectedRow();
    return isPositiveAndBelow(i, int(rows.size())) ? &rows[i] : nullptr;
  }
  void persist() {
    if (!prefs.save())
      d.message = "Manager preferences could not be saved";
    d.tree();
    refresh();
  }
  void directory(String select) {
    paths.clear(dontSendNotification);
    paths.addItemList(prefs.dirs, 1);
    paths.setSelectedItemIndex(prefs.dirs.isEmpty()?-1:jmax(0, prefs.dirs.indexOf(select, true)), dontSendNotification);
    updatePath();
    prefs.save();
  }
  void updatePath() {
    auto p = paths.getText();
    bool active = !prefs.off.contains(p);
    paths.setTooltip(p);
    toggle.setButtonText(active ? "Disable folder" : "Enable folder");
    toggle.setEnabled(p.isNotEmpty());
    remove.setEnabled(p.isNotEmpty());
    folder.setEnabled(active && p.isNotEmpty());
    path.setText(p, false);
  }
  void scan(int kind) {
    if (d.scan || d.recording() || d.job)
      return;
    auto scan = std::make_unique<Scan>();
    if (kind == 3) {
      auto *r = selected();
      if (!r)
        return;
      scan->list.add(File(r->desc.fileOrIdentifier));
    } else
      for (auto p : prefs.dirs)
        if (!prefs.off.contains(p) && (kind != 2 || paths.getText() == p))
          scan->roots.add(File(p));
    if (kind == 1) {
      for (auto &desc : d.catalog)
        scan->known.add(desc.fileOrIdentifier);
      scan->known.addArray(prefs.failed);
    }
    d.scan = std::move(scan);
    d.scan->startThread();
  }
  void timerCallback() override {
    if (!isShowing())
      return;
    auto *s = d.scan.get();
    cancel.setEnabled(s != nullptr);
    progress.setText(s ? "Probing  " + String(s->current.load()) + " / " + String(s->total.load())
                       : String(d.catalog.size()) + " indexed    " + String(prefs.failed.size()) +
                             " failed    " + d.managerStatus,
                     dontSendNotification);
  }
  void refresh() {
    table.deselectAllRows();
    rows.clear();
    auto append = [this](PluginDescription desc, bool failed) {
      auto info = prefs.get(desc);
      auto file = desc.fileOrIdentifier;
      String state = failed                 ? "Failed"
                     : info.blocked         ? "Disabled"
                     : !File(file).exists() ? "Missing"
                                            : "Detected";
      int f=filter.getSelectedId();
      if((f==2&&!desc.isInstrument)||(f==3&&desc.isInstrument)||(f==4&&!d.stars.contains(file))||(f==5&&!info.fresh)||(f==6&&(!File::isAbsolutePath(paths.getText())||!File(file).isAChildOf(File(paths.getText())))))return;
      if(info.fresh&&!failed)state="NEW / "+state;
      auto name = failed ? File(file).getFileName() : desc.name;
      StringArray values{(d.stars.contains(file) ? "* " : "") + name,
                         desc.manufacturerName,
                         failed              ? "-"
                         : desc.isInstrument ? "Instrument"
                                             : "Effect",
                         failed?"-":desc.pluginFormatName=="VST"?"VST2":"VST3",
                         desc.version,
                         state,
                         info.category.isEmpty() ? desc.category : info.category,
                         info.tags,
                         file};
      if (query.getText().trim().isEmpty() ||
          values.joinIntoString(" ").containsIgnoreCase(query.getText().trim()))
        rows.push_back({desc, values, failed});
    };
    for (auto &desc : d.catalog)
      append(desc, prefs.failed.contains(desc.fileOrIdentifier));
    for (auto f : prefs.failed)
      if (File::isAbsolutePath(f) && std::none_of(d.catalog.begin(), d.catalog.end(),
                                                  [&](auto &a) { return a.fileOrIdentifier == f; })) {
        PluginDescription desc;
        desc.fileOrIdentifier = f;
        append(desc, true);
      }
    sortOrderChanged(sort, asc);
    selectedRowsChanged(-1);
  }
  void sortOrderChanged(int column, bool up) override {
    sort = jlimit(1, 9, column);
    asc = up;
    table.deselectAllRows();
    std::stable_sort(rows.begin(), rows.end(), [&](auto &a, auto &b) {
      return a.values[sort - 1].compareNatural(b.values[sort - 1]) * (asc ? 1 : -1) < 0;
    });
    table.updateContent();
    table.repaint();
  }
  void selectedRowsChanged(int) override {
    auto *r = selected();
    details.setText(r?r->values[0]+"\n"+r->values[1]+"\n"+r->values[3]+(r->failed?" ":" x64 ")+r->values[4]+" / "+r->values[2]+"\n"+r->values[5]+"\n"+prefs.get(r->desc).date.substring(0,16)+(r->failed?"\nProbe failed or timed out":""):"Select a plug-in",dontSendNotification);
    location.setEnabled(r&&File(r->desc.fileOrIdentifier).exists());
    reviewed.setEnabled(r&&prefs.get(r->desc).fresh);
    if(!r){path.clear();category.clear();tags.clear();}
    for (auto *b : {&star, &save, &enable})
      b->setEnabled(r && !r->failed);
    one.setEnabled(r != nullptr);
    if (!r)
      return;
    auto info = prefs.get(r->desc);
    category.setText(info.category, false);
    tags.setText(info.tags, false);
    path.setText(r->desc.fileOrIdentifier, false);
    enable.setButtonText(info.blocked ? "Enable" : "Disable");
    star.setButtonText(d.stars.contains(r->desc.fileOrIdentifier) ? "Unfavorite" : "Favorite");
  }
  int getNumRows() override { return int(rows.size()); }
  void paintRowBackground(Graphics &g, int i, int, int, bool selectedRow) override {
    g.fillAll(selectedRow ? d.skin.accent.withAlpha(.32f) : Colour(i % 2 ? 0xff20212a : 0xff181920));
  }
  void paintCell(Graphics &g, int i, int col, int w, int h, bool) override {
    if (!isPositiveAndBelow(i, int(rows.size())))
      return;
    g.setColour(col == 6 || (col==1&&rows[i].values[5].startsWith("NEW")) ? d.skin.accent : Colours::white);
    g.drawText((col==1&&rows[i].values[5].startsWith("NEW")?String("NEW  "):String())+rows[i].values[col - 1], 5, 0, w - 8, h, Justification::centredLeft);
  }
  void resized() override {
    auto r = getLocalBounds().reduced(9);
    auto top = r.removeFromTop(32);
    for (auto *b : {&folder, &toggle, &remove, &add})
      b->setBounds(top.removeFromRight(110).reduced(2));
    paths.setBounds(top.reduced(2));
    auto bar = r.removeFromTop(32);
    for (auto *b : {&all, &fresh, &one, &cancel})
      b->setBounds(bar.removeFromLeft(b == &one ? 129 : 85).reduced(2));
    query.setBounds(bar.reduced(2));
    progress.setBounds(r.removeFromBottom(25));
    auto foot = r.removeFromBottom(32);
    for (auto *b : {&enable, &star, &save})
      b->setBounds(foot.removeFromRight(99).reduced(2));
    category.setBounds(foot.removeFromLeft(foot.getWidth() / 2).reduced(2));
    tags.setBounds(foot.reduced(2));
    path.setBounds(r.removeFromBottom(28));
    auto side=r.removeFromRight(jmin(190,r.getWidth()/4)).reduced(3);
    location.setBounds(side.removeFromBottom(28));reviewed.setBounds(side.removeFromBottom(28));details.setBounds(side);
    auto left=r.removeFromLeft(106).reduced(2);
    filter.setBounds(left.removeFromTop(29));reload.setBounds(left.removeFromTop(29));
    for(auto*b:{&add,&remove,&toggle,&folder})b->setBounds(left.removeFromTop(29));
    addFileButton.setBounds(left.removeFromTop(29));
    exclude.setBounds(left.removeFromTop(29));
    removePlugin.setBounds(left.removeFromTop(29));
    catalogButton.setBounds(left.removeFromTop(29));
    paths.setBounds(11,11,getWidth()-22,28);
    table.setBounds(r);
  }
  void paint(Graphics &g) override { Suite::Style::finish(g,getLocalBounds().toFloat(),Colour(0xff171820),5); }
};
String managerStatus;
std::unique_ptr<Manager09> manager;
void managePlugins() {
  auto &w = managerWindow;
  if (!manager) {
    manager = std::make_unique<Manager09>(*this);
    workspace.addChildComponent(w);
    w.id = 6;
    w.audioClip = true;
    wire(w);
    w.title = "Plugin Manager    /    VST2 + VST3   x64";
    w.normal = {9, 6, 1115, 565};
    w.body.addAndMakeVisible(*manager);
  }
  manager->directory(manager->paths.getText());
  manager->refresh();
  w.show();
}
bool blocked(const PluginDescription &desc) {
  return prefs09.blocked(desc) || prefs09.failed.contains(desc.fileOrIdentifier, true);
}
