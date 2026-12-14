// Internal workspace layer. The logical coordinates match the original editors.
struct Internal : Component {
  struct Body : Component {
    std::function<void(Graphics &)> draw;
    std::function<void(const MouseEvent &, int)> mouse;
    std::function<void(const MouseEvent &, const MouseWheelDetails &)> wheel;
    void paint(Graphics &g) override {
      g.fillAll(Colour(0xff191a23));
      if (draw)
        draw(g);
    }
    std::function<void()> hover;
    void mouseMove(const MouseEvent&) override {if(hover)hover();}
    void mouseEnter(const MouseEvent&) override {if(hover)hover();}
    void mouseDown(const MouseEvent &e) override {
      if (mouse)
        mouse(e, 0);
    }
    void mouseDrag(const MouseEvent &e) override {
      if (mouse)
        mouse(e, 1);
    }
    void mouseUp(const MouseEvent &e) override {
      if (mouse)
        mouse(e, 2);
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &m) override {
      if (wheel)
        wheel(e, m);
    }
  } body;
  Component clip;
  struct Bounds : ComponentBoundsConstrainer {
    std::function<void(R &, const R &, bool, bool, bool, bool)> adjust;
    void checkBounds(R &b, const R &prev, const R &zone, bool top, bool left, bool bottom,
                     bool right) override {
      ComponentBoundsConstrainer::checkBounds(b, prev, zone, top, left, bottom, right);
      if (adjust)
        adjust(b, prev, top, left, bottom, right);
      ComponentBoundsConstrainer::checkBounds(b, prev, zone, top, left, bottom, right);
    }
    std::function<void()> finish;
    void resizeEnd() override {
      if (finish)
        finish();
    }
  } limits;
  ResizableBorderComponent border{this, &limits};
  Insert effect;
  Viewport viewer;
  float requestedScale = 0, lastScale = -1;
  int preferredW = 0, preferredH = 0;
  std::function<void()> reflow;
  bool audioClip = false;
  int minWidth() const {
    return effect      ? 130
           : id == 6   ? 765
           : id == 5   ? 658
           : audioClip ? 610
           : id == 0   ? 355
           : id == 2   ? 399
           : id == 1   ? 480
                       : 410;
  }
  int minHeight() const { return effect ? 60 : id == 5 ? 268 : audioClip ? 475 : id == 2 ? 176 : 240; }
  int logical() const {
    int w = jmax(1, getWidth() - 4);
    return id == 0   ? jmax(632, int(w * 1.17))
           : id == 1 ? roundToInt(w / .72f)
           : id == 2 ? jmax(572, roundToInt(w / jlimit(.68f, .91f, (getHeight() - 32) / 227.f)))
                     : jmax(814, w);
  }

