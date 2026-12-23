#include "Suite.h"
#include "../../CrownPresets.h"
const Colour snow = Suite::white, grey = Suite::muted, dark = Suite::base, panel(0xff1d1d25);
struct Skin : Suite::Style {
  Font face(float h, bool big = false) { return font(h<16.f?jmin(18.f,h+2.5f):h+1.f, big); }
  Font getTextButtonFont(TextButton&,int height) override {
    return font(jlimit(14.f,18.f,height*.76f));
  }
  Font getComboBoxFont(ComboBox& c) override {
    return font(jlimit(15.f,18.f,c.getHeight()*.74f));
  }
  Skin() { theme(Suite::read("KingKDrums", 2)); }
  void drawLinearSlider(Graphics &g, int x, int y, int w, int h, float v, float a, float b,
                        Slider::SliderStyle style, Slider &s) override {
    if (style != Slider::LinearVertical) {
      LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, v, a, b, style, s);
      return;
    }
    float mid = x + w * .5f;
    g.setColour(Colours::black);
    g.fillRoundedRectangle(mid - 3, y, 6, h, 3);
    g.setColour(grey.darker());
    for (int i = 0; i <= 20; i++)
      g.fillRect(mid - 16, float(y) + h * i / 20.f, i % 5 ? 6.f : 10.f, 1.f);
    ColourGradient steel(Colour(0xffbfc3ca), mid, v - 16, KksTheme::workspace(Colour(0xff52555a)), mid, v + 16, false);
    steel.addColour(.19, KksTheme::workspace(Colour(0xff585a60)));
    steel.addColour(.7, Colour(0xffdbdde0));
    g.setGradientFill(steel);
    g.fillRoundedRectangle(mid - 14, v - 16, 28, 32, 3);
    g.setColour(Colour(0x88ffffff));g.drawRoundedRectangle(mid-14,v-16,28,32,3,.8f);
    g.setColour(dark);
    g.fillRect(mid - 14, v - 2, 28.f, 4.f);
    g.setColour(accent);
    g.fillRect(mid - 14, v - 1, 28.f, 2.f);
  }
};
struct DragKey : TextButton {
  std::function<void()> drag;
  void mouseDrag(const MouseEvent &e) override {
    if (e.getDistanceFromDragStart() > 6 && drag) {
      drag();
      return;
    }
    TextButton::mouseDrag(e);
  }
};
struct TempoBox final : Component {
  struct Arrow final : TextButton {
    bool shift = false;
    void mouseUp(const MouseEvent &e) override {
      shift = e.mods.isShiftDown();
      TextButton::mouseUp(e);
      shift = false;
    }
  };
  Engine &p;
  Skin &palette;
  TextEditor field;
  Arrow down, up;
  bool dirty = false, updating = false;
  std::function<void()> changed;
  explicit TempoBox(Engine &engine, Skin &skin) : p(engine), palette(skin) {
    addAndMakeVisible(field);
    field.setInputRestrictions(7, "0123456789.");
    field.setSelectAllWhenFocused(true);
    field.setJustification(Justification::centred);
    field.setFont(skin.face(16));
    field.setIndents(1, 1);
    field.setColour(TextEditor::backgroundColourId, KksTheme::workspace(Colour(0xff24262c)));
    field.setColour(TextEditor::focusedOutlineColourId, skin.accent);
    field.setColour(TextEditor::textColourId, snow);
    field.onTextChange = [this] {
      if (!updating)
        dirty = true;
    };
    field.onFocusLost = [this] { commit(); };
    field.onReturnKey = [this] {
      commit();
      if (isShowing())
        getParentComponent()->grabKeyboardFocus();
    };
    field.onEscapeKey = [this] {
      dirty = false;
      update(true);
      if (isShowing())
        getParentComponent()->grabKeyboardFocus();
    };
    for (auto *a : {&down, &up}) {
      addAndMakeVisible(a);
      a->setButtonText(a == &down ? "<" : ">");
      a->setTitle(a == &down ? "Decrease BPM" : "Increase BPM");
      a->onClick = [this, a] {
        adjust(a == &down ? -1 : 1, a->shift || ModifierKeys::getCurrentModifiers().isShiftDown());
      };
    }
    field.setExplicitFocusOrder(100);
    field.setTitle("Tempo in BPM");
    update(true);
  }
  void update(bool force = false) {
    bool sync = p.hostRate();
    double host = p.reportedBpm.load();
    down.setEnabled(!sync);
    up.setEnabled(!sync);
    field.setReadOnly(sync);
    if (!force && !sync && (dirty || field.hasKeyboardFocus(true)))
      return;
    if (sync)
      dirty = false;
    double value = sync && host > 0 ? host : double(p.tempo);
    String text = String(value, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
    if (field.getText() != text) {
      updating = true;
      field.setText(text, false);
      updating = false;
    }
    repaint();
  }
  void commit() {
    if (!dirty)
      return;
    String t = field.getText().trim();
    dirty = false;
    if (t.isNotEmpty() && t != "." && t.containsOnly("0123456789.") &&
        t.retainCharacters(".").length() <= 1)
      p.setTempo(std::round(t.getDoubleValue() * 100) / 100);
    update(true);
    if (changed)
      changed();
  }
  void adjust(int direction, bool shift) {
    if (p.hostRate())
      return;
    commit();
    p.setTempo(p.tempo + direction * (shift ? 10 : 1));
    update(true);
    if (changed)
      changed();
  }
  void resized() override {
    auto r = getLocalBounds();
    int w = jmin(35, getHeight());
    r.removeFromRight(42);
    down.setBounds(r.removeFromLeft(w));
    up.setBounds(r.removeFromRight(w));
    field.setBounds(r.reduced(3, 0));
  }
  void paint(Graphics &g) override {
    g.setColour(p.hostRate() ? palette.accent : grey);
    g.setFont(15.f);
    g.drawText(p.hostRate() ? "DAW" : "BPM", getLocalBounds().removeFromRight(40), Justification::centred);
  }
};
#include "Groove.h"
struct View : Component, Timer, FileDragAndDropTarget {
  Engine &p;
  Skin skin;
  Colour &red = skin.accent;
  TooltipWindow tips{this, 650};
  int themeIndex = Suite::read("KingKDrums", 2);
  Image photo = ImageCache::getFromMemory(BinaryData::kit_png, BinaryData::kit_pngSize);
  OwnedArray<Component> items;
  std::unique_ptr<FileChooser> chooser;
  int tab = 0, id = 0, page = 0, note = 36;
  String status = "Ready";
  int prev = -1;
  bool listening = false;
  ComboBox *kit = nullptr, *selector = nullptr, *mixChoice = nullptr;
  const StringArray tabs = {"KIT", "MIXER", "GROOVES", "BUILD", "MAPPING", "LIBRARY", "SETTINGS"};
  const int pos[20][2] = {{278, 254}, {396, 254}, {176, 233}, {172, 275}, {124, 231},
                          {64, 179},  {80, 185},  {58, 165},  {94, 350},  {228, 121},
                          {304, 111}, {396, 107}, {500, 236}, {634, 254}, {129, 66},
                          {481, 42},  {529, 149}, {549, 111}, {653, 87},  {323, 33}};
  TempoBox mainTempo, detailTempo;
  Groove lab{p, skin};
  bool recordingKeys = false;
  int selectedPad = 0;
  StringArray padNames;
  double recordStart = 0;
  String cleanKit;
  String signature() {
    const ScopedLock lock(p.getCallbackLock());
    auto state = p.state();
    String result;
    for (auto *e : state->getChildWithTagNameIterator("strip"))
      result += e->toString();
    return result;
  }
  void switchKit(int i, File f = {}, bool confirmed = false) {
    if (!confirmed && (signature() != cleanKit || f != File())) {
      if (kit)
        kit->setSelectedItemIndex(p.kit, dontSendNotification);
      AlertWindow::showOkCancelBox(
          MessageBoxIconType::QuestionIcon, "Change kit?",
          "Save a recovery copy of this kit and continue?", "Save and switch", "Cancel", this,
          ModalCallbackFunction::create([self = SafePointer<View>(this), i, f](int n) {
            if (self && n)
              self->switchKit(i, f, true);
          }));
      return;
    }
    if (confirmed) {
      auto dir = home().getChildFile("Recovery");
      dir.createDirectory();
      auto state = p.state();
      if (!state->writeTo(dir.getNonexistentChildFile("Before switch", ".kkd"))) {
        status = "Could not save backup";
        return;
      }
    }
    if (f == File())
      p.factory(i);
    else {
      auto xml = parseXML(f);
      if (!xml || !p.recall(*xml, f.getParentDirectory())) {
        status = "Unreadable kit";
        return;
      }
      lab.past.clear();
      lab.future.clear();
      lab.pull();
    }
    cleanKit = signature();
    p.preview = 2;
    status = p.missing.size() ? String(p.missing.size()) + " missing. Use Relink"
                              : "Loaded " + (f == File() ? kits[i] : f.getFileName());
    later();
  }
  void playPad(int i) {
    if (!isPositiveAndBelow(i, 29))
      return;
    int piece = p.pads[i];
    p.padVel[piece] = p.padStrength;
    selectedPad = i;
    if (recordingKeys) {
      const ScopedLock guard(p.getCallbackLock());
      auto &c = lab.clip();
      double t = (p.play || p.hostPlaying)
                     ? p.beat
                     : ((Time::getMillisecondCounterHiRes() - recordStart) * p.effectiveRate() / 60000.);
      if (c.to > c.from)
        t = c.from + std::fmod(t, c.to - c.from);
      else
        t = std::fmod(t, c.length);
      if (c.notes.size() < 32000)
        c.notes.push_back({jmax(0., t), gm[piece], p.padStrength});
    }
    repaint();
  }
  void perform(bool b) {
    p.keyboard = b;
    if (!b) {
      recordingKeys = false;
      p.panic05 = true;
    }
    later();
  }

