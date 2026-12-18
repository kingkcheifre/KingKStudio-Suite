#pragma once
struct StepChoice : ComboBox {
  void mouseWheelMove(const MouseEvent &, const MouseWheelDetails &w) override {
    if (isEnabled() && getNumItems() && w.deltaY != 0)
      setSelectedItemIndex(
          jlimit(0, getNumItems() - 1, getSelectedItemIndex() + (w.deltaY > 0 ? -1 : 1)),
          sendNotificationSync);
  }
};
struct Groove : Component {
  Engine &p;
  Skin &skin;
  StepChoice list, pieceBox;
  TextEditor search;
  Slider size, seed, knobs[Feel::Count];
  TextButton buttons[16],compose{"Generate"};
  void composeDialog(){
    auto* w=new AlertWindow("Groove composer","Creates editable hits in this groove. Undo restores the previous take.",MessageBoxIconType::NoIcon);
    w->addComboBox("style",{"Rock","Metal / half-time","Dance","Trap","Blast beat"},"Style");
    w->addComboBox("section",{"Verse","Chorus","Transition","Replace ending only"},"Section");
    w->addComboBox("fill",{"1 beat","2 beats","4 beats"},"Ending fill");
    for(auto id:{"style","section","fill"})w->getComboBoxComponent(id)->setSelectedId(1);
    w->addTextEditor("complex","50","Complexity 0-100");
    w->addTextEditor("power","96","Intensity 1-127");
    w->addButton("Generate",1);w->addButton("Variation",2);w->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
    w->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<Groove>(this),w](int result){
      if(!s||!result)return;
      auto& engine=s->p;
      auto index=[w](String key){return w->getComboBoxComponent(key)->getSelectedItemIndex();};
      double tempo=engine.effectiveRate();
      auto next=s->clip();
      auto seed=result==2?1+engine.feel.seed%999999:engine.feel.seed;
      Composer::generate(next,index("style"),index("section"),jlimit(0,100,w->getTextEditorContents("complex").getIntValue()),
        jlimit(1,127,w->getTextEditorContents("power").getIntValue()),seed,tempo,4<<index("fill"));
      s->remember();
      {const ScopedLock lock(engine.getCallbackLock());s->clip()=std::move(next);engine.feel.seed=seed;}
      s->pull();
    }),true);
  }
  StringArray caption{"Velocity", "Timing", "Swing",    "Intensity", "Ghosts",   "Accents",
                      "Hands",    "Fills",  "Hat open", "Tightness", "Humanize", "RR"};
  int page = 0, top = 0, selected = 2, last = -1, origin = -1, historyId = -1;
  bool erase = false, velocity = false, loop = false, autoChange = false;
  struct Snapshot {
    Clip clip;
    Feel feel;
  };
  std::vector<Snapshot> past, future;
  Clip copied;
  std::function<void()> refresh;
  Clip &clip() { return p.clips[p.pattern]; }
  void remember() {
    if (historyId != p.pattern) {
      historyId = p.pattern;
      past.clear();
      future.clear();
    }
    if (past.size() >= 48)
      past.erase(past.begin());
    past.push_back({clip(), p.feel});
    future.clear();
  }
  void undo(bool redo) {
    auto &src = redo ? future : past;
    auto &dst = redo ? past : future;
    if (historyId != p.pattern || src.empty())
      return;
    dst.push_back({clip(), p.feel});
    {
      const ScopedLock guard(p.getCallbackLock());
      clip() = std::move(src.back().clip);
      p.feel = src.back().feel;
      src.pop_back();
    }
    pull();
  }
  void choose(int i) {
    if (!isPositiveAndBelow(i, int(p.clips.size())))
      return;
    {
      const ScopedLock guard(p.getCallbackLock());
      p.pattern = i;
      p.arrange = false;
      p.beat = 0;
      p.reseed();
      if (p.clips[i].bpm && !p.hostRate())
        p.setTempo(p.clips[i].bpm);
      if (p.autoPlay && !p.sync())
        p.play = true;
    }
    page = 0;
    past.clear();
    future.clear();
    pull();
    if (refresh)
      refresh();
  }
  void filter() {
    list.clear(dontSendNotification);
    auto term = search.getText().trim();
    for (int ordinal = 0; ordinal < int(p.clips.size()); ordinal++) {
      int i = (ordinal + 120) % int(p.clips.size());
      auto &c = p.clips[i];
      String n = c.name;
      if (!c.bpm)
        n += "   /   " + String(p.effectiveRate(), 0) + " BPM   " + (c.length == 7 ? "7/8" : "4/4");
      if (term.isEmpty() || n.containsIgnoreCase(term))
        list.addItem(n, i + 1);
    }
    list.setSelectedId(p.pattern + 1, dontSendNotification);
  }
  void pull() {
    filter();
    seed.setValue(p.feel.seed, dontSendNotification);
    size.setValue(clip().length, dontSendNotification);
    for (int i = 0; i < Feel::Count; i++)
      knobs[i].setValue(p.feel.v[i], dontSendNotification);
    buttons[2].setToggleState(p.autoPlay, dontSendNotification);
    buttons[8].setToggleState(clip().expressive, dontSendNotification);
    page = jlimit(0, jmax(0, int(clip().length * 4) - 32), page);
    repaint();
  }
  Groove(Engine &e, Skin &s) : p(e), skin(s) {
    addAndMakeVisible(search);
    search.setTextToShowWhenEmpty("Genre, section, BPM...", grey);
    search.onTextChange = [this] { filter(); };
    search.onReturnKey = [this] {
      if (list.getNumItems())
        choose(list.getItemId(0) - 1);
    };
    search.setBounds(4, 3, 192, 28);
    addAndMakeVisible(list);
    list.setBounds(233, 3, 374, 28);
    list.onChange = [this] { choose(list.getSelectedId() - 1); };
    addAndMakeVisible(pieceBox);
    pieceBox.addItemList(StringArray(drums.begin(), 20), 1);
    pieceBox.setSelectedItemIndex(selected, dontSendNotification);
    pieceBox.setBounds(4, 37, 130, 26);
    pieceBox.onChange = [this] {
      selected = pieceBox.getSelectedItemIndex();
      top = jlimit(0, 10, selected - 4);
      p.preview = selected;
      repaint();
    };
    StringArray names{"<",    ">",    "Auto",      "Undo",   "Redo",   "Copy",    "Paste",  "Quantize",
                      "Feel", "Bake", "Full loop", "< Time", "Time >", "Lanes +", "Lanes -","Limbs"};
    int x = 140;
    for (int i = 0; i < 16; i++) {
      auto &b = buttons[i];
      if(i==15)b.setTooltip("Resolve simultaneous hits for two hands and two feet. Undo restores all notes.");
      addAndMakeVisible(b);
      b.setButtonText(names[i]);
      if (i < 3)
        b.setBounds(i ? 610 + (i - 1) * 35 : 199, 3, i == 2 ? 61 : 31, 28);
      else {
        b.setBounds(x, 37, 68, 26);
        x += 71;
      }
      b.onClick = [this, i] {
        if (i < 2) {
          if (list.getNumItems())
            choose(list.getItemId(
                       jlimit(0, list.getNumItems() - 1, list.getSelectedItemIndex() + (i ? 1 : -1))) -
                   1);
          return;
        }
        if (i == 2) {
          p.autoPlay = !p.autoPlay;
          pull();
          return;
        }
        if (i == 3 || i == 4) {
          undo(i == 4);
          return;
        }
        if (i == 5) {
          copied = clip();
          return;
        }
        if(i==15){
          remember();
          {
            const ScopedLock guard(p.getCallbackLock());
            auto& c=clip();
            Composer::resolve(c,p.effectiveRate());
          }
          pull();return;
        }
        if (i >= 11) {
          if (i <= 12)
            page += i == 11 ? -16 : 16;
          else
            top = jlimit(0, 10, top + (i == 13 ? 5 : -5));
          pull();
          return;
        }
        remember();
        {
          const ScopedLock guard(p.getCallbackLock());
          auto &c = clip();
          if (i == 6 && !copied.notes.empty()) {
            c.notes = copied.notes;
            c.length = copied.length;
            c.from = c.to = 0;
          }
          if (i == 7)
            for (auto &h : c.notes)
              h.beat = jmin(c.length - .25, std::round(h.beat * 4) * .25);
          if (i == 8)
            c.expressive = !c.expressive;
          if (i == 9 && c.expressive) {
            for (auto &h : c.notes)
              h = p.feel.shape(h, c.length);
            std::erase_if(c.notes, [](auto h) { return !h.vel; });
            c.expressive = false;
          }
          if (i == 10)
            c.from = c.to = 0;
        }
        pull();
      };
    }
    for (auto *s : {&size, &seed}) {
      addAndMakeVisible(s);
      s->setTextBoxStyle(Slider::TextBoxRight, false, 85, 22);
      s->setRange(1, s == &size ? 4100 : 999999, s == &size ? .25 : 1);
    }
    size.setBounds(708, 4, 190, 26);
    size.setTextValueSuffix(" beats");
    seed.setBounds(905,4,100,26);
    addAndMakeVisible(compose);compose.setBounds(1008,4,79,26);
    compose.onClick=[this]{composeDialog();};
    seed.setTextValueSuffix(" seed");
    size.onValueChange = [this] {
      remember();
      const ScopedLock guard(p.getCallbackLock());
      auto &c = clip();
      c.length = size.getValue();
      c.from = c.to = 0;
      std::erase_if(c.notes, [&](auto h) { return h.beat >= c.length; });
      page = jmin(page, jmax(0, int(c.length * 4) - 32));
    };
    seed.onValueChange = [this] {
      remember();
      const ScopedLock guard(p.getCallbackLock());
      p.feel.seed = int(seed.getValue());
      clip().expressive = true;
      buttons[8].setToggleState(true, dontSendNotification);
    };
    for (int i = 0; i < Feel::Count; i++) {
      auto &s = knobs[i];
      addAndMakeVisible(s);
      s.setRange(0, 100, i == Feel::RR ? 100 : 1);
      s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      s.setTextBoxStyle(Slider::TextBoxBelow, false, 62, 17);
      s.setDoubleClickReturnValue(true, Feel{}.v[i]);
      s.setBounds(i * 91 + 5, 343, 85, 65);
      s.onDragStart = [this] {
        remember();
        autoChange = true;
      };
      s.onDragEnd = [this] { autoChange = false; };
      s.onValueChange = [this, i] {
        if (!autoChange)
          remember();
        const ScopedLock guard(p.getCallbackLock());
        p.feel.v[i] = int(knobs[i].getValue());
        clip().expressive = true;
        buttons[8].setToggleState(true, dontSendNotification);
      };
    }
    pull();
  }
  int lane(Hit h) {
    if (h.key < 0)
      return p.map[-1 - h.key];
    for (int i = 0; i < 20; i++)
      if (gm[i] == h.key)
        return i;
    return -1;
  }
  int cell(int x) { return page + jlimit(0, 31, (x - 110) / 30); }
  void mouseDown(const MouseEvent &e) override {
    origin = -1;
    if (e.y < 68 || e.y >= 320)
      return;
    loop = e.y < 88;
    velocity = e.y >= 268;
    erase = e.mods.isRightButtonDown();
    origin = cell(e.x);
    last = -1;
    if (!loop && !velocity) {
      selected = top + (e.y - 88) / 18;
      pieceBox.setSelectedItemIndex(selected, dontSendNotification);
      if (e.x < 110) {
        origin = -1;
        p.preview = selected;
        return;
      }
    }
    if (e.x < 110 || origin >= clip().length * 4) {
      origin = -1;
      return;
    }
    remember();
    mouseDrag(e);
  }
  void mouseDrag(const MouseEvent &e) override {
    if (origin < 0 || e.x < 110 || e.y >= 320 || e.y < 68)
      return;
    auto &c = clip();
    int k = cell(e.x);
    if (k >= c.length * 4)
      return;
    const ScopedLock guard(p.getCallbackLock());
    if (loop) {
      c.from = jmin(origin, k) * .25;
      c.to = jmin(c.length, (1 + jmax(origin, k)) * .25);
      p.beat = 0;
      return;
    }
    if (velocity) {
      for (auto &h : c.notes)
        if (lane(h) == selected && int(h.beat * 4 + 1.e-7) == k)
          h.vel = jlimit(1, 127, (320 - e.y) * 127 / 52);
      return;
    }
    for (int j = last < 0 ? k : jmin(last, k); j <= jmax(last, k); j++) {
      auto same = [&](Hit h) { return lane(h) == selected && int(h.beat * 4 + 1.e-7) == j; };
      if (erase)
        std::erase_if(c.notes, same);
      else if (std::none_of(c.notes.begin(), c.notes.end(), same)) {
        c.notes.push_back({j * .25, gm[selected], 100});
        p.preview = selected;
      }
    }
    last = k;
    repaint();
  }
  void mouseUp(const MouseEvent &) override { origin = -1; }
  void mouseWheelMove(const MouseEvent &, const MouseWheelDetails &w) override {
    top = jlimit(0, 10, top + (w.deltaY > 0 ? -1 : 1));
    repaint();
  }
  void paint(Graphics &g) override {
    auto a = skin.accent;
    auto &c = clip();
    g.setGradientFill(ColourGradient(panel.brighter(.12f),0,0,dark,0,414,false));g.fillAll();
    g.setColour(a.withAlpha(.48f));g.drawHorizontalLine(66,3.f,1070.f);
    g.setFont(skin.face(13));
    for (int j = 0; j < 10; j++) {
      int y = 88 + j * 18;
      g.setColour(j + top == selected ? a.withAlpha(.24f) : j % 2 ? dark : Colour(0xff23242d));
      g.fillRect(3, y, 1067, 17);
      if(j+top==selected){g.setColour(a);g.fillRoundedRectangle(3.f,float(y),3,17,1.5f);}
      g.setColour(snow);
      g.drawText(drums[j + top], 9, y, 96, 17, Justification::centredLeft);
    }
    g.setColour(grey);
    g.drawText("Loop range", 8, 68, 100, 19, Justification::centredLeft);
    g.drawText("Velocity", 8, 280, 98, 24, Justification::centredLeft);
    for (int j = 0; j < 32; j++) {
      int x = 110 + j * 30, t = page + j;
      if (t >= c.length * 4) {
        g.setColour(dark);
        g.fillRect(x, 68, 30, 250);
        continue;
      }
      if (c.to > 0 && t >= 4 * c.from && t < c.to * 4) {
        g.setColour(a.withAlpha(.5f));
        g.fillRect(x, 68, 30, 19);
      }
      if(t%16<4){g.setColour(a.withAlpha(.045f));g.fillRect(x,88,30,230);}
      g.setColour(t%16==0?a:j % 4 ? grey.withAlpha(.16f) : grey);
      g.fillRect(x, 88, 1, 230);
      if (t % 4 == 0)
        g.drawText(String(1 + t / 16) + "." + String(1 + (t / 4) % 4), x + 4, 67, 60, 20,
                   Justification::centredLeft);
    }
    for (auto h : c.notes) {
      int i = lane(h), x = 110 + int((h.beat * 4 - page) * 30);
      if (c.expressive)
        h = p.feel.shape(h, c.length);
      if (!h.vel || x < 110 || x > 1069)
        continue;
      g.setColour((i == selected ? a : snow).withAlpha(.26f + .74f * h.vel / 127));
      if (i >= top && i < top + 10)
        g.fillRoundedRectangle(float(x + 2), float(90 + 18 * (i - top)), float(jmin(25, 1070 - x)), 13.f,
                               3.f);
      if (i == selected)
        g.fillRect(x + 2, 319 - h.vel * 49 / 127, 12, h.vel * 49 / 127);
    }
    int x = 110 + int((p.beat + c.from) * 120) - page * 30;
    if (x >= 110 && x < 1070) {
      g.setColour(a);
      g.fillRect(x, 68, 2, 250);
    }
    g.setColour(snow);
    for (int i = 0; i < Feel::Count; i++)
      g.drawText(caption[i], i * 91, 323, 91, 20, Justification::centred);
  }
};