  ResizableCornerComponent corner{this, &limits};
  R normal;
  int id = 0;
  bool maxim = false, mini = false, closed = false, active = false;
  String title;
  std::function<void()> focus;
  TextButton minus{"-"}, expand{"+"}, close{"x"};
  ComponentDragger drag;
  Internal() {
    addAndMakeVisible(clip);
    clip.addAndMakeVisible(body);
    addAndMakeVisible(border);
    border.setBorderThickness(BorderSize<int>(4));
    addAndMakeVisible(corner);
    addChildComponent(viewer);
    for (auto b : {&minus, &expand, &close})
      addAndMakeVisible(b);
    minus.setTooltip("Minimize");
    expand.setTooltip("Maximize or restore");
    close.setTooltip("Close view only");
    minus.onClick = [this] { minimise(); };
    expand.onClick = [this] { maximize(); };
    close.onClick = [this] { hide(); };
    for (auto *c : getChildren())
      c->addMouseListener(this, true);
  }
  ~Internal() override {
    for (auto *c : getChildren())
      c->removeMouseListener(this);
  }
  void raise() {
    toFront(false);
    if (focus)
      focus();
  }
  std::function<void()> dismiss;
  void hide() {
    if (dismiss)
      dismiss();
    closed = true;
    mini = maxim = false;
    setVisible(false);
    if (effect)
      viewer.setViewedComponent(nullptr);
    if (auto *top = getTopLevelComponent(); top->isShowing())
      top->grabKeyboardFocus();
  }
  void minimise() {
    if (mini) {
      show();
      return;
    }
    mini = true;
    fit();
  }
  void maximize() {
    if (mini)
      mini = false;
    else
      maxim = !maxim;
    fit();
    raise();
    if (reflow)
      reflow();
  }
  bool fitting = false;
  R lastEditor, lastSpace;
  void attachEditor(AudioProcessorEditor *ed) {
    preferredW = jmax(1, ed->getWidth());
    preferredH = jmax(1, ed->getHeight());
    lastScale = 1;
    requestedScale = 0;
    lastEditor = {};
    lastSpace = {};
    viewer.setViewedComponent(ed, true);
    viewer.setViewPosition(0, 0);
    normal.setSize(preferredW + 4, preferredH + 31);
  }
  // Native scale is owned by JUCE. Request only a relative zoom and read back
  // the dimensions actually accepted by the plug-in before sizing the frame.
  void adapt(bool external = false) {
    auto *ed = dynamic_cast<AudioProcessorEditor *>(viewer.getViewedComponent());
    if (!ed || mini || closed || fitting || !getParentComponent())
      return;
    auto full = getParentComponent()->getLocalBounds();
    auto area = full;
    if (area.getWidth() < 10 || area.getHeight() < 40)
      return;
    ScopedValueSetter<bool> guard(fitting, true);
    auto actual = ed->getLocalBounds();
    if (actual.isEmpty())
      return;
    if (external && actual != lastEditor && !lastEditor.isEmpty()) {
      preferredW = actual.getWidth();
      preferredH = actual.getHeight();
      requestedScale = 0;
    }
    double maxFactor = jmin((area.getWidth() - 4.) / preferredW, (area.getHeight() - 31.) / preferredH);
    double scale =
        jmin(maxFactor, maxim ? maxFactor : (requestedScale > 0 ? double(requestedScale) : 1.));
    if (!ed->isResizable())
      scale = jmin(scale, requestedScale > 0 ? double(requestedScale) : 1.);
    if (ed->isResizable()) {
      int ww = roundToInt(preferredW * scale), hh = roundToInt(preferredH * scale);
      if (ww != ed->getWidth() || hh != ed->getHeight())
        ed->setBoundsConstrained({0, 0, ww, hh});
    } else {
      float user = jlimit(.25f, 2.f, float(scale));
      if (external && actual != lastEditor && !lastEditor.isEmpty() && maxFactor >= 1)
        user = lastScale;
      if (std::abs(lastScale - user) > .001f) {
        lastScale = user;
        ed->setScaleFactor(user);
      }
    }
    if (ed->getWidth() > area.getWidth() - 4 || ed->getHeight() > area.getHeight() - 31) {
      float retry = jlimit(.25f, 1.f,
                           lastScale * jmin((area.getWidth() - 6.f) / ed->getWidth(),
                                            (area.getHeight() - 33.f) / ed->getHeight()));
      if (std::abs(lastScale - retry) > .001f) {
        lastScale = retry;
        ed->setScaleFactor(retry);
      }
    }
    lastEditor = ed->getLocalBounds();
    lastSpace = full;

    int w = lastEditor.getWidth(), h = lastEditor.getHeight();
    bool x = w > area.getWidth() - 4, y = h > area.getHeight() - 31;
    int bar = viewer.getScrollBarThickness();
    if (y && w + bar > area.getWidth() - 4)
      x = true;
    if (x && h + bar > area.getHeight() - 31)
      y = true;
    viewer.setScrollBarsShown(y, x);
    auto r = (maxim ? area : normal)
                 .withSize(jmin(w + 4 + (y ? bar : 0), area.getWidth()),
                           jmin(h + 31 + (x ? bar : 0), area.getHeight()))
                 .constrainedWithin(area);
    if (!maxim)
      normal = r;
    {
      ScopedValueSetter<bool> flag(applying, true);
      setBounds(r);
      viewer.setBounds(getLocalBounds().withTrimmedTop(27).reduced(2));
    }
    if (!x && !y)
      viewer.setViewPosition(0, 0);
  }
  void followEditor() {
    if (!mini && !closed && effect && getParentComponent())
      if (auto *ed = viewer.getViewedComponent();
          ed &&
          (ed->getLocalBounds() != lastEditor || lastSpace != getParentComponent()->getLocalBounds()))
        adapt(true);
  }
  void show() {
    closed = mini = false;
    setVisible(true);
    fit();
    raise();
  }
  void fit() {
    if (!getParentComponent())
      return;
    auto r = getParentComponent()->getLocalBounds();
    if (r.isEmpty())
      return;
    int mw = jmin(minWidth(), r.getWidth()), mh = jmin(minHeight(), r.getHeight());
    limits.setSizeLimits(mw, mh, r.getWidth(), r.getHeight());
    limits.setMinimumOnscreenAmounts(28, 140, 28, 140);
    auto n = normal
                 .withSize(jlimit(mw, r.getWidth(), normal.getWidth()),
                           jlimit(mh, r.getHeight(), normal.getHeight()))
                 .constrainedWithin(r);
    auto b = mini ? R((id % 5) * 145, r.getHeight() - 28 - (id / 5) * 29, 144, 28) : maxim ? r : n;
    applying = true;
    setBounds(b);
    resized();
    applying = false;
    setVisible(!closed);
    if (effect && !mini && !closed)
      adapt();
  }
  bool applying = false;
  void moved() override {
    if (!applying && !mini && !maxim)
      normal = getBounds();
  }
  void resized() override {
    if (!applying && !mini && !maxim)
      normal = getBounds();
    auto bar = getLocalBounds().removeFromTop(27);
    for (auto b : {&close, &expand, &minus})
      b->setBounds(bar.removeFromRight(27).reduced(2));
    expand.setButtonText(maxim || mini ? "R" : "+");
    border.setBounds(getLocalBounds());
    border.setVisible(!mini && !maxim);
    viewer.setVisible(!mini && effect != nullptr);
    clip.setVisible(!mini && !effect);
    corner.setVisible(!mini && !maxim);
    if (mini)
      return;
    clip.setBounds(getLocalBounds().withTrimmedTop(27).reduced(2));
    corner.setBounds(getWidth() - 15, getHeight() - 15, 15, 15);
    int w = clip.getWidth(), h = clip.getHeight();
    if (w <= 0 || h <= 0)
      return;
    if (effect) {
      viewer.setBounds(clip.getBounds());
      if (!applying && !fitting && !mini && !maxim && preferredW && preferredH) {
        requestedScale = float(w) / preferredW;
        if (std::abs(h - lastEditor.getHeight()) > std::abs(w - lastEditor.getWidth()))
          requestedScale = float(h) / preferredH;
        adapt();
      }
      return;
    }
    if (audioClip) {
      float factor = id == 6   ? jmin(1.f, w / 760.f, h / 390.f)
                     : id == 5 ? jmin(1.f, w / 654.f, h / 235.f)
                               : jmin(1.f, w / 606.f, h / 444.f);
      body.setTransform(AffineTransform::scale(factor));
      body.setBounds(0, 0, int(w / factor), int(h / factor));
      for (auto *child : body.getChildren())
        child->setBounds(body.getLocalBounds());
      return;
    }
    float sx = float(w) / logical(), sy = id == 1 ? jmin(.72f, float(h) / 546) : sx;
    if (id == 3)
      sy = jmin(sx, float(h) / 330);

    body.setBounds(0, 0, logical(), 125 + roundToInt(h / sy));
    body.setTransform(AffineTransform::translation(0, -125).scaled(sx, sy));
    if (id >= 2)
      for (auto c : body.getChildren())
        if (auto p = dynamic_cast<PatternEditor *>(c))
          p->setSize(logical(), jmax(112, body.getHeight() - 160));
    if (!applying && reflow)
      reflow();
  }
  void mouseDown(const MouseEvent &e) override {
    raise();
    if (e.eventComponent != this)
      return;
    if (effect && e.mods.isPopupMenu()) {
      PopupMenu m;
      int i = 0;
      for (auto label : {"Fit native view", "50%", "67%", "75%", "85%", "100%", "125%"})
        m.addItem(++i, label);
      m.showMenuAsync(PopupMenu::Options(), [p = SafePointer<Internal>(this)](int n) {
        if (n && p) {
          float scales[] = {0, 0, .5f, .67f, .75f, .85f, 1.f, 1.25f};
          p->maxim = false;
          p->requestedScale = scales[n];
          p->adapt();
        }
      });
      return;
    }
    if (e.getNumberOfClicks() == 2) {
      maximize();
      return;
    }
    if (effect && maxim) {
      maxim = false;
      fit();
      setTopLeftPosition(jlimit(0, jmax(0, getParentWidth() - getWidth()), getX()), 0);
    }
    if (!maxim && !mini)
      drag.startDraggingComponent(this, e);
  }
  void mouseDrag(const MouseEvent &e) override {
    if (e.eventComponent == this && !mini && !maxim) {
      drag.dragComponent(this, e, &limits);
      setTopLeftPosition(jlimit(0, jmax(0, getParentWidth() - getWidth()), getX()),
                         jlimit(0, jmax(0, getParentHeight() - getHeight()), getY()));
    }
  }
  void mouseUp(const MouseEvent &e) override {
    if (e.eventComponent == this && limits.finish)
      limits.finish();
  }
  void paint(Graphics &g) override {
    auto a = findColour(Slider::trackColourId);
    g.fillAll(Colour(0xff11121a));
    g.setColour(active ? a.darker(1.65f) : Colour(0xff353744));
    g.fillRect(0, 0, getWidth(), 27);
    g.setColour(Colours::white);
    g.setFont(FontOptions(14).withStyle("Bold"));
    g.drawText(title, 10, 1, getWidth() - 94, 24, Justification::centredLeft);
    g.setColour(active ? a : Colour(0xff555966));
    g.drawRect(getLocalBounds());
  }
};
struct Stage : Component {
  int gx = -1, gy = -1;
  void paintOverChildren(Graphics &g) override {
    g.setColour(Colour(0xff63eace));
    if (gx >= 0)
      g.drawVerticalLine(gx, 0, getHeight());
    if (gy >= 0)
      g.drawHorizontalLine(gy, 0, getWidth());
  }
} workspace;
bool snapping = true;
std::vector<std::unique_ptr<Internal>> editors;
void magnetize(Internal &win, R &b, bool top, bool left, bool bottom, bool right) {
  workspace.gx = workspace.gy = -1;
  if (!snapping || ModifierKeys::getCurrentModifiers().isAltDown())
    return;
  bool move = !(top || left || bottom || right);
  int dx = 9, dy = 9;
  auto align = [&](int x, int y) {
    for (int side : {0, 1}) {
      int a = x - (side ? b.getRight() : b.getX()), c = y - (side ? b.getBottom() : b.getY());
      if ((move || (side ? right : left)) && std::abs(a) < std::abs(dx)) {
        dx = a;
        workspace.gx = x;
      }
      if ((move || (side ? bottom : top)) && std::abs(c) < std::abs(dy)) {
        dy = c;
        workspace.gy = y;
      }
    }
  };
  for (auto child : workspace.getChildren())
    if (child != &win && child->isVisible()) {
      align(child->getX(), child->getY());
      align(child->getRight(), child->getBottom());
    }
  align(0, 0);
  align(workspace.getWidth(), workspace.getHeight());
  if (workspace.gx >= 0) {
    if (move)
      b.translate(dx, 0);
    else if (left)
      b.setLeft(b.getX() + dx);
    else
      b.setRight(b.getRight() + dx);
  }
  if (workspace.gy >= 0) {
    if (move)
      b.translate(0, dy);
    else if (top)
      b.setTop(b.getY() + dy);
    else
      b.setBottom(b.getBottom() + dy);
  }
  workspace.repaint();
}
void wire(Internal &w) {
  w.limits.adjust = [this, &w](R &r, const R &, bool t, bool l, bool b, bool a) {
    magnetize(w, r, t, l, b, a);
  };
  w.limits.finish = [this, &w] {
    workspace.gx = workspace.gy = -1;
    workspace.repaint();
    if (!job && !w.effect)
      refreshPage();
  };
}
AudioProcessorEditor* editorFor(const Insert& fx){
  if(auto* ed=fx->plugin->createEditorIfNeeded())return ed;
  if(fx->desc.name=="mda JX10"||fx->desc.name=="mda Limiter")
    return new GenericAudioProcessorEditor(*fx->plugin);
  return nullptr;
}
void openEditor(Insert fx) {
  if (!fx || !fx->plugin)
    return;
  for (auto &w : editors)
    if (w->effect == fx) {
      if (!w->viewer.getViewedComponent()) {
        auto *ed = editorFor(fx);
        if (!ed) {
          message = "No editor available";
          return;
        }
        w->attachEditor(ed);
      }
      w->show();
      return;
    }
  auto *e = editorFor(fx);
  if (!e) {
    message = "This plug-in has no editor.";
    return;
  }
  auto &w = *editors.emplace_back(std::make_unique<Internal>());
  w.id = 4 + int(editors.size()) - 1;
  w.effect = fx;
  if (fx->desc.name == "KingKDrums")
    w.dismiss = [fx] { fx->save(); };
  w.title = fx->desc.name + "    v" + fx->desc.version + "    /    " + fx->desc.fileOrIdentifier;
  message = w.title;
  workspace.addAndMakeVisible(w);
  wire(w);
  w.attachEditor(e);
  auto file = sub("Editor layouts")
                  .getChildFile(String::toHexString(fx->desc.fileOrIdentifier.hashCode64()) + ".txt");
  if (file.existsAsFile())
    w.normal.setPosition(R::fromString(file.loadFileAsString()).getPosition());
  auto area = workspace.getLocalBounds();
  int offset = int(editors.size() - 1) % 4;

  if (!file.existsAsFile())
    w.normal.setPosition(16 + 18 * offset, 12 + 10 * offset);
  w.show();
  w.viewer.setViewPosition(0, 0);
  dirty = true;
}
void closeEditors() {
  for (auto &w : editors)
    sub("Editor layouts")
        .getChildFile(String::toHexString(w->effect->desc.fileOrIdentifier.hashCode64()) + ".txt")
        .replaceWithText(w->normal.toString());
  editors.clear();
}