  TextButton *transport = nullptr;
  TextButton *pads05[12]{};
  bool spaceDown = false;
  bool startupFocus = JUCEApplicationBase::isStandaloneApp();
  void updateTempo() {
    mainTempo.update();
    detailTempo.update();
  }
  void updateTransport() {
    bool sync = p.sync();
    bool running = sync ? p.hostPlaying.load() : p.play;
    transport->setEnabled(!sync);
    transport->setButtonText(sync ? (running ? "DAW on" : "DAW off") : (running ? "Stop" : "Play"));
    transport->setToggleState(running, dontSendNotification);
  }
  bool handleSpace(const KeyPress &k, Component *focus) {
    if (!k.isKeyCode(KeyPress::spaceKey) || k.getModifiers().isAnyModifierKeyDown() || p.sync())
      return false;
    if (!focus || !(focus == this || isParentOf(focus) || focus == getParentComponent()))
      return false;
    if (dynamic_cast<TextEditor *>(focus) || focus->findParentComponentOfClass<TextEditor>() ||
        Component::getCurrentlyModalComponent())
      return false;
    if (!spaceDown) {
      spaceDown = true;
      p.togglePreview();
      updateTransport();
    }
    return true;
  }
  bool keyPressed(const KeyPress &k) override {
    return handleSpace(k, Component::getCurrentlyFocusedComponent());
  }
  bool keyStateChanged(bool) override {
    if (!KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey))
      spaceDown = false;
    return false;
  }
  Suite::PresetBank bankMenu;
  void requestOutputs(){
    bool native=false;
   #if JUCE_WINDOWS
    auto child=static_cast<HWND>(getWindowHandle());
    auto host=GetAncestor(child,GA_ROOT);
    native=child&&host&&GetPropW(host,L"KingKStudio.KitReturns.1")!=nullptr;
   #endif
    const bool standalone=p.wrapperType==AudioProcessor::wrapperType_Standalone;
    auto options=MessageBoxOptions().withTitle("Split KKD to Mixer")
      .withMessage(native?"Create twelve separate returns for this kit, or edit mixer destinations.":
        standalone?"Virtual mixer returns require the VST3 instrument. Load KingKDrums in KingKStudio or a multi-output host.":
        "Enable the twelve stereo output buses in your DAW and assign each to one return. Confirm sets the kit output map. Edit opens the KKD mixer.");
    if(standalone){AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Split KKD to Mixer",options.getMessage());return;}
    AlertWindow::showAsync(options.withButton("Confirm").withButton("Edit").withButton("Cancel"),
      [safe=SafePointer<View>(this),native](int choice){
        if(!safe||(choice!=1&&choice!=2))return;
       #if JUCE_WINDOWS
        if(native){
          auto h=static_cast<HWND>(safe->getWindowHandle());auto root=GetAncestor(h,GA_ROOT);
          if(h&&root&&GetPropW(root,L"KingKStudio.KitReturns.1"))
            PostMessageW(root,RegisterWindowMessageW(L"KingKStudio.KitReturns.1"),WPARAM(h),choice);
          return;
        }
       #endif
        if(choice==1)safe->p.outputs(true);
        else safe->tab=1;
        safe->later();
      });
  }
  View(Engine &e) : p(e), mainTempo(e, skin), detailTempo(e, skin) {
    themeIndex=KksTheme::resolve(Suite::pref("KingKDrums"),Suite::read("KingKStudio DAW",0),2);
    skin.theme(themeIndex);
    bankMenu.attach(e,*this,"KingKDrums",{866,644,106,26},[this]{later();});
    setLookAndFeel(&skin);
    setWantsKeyboardFocus(true);
    setExplicitFocusOrder(1);
    cleanKit = signature();
    for (auto c : String("ZXCVBNMQWERTYUIOP"))
      padNames.add(String::charToString(c));
    for (int i = 0; i < 10; i++)
      padNames.add("Num " + String(i));
    padNames.add("Num .");
    padNames.add("Enter");
    addChildComponent(lab);
    lab.setBounds(29, 133, 1098, 413);
    lab.refresh = [this] { repaint(); };
    addAndMakeVisible(mainTempo);
    addChildComponent(detailTempo);
    mainTempo.setBounds(779, 74, 186, 34);
    mainTempo.changed = detailTempo.changed = [this] { updateTempo(); };
    refresh();
    startTimerHz(25);
  }
  ~View() override {
    stopTimer();
    setLookAndFeel(nullptr);
  }
  template <class T> T *widget(T *c, Rect r) {
    items.add(c);
    addAndMakeVisible(c);
    c->setBounds(r);
    return c;
  }
  TextButton *button(String s, Rect r, std::function<void()> fn, bool on = false) {
    auto b = widget(new TextButton(s), r);
    b->setToggleState(on, dontSendNotification);
    b->onClick = fn;
    return b;
  }
  ComboBox *combo(const StringArray &list, int sel, Rect r, std::function<void(int)> fn) {
    auto c = widget(new StepChoice, r);
    c->addItemList(list, 1);
    c->setSelectedItemIndex(sel, dontSendNotification);
    c->onChange = [c, fn] {
      int j = c->getSelectedItemIndex();
      if (j >= 0)
        fn(j);
    };
    return c;
  }
  void label(Graphics &g, String s, Rect r, float h = 15, Colour c = snow, bool big = false,
             int just = Justification::centredLeft) {
    auto face=skin.face(h,big);
    g.setFont(face.withHeight(jmin(float(r.getHeight()),face.getHeight())));
    g.setColour(c);
    g.drawFittedText(s, r, just, 1, .75f);
  }
  void box(Graphics &g, Rect r, Colour c = panel) {
    g.setColour(c);
    g.fillRoundedRectangle(r.toFloat(), 7);
  }
  void later() {
    MessageManager::callAsync([self = SafePointer<View>(this)] {
      if (self)
        self->refresh();
    });
  }
  void pick(int n, bool sound = true) {
    id = n;
    if (sound && n < 20)
      p.preview = n;
    later();
  }
  static Rect cell(int k, int count) {
    int n = jmin(3, count - 3 * (k / 3));
    return {854 + 47 * (3 - n) + 95 * (k % 3), 192 + 107 * (k / 3), 94, 105};
  }
  Slider *slider(float &v, float a, float b, Rect r, String suffix = "", bool vertical = false,
                 int key = -1, int channel = -1) {
    bool rotary = key >= 0 && !vertical && r.getHeight() > 60;
    auto s = widget(new Slider, r);
    s->setSliderStyle(vertical ? Slider::LinearVertical
                      : rotary ? Slider::RotaryHorizontalVerticalDrag
                               : Slider::LinearHorizontal);
    bool pct = key == Pan || key == Comp || key == Punch || key == Drive || key == Layer || key == OH ||
               key == Room;
    s->setRange(a, b, pct ? .001 : b - a > 30 ? .1 : .01);
    s->setSliderSnapsToMousePosition(false);
    s->setMouseDragSensitivity(210);
    s->setVelocityModeParameters(.65, 1, 0, true, ModifierKeys::shiftModifier);
    s->setTextBoxStyle(vertical || rotary ? Slider::TextBoxBelow : Slider::TextBoxRight, false,
                       vertical ? 64 : 80, 21);
    if (pct)
      suffix = "%";
    s->textFromValueFunction = [pct, suffix](double x) {
      return String(x * (pct ? 100 : 1), pct || suffix == " dB" || suffix == " ms" ? 1 : 2) + suffix;
    };
    Component::SafePointer<Slider> safe(s);
    s->valueFromTextFunction = [safe, pct, suffix, a, b](String str) {
      str = str.trim();
      if (suffix.isNotEmpty() && str.endsWithIgnoreCase(suffix.trim()))
        str = str.dropLastCharacters(suffix.trim().length()).trim();
      str = str.replaceCharacter(',', '.');
      auto digits = str.trimCharactersAtStart("+-");
      if (str.length() - digits.length() > 1 || !digits.containsAnyOf("0123456789") ||
          !digits.containsOnly("0123456789.") || digits.indexOf(".") != digits.lastIndexOf("."))
        return safe ? safe->getValue() : 0.;
      return jlimit(double(a), double(b), str.getDoubleValue() / (pct ? 100. : 1.));
    };
    s->setValue(v, dontSendNotification);
    s->updateText();
    Strip defaults;
    if (key >= 0)
      Engine::stripDefaults(channel, p.kit, defaults.p);
    s->setDoubleClickReturnValue(true, key >= 0 ? defaults.p[key] : 0.f);
    s->setTooltip((key >= 0 ? params[key] : String("Variation")) +
                  " • Shift-drag for fine control, double-click to reset, click value to type");
    if(key>=0&&channel>=0){s->getProperties().set("strip",channel);s->getProperties().set("mixKey",key);}
    s->onValueChange = [this, s, &v] {
      const ScopedLock lock(p.getCallbackLock());
      v = float(s->getValue());
    };
    return s;
  }
  void param(int ch, int k, Rect r) {
    slider(p.mix[ch].p[k], lo[k], hi[k], r,
           k == Gain || k == Low || k == Air ? " dB"
           : k == Tune                       ? " st"
           : k == Decay                      ? " s"
           : k == Fade                       ? " ms"
                                             : "",
           false, k, ch);
  }
  void choose(String pattern, bool save, std::function<void(File)> fn, bool dir = false) {
    home().createDirectory();
    chooser = std::make_unique<FileChooser>(save ? "Save" : "Open", home(), pattern);
    chooser->launchAsync(
        (save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
              : FileBrowserComponent::openMode) |
            (dir ? FileBrowserComponent::canSelectDirectories : FileBrowserComponent::canSelectFiles),
        [this, fn](const FileChooser &c) {
          auto f = c.getResult();
          if (f != File()) {
            fn(f);
            later();
          }
        });
  }
  void result(bool ok) { status = ok ? "Done" : "Check file format or missing samples"; }
  std::function<void(File)> review, savePath;
  std::function<void(File, Point<int>, bool)> drop;
  void load(File f, bool layer = false) {
    if (review && (f.isDirectory() || f.hasFileExtension("zip;sfz"))) {
      review(f);
      return;
    }
    if (f.hasFileExtension("mid;midi")) {
      result(p.importMidi(f));
      tab = 2;
    } else if (f.hasFileExtension("kkd")) {
      switchKit(0, f);
    } else if (f.hasFileExtension("sfz")) {
      status = String(p.sfz(f)) + " SFZ regions added";
    } else if (f.hasFileExtension("csv")) {
      p.readMap(f.loadFileAsString());
      status = "Map loaded";
    } else {
      result(p.addFile(f, id, layer, true));
      p.preview = id;
    }
  }
  bool isInterestedInFileDrag(const StringArray &) override { return true; }
  void filesDropped(const StringArray &files, int x, int y) override {
    if (files.size()) {
      File f(files[0]);
      if (drop && audioFile(f))
        drop(f, {x, y}, ModifierKeys::getCurrentModifiers().isShiftDown());
      else
        load(f);
    }
    later();
  }
  void refresh() {
    for (auto &pad : pads05)
      pad = nullptr;
    bool focused = hasKeyboardFocus(true);
    items.clear();
    mixChoice=nullptr;
    if(tab==0||tab==1||tab==3){
      mixChoice=combo(mixReadyNames,p.mixReady.load(),tab==1?Rect{365,522,292,34}:Rect{573,606,256,27},
        [this](int index){p.selectMix(index);later();});
      mixChoice->setName(tab==1?"Mixer Preset":"Mix Ready Presets");
      mixChoice->setTextWhenNothingSelected("Current kit mix");
      mixChoice->setTooltip("Process individual drums before stereo or split output");
    }
    detailTempo.setVisible(tab == 2 || tab == 6);
    if (tab != 1 && id > 19)
      id = 0;
    prev = p.kit;
    for (int i = 0; i < tabs.size(); i++)
      button(
          tabs[i], {231 + 89 * i, 11, 85, 42},
          [this, i] {
            tab = i;
            later();
          },
          tab == i);
    auto* appearance=combo(Suite::themes(), themeIndex, {856, 11, 139, 42}, [this](int) {
    });
    KksTheme::bind(*appearance,Suite::pref("KingKDrums"),2,[this] {
      themeIndex=KksTheme::resolve(Suite::pref("KingKDrums"),Suite::read("KingKStudio DAW",0),2);
      skin.theme(themeIndex);
      for (auto *t : {&mainTempo, &detailTempo})
        t->field.setColour(TextEditor::focusedOutlineColourId, red);
      sendLookAndFeelChange();
      repaint();
    });
    button("Open", {1000, 11, 60, 42}, [this] { choose("*.kkd", false, [this](File f) { load(f); }); });
    button("Save kit", {1065, 11, 82, 42}, [this] {
      choose("*.kkd", true, [this](File f) {
        auto x = p.state();
        result(x && x->writeTo(f.withFileExtension("kkd")));
        cleanKit = signature();
        if (savePath)
          savePath(f.getParentDirectory());
      });
    });
    button("Split to Mixer",{387,639,188,36},[this]{requestOutputs();});
    kit = combo(kits, p.kit, {51, 74, 180, 34}, [this](int i) { switchKit(i); });
    button("<", {19, 74, 29, 34}, [this] { switchKit((p.kit + 3) % 4); });
    button(">", {234, 74, 29, 34}, [this] { switchKit((p.kit + 1) % 4); });
    lab.setVisible(tab == 2);
    if (tab == 2)
      lab.pull();
    selector = combo(tab == 1 ? drums : StringArray(drums.begin(), 20), id, {280, 74, 190, 34},
                     [this](int i) { pick(i); });
    button("Audition", {480, 74, 90, 34}, [this] {
      if (id < 20)
        p.preview = id;
    });
    transport = button("Play", {975, 74, 80, 34}, [this] {
      p.togglePreview();
      updateTransport();
    });
    updateTransport();
    updateTempo();
    if (focused && !hasKeyboardFocus(true) && isShowing())
      grabKeyboardFocus();
    button("Panic", {1062, 74, 83, 34}, [this] {
      const ScopedLock lock(p.getCallbackLock());
      p.play = p.follow = false;
      p.silence();
      later();
    });
    if (tab == 0 || tab == 3) {
      int keys[] = {Gain, Pan, Tune, Decay, Fade, Layer, OH, Room};
      for (int k = 0; k < 8; k++)
        param(id, keys[k], cell(k, 8).withTrimmedTop(17));
      button("Replace", {865, 542, 126, 34},
             [this] { choose("*.wav;*.ogg;*.flac", false, [this](File f) { load(f); }); });
      button("Add layer", {999, 542, 129, 34},
             [this] { choose("*.wav;*.ogg;*.flac", false, [this](File f) { load(f, true); }); });
      button("Restore factory drum", {865, 585, 263, 32}, [this] {
        const ScopedLock lock(p.getCallbackLock());
        p.silence();
        p.zones[id].clear();
        later();
      });
      if (tab == 3) {
        for (int i = 0; i < 20; i++)
          button(
              drums[i], {38 + i % 4 * 197, 195 + i / 4 * 64, 184, 47}, [this, i] { pick(i); }, i == id);
        button("Import SFZ", {38, 535, 176, 39},
               [this] { choose("*.sfz", false, [this](File f) { load(f); }); });
        button("Review kit folder", {224, 535, 222, 39}, [this] { folder(); });
        button("Save portable kit", {457, 535, 213, 39}, [this] { portable(); });
      }
    }
    if (tab == 1) {
      for (int j = 0; j < 8; j++) {
        int i = page * 8 + j;
        if (i >= 23)
          break;
        int x = 24 + j * 101;
        button(drums[i], {x, 148, 91, 30}, [this, i] { pick(i, false); }, i == id);
        slider(p.mix[i].p[Gain], -60, 12, {x + 2, 209, 65, 267}, " dB", true, Gain, i);
        button(
            "M", {x + 5, 487, 37, 29},
            [this, i] {
              const ScopedLock lock(p.getCallbackLock());
              p.mix[i].mute ^= true;
              later();
            },
            p.mix[i].mute);
        button(
            "S", {x + 48, 487, 37, 29},
            [this, i] {
              const ScopedLock lock(p.getCallbackLock());
              p.mix[i].solo ^= true;
              later();
            },
            p.mix[i].solo);
      }
      for (int j = 0; j < 3; j++)
        button(
            StringArray{"Shells & hats", "Toms & crashes", "Cymbals & buses"}[j],
            {32 + 266 * j, 564, 255, 39},
            [this, j] {
              page = j;
              later();
            },
            j == page);
      for (int k = 0; k < 7; k++)
        param(id, k, cell(k, 7).withTrimmedTop(17));
      button(
          "Invert phase", {866, 519, 260, 31},
          [this] {
            const ScopedLock lock(p.getCallbackLock());
            p.mix[id].flip ^= true;
            later();
          },
          p.mix[id].flip);
      StringArray buses = returns04;
      if (id != 22)
        combo(buses, p.mix[id].bus, {866, 565, 260, 31}, [this](int n) {
          const ScopedLock lock(p.getCallbackLock());
          p.mix[id].group = -1;
          p.stereoOnly = false;
          p.mix[id].bus = n;
        });
    }
    if (tab == 2) {

      button("+ Part", {38, 598, 85, 26}, [this] {
        const ScopedLock lock(p.getCallbackLock());
        p.song.push_back(p.pattern);
      });
      button("Undo part", {130, 598, 96, 26}, [this] {
        const ScopedLock lock(p.getCallbackLock());
        if (!p.song.empty())
          p.song.pop_back();
      });
      button(
          "Song mode", {232, 598, 115, 26},
          [this] {
            const ScopedLock lock(p.getCallbackLock());
            p.arrange = !p.arrange;
            p.beat = 0;
            later();
          },
          p.arrange);
      button("Import MIDI", {38, 557, 143, 41},
             [this] { choose("*.mid;*.midi", false, [this](File f) { load(f); }); });
      button("Export MIDI", {192, 557, 143, 41}, [this] {
        choose("*.mid", true, [this](File f) { result(p.exportMidi(f.withFileExtension("mid"))); });
      });
      auto d = widget(new DragKey, {349, 557, 223, 41});
      d->setButtonText("Drag MIDI to DAW");
      d->drag = [this] {
        auto f =
            File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("KingKDrums", ".mid");
        if (p.exportMidi(f))
          DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
      };
      detailTempo.setBounds(842, 561, 270, 31);
    }
    if (tab == 4) {
      combo(maps, p.mode, {50, 214, 300, 37}, [this](int m) {
        p.mapping(m);
        later();
      });
      StringArray nums;
      for (int i = 0; i < 128; i++)
        nums.add("Note " + String(i));
      combo(nums, note, {370, 214, 155, 37}, [this](int i) {
        note = i;
        later();
      });
      StringArray targets{"Unassigned"};
      for (int i = 0; i < 20; i++)
        targets.add(drums[i]);
      targets.add("Choke cymbals");
      targets.add("Percussion");
      for(int k=44;k<=46;++k)targets.add(piece(k));
      combo(targets,
            p.map[note]>=44&&p.map[note]<=46?p.map[note]-21:
            p.map[note] == 40   ? 22
            : p.map[note] >= 20 ? 21
                                : p.map[note] + 1,
            {545, 214, 241, 37}, [this](int i) {
              const ScopedLock lock(p.getCallbackLock());
              p.map[note] = i>=23?i+21:i == 22 ? 40 : i == 21 ? 99 : i - 1;
            });
      button(
          p.learn >= 0 ? "Listening..." : "Learn selected", {804, 214, 240, 37},
          [this] {
            p.learn = p.learn >= 0 ? -1 : id;
            listening = p.learn >= 0;
            later();
          },
          p.learn >= 0);
      button("E-kit response", {48,594,167,34},[this]{
        auto* w=new AlertWindow("E-kit response","CC4 closes toward 127. Snare uses recorded zones where available. Untagged hits use modeled position.",MessageBoxIconType::NoIcon);
        auto field=[w](String name,int v){w->addTextEditor(name,String(v),name);};
        field("Open through",p.pedalLow);field("Closed above",p.pedalHigh);field("Velocity curve %",p.curve);
        field("Position CC (-1 off)",p.snareCC);field("Center to edge 0-127",p.position);
        w->addComboBox("pedal",{"Off","On"},"Pedal chick and splash");w->getComboBoxComponent("pedal")->setSelectedId(p.pedalSounds?2:1);
        w->addButton("Save",1);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<View>(this),w](int ok){
          if(!ok||!s)return;auto val=[w](String name){return w->getTextEditorContents(name).getIntValue();};
          auto& a=s->p;const ScopedLock lock(a.getCallbackLock());
          a.pedalLow=jlimit(0,125,val("Open through"));a.pedalHigh=jlimit(a.pedalLow+1,126,val("Closed above"));
          a.curve=jlimit(30,250,val("Velocity curve %"));a.snareCC=jlimit(-1,119,val("Position CC (-1 off)"));
          a.position=jlimit(0,127,val("Center to edge 0-127"));a.pedalSounds=w->getComboBoxComponent("pedal")->getSelectedId()==2;
        }),true);
      });
      button("Mic bleed", {225,594,165,34},[this]{
        if(id>=20)return;
        auto* w=new AlertWindow(drums[id]+" / simulated bleed","Direct crossfeed in %. Recorded room and overhead levels are on the Kit page.",MessageBoxIconType::NoIcon);
        for(int j=0;j<2;j++)if(id!=2*j)w->addTextEditor(String(j),String(p.leak[id][j]),j?"Snare mic":"Kick mic");
        w->addButton("Apply",1);w->addButton("Cancel",0);
        w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<View>(this),w,src=id](int ok){
          if(!s||!ok)return;const ScopedLock lock(s->p.getCallbackLock());
          for(int j=0;j<2;j++)if(src!=2*j)s->p.leak[src][j]=jlimit(0,100,w->getTextEditorContents(String(j)).getIntValue());
        }),true);
      });
      button("Import CSV", {48, 542, 165, 40},
             [this] { choose("*.csv", false, [this](File f) { load(f); }); });
      button("Export CSV", {225, 542, 165, 40}, [this] {
        choose("*.csv", true,
               [this](File f) { result(f.withFileExtension("csv").replaceWithText(p.mapText())); });
      });
    }
    if (tab == 5) {
      button("Open kit", {49, 476, 170, 39},
             [this] { choose("*.kkd", false, [this](File f) { load(f); }); });
      button("Import folder", {231, 476, 170, 39}, [this] { folder(); });
      button("Portable kit", {413, 476, 170, 39}, [this] { portable(); });
      button("Factory files", {595, 476, 170, 39}, [] { root().revealToUser(); });
    }
    if (tab == 6) {
      slider(p.human, 0, .5, {292, 209, 360, 36});
      detailTempo.setBounds(292, 270, 260, 36);
      button(
          "Follow DAW transport", {292, 336, 324, 37},
          [this] {
            const ScopedLock lock(p.getCallbackLock());
            p.follow = !p.follow;
            p.play = false;
            p.beat = 0;
            later();
          },
          p.sync())
          ->setEnabled(p.wrapperType != AudioProcessor::wrapperType_Standalone);
      button("Host BPM",{561,270,108,36},[this]{
        const ScopedLock lock(p.getCallbackLock());p.tempoLink=!p.tempoLink;later();
      },p.hostRate())->setEnabled(!p.sync()&&p.wrapperType==AudioProcessor::wrapperType_VST3);
      param(22, Gain, {292, 396, 360, 35});
      combo(padNames, selectedPad, {710, 230, 148, 32}, [this](int i) {
        selectedPad = i;
        later();
      });
      combo(StringArray(drums.begin(), 20), p.pads[selectedPad], {864, 230, 220, 32}, [this](int i) {
        p.pads[selectedPad] = i;
        playPad(selectedPad);
      });
      button("MIDI Learn", {710, 269, 161, 29}, [this] {
        p.learn = p.pads[selectedPad];
        listening = true;
      });
      button("Strike", {878, 269, 136, 29}, [this] { playPad(selectedPad); });
      for (int i = 0; i < 12; i++) {
        int pad = 17 + std::array<int, 12>{7, 8, 9, 4, 5, 6, 1, 2, 3, 0, 10, 11}[i];
        pads05[i] = button(
            padNames[pad] + "  " + drums[p.pads[pad]],
            {699 + 141 * (i % 3), 310 + 58 * (i / 3), 137, 54},
            [this, pad] {
              selectedPad = pad;
              playPad(pad);
              later();
            },
            selectedPad == pad);
      }
    }
    repaint();
  }
  void folder() {
    choose("*", false, [this](File f) { load(f); }, true);
  }
  void portable() {
    choose("*.kkd", true, [this](File f) {
      auto folder = f.getParentDirectory().getNonexistentChildFile(f.getFileNameWithoutExtension(), "");
      if (folder.createDirectory().failed()) {
        result(false);
        return;
      }
      auto x = p.state(folder);
      result(x && x->writeTo(folder.getChildFile("Kit.kkd")));
    });
  }
  int appearanceTick=0;
  void timerCallback() override {
    if(++appearanceTick>=25){appearanceTick=0;
      int t=KksTheme::resolve(Suite::pref("KingKDrums"),Suite::read("KingKStudio DAW",0),2);
      if(t!=themeIndex){themeIndex=t;skin.theme(t);sendLookAndFeelChange();repaint();}}
    if (startupFocus && isShowing() && Process::isForegroundProcess()) {
      startupFocus = false;
      if (!mainTempo.field.hasKeyboardFocus(true) && !detailTempo.field.hasKeyboardFocus(true))
        grabKeyboardFocus();
    }
    if (spaceDown && !KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey))
      spaceDown = false;
    updateTempo();
    updateTransport();
    if (tab == 1)
      for (auto *c : items)
        if (auto *s = dynamic_cast<Slider *>(c); s && s->getProperties().contains("strip") &&
                                                 !s->isMouseButtonDown() && !s->hasKeyboardFocus(true))
          s->setValue(p.mix[int(s->getProperties()["strip"])].p[int(s->getProperties()["mixKey"])], dontSendNotification);
    for (auto &a : p.flash)
      a = a.load() * .78f;
    for (auto &a : p.meters)
      a = a.load() * .86f;
    if (tab == 6)
      for (int i = 0; i < 12; i++)
        if (pads05[i]) {
          int key = 17 + std::array<int, 12>{7, 8, 9, 4, 5, 6, 1, 2, 3, 0, 10, 11}[i];
          pads05[i]->setToggleState(p.flash[p.pads[key]] > .03f, dontSendNotification);
        }
    if(mixChoice&&mixChoice->getSelectedItemIndex()!=p.mixReady.load())
      mixChoice->setSelectedItemIndex(p.mixReady.load(),dontSendNotification);
    if (lab.isVisible())
      lab.repaint();
    if (listening && p.learn < 0) {
      listening = false;
      note = jlimit(0, 127, p.last.load());
      later();
    } else if (prev != p.kit)
      later();
    repaint();
  }
  int under=-1;
  // Normalized to the original 720 x 405 reference plate, shared by drops and audition.
  int locate(Point<float> at,float* pressure=nullptr)const{
    float x=(at.x-18)*720/813,y=(at.y-149)*405/457;
    struct Head{int id;float x,y,rx,ry;};
    static constexpr Head heads[]={
      {5,64,179,56,38},{8,94,350,23,54},{2,175,239,57,40},
      {9,230,123,33,24},{10,304,111,39,30},{11,397,108,52,35},
      {12,499,235,58,42},{13,635,252,71,49},{19,322,31,32,15},
      {18,658,94,62,52},{14,129,65,91,63},{15,479,44,70,43},
      {16,546,137,79,54},{0,273,254,57,54},{1,392,254,56,54},
      {0,277,321,24,47},{1,392,321,24,47}};
    for(auto h:heads){
      float d=std::hypot((x-h.x)/h.rx,(y-h.y)/h.ry);
      if(d>1.f)continue;
      if(pressure)*pressure=1.f-d;
      if(h.id==2&&d>.8f)return x<144?4:3;
      if(h.id==5)return y<170?7:x>73?6:5;
      if(h.id==16&&std::hypot(x-549,y-116)<17)return 17;
      return h.id;
    }
    return -1;
  }
  int pieceAt(const MouseEvent& e)const{
    if(tab!=0||!Rectangle<int>(18,149,813,457).contains(e.getPosition()))return -1;
    return locate(e.position);
  }
  void mouseMove(const MouseEvent& e)override{
    int target=pieceAt(e);
    if(target!=under){under=target;setMouseCursor(target>=0?MouseCursor::PointingHandCursor:MouseCursor::NormalCursor);repaint();}
  }
  void mouseExit(const MouseEvent&)override{under=-1;setMouseCursor(MouseCursor::NormalCursor);repaint();}
  void mouseDown(const MouseEvent &e) override {
    grabKeyboardFocus();if(tab!=0)return;
    float force=0;int which=locate(e.position,&force);if(which<0)return;
    if(e.mods.isShiftDown())force=.16f;
    if(e.mods.isCtrlDown())force=1;
    pick(which,false);
    p.preview=which|(jlimit(1,127,roundToInt(28+force*99))<<8);
  }
  void meter(Graphics &g, Rect r, int i) {
    box(g, r, dark);
    float a = jlimit(0.f, 1.f, (Decibels::gainToDecibels(p.meters[i].load()) + 55) / 55);
    g.setGradientFill(
        ColourGradient(red, r.getX(), r.getY(), Colour(0xff71ddb7), r.getX(), r.getBottom(), false));
    g.fillRect(r.removeFromBottom(int(a * r.getHeight())));
  }
  void paint(Graphics &g) override {
    g.fillAll(dark);
    box(g, {0, 0, 1160, 64}, panel);
    skin.brand(g, "DRUMS", "Acoustic Drum Instrument");
    g.setColour(red);
    g.fillRect(0, 62, 1160, 2);
    label(g, p.clips[p.pattern].name, {590, 74, 184, 34}, 16);

    box(g, {18, 127, tab <= 1 || tab == 3 ? 813 : 1127, 502});
    if (tab == 0) {
      g.setImageResamplingQuality(Graphics::highResamplingQuality);
      g.drawImage(photo, Rectangle<float>(18, 149, 813, 457), RectanglePlacement::stretchToFit);
      for (int j = 0; j < 20; j++) {
        float a = p.flash[j].load();
        if (a < .025f && j != id && j!=under)
          continue;
        float x = 18 + pos[j][0] * 813.f / 720, y = 149 + pos[j][1] * 457.f / 405;
        float d = 11 + 22 * a;
        g.setGradientFill(ColourGradient(red.withAlpha(j==under?.56f:.36f*a),x,y,red.withAlpha(0.f),x+46,y,true));
        g.fillEllipse(x-46,y-46,92,92);
        g.setColour(red.withAlpha(a * .23f));
        g.fillEllipse(x - d, y - d, 2 * d, 2 * d);
        g.setColour(j==under?snow:j == id ? red : snow.withAlpha(a));
        g.drawEllipse(x - d, y - d, 2 * d, 2 * d, 2);
        if (j == id) {
          g.setColour(snow);
          g.fillEllipse(x - 3, y - 3, 6, 6);
        }
      }
      label(g, "  PERFORMANCE   /   Click a drum to audition", {28, 127, 493, 22}, 13, grey);
      label(g,drums[under>=0?under:id].toUpperCase(),{536,127,282,22},14,under>=0?snow:red,true);
      g.setColour(snow.withAlpha(.22f));g.drawRoundedRectangle(18.f,149.f,813.f,457.f,4.f,1.f);
      label(g, "  CC4    HI-HAT      /      AFTERTOUCH    CHOKE", {28, 606, 359, 22}, 13, grey);
    }
    if(tab==1)label(g,"Mixer Preset",{207,522,150,34},16,snow,true);
    if(tab==0||tab==3)label(g,"Mix Ready Presets",{389,606,181,27},15,snow,true);
    if (tab == 0 || tab == 1 || tab == 3) {
      box(g, {847, 127, 298, 502});
      label(g, drums[id].toUpperCase(), {868, 138, 254, 36}, 24, snow, true);
      label(g,
            tab == 1              ? "CHANNEL STRIP"
            : p.zones[id].empty() ? "FACTORY   /   MULTISAMPLE"
                                  : String(p.zones[id].size()) + " CUSTOM TAKES",
            {869, 170, 250, 22}, 13, red);
      int keys[] = {Gain, Pan, Tune, Decay, Fade, Layer, OH, Room};
      for (int k = 0; k < (tab == 1 ? 7 : 8); k++)
        label(g, params[tab == 1 ? k : keys[k]], cell(k, tab == 1 ? 7 : 8).withHeight(18), 15, snow,
              false, Justification::centred);
    }
    if (tab == 1)
      for (int j = 0; j < 8; j++) {
        int i = page * 8 + j;
        if (i >= 23)
          break;
        int x = 24 + j * 101;
        meter(g, {x + 69, 217, 10, 220}, i);
      }
    if (tab == 2) {
      String chain;
      for (int j : p.song)
        chain << p.clips[j].name << "    >    ";
      label(g,
            chain.isEmpty() ? "Drag ruler to loop   /   Right-click erase   /   Bake commits Feel"
                            : chain,
            {365, 597, 734, 26}, 14, grey);
    }
    if (tab == 3)
      label(g, "KIT BUILDER    /    SELECT A DRUM", {38, 142, 740, 42}, 20, snow, true);
    if (tab == 4) {
      label(g, "MIDI INPUT    /    " + maps[p.mode], {48, 148, 1000, 45}, 22, snow, true);
      for (int i = 0; i < 20; i++) {
        String keys;
        for (int k = 0; k < 128; k++)
          if (p.map[k] == i)
            keys << k << " ";
        label(g, drums[i] + "   " + keys, {49 + i % 4 * 267, 290 + i / 4 * 43, 257, 33}, 16,
              i == id ? red : snow);
      }
      label(g,
            "Last note   " + String(p.last.load()) + "      /      Learn assigns the next hit to " +
                drums[id],
            {410, 540, 695, 40}, 16, grey);
    }
    if (tab == 5) {
      label(g, "FACTORY LIBRARY", {50, 159, 580, 38}, 25, snow, true);
      label(g,
            String(p.lib->count) +
                " / 360 microphone files    •    3 velocity bands    •    2 takes per band",
            {50, 216, 1050, 36}, 19, red);
      label(g, "KingKDrums   /   User library", {50, 268, 1050, 34}, 16, grey);
      label(g, "MuldjordKit   /   DRSKit   /   Naked Drums   /   Big Rusty Drums   /   Frankensnare",
            {50, 322, 1050, 50}, 19);
      label(
          g,
          drums[id] + "    /    " +
              (p.zones[id].empty() ? String("Factory takes") : p.zones[id][0].sound->file.getFileName()),
          {50, 395, 1050, 30}, 17, grey);
    }
    if (tab == 6) {
      label(g, "PERFORMANCE    /    KEY TO ARTICULATION", {699, 156, 415, 38}, 16, red, true);
      label(g, "Assign letters or pads below. Enable Keys in the mixer bar.", {699, 192, 420, 27}, 14,
            grey);
      label(g, "SESSION", {53, 143, 500, 44}, 22, snow, true);
      for (int j = 0; j < 4; j++)
        label(g, StringArray{"Velocity variation", "Internal tempo", "Playback", "Master gain"}[j],
              {54, 208 + j * 63, 216, 38}, 17, grey);
      label(g,
            "Enable stereo outputs in your host before assigning mixer strips. Disabled outputs fold "
            "into Master.",
            {54, 494, 585, 60}, 17);
    }
    skin.footer(g, "KKD     1.0.4", 646);
    label(g, p.lib->count == 360 ? "FACTORY ONLINE" : "CHECK FACTORY BANK", {224, 639, 154, 36}, 14,
          p.lib->count == 360 ? Colour(0xff79d1b4) : red);
    label(g, maps[p.mode] + " / " + String(p.sr / 1000, 1) + " kHz", {580, 639, 142, 36}, 14, grey);
    label(g, status, {726, 639, 135, 36}, 14, snow);
    label(g, "MASTER", {987, 639, 75, 36}, 14, grey);
    g.setColour(panel);
    g.fillRect(1064, 653, 79, 8);
    g.setColour(red);
    g.fillRect(1064, 653, int(jlimit(0.f, 1.f, p.meters[22].load()) * 79), 8);
  }
};
#include "Dock.h"
#include "LibraryPanel.h"
struct Editor : Component, KeyListener, private Timer {
  std::set<int> down;
  static int padFor(int code) {
    if (code == KeyPress::numberPadDecimalPoint || code == KeyPress::numberPadDelete)
      return 27;
    if (code == KeyPress::returnKey)
      return 28;
    if (isPositiveAndBelow(code - KeyPress::numberPad0, 10))
      return 17 + code - KeyPress::numberPad0;
    if (code < 'A' || code > 'Z')
      return -1;
    return String("ZXCVBNMQWERTYUIOP").indexOfChar(juce_wchar(code));
  }
  bool keyPressed(const KeyPress &key, Component *c) override {
    if (key.getModifiers().isAnyModifierKeyDown() || Component::getCurrentlyModalComponent() ||
        wizard.isVisible() || !c || dynamic_cast<TextEditor *>(c) ||
        c->findParentComponentOfClass<TextEditor>())
      return false;
    int code = key.getKeyCode();
    if ((code == KeyPress::leftKey || code == KeyPress::rightKey) && !dynamic_cast<Slider *>(c) &&
        !dynamic_cast<ComboBox *>(c)) {
      int delta = code == KeyPress::leftKey ? -1 : 1;
      if (view.tab == 2)
        view.lab.buttons[delta > 0 ? 1 : 0].onClick();
      else
        view.switchKit((view.p.kit + 4 + delta) % 4);
      return true;
    }
    int i = padFor(code);
    if (!view.p.keyboard || i < 0)
      return false;
    if (down.insert(code).second)
      view.playPad(i);
    return true;
  }
  bool keyStateChanged(bool, Component *) override {
    std::erase_if(down, [](int k) { return !KeyPress::isKeyCurrentlyDown(k); });
    return false;
  }
  void timerCallback() override {
    if (!down.empty() && (!hasKeyboardFocus(true) || !Process::isForegroundProcess())) {
      down.clear();
      view.p.panic05 = true;
    } else
      keyStateChanged(false, this);
  }

