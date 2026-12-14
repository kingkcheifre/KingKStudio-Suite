TextButton pauseBtn{"Pause"}, modeBtn{"Song"}, magnet{"Snap"}, newStrip{"+ Strip"};
bool patternMode = false, paused = false, started = false;
double returnPoint = 0, songCursor = 0;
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
    t.name = "Insert " + String(song.lanes.size() + 1);
    song.lanes.push_back(t);
  }
}
void publish() {
  if (!patternMode || recording() || !beat.pattern.isValid()) {
    engine.publish(song);
    return;
  }
  Song cue = song;
  cue.loop = true;
  cue.outPoint = cue.inPoint = 0;
  cue.clips.clear();
  for (auto &l : cue.lanes) {
    l.start = l.trim = 0;
    l.file = File();
    l.data.reset();
    l.pattern.clear();
  }
  cue.clips.push_back({beat.pattern["id"].toString(), 0, 0, 0, false});
  engine.publish(cue);
}
void activatePattern(ValueTree p) {
  if (!p.isValid())
    return;
  audioSource.clear();
  beat.choose(p);
  song.active = p["id"].toString();
  bound = chosen;
  syncRoll();
  publish();
  refreshPage();
}
void setMode(bool b) {
  if (recording())
    return;
  engine.play(false);
  if (!patternMode)
    songCursor = engine.cursor;
  paused = started = false;
  patternMode = b;
  modeBtn.setButtonText(b ? "Pattern" : "Song");
  toggle(modeBtn, b);
  publish();
  engine.seek(b ? 0 : songCursor);
  returnPoint = engine.cursor;
}
void pauseNow() {
  if (recording())
    return;
  if (engine.playing) {
    engine.play(false);
    paused = true;
  }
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
  if (patternMode)
    bind();
  publish();
  if (!patternMode && song.end() == 0 && !song.click) {
    message = "Choose Pattern to audition the current sequence.";
    return;
  }
  if (!paused)
    returnPoint = engine.cursor >= engine.end && engine.end > 0 ? engine.loopIn : engine.cursor.load();
  started = true;
  paused = false;
  engine.play(true);
}
void run() {
  if (engine.playing || recording())
    halt();
  else
    playNow();
}
TextButton menubar[7], patternPick;
void appMenu(int i) {
  PopupMenu m;
  StringArray list;
  const char *groups[] = {"New|Open|Save|Save as|Demo|Export|Takes",
                          "Undo|Redo|Clip operations|Remove track",
                          "Track or plug-in|Audio file|Mixer strip",
                          "New pattern|Duplicate pattern|Rename active pattern|Pattern / Song",
                          "Playlist|Beat Rack|Piano Roll|Mixer|Browser|Reset layout",
                          "Audio setup|Snap windows|Typing keyboard|Refresh browser|Manage Plugins",
                          "Keyboard shortcuts|Recording guide"};
  list.addTokens(groups[i], "|", "");
  for (int j = 0; j < list.size(); j++)
    m.addItem(j + 1, list[j]);
  menu(m, [this, i](int n) {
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
        bankStart = chosen;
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
        patName.showEditor();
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
      if (n == 1)
        message = "Space Play / Stop     F5 Playlist     F6 Rack     F7 Piano     F9 Mixer     "
                  "Middle-click tools";
      else
        nav[1].triggerClick();
    }
  });
}
void initSequence() {
  btn(patternPick, {304, 91, 228, 27}, "Current pattern. Select or create a sequence.", [this] {
    PopupMenu m;
    int i = 2;
    m.addItem(1, "New pattern");
    for (auto p : song.patterns)
      m.addItem(i++, p["name"].toString(), true, p == beat.pattern);
    menu(m, [this](int n) {
      if (n == 1) {
        remember();
        activatePattern(bank.addPattern("Pattern " + String(song.patterns.getNumChildren() + 1)));
        changed();
      } else
        activatePattern(song.patterns.getChild(n - 2));
      openView(2);
    });
  });
  for (int i = 0; i < 7; i++) {
    auto title = StringArray{"File", "Edit", "Add", "Patterns", "View", "Options", "Help"}[i];
    menubar[i].setComponentID("menu");
    menubar[i].setButtonText(title);
    btn(menubar[i], {223 + 70 * i, 9, 68, 27}, title, [this, i] { appMenu(i); });
  }
  btn(pauseBtn, {6, 47, 33, 29}, "Pause and retain position", [this] { pauseNow(); });
  pauseBtn.setComponentID("transport");
  btn(modeBtn, {142, 47, 78, 29}, "Switch between the active pattern and Playlist",
      [this] { setMode(!patternMode); });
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
double snapTime(double t) {
  auto s = 15. / song.bpm;
  return jmax(0., beat.snap ? std::round(t / s) * s : t);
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
  remember();
  auto &c = song.clips[i];
  auto p = song.patterns.getChildWithProperty("id", c.pattern).createCopy();
  c.pattern = Uuid().toString();
  p.setProperty("id", c.pattern, nullptr);
  p.setProperty("name", p["name"].toString() + " variation", nullptr);
  song.patterns.addChild(p, -1, nullptr);
  activatePattern(p);
  changed();
}
void instanceMenu(int i) {
  PopupMenu m;
  m.addItem(1, "Duplicate");
  m.addItem(2, "Make Unique");
  m.addItem(3, "Rename pattern");
  m.addItem(4, "Remove instance");
  for (int j = 0; j < 6; j++)
    m.addColouredItem(10 + j, "Colour " + String(j + 1), tintFor(j));
  menu(m, [this, i](int n) {
    if (!isPositiveAndBelow(i, int(song.clips.size())))
      return;
    auto c = song.clips[i];
    auto p = song.patterns.getChildWithProperty("id", c.pattern);
    activatePattern(p);
    if (n == 1) {
      remember();
      c.start += song.length(c);
      song.clips.push_back(c);
      changed();
    }
    if (n == 2)
      uniqueClip(i);
    if (n == 3) {
      openView(2);
      patName.showEditor();
    }
    if (n == 4)
      removeClip(i);
    if (n >= 10) {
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
    g.drawText(p["name"].toString(), int(x) + 4, y + 2, jmax(1, int(width) - 6), 16,
               Justification::centredLeft);
    g.setColour(col);
    int ci = 0;
    for (auto ch : p.getChildWithName("Channels")) {
      for (auto n : ch) {
        float xx = x + float(double(n["beat"]) * 60 / song.bpm * scale);
        g.fillRect(xx, float(y + 20 + ((127 - int(n["pitch"]) + ci * 4) % jmax(1, rh - 25))),
                   jmax(2.f, float(double(n["length"]) * 60 / song.bpm * scale)), 2.f);
      }
      ci++;
    }
    g.setColour(i == selectedClip ? ink : col);
    g.drawRoundedRectangle(x, y + 1, width - 1, rh - 3, 3, 1);
  }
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
      if (ids.contains(l.send))
        l.send.clear();
    }
    std::erase_if(w->song.lanes, [&](auto &l) { return ids.contains(l.rack->id); });
    w->beat.selected = 0;
    w->engine.midiTarget = -1;
    w->sync();
    w->changed();
  };
  if (confirmed || song.lanes[i].kind != "instrument") {
    eraseRack(1);
    return;
  }
  AlertWindow::showAsync(MessageBoxOptions()
                             .withTitle("Remove " + song.lanes[i].name + "?")
                             .withMessage("This removes the instrument, its output returns and linked "
                                          "notes in all patterns. The installed plug-in stays on disk.")
                             .withButton("Remove")
                             .withButton("Cancel")
                             .withAssociatedComponent(this),
                         eraseRack);
}
void setAssignment(ValueTree c, int i) {
  if (!c.getParent().isValid() || i < 0 || i > 512)
    return;
  int ins = number(c["instrument"].toString());
  if (!ins && i && i <= int(song.lanes.size()) && song.lanes[i - 1].kind == "instrument") {
    message = "Select a sample mixer strip or bus.";
    return;
  }
  if (ins && i && i <= int(song.lanes.size()) && i != ins && song.lanes[i - 1].kind != "strip" &&
      song.lanes[i - 1].kind != "bus") {
    message = "Select a numbered insert or bus.";
    return;
  }
  remember();
  ensureStrips(i);
  auto id = i ? song.lanes[i - 1].rack->id : String();
  if (ins) {
    song.lanes[ins - 1].bus = i == ins ? String() : id;
    c.setProperty("output", i == ins ? String("self") : id, nullptr);
  } else
    c.setProperty("dest", id, nullptr);
  if (i) {
    chosen = i - 1;
    bankStart = jmax(0, i - visible);
    bound = chosen;
  }
  sync();
  changed();
}
ValueTree noteClipboard;
void channelEdit(ValueTree c, int n) {
  if (!c.isValid() || c.getParent() != beat.channels())
    return;
  if (n == 20 || n == 21) {
    noteClipboard = c.createCopy();
    if (n == 20)
      return;
  }
  if (n == 24) {
    auto clone = c.createCopy();
    int ins = number(c["instrument"].toString());
    remember();
    if (ins) {
      auto l = song.lanes[ins - 1];
      if (l.rack->split) {
        message = "Clone before splitting instrument outputs.";
        return;
      }
      cloneRack(l);
      l.name += " copy";
      clone.setProperty("instrument", l.rack->id, nullptr);
      song.lanes.push_back(l);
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
void channelAction(ValueTree c, int op) {
  int ins = number(c["instrument"].toString()), ix = beat.assignment(c);
  syncRoll();
  if (op == 2) {
    if (ins)
      requestRemoval(ins - 1);
    else {
      remember();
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
      bankStart = jmax(0, ix - visible);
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
      bankStart = jmax(0, ix - visible);
      sync();
    }
    if (op == 4)
      openView(1);
    else if (!ins && beat.preview)
      beat.preview(File(c["path"].toString()));
    return;
  }
  if (op == 5) {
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
                             op == 6 ? "0 = Master, 1 to 512" : "", MessageBoxIconType::NoIcon, this);
    a->addTextEditor("value", op == 6 ? String(ix) : c["name"].toString());
    if (op == 6)
      a->getTextEditor("value")->setInputRestrictions(3, "0123456789");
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
            s->setAssignment(c, v.getIntValue());
          else {
            s->remember();
            c.setProperty("name", v, nullptr);
            int ix = s->number(c["instrument"].toString());
            if (ix)
              s->song.lanes[ix - 1].name = v;
            s->changed();
          }
        }),
        true);
    return;
  }
  PopupMenu m;
  m.addItem(5, ins ? "Open instrument" : "Audition sample");
  m.addItem(8, "Piano Roll");
  m.addItem(7, "Rename");
  m.addItem(6, "Mixer number");
  m.addItem(3, "Routing list");
  m.addItem(4, "Focus mixer");
  m.addItem(9, "Replace sample", !ins);
  m.addItem(10, "Split KKD to Mixer", ins > 0 && !song.lanes[ins - 1].sound.valid());
  PopupMenu colors, notes, fill;
  for (int j = 0; j < 6; j++)
    colors.addColouredItem(40 + j, StringArray{"Teal", "Blue", "Lavender", "Rose", "Amber", "Green"}[j],
                           tintFor(j));
  m.addSubMenu("Channel colour", colors);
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
  if (ins) {
    PopupMenu options;
    options.addItem(100, "KingKDrums / system installation");
    for (int j = 0; j < int(catalog.size()); j++)
      if (catalog[j].isInstrument && !blocked(catalog[j]))
        options.addItem(101 + j,
                        catalog[j].name + " " + catalog[j].version + " " + catalog[j].fileOrIdentifier);
    m.addSubMenu("Replace instrument", options);
  }
  menu(m, [this, c, ins](int n) mutable {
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
      splitDrums();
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
                               changed();
                             }
                           });
    } else
      channelAction(c, n);
  });
}
struct Secondary : TextButton {
  using TextButton::TextButton;
  std::function<void(bool)> secondary;
  void mouseDown(const MouseEvent &e) override {
    if (secondary && (e.mods.isMiddleButtonDown() || e.mods.isRightButtonDown()))
      secondary(e.mods.isRightButtonDown());
    else
      TextButton::mouseDown(e);
  }
};
void forkRack() {
  auto old = lane().rack;
  auto freshRack = std::make_shared<Rack>();
  freshRack->id = old->id;
  freshRack->split = old->split;
  freshRack->slots = old->slots;
  lane().rack = freshRack;
}
void splitDrums() {
  if (!projectLoaded() || lane().rack->split || lane().rack->slots.empty())
    return;
  remember();
  forkRack();
  auto rack = lane().rack;
  auto &s = rack->slots;
  engine.suspend();
  auto f = s.front();
  if (f->plugin && f->split()) {
    rack->split = true;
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
      t.pair = j;
      song.lanes.push_back(t);
    }
  } else
    message = "Select a compatible KingKDrums instrument.";
  if (f->plugin)
    f->plugin->prepareToPlay(engine.sr, 512);
  changed();
  engine.resume();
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
    m.addColouredItem(10 + n, "Colour " + String(n + 1), tintFor(n));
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