Internal windows[4];
PatternEditor roll{bank,
                   [this] {
                     beat.selected = roll.selected;
                     changed();
                   },
                   [this](ValueTree p) { place(p); }};
void focusView(int i) {
  page = i;
  for (int j = 0; j < 4; j++) {
    windows[j].active = i == j;
    windows[j].repaint();
    if (j < 3)
      toggle(tabs[j], i == j);
  }
  toggle(nav[2], i == 3);
}
void openView(int i) {
  windows[i].show();
  focusView(i);
}
int basisX = 1023, basisY = 548;
Rectangle<float> relative[4];
R prior[4];
void resetLayout() {
  basisX = 1023;
  basisY = 548;
  for (auto &b : prior)
    b = R();
  browser = true;
  guide = false;
  bw = 188;
  header = 148;
  row = 62;
  zoom = 1;
  origin = 0;
  R r[] = {{478, 0, 545, 548}, {0, 191, 704, 357}, {0, 0, 478, 191}, {88, 18, 876, 458}};
  for (int i = 0; i < 4; i++) {
    auto &w = windows[i];
    w.normal = r[i];
    w.closed = i == 3;
    w.maxim = false;
    w.mini = false;
    w.fit();
  }
  openView(0);
  openView(1);
  openView(2);
}
int header = 152;
File layoutFile() { return root().getChildFile("workspace-04.xml"); }
void saveLayout() {
  XmlElement doc("Workspace");
  doc.setAttribute("workspaceWidth", basisX);
  doc.setAttribute("workspaceHeight", basisY);
  doc.setAttribute("density", density);
  doc.setAttribute("snap", int(snapping));
  doc.setAttribute("zoom", zoom);
  doc.setAttribute("row", row);
  doc.setAttribute("header", header);
  doc.setAttribute("bw", bw);
  doc.setAttribute("browser", int(browser));
  doc.setAttribute("guide", int(guide));
  for (auto c : workspace.getChildren())
    if (auto w = dynamic_cast<Internal *>(c)) {
      auto e = doc.createNewChildElement("View");
      e->setAttribute("id", w->id);
      e->setAttribute("bounds", w->normal.toString());
      e->setAttribute("closed", int(w->closed));
      e->setAttribute("mini", int(w->mini));
      e->setAttribute("max", int(w->maxim));
    }
  doc.writeTo(layoutFile());
}
void readLayout() {
  auto doc = parseXML(layoutFile());
  if (!doc || !doc->hasTagName("Workspace"))
    return;
  basisX = jmax(1, doc->getIntAttribute("workspaceWidth", 1023));
  basisY = jmax(1, doc->getIntAttribute("workspaceHeight", 548));
  for (auto &b : prior)
    b = R();
  density = jlimit(0, 2, doc->getIntAttribute("density", 1));
  snapping = doc->getBoolAttribute("snap", true);
  zoom = jlimit(1., 128., doc->getDoubleAttribute("zoom", 1));
  row = jlimit(36, 130, doc->getIntAttribute("row", 60));
  header = jlimit(148, 360, doc->getIntAttribute("header", 152));
  bw = jlimit(116, 540, doc->getIntAttribute("bw", 206));
  browser = doc->getBoolAttribute("browser", true);
  guide = doc->getBoolAttribute("guide");
  for (auto e : doc->getChildWithTagNameIterator("View")) {
    int i = e->getIntAttribute("id");
    if (!isPositiveAndBelow(i, 4))
      continue;
    auto &w = windows[i];
    w.normal = R::fromString(e->getStringAttribute("bounds"));
    w.mini = e->getBoolAttribute("mini");
    w.maxim = e->getBoolAttribute("max");
    w.closed = e->getBoolAttribute("closed");
    w.fit();
    if (!w.closed)
      w.raise();
  }
}
void initWindows() {
  addAndMakeVisible(workspace);
  workspace.setBounds(212, 124, 1060, 548);
  for (int i = 0; i < 4; i++) {
    auto &w = windows[i];
    wire(w);
    w.id = i;
    w.title = StringArray{"Playlist    F5", "Mixer    F9", "Beat Rack    F6", "Piano Roll    F7"}[i];
    workspace.addAndMakeVisible(w);
    if (i == 1)
      w.reflow = [this] { refreshPage(); };
    w.focus = [this, i] { focusView(i); };
    w.body.draw = [this, i](Graphics &g) {
      if (i < 2)
        paintWindow(g, i);
    };
    if (i == 1)
      w.body.wheel = [this](auto &, const MouseWheelDetails &wheel) { scrollConsole(wheel); };
    if (!i) {
      w.body.hover=[this]{refreshCursor();};
      w.body.mouse = [this](auto &e, int n) {
        if (n == 0)
          arrDown(e);
        if (n == 1)
          arrDrag(e);
        if (n == 2)
          arrUp(e);
      };
      w.body.wheel = [this](auto &e, auto &m) { arrWheel(e, m); };
    }
  }
  windows[2].body.addAndMakeVisible(beat);
  windows[2].body.addAndMakeVisible(patName);
  windows[3].body.addAndMakeVisible(roll);
  roll.piano = true;
  roll.mode.setButtonText("Beat rack");
  roll.low = 48;
  roll.preview = beat.preview;
  beat.mode.onClick = [this] {
    syncRoll();
    openView(3);
  };
  roll.mode.onClick = [this] { openView(2); };
  resetLayout();
  readLayout();
  initKeys();
  initSequence();
}
ValueTree targetChannel;
String routeKey;
void syncRoll() {
  auto channel = beat.active();
  auto path = channel["path"].toString();
  int dest = number(channel["dest"].toString()) - 1, ins = number(channel["instrument"].toString()) - 1;
  String route = path + "|" + String(dest) + "|" + String(ins);
  if (channel != targetChannel || route != routeKey) {
    targetChannel = channel;
    routeKey = route;
    releaseKeys();
    Lane sample;
    if (File::isAbsolutePath(path)) {
      sample.file = File(path);
      if (lib.read(sample))
        sample.rate *= std::exp2((60 - jlimit(0, 127, int(channel.getProperty("root", 60)))) / 12.);
    }
    const ScopedLock guard(engine.devices.getAudioCallbackLock());
    engine.midiTarget = ins;
    engine.sampleTarget = sample;
    engine.sampleStrip = dest;
  }
  if (roll.pattern != beat.pattern)
    roll.choose(beat.pattern);
  roll.selected = beat.selected;
  roll.snap = beat.snap;
  roll.velocity = beat.velocity;
  roll.length = beat.length;
  roll.repaint();
}
void drawPage() {
  if (settings || job)
    return;
  if (instrumentWindow.isVisible())
    instrument.pull();
  layout();
  controls.clear();
  bind();
  syncRoll();
  beat.setVisible(true);
  patName.setVisible(true);
  cancelJob.setVisible(false);
  workspace.setBounds(browser ? bw + 6 : 8, 124, getWidth() - (guide ? 250 : 8) - (browser ? bw + 6 : 8),
                      getHeight() - 172);
  int nw = workspace.getWidth(), nh = workspace.getHeight();
  for (int i = 0; i < 4; i++) {
    auto &w = windows[i];
    if (w.normal != prior[i] || relative[i].isEmpty())
      relative[i] = w.normal.toFloat().transformedBy(AffineTransform::scale(1.f / basisX, 1.f / basisY));
    if (nw != basisX || nh != basisY)
      w.normal =
          relative[i].transformedBy(AffineTransform::scale(float(nw), float(nh))).toNearestIntEdges();
    prior[i] = w.normal;
  }
  basisX = nw;
  basisY = nh;
  if (managerWindow.isVisible())
    managerWindow.fit();
  if (instrumentWindow.isVisible())
    instrumentWindow.fit();
  if (soundWindow.isVisible())
    soundWindow.fit();
  for (auto &e : editors)
    e->fit();
  int current = page;
  for (int i = 0; i < 4; i++) {
    auto &w = windows[i];
    int index = controls.size();
    w.fit();
    x1 = w.logical();
    buildPanel(i == 3 ? 2 : i);
    for (; index < controls.size(); index++)
      w.body.addAndMakeVisible(controls[index]);
    if (i == 2)
      patName.setBounds(x1 >= 824 ? 661 : 438, 126, x1 - (x1 >= 824 ? 666 : 443), 27);
    w.fit();
  }
  roll.setBounds(0, 160, 814, 507);
  windows[2].resized();
  windows[3].resized();
  x1 = windows[0].logical()-rail;
  focusView(current);
}
TextButton typing{"Keys"}, octDown{"-"}, octUp{"+"}, writeNotes{"MIDI Rec"};
int octave = 4;
std::map<int, int> held;
struct Held {
  double start;
  ValueTree channel;
  int target;
  int velocity;
  double beatAt;
  bool usb;
};
std::map<int, Held> notes;
double recStart = 0;
Slider force;
TextButton pedal{"Hold"};
void initKeys() {
  addAndMakeVisible(force);
  force.setRange(1, 127, 1);
  force.setValue(108);
  force.setTextBoxStyle(Slider::TextBoxRight, false, 53, 21);
  force.setTextValueSuffix(" vel");
  force.setTooltip("Typing velocity");
  btn(
      pedal, {1100, 91, 60, 27}, "Sustain",
      [this] {
        engine.handleIncomingMidiMessage(
            nullptr, MidiMessage::controllerEvent(1, 64, pedal.getToggleState() ? 127 : 0));
      },
      true);
  btn(
      typing, {804, 9, 58, 27}, "Typing keyboard to piano. Z and Q start adjacent octaves.",
      [this] { releaseKeys(); }, true);
  btn(octDown, {865, 9, 24, 27}, "Octave down", [this] {
    releaseKeys();
    octave = jmax(0, octave - 1);
  });
  btn(octUp, {914, 9, 24, 27}, "Octave up", [this] {
    releaseKeys();
    octave = jmin(7, octave + 1);
  });
  btn(
      writeNotes, {941, 9, 88, 27},
      "Record typing or MIDI into the selected pattern. Enable pre-roll for count-in.",
      [this] {
        releaseKeys();
        recStart = 0;
        const ScopedLock guard(engine.devices.getAudioCallbackLock());
        engine.lead = 0;
        if (writeNotes.getToggleState()) {
          toggle(typing, true);
          if (song.preRoll && !engine.playing) {
            double ms = 240000. * song.numerator / song.denominator / song.bpm;
            recStart = Time::getMillisecondCounterHiRes() + ms;
            engine.totalLead = engine.lead = int(ms * .001 * engine.sr);
          }
        }
      },
      true);
}
void seed() {
  bind();
  if (beat.channels().getNumChildren())
    return;
  ensureStrips(10);
  Random rng(89);
  int k = 0;
  for (auto name : {"Kick", "Snare", "Clap", "Hi-hat"}) {
    auto f = sub("Starter drums").getChildFile(String(name) + ".wav");
    if (!f.exists()) {
      TemporaryFile tmp(f);
      auto stream = tmp.getFile().createOutputStream();
      if (stream) {
        std::unique_ptr<AudioFormatWriter> w(
            WavAudioFormat().createWriterFor(stream.get(), 44100, 1, 16, {}, 0));
        if (w) {
          stream.release();
          Buffer b(1, 22050);
          double prev = 0;
          for (int i = 0; i < b.getNumSamples(); i++) {
            double t = i / 44100., noise = rng.nextFloat() * 2. - 1., high = (noise - prev) * .5;
            prev = noise;
            double s = k == 0   ? sin(6.283185 * (51 * t + 2.8 * (1 - exp(-46 * t)))) * exp(-10 * t)
                       : k == 1 ? (.55 * noise + .4 * sin(1194 * t)) * exp(-16 * t)
                       : k == 2 ? high * (exp(-12 * t) + .45 * exp(-110 * fmod(t, .013)) * (t < .04))
                                : high * exp(-35 * t);
            b.setSample(0, i, float(.76 * s * jmin(1., (22050 - i) / 500.)));
          }
          bool ok = w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
          w.reset();
          if (ok)
            tmp.overwriteTargetFileWithTemporary();
        }
      }
    }
    ValueTree ch("Channel");
    ch.setProperty("name", name, nullptr);
    ch.setProperty("path", f.getFullPathName(), nullptr);
    song.lanes[k].name = name;
    ch.setProperty("dest", song.lanes[k].rack->id, nullptr);
    beat.channels().addChild(ch, -1, nullptr);
    k++;
  }
  beat.selected = 0;
  bank.undo.clearUndoHistory();
  dirty = false;
  syncRoll();
}
bool canType() {
  auto *c = Component::getCurrentlyFocusedComponent();
  return !settings && !job && !recording() && typing.getToggleState() &&
         !Component::getCurrentlyModalComponent() && c && (c == this || isParentOf(c)) &&
         !dynamic_cast<TextEditor *>(c) && !c->findParentComponentOfClass<TextEditor>();
}
int musical(int code) {
  int ix = engine.midiTarget;
  if (isPositiveAndBelow(ix, int(song.lanes.size()))) {
    auto &slots = song.lanes[ix].rack->slots;
    if (!slots.empty() && slots.front()->desc.name == "KingKDrums") {
      auto &drum = *slots.front();
      if (drum.drumKeys && code >= 65 && code <= 90) {
        int pad = String("ZXCVBNMQWERTYUIOP").indexOfChar(juce_wchar(code));
        if (pad >= 0)
          return drum.padMap[pad];
      }
      int index = code == KeyPress::numberPadDecimalPoint || code == KeyPress::numberPadDelete ? 10
                  : code == KeyPress::returnKey ? 11
                                                : code - KeyPress::numberPad0;
      if (isPositiveAndBelow(index, 12))
        return drum.padMap[17 + index];
    }
  }
  int i = String("ZSXDCVGBHNJMQ2W3ER5T6Y7U").indexOfChar(juce_wchar(code));
  return i < 0 ? -1 : 12 * (octave + 1) + i;
}
void drainKeyboard() {
  std::array<Engine::Incoming, 512> queue;
  int count;
  {
    const ScopedLock guard(engine.devices.getAudioCallbackLock());
    count = engine.inputCount;
    std::copy_n(engine.inputEvents.begin(), count, queue.begin());
    engine.inputCount = 0;
  }
  for (int i = 0; i < count; i++) {
    auto e = queue[i];
    if (e.key < 0) {
      releaseKeys();
      continue;
    }
    if (e.vel)
      pressNote(e.key, e.vel, e.time);
    else
      releaseNote(e.key, e.time);
  }
}
void pressNote(int n, int external = 0, double stamp = 0) {
  if (notes.count(n))
    return;
  syncRoll();
  auto ch = beat.active();
  int target = engine.midiTarget;
  if (target < 0 && !engine.sampleTarget.data) {
    message = "Select a playable channel";
    return;
  }
  int velocity = external ? external : int(force.getValue());
  if (!external)
    engine.pianoKey(n, true, engine.sampleTarget, target, velocity);
  double now = stamp ? stamp : Time::getMillisecondCounterHiRes();
  if (!recStart)
    recStart = now;
  double pos =
      engine.playing ? double(engine.cursor) * song.bpm / 60. : (now - recStart) * song.bpm / 60000.;
  notes[n] = {now,    writeNotes.getToggleState() && now >= recStart ? ch : ValueTree(),
              target, velocity,
              pos,    external != 0};
  if (n < roll.low || n >= roll.low + roll.rows())
    roll.low = jlimit(0, 128 - roll.rows(), n - 10);
  roll.lit.insert(n);
  roll.repaint();
}
void releaseNote(int n, double stamp = 0) {
  if (!notes.count(n))
    return;
  auto h = notes.at(n);
  notes.erase(n);
  roll.lit.erase(n);
  roll.repaint();
  if (!h.usb)
    engine.pianoKey(n, false, Lane{}, h.target);
  if (h.channel.isValid()) {
    double length = double(h.channel.getParent().getParent()["steps"]) * .25;
    if (length <= 0)
      return;
    double t = fmod(h.beatAt, length);
    if (beat.snap)
      t = fmod(std::round(t * 4) * .25, length);
    bank.undo.beginNewTransaction();
    bank.addNote(
        h.channel, n, t,
        jmin(length - t, jmax(.0625, ((stamp ? stamp : Time::getMillisecondCounterHiRes()) - h.start) *
                                         song.bpm / 60000.)),
        h.velocity);
    changed();
  }
}
void releaseKeys() {
  while (!notes.empty())
    releaseNote(notes.begin()->first);
  held.clear();
  toggle(pedal, false);
  engine.silenceKeys();
}
bool keyStateChanged(bool) override {
  bool any = false;
  for (auto i = held.begin(); i != held.end();) {
    if (!KeyPress::isKeyCurrentlyDown(i->first)) {
      releaseNote(i->second);
      i = held.erase(i);
      any = true;
    } else
      ++i;
  }
  return any;
}
void focusOfChildComponentChanged(FocusChangeType) override {
  if (!held.empty() && !canType())
    releaseKeys();
}
