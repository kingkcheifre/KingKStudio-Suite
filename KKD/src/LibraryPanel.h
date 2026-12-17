#pragma once
struct Wizard : Component, ListBoxModel {
  Engine &p;
  Plan plan;
  ListBox list{"Mapping", this};
  TextButton apply{"Import"}, layer{"Layer"}, cancel{"Cancel"};
  ComboBox target, mic;
  Label low, high, rr, info;
  std::function<void(int)> finished;
  int row = -1;
  Wizard(Engine &e) : p(e) {
    for (Component *c : std::initializer_list<Component *>{&list, &apply, &layer, &cancel, &target, &mic,
                                                           &low, &high, &rr, &info})
      addAndMakeVisible(c);
    list.setRowHeight(23);
    list.setColour(ListBox::backgroundColourId, dark);
    target.addItem("Skip", 1);
    for (int i = 0; i < 20; i++)
      target.addItem(piece(i), i + 2);
    target.addItem("Percussion", 25);
    mic.addItemList({"Direct", "Overheads", "Room"}, 1);
    auto change = [this] {
      if (!isPositiveAndBelow(row, int(plan.size())))
        return;
      auto &r = plan[row];
      r.id = target.getSelectedId() - 2;
      r.mic = mic.getSelectedId() - 1;
      r.low = jlimit(1, 127, low.getText().getIntValue());
      r.high = jlimit(r.low, 127, high.getText().getIntValue());
      r.rr = jmax(1, rr.getText().getIntValue());
      list.repaint();
    };
    target.onChange = mic.onChange = change;
    for (auto *l : {&low, &high, &rr}) {
      l->setEditable(true);
      l->onTextChange = change;
      l->setColour(Label::backgroundColourId, panel);
    }
    apply.onClick = [this] { commit(false); };
    layer.onClick = [this] { commit(true); };
    cancel.onClick = [this] { setVisible(false); };
    setWantsKeyboardFocus(true);
  }
  void commit(bool stack) {
    int n = p.applyPlan(plan, stack);
    if (!n) {
      info.setText("No import. Check readable files, mapping, memory limit and mic assignments.",
                   dontSendNotification);
      return;
    }
    setVisible(false);
    finished(n);
  }
  void show(Plan items) {
    plan = std::move(items);
    row = -1;
    list.deselectAllRows();
    list.updateContent();
    list.selectRow(0);
    setVisible(true);
    toFront(true);
  }
  int getNumRows() override { return int(plan.size()); }
  void selectedRowsChanged(int i) override {
    row = i;
    if (!isPositiveAndBelow(row, int(plan.size())))
      return;
    auto &r = plan[row];
    target.setSelectedId(r.id + 2, dontSendNotification);
    mic.setSelectedId(r.mic + 1, dontSendNotification);
    low.setText(String(r.low), dontSendNotification);
    high.setText(String(r.high), dontSendNotification);
    rr.setText(String(r.rr), dontSendNotification);
    info.setText(r.file.getFullPathName(), dontSendNotification);
  }
  void listBoxItemDoubleClicked(int i, const MouseEvent &) override {
    if (isPositiveAndBelow(i, int(plan.size())))
      p.listen(plan[i].file);
  }
  void paintListBoxItem(int i, Graphics &g, int w, int h, bool selected) override {
    if (!isPositiveAndBelow(i, int(plan.size())))
      return;
    auto &r = plan[i];
    g.fillAll(selected ? Colour(0xff384552) : i % 2 ? panel : dark);
    g.setColour(r.id < 0 ? Colours::orange : snow);
    auto text = [&](String s, int x, int width) {
      g.drawText(s, x, 0, width, h, Justification::centredLeft);
    };
    text(piece(r.id), 5, 108);
    text(StringArray{"Direct", "OH", "Room"}[r.mic], 115, 67);
    text(String(r.low) + " - " + String(r.high), 185, 87);
    text(String(r.rr), 276, 42);
    text(r.file.getParentDirectory().getFileName() + "/" + r.file.getFileName(), 319, w - 323);
  }
  void resized() override {
    int w = getWidth(), y = getHeight() - 40;
    list.setBounds(10, 61, w - 20, y - 112);
    info.setBounds(10, y - 49, w - 20, 24);
    target.setBounds(10, y, 135, 28);
    mic.setBounds(150, y, 112, 28);
    int x = 267;
    for (auto *l : {&low, &high, &rr}) {
      l->setBounds(x, y, 47, 28);
      x += 51;
    }
    for (auto *b : {&cancel, &layer, &apply}) {
      b->setBounds(w - 90, y, 80, 28);
      w -= 85;
    }
  }
  void paint(Graphics &g) override {
    g.fillAll(panel);
    g.setColour(snow);
    g.drawText(
        "KIT IMPORT    /    Select a row to edit. Double-click to preview. Skipped rows stay out.", 14,
        4, getWidth() - 28, 26, Justification::centredLeft);
    g.drawText("Piece                    Mic             Velocity           RR         Sample", 14, 32,
               getWidth() - 28, 26, Justification::centredLeft);
    g.drawText("Low       High      RR", 267, getHeight() - 63, 155, 21, Justification::centredLeft);
  }
};
struct Shelf : Component, ListBoxModel {
  View &view;
  Engine &p;
  Wizard &review;
  TextEditor find05;
  TextButton prev05{"<"}, next05{">"};
  TextButton folder{"+ Folder"}, pack{"Import"}, link{"Relink"}, back{"<"}, star{"Star"};
  ListBox list{"Library", this};
  StringArray sections{
      "Factory Kits", "User Kits", "Imported Kits", "Kicks",        "Snares",
      "Toms",         "Hi-Hats",   "Cymbals",       "Percussion",   "Room / Overhead Samples",
      "MIDI Grooves", "Favorites", "Local folders", "Missing files"};
  struct Entry {
    String label;
    File file;
    int index = -1;
  };
  std::vector<Entry> rows;
  StringArray paths, favorites, imports;
  int page = -1;
  File current, drag;
  std::function<void(File, Point<int>, bool)> drop;
  File prefs() { return home().getChildFile("Library04.xml"); }
  Shelf(View &v, Wizard &w) : view(v), p(v.p), review(w) {
    for (auto *b : {&folder, &pack, &link, &back, &star})
      addAndMakeVisible(b);
    addAndMakeVisible(list);
    list.setColour(ListBox::backgroundColourId, dark);
    list.setRowHeight(24);
    addAndMakeVisible(find05);
    addAndMakeVisible(prev05);
    addAndMakeVisible(next05);
    find05.setTextToShowWhenEmpty("Search", grey);
    find05.onTextChange = [this] { reload(); };
    prev05.onClick = [this] { step05(-1); };
    next05.onClick = [this] { step05(1); };
    if (auto doc = parseXML(prefs()))
      for (auto *el : doc->getChildIterator()) {
        auto path = el->getStringAttribute("path");
        if (File::isAbsolutePath(path))
          (el->hasTagName("root")  ? paths
           : el->hasTagName("kit") ? imports
                                   : favorites)
              .addIfNotAlreadyThere(path);
      }
    folder.onClick = [this] {
      view.choose(
          "*", false,
          [this](File f) {
            remember(f);
            page = 12;
            current = f;
            reload();
          },
          true);
    };
    pack.onClick = [this] {
      PopupMenu m;
      m.addItem(1, "Scan kit folder");
      m.addItem(2, "ZIP or SFZ");
      if (current.isDirectory())
        m.addItem(3, "Scan current folder");
      m.showMenuAsync(PopupMenu::Options().withTargetComponent(pack),
                      [self = SafePointer<Shelf>(this)](int n) {
                        if (!self || !n)
                          return;
                        if (n == 3)
                          self->scan(self->current);
                        else
                          self->view.choose(
                              n == 1 ? "*" : "*.zip;*.sfz", false,
                              [self](File f) {
                                if (self)
                                  self->scan(f);
                              },
                              n == 1);
                      });
    };
    link.onClick = [this] {
      view.choose(
          "*", false,
          [this](File f) {
            int n = p.relink(f);
            view.status = String(n) + " relinked";
            go(13);
          },
          true);
    };
    back.onClick = [this] {
      if (current.isDirectory() && !paths.contains(current.getFullPathName()) &&
          current.getParentDirectory() != current) {
        current = current.getParentDirectory();
        reload();
      } else
        go(-1);
    };
    star.onClick = [this] {
      int ix = list.getSelectedRow();
      if (!isPositiveAndBelow(ix, int(rows.size())))
        return;
      auto f = rows[ix].file;
      if (f == File())
        return;
      auto s = f.getFullPathName();
      if (favorites.contains(s))
        favorites.removeString(s);
      else
        favorites.add(s);
      save();
      reload();
    };
    review.finished = [this](int n) {
      auto f = home().getChildFile("Imported").getNonexistentChildFile("Imported kit", ".kkd");
      f.getParentDirectory().createDirectory();
      auto doc = p.state();
      if (doc && doc->writeTo(f)) {
        imports.add(f.getFullPathName());
        save();
      }
      view.status = String(n) + " mappings loaded";
      view.later();
      go(2);
    };
    reload();
  }
  void save() {
    home().createDirectory();
    XmlElement doc("library");
    for (auto *items : {&paths, &favorites, &imports})
      for (auto f : *items)
        doc.createNewChildElement(items == &paths       ? "root"
                                  : items == &favorites ? "favorite"
                                                        : "kit")
            ->setAttribute("path", f);
    doc.writeTo(prefs());
  }
  void remember(File f) {
    paths.addIfNotAlreadyThere(f.getFullPathName());
    save();
  }
  void scan(File f) {
    if (f.hasFileExtension("zip"))
      f = unpack(f);
    if (f == File()) {
      view.status = "Archive rejected or empty";
      return;
    }
    if (f.isDirectory())
      remember(f);
    auto rows04 = f.isDirectory() ? scanFolder(f) : p.sfzPlan(f);
    if (rows04.empty()) {
      view.status = "No supported samples or scan limit exceeded";
      return;
    }
    review.show(std::move(rows04));
  }
  void go(int n) {
    find05.clear();
    page = n;
    current = File();
    reload();
  }
  void step05(int direction) {
    if (rows.empty() || page < 0)
      return;
    int i = jlimit(0, int(rows.size()) - 1, list.getSelectedRow() + direction);
    list.selectRow(i);
    auto e = rows[i];
    if (page == 0)
      view.switchKit(e.index);
    else if (page == 10 && e.index >= 0)
      view.lab.choose(e.index);
    else if (audioFile(e.file))
      p.listen(e.file);
    else if (e.file.hasFileExtension("kkd"))
      view.load(e.file);
  }
  void returnKeyPressed(int) override { step05(0); }
  void reload() {
    list.deselectAllRows();
    rows.clear();
    auto add = [&](File f) {
      rows.push_back({(f.isDirectory()                           ? String("+ ")
                       : favorites.contains(f.getFullPathName()) ? String("* ")
                                                                 : String()) +
                          f.getFileName(),
                      f});
    };
    auto discovered = home().getSiblingFile("Content").getChildFile("Drums");
    if (page < 0) {
      for (int i = 0; i < sections.size(); i++)
        rows.push_back(
            {">  " + sections[i] + (i == 13 ? "  " + String(p.missing.size()) : String()), {}, i});
    } else if (current.isDirectory()) {
      auto files = current.findChildFiles(File::findFilesAndDirectories, false);
      files.sort();
      for (auto &f : files)
        if (f.isDirectory() || audioFile(f) || f.hasFileExtension("kkd;mid;midi;zip;sfz"))
          add(f);
    } else if (page == 0) {
      for (int i = 0; i < kits.size(); i++)
        rows.push_back({kits[i], {}, i});
    } else if (page == 2 || page >= 11) {
      if (page == 2) {
        for (auto kit : discovered.findChildFiles(File::findDirectories,false)) {
          add(kit);
          for (auto mapping : kit.findChildFiles(File::findFiles,true,"*.sfz")) add(mapping);
        }
      }
      for (auto f : page == 2 ? imports : page == 11 ? favorites : page == 12 ? paths : p.missing)
        add(File(f));
    } else {
      if (page == 10)
        for (int i = 0; i < int(p.clips.size()); i++)
          rows.push_back({p.clips[i].name, {}, i});
      auto roots = paths;
      if (discovered.isDirectory()) roots.addIfNotAlreadyThere(discovered.getFullPathName());
      if (page == 1)
        roots.addIfNotAlreadyThere(home().getFullPathName());
      for (auto dir : roots)
        for (auto &e :
             RangedDirectoryIterator(File(dir), true, "*", File::findFiles, File::FollowSymlinks::no)) {
          auto f = e.getFile();
          if (page == 1) {
            if (f.hasFileExtension("kkd") && !imports.contains(f.getFullPathName()))
              add(f);
            continue;
          }
          if (page == 10) {
            if (f.hasFileExtension("mid;midi"))
              add(f);
            continue;
          }
          if (!audioFile(f))
            continue;
          auto r = identify(f, f.getRelativePathFrom(File(dir)));
          int i = r.id;
          int cat = r.mic    ? 9
                    : i < 0  ? -1
                    : i < 2  ? 3
                    : i < 5  ? 4
                    : i < 9  ? 6
                    : i < 14 ? 5
                    : i < 20 ? 7
                             : 8;
          if (page == cat)
            add(f);
        }
    }
    if (page >= 0 && find05.getText().isNotEmpty())
      std::erase_if(rows, [&](auto &e) { return !e.label.containsIgnoreCase(find05.getText()); });
    list.updateContent();
    list.scrollToEnsureRowIsOnscreen(0);
    repaint();
  }
  int getNumRows() override { return int(rows.size()); }
  void paintListBoxItem(int i, Graphics &g, int w, int h, bool selected) override {
    if (!isPositiveAndBelow(i, int(rows.size())))
      return;
    g.fillAll(selected ? view.red.withAlpha(.45f) : i % 2 ? panel : dark);
    g.setColour(snow);
    g.setFont(view.skin.face(14));
    g.drawText(rows[i].label, 5, 0, w - 9, h, Justification::centredLeft);
  }
  void listBoxItemClicked(int i, const MouseEvent &e) override {
    drag = File();
    if (!isPositiveAndBelow(i, int(rows.size())))
      return;
    auto item = rows[i];
    auto f = item.file;
    if (page < 0) {
      go(item.index);
      return;
    }
    if (f.isDirectory()) {
      if (page == 2) { scan(f); return; }
      current = f;
      reload();
      return;
    }
    if (page == 0) {
      view.switchKit(item.index);
      return;
    }
    if (item.index >= 0 && page == 10) {
      view.lab.choose(item.index);
      view.later();
      return;
    }
    if (audioFile(f)) {
      p.listen(f);
      drag = f;
      view.status = f.getFileName();
      if (e.getNumberOfClicks() > 1)
        view.load(f, e.mods.isShiftDown());
    } else if (f.hasFileExtension("zip;sfz"))
      scan(f);
    else if (f.existsAsFile()) {
      view.load(f);
      view.later();
    }
  }
  void resized() override {
    int w = getWidth();
    folder.setBounds(3, 4, w / 2 - 4, 25);
    pack.setBounds(w / 2, 4, w / 2 - 3, 25);
    back.setBounds(3, 34, 26, 24);
    prev05.setBounds(2, 62, 25, 23);
    next05.setBounds(w - 27, 62, 25, 23);
    find05.setBounds(29, 62, w - 58, 23);
    list.setBounds(2, 89, w - 4, getHeight() - 121);
    star.setBounds(3, getHeight() - 29, w / 2 - 4, 25);
    link.setBounds(w / 2, getHeight() - 29, w / 2 - 3, 25);
  }
  void paint(Graphics &g) override {
    g.fillAll(dark);
    g.setColour(view.red);
    g.setFont(view.skin.face(14, true));
    g.drawText(page < 0                ? "LIBRARY"
               : current.isDirectory() ? current.getFileName()
                                       : sections[page],
               34, 32, getWidth() - 36, 27, Justification::centredLeft);
    if (rows.empty())
      g.drawText("Empty", 5, 95, getWidth() - 10, 25, Justification::centred);
  }
};