  View view;
  Console console;
  Wizard wizard;
  Shelf shelf;
  int side = 168, height = 186, grab = 0;
  Editor(Engine &e) : view(e), console(view), wizard(e), shelf(view, wizard) {
    addKeyListener(this);
    startTimerHz(40);
    setLookAndFeel(&view.skin);
    setWantsKeyboardFocus(true);
    addAndMakeVisible(view);
    addAndMakeVisible(console);
    addAndMakeVisible(shelf);
    addChildComponent(wizard);
    view.review = [this](File f) { shelf.scan(f); };
    view.savePath = [this](File f) { shelf.remember(f); };
    view.drop = [this](File f, Point<int> at, bool layer) {
      if (view.tab != 0)
        return;
      int idx=view.locate(at.toFloat());
      if (idx >= 0 && view.p.addFile(f, idx, layer, true)) {
        view.pick(idx);
        view.status = layer ? "Layer added" : "Piece replaced";
      }
    };
    shelf.addMouseListener(this, true);
    view.setSize(1160, 684);
    setOpaque(true);
    setSize(1338, 875);
  }
  ~Editor() override {
    stopTimer();
    removeKeyListener(this);
    shelf.removeMouseListener(this);
    setLookAndFeel(nullptr);
  }
  bool keyPressed(const KeyPress &key) override {
    return !wizard.isVisible() && Component::getCurrentlyFocusedComponent() == this &&
           view.handleSpace(key, this);
  }
  void resized() override {
    int w = getWidth(), h = getHeight();
    side = jlimit(155, w / 3, side);
    height = jlimit(186, h - 325, height);
    int bottom = console.folded ? 25 : height, x = side + 6;
    shelf.setBounds(0, 0, side, h);
    console.setBounds(x, h - bottom, w - x, bottom);
    float z = jmin((w - x) / 1160.f, (h - bottom - 6) / 684.f);
    view.setTransform(AffineTransform::scale(z).translated(x + (w - x - z * 1160) / 2,
                                                           (h - bottom - 6 - z * 684) / 2));
    wizard.setBounds(getLocalBounds().reduced(38));
  }
  void paint(Graphics &g) override {
    g.fillAll(dark);
    g.setColour(view.red.withAlpha(.52f));
    g.fillRect(side + 2, 0, 2, getHeight());
    g.fillRect(side + 6, console.getY() - 4, getWidth() - side - 6, 2);
  }
  void mouseDown(const MouseEvent &e) override {
    if (e.eventComponent != this)
      return;
    grab = e.x >= side && e.x < side + 6 ? 1 : std::abs(e.y - console.getY()) < 7 ? 2 : 0;
  }
  void mouseDrag(const MouseEvent &e) override {
    if (grab == 1)
      side = e.x;
    if (grab == 2)
      height = getHeight() - e.y;
    if (grab)
      resized();
  }
  void mouseUp(const MouseEvent &e) override {
    grab = 0;
    if (shelf.drag != File() && e.mouseWasDraggedSinceMouseDown()) {
      auto at = e.getEventRelativeTo(&view).getPosition();
      if (view.getLocalBounds().contains(at))
        view.drop(shelf.drag, at, e.mods.isShiftDown());
    }
    shelf.drag = File();
  }
};
AudioProcessorEditor *Engine::createEditor() { return new Suite::InstrumentFrame<Editor,1216,795>(*this,"KingKDrums"); }
