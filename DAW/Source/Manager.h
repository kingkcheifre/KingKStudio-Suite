#pragma once
struct Preferences09 {
  struct Info {
    String category, tags;
    bool blocked = false;
  };
  StringArray dirs, off, failed;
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
    failed.clear();
    if (auto doc = parseXML(file())) {
      for (auto *e : doc->getChildIterator()) {
        auto path = e->getStringAttribute("path");
        if (e->hasTagName("directory") && File::isAbsolutePath(path)) {
          add(File(path));
          if (e->getBoolAttribute("off"))
            off.add(path);
        }
        if (e->hasTagName("failed"))
          failed.add(path);
        if (e->hasTagName("plugin"))
          custom[path] = {e->getStringAttribute("category"), e->getStringAttribute("tags"),
                          e->getBoolAttribute("off")};
      }
      return;
    }
    add(standard("KingKDrums").getParentDirectory());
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
    for (auto path : failed)
      doc.createNewChildElement("failed")->setAttribute("path", path);
    for (auto &[id, info] : custom) {
      auto *e = doc.createNewChildElement("plugin");
      e->setAttribute("path", id);
      e->setAttribute("off", info.blocked);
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
  TableListBox table{"Plugins", this};
  ComboBox paths;
  TextEditor query, category, tags, path;
  Label progress;
  TextButton add{"+ Folder"}, remove{"Remove"}, toggle{"Disable folder"}, folder{"Scan folder"},
      all{"Scan all"}, fresh{"New only"}, one{"Rescan selected"}, enable{"Disable"}, star{"Favorite"},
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
    paths.onChange = [this] { updatePath(); };
    add.onClick = [this] {
      picker = std::make_unique<FileChooser>("Choose VST3 folder");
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
      auto p = paths.getText();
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
    paths.setSelectedItemIndex(jmax(0, prefs.dirs.indexOf(select, true)), dontSendNotification);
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
      auto name = failed ? File(file).getFileName() : desc.name;
      StringArray values{(d.stars.contains(file) ? "* " : "") + name,
                         desc.manufacturerName,
                         failed              ? "-"
                         : desc.isInstrument ? "Instrument"
                                             : "Effect",
                         "VST3",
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
    g.setColour(col == 6 ? d.skin.accent : Colours::white);
    g.drawText(rows[i].values[col - 1], 5, 0, w - 8, h, Justification::centredLeft);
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
    table.setBounds(r);
  }
  void paint(Graphics &g) override { g.fillAll(Colour(0xff171820)); }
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
    w.title = "Plugin Manager    /    VST3";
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
