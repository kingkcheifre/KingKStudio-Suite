#include "CrownShelf.h"
std::weak_ptr<Slot> learnSlot;
String learnUid;
int learnRig=0;
void pollBindings(){
  std::bitset<2048> changed,pressed;
  std::array<int,2048> values;
  {
    const ScopedLock lock(engine.devices.getAudioCallbackLock());
    if(engine.ccChanged.none())return;
    changed=engine.ccChanged;pressed=engine.ccPressed;values=engine.ccPending;engine.ccChanged.reset();engine.ccPressed.reset();
  }
  if(job||engine.suspended)return;
  if(auto slot=learnSlot.lock()){
    for(int key=0;key<2048;key++)if(changed[key]&&(!learnRig||pressed[key])){
      slot->midiBindings.erase(key);slot->rigTriggers.erase(key);
      if(learnRig>0)slot->rigTriggers[key]=learnRig;else slot->midiBindings[key]=learnUid;
      learnSlot.reset();learnRig=0;dirty=true;
      message="Assigned MIDI ch "+String(1+key/128)+" CC "+String(key%128);break;
    }
  }
  for(auto& lane:song.lanes)for(auto& slot:lane.rack->slots){
    auto* processor=slot->plugin.get();
    if(!processor)continue;
    if(slot->desc.name=="KingKGuitar")for(auto& pair:slot->rigTriggers){
      if(!pressed[pair.first])continue;
      for(int i=0;i<processor->getParameters().size();++i){
        auto* param=processor->getHostedParameter(i);
        if(param&&param->getName(80)=="Rig snapshot"){
          param->beginChangeGesture();param->setValueNotifyingHost(pair.second/5.f);param->endChangeGesture();
          dirty=true;break;
        }
      }
    }
    for(auto& pair:slot->midiBindings)if(changed[pair.first]){
      for(int i=0;i<processor->getParameters().size();++i){
        auto* param=processor->getHostedParameter(i);
        if(!param||param->getParameterID()!=pair.second||!param->isAutomatable())continue;
        param->beginChangeGesture();param->setValueNotifyingHost(values[pair.first]/127.f);param->endChangeGesture();
        dirty=true;break;
      }
    }
  }
}
// Internal workspace layer. The logical coordinates match the original editors.
struct Internal : Component {
  struct Body : Component, FileDragAndDropTarget {
    std::function<bool(const StringArray&)> acceptsFiles;
    std::function<void(const StringArray&,int,int)> dropFiles;
    bool isInterestedInFileDrag(const StringArray& f) override {
      return acceptsFiles&&acceptsFiles(f);
    }
    void filesDropped(const StringArray& f,int x,int y) override {
      if(dropFiles)dropFiles(f,x,y);
    }
    std::function<void(Graphics &)> draw;
    std::function<void(const MouseEvent &, int)> mouse;
    std::function<void(const MouseEvent &, const MouseWheelDetails &)> wheel;
    void paint(Graphics &g) override {
      // Host frame supplies the opaque or frosted background.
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
  std::function<void(int)> presetAction;
  struct CompareState{
    MemoryBlock data;
    std::map<String,float> params;
    float power=0, trim=0;
  } compare[2],priorState;
  bool gainMatch=false;
  int comparing=0;
  Viewport viewer;
  Component editorHolder;
  std::unique_ptr<AudioProcessorEditor> ownedEditor;
  AudioProcessorEditor* activeEditor() const { return ownedEditor.get(); }
  PluginChrome chrome;
  int lastChromeHeight=PluginChrome::height;
  int frameTop() const {return PluginChrome::height+4;}
  float requestedScale = 0, lastScale = -1;
  int preferredW = 0, preferredH = 0;
  std::function<void()> reflow;
  std::function<void()> geometryChanged;
  bool audioClip = false;
  int minWidth() const {
    return effect      ? 260
           : id == 6   ? 765
           : id == 5   ? 658
           : audioClip ? 410
           : id == 0   ? 355
           : id == 2   ? PatternEditor::rackWindowWidth(16,rackCellSize())
           : id == 1   ? 640
                       : 410;
  }
  int rackCellSize() const {
    for(auto* c:body.getChildren())
      if(auto* p=dynamic_cast<PatternEditor*>(c))return p->rackWidth;
    return 20;
  }
  int maxWidth() const {
    return !effect && id==2 ? PatternEditor::rackWindowWidth(32,rackCellSize()) : 0x3fffffff;
  }
  int minHeight() const { return effect ? 60 : id == 5 ? 180 : audioClip ? 315 : id == 2 ? 176 : 240; }
  int logical() const {
    int w = jmax(1, getWidth() - 4);
    return id == 0   ? jmax(632, int(w * 1.17))
           : id == 1 ? roundToInt(w / .78f)
           : id == 2 ? jmax(572, w)
                     : jmax(814, w);
  }

  ResizableCornerComponent corner{this, &limits};
  R normal;
  int id = 0;
  bool maxim = false, mini = false, closed = false, active = false;
  String title;
  std::function<void()> focus;
  TextButton minus{"-"}, expand{"+"}, close{"x"}, splitKit{"Split KKD to Mixer"};
  ComponentDragger drag;
  Point<int> dragOffset;
  Internal() {
    setWantsKeyboardFocus(true);
    addAndMakeVisible(clip);
    clip.addAndMakeVisible(body);
    addChildComponent(chrome);
    chrome.layoutChanged=[this]{
      if(!effect){resized();return;}
      ScopedValueSetter<bool> flag(applying,true);
      int nextHeight=chrome.visibleHeight(),delta=nextHeight-lastChromeHeight;
      lastChromeHeight=nextHeight;
      if(delta){
        auto b=getBounds().withHeight(jmax(60,getHeight()+delta));
        if(!maxim){
          if(getParentComponent())b=b.withHeight(jmin(b.getHeight(),getParentHeight())).constrainedWithin(getParentComponent()->getLocalBounds());
          setBounds(b);
          if(!mini)normal=getBounds();
        }
        viewer.setScrollBarsShown(true,true);
      }
      resized();
    };
    addAndMakeVisible(border);
    border.setBorderThickness(BorderSize<int>(6));
    addAndMakeVisible(corner);
    addChildComponent(viewer);
    for (auto b : {&minus, &expand, &close})
      addAndMakeVisible(b);
    int captionKind=0;for(auto* b:{&minus,&expand,&close}){b->setComponentID("window-caption");b->getProperties().set("captionKind",captionKind++);}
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
    if(effect)effect->measure=false;
    for (auto *c : getChildren())
      c->removeMouseListener(this);
  }
  bool containsNativeWindow(void* hwnd){
    if(!effect)return false;
    bool found=false;
    auto visit=[&](auto&& self,Component& c)->void{
      if(auto* native=dynamic_cast<HWNDComponent*>(&c))
        found|=InsertInput::containsWindow(native->getHWND(),hwnd);
      for(auto* child:c.getChildren())self(self,*child);
    };
    visit(visit,viewer);return found;
  }
  void raiseNativeChildren(){
    auto visit=[&](auto&& self,Component& c)->void{
      if(auto* native=dynamic_cast<HWNDComponent*>(&c))InsertInput::raiseWindow(native->getHWND());
      for(auto* child:c.getChildren())self(self,*child);
    };
    if(effect)visit(visit,viewer);
  }
  bool keyPressed(const KeyPress&) override {
    // Unhandled editor keys stop here instead of reaching DAW shortcuts.
    return effect!=nullptr;
  }
  void raise() {
    scene=0;
    toFront(false);
    raiseNativeChildren();
    if (!effect && getParentComponent()) {
      // Workspace panes may be selected while editors remain open. Keep the
      // editor layer above them, preserving the editors' existing z-order.
      auto siblings=getParentComponent()->getChildren();
      for(auto* child:siblings)
        if(auto* pane=dynamic_cast<Internal*>(child);pane&&pane->effect&&pane->isVisible())
          pane->toFront(false);
    }
    if (focus)
      focus();
  }
  std::function<void()> dismiss;
  void hide() {
    if(effect)effect->measure=false;
    rememberWindow();
    if (dismiss)
      dismiss();
    closed = true;
    mini = maxim = false;
    setVisible(false);
    if (effect) {
      if(auto* ed=activeEditor())ed->removeKeyListener(&chrome);
      viewer.setViewedComponent(nullptr, false);
      editorHolder.removeAllChildren();
      ownedEditor.reset();
    }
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
  float defaultFraction=.78f;
  bool resizingSuiteFrame=false;
  bool scaledInstrument()const{return effect&&(effect->desc.name=="KingKGuitar"||effect->desc.name=="KingKBass"||effect->desc.name=="KingKVox");}
  bool fullSizeInstrument()const{return effect&&(effect->desc.name=="KingKGuitar"||effect->desc.name=="KingKBass");}
  bool ownEditor()const{
    return effect&&(effect->desc.name=="KingKDrums"||effect->desc.name=="KingKGuitar"||effect->desc.name=="KingKBass"||effect->desc.name=="KingKVox");
  }
  void rememberWindow(){
    if(!effect||closed||normal.isEmpty()||!activeEditor())return;
    effect->windowState={normal,requestedScale,maxim};
  }
  void attachEditor(AudioProcessorEditor *ed) {
    preferredW = jmax(1, ed->getWidth());
    preferredH = jmax(1, ed->getHeight());
    lastScale = 1;
    requestedScale = 0;
    lastEditor = {};
    lastSpace = {};
    ownedEditor.reset(ed);
    editorHolder.addAndMakeVisible(ed);
    viewer.setViewedComponent(&editorHolder, false);
    ed->addKeyListener(&chrome);
    viewer.setViewPosition(0, 0);
    if(ownEditor()&&!scaledInstrument()){
      const bool drums=effect->desc.name=="KingKDrums", guitar=effect->desc.name=="KingKGuitar"||effect->desc.name=="KingKBass";
      preferredW=drums?1216:guitar?1200:1180;
      preferredH=drums?795:guitar?760:704;
    }
    auto saved=effect->windowState;
    if(!saved.bounds.isEmpty()){
      normal=saved.bounds;
      requestedScale=float(saved.scale);
      maxim=saved.maximized;
      if(requestedScale<=0 && ed->isResizable())requestedScale=jmin((normal.getWidth()-4.f)/preferredW,(normal.getHeight()-float(frameTop()))/preferredH);
    }else{
      normal.setSize(preferredW+4,preferredH+frameTop());
      if(getParentWidth()>0&&getParentHeight()>0){
        const bool royal=dynamic_cast<RoyalReferenceView*>(ed)!=nullptr||dynamic_cast<SpaceView*>(ed)!=nullptr;
        float fit=jmin((getParentWidth()*defaultFraction-4)/preferredW,(getParentHeight()*defaultFraction-frameTop())/preferredH);
        // Royal faceplates start at half their artwork size. Do not apply a
        // second two-thirds shrink to that already reduced logical size.
        requestedScale=royal?jlimit(.85f,1.40f,fit):
          jmax(.20f,(ownEditor()?jlimit(.20f,effect->desc.name=="KingKDrums"?1.35f:1.f,fit):jmin(1.f,fit)));
        normal.setSize(roundToInt(preferredW*requestedScale)+4,roundToInt(preferredH*requestedScale)+frameTop());
      }
    }
  }
  // Native scale is owned by JUCE. Request only a relative zoom and read back
  // the dimensions actually accepted by the plug-in before sizing the frame.
  void adapt(bool external = false) {
    auto *ed = activeEditor();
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
    if (!ownEditor() && external && actual != lastEditor && !lastEditor.isEmpty()) {
      preferredW = actual.getWidth();
      preferredH = actual.getHeight();
      requestedScale = 0;
    }
    const double fitFraction = fullSizeInstrument() ? 1.0 : .94;
    double maxFactor = jmin((area.getWidth() * fitFraction - 4.) / preferredW,
                            (area.getHeight() * fitFraction - frameTop()) / preferredH);
    double scale =
        jmin(maxFactor, maxim ? maxFactor : (requestedScale > 0 ? double(requestedScale) : 1.));
    if (!ed->isResizable())
      scale = jmin(scale, requestedScale > 0 ? double(requestedScale) : 1.);
    // Built-in reference artwork and its hitboxes share the same logical scale.
    // The hosted KKD editor uses a native VST3 child window. Apply its
    // content scale so Windows resizes the native surface along with the frame.
    const bool kkdNativeScale = effect && effect->desc.name == "KingKDrums";
    if (scaledInstrument()) {
      // VST3 content scale resizes the native child and its complete control tree.
      // Setting the host wrapper bounds alone crops the plug-in's native view.
      const float user=jlimit(.20f,2.f,float(scale));
      if(std::abs(lastScale-user)>.001f){lastScale=user;ed->setScaleFactor(user);}
    } else if (ed->isResizable() && !kkdNativeScale && dynamic_cast<RoyalReferenceView*>(ed)==nullptr) {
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
    lastEditor = ed->getLocalBounds();
    lastSpace = full;
    auto physical = ed->getBoundsInParent();
    int w = jmax(1, physical.getRight()), h = jmax(1, physical.getBottom());
    editorHolder.setSize(w,h);
    bool x = w > area.getWidth() - 4, y = h > area.getHeight() - frameTop();
    int bar = viewer.getScrollBarThickness();
    if (y && w + bar > area.getWidth() - 4)
      x = true;
    if (x && h + bar > area.getHeight() - frameTop())
      y = true;
    viewer.setScrollBarsShown(y, x);
    auto r = (maxim ? area : normal)
                 .withSize(jmin(w + 4 + (y ? bar : 0), area.getWidth()),
                           jmin(h + chrome.visibleHeight()+4 + (x ? bar : 0), area.getHeight()))
                 .constrainedWithin(area);
    if (!maxim)
      normal = r;
    {
      ScopedValueSetter<bool> flag(applying, true);
      if(!resizingSuiteFrame)setBounds(r);
      viewer.setBounds(getLocalBounds().withTrimmedTop(chrome.visibleHeight()).reduced(2));
    }
    if (!x && !y)
      viewer.setViewPosition(0, 0);
    if(!resizingSuiteFrame)rememberWindow();
  }
  void followEditor() {
    if (!mini && !closed && effect && getParentComponent())
      if (auto *ed = activeEditor();
          ed &&
          (ed->getLocalBounds() != lastEditor || lastSpace != getParentComponent()->getLocalBounds()))
        adapt(true);
  }
  void show() {
    if(effect&&presetAction)effect->measure=true;
    closed = mini = false;
    setVisible(true);
    fit();
    raise();
    if(effect){
      if(auto* ed=activeEditor();ed&&ed->getWantsKeyboardFocus())ed->grabKeyboardFocus();
      else grabKeyboardFocus();
    }
  }
  void fit() {
    if (!getParentComponent())
      return;
    auto r = getParentComponent()->getLocalBounds();
    if (r.isEmpty())
      return;
    int mw = jmin(minWidth(), r.getWidth()), mh = jmin(minHeight(), r.getHeight());
    int maxW=jmax(mw,jmin(maxWidth(),r.getWidth()));
    limits.setSizeLimits(mw, mh, maxW, r.getHeight());
    limits.setMinimumOnscreenAmounts(28, 140, 28, 140);
    auto n = normal
                 .withSize(jlimit(mw, maxW, normal.getWidth()),
                           jlimit(mh, r.getHeight(), normal.getHeight()))
                 .constrainedWithin(r);
    auto b = mini ? R((id % 5) * 145, r.getHeight() - 28 - (id / 5) * 29, 144, 28) : maxim ? r.withWidth(maxW) : n;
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
    if (!applying && !mini && !maxim){normal=getBounds();rememberWindow();}
  }
  void resized() override {
    if (!applying && !mini && !maxim)
      normal = getBounds();
    auto bar = getLocalBounds().removeFromTop(27);
    for (auto b : {&close, &expand, &minus})
      b->setBounds(bar.removeFromRight(27).reduced(2));
    if(splitKit.isVisible())splitKit.setBounds(bar.removeFromRight(jmin(164,bar.getWidth())).reduced(2));
    expand.setButtonText(maxim || mini ? "R" : "+");
    border.setBounds(getLocalBounds());
    border.setVisible(!mini && !maxim);
    chrome.setVisible(!mini&&effect!=nullptr);
    chrome.setBounds(0,0,getWidth(),chrome.componentHeight(getHeight()));
    viewer.setVisible(!mini && effect != nullptr && !chrome.settingsOpen);
    clip.setVisible(!mini && !effect);
    corner.setVisible(!mini && !maxim);
    if (mini)
      return;
    clip.setBounds(getLocalBounds().withTrimmedTop(effect?chrome.visibleHeight():27).reduced(2));
    corner.setBounds(getWidth() - 15, getHeight() - 15, 15, 15);
    border.toFront(false);
    corner.toFront(false);
    int w = clip.getWidth(), h = clip.getHeight();
    if (w <= 0 || h <= 0)
      return;
    if (effect) {
      viewer.setBounds(clip.getBounds());
      if(chrome.settingsOpen)return;
      if (!applying && !fitting && !mini && !maxim && preferredW && preferredH) {
        if(scaledInstrument()){
          // During a frame drag, size the entire native editor to the available
          // rectangle. Do not resize the frame back from inside its resize event.
          requestedScale=jmin(float(w)/preferredW,float(h)/preferredH);
          ScopedValueSetter<bool> dragResize(resizingSuiteFrame,true);
          adapt();return;
        }
        requestedScale = float(w) / preferredW;
        if (std::abs(h - lastEditor.getHeight()) > std::abs(w - lastEditor.getWidth()))
          requestedScale = float(h) / preferredH;
        adapt();
      }
      return;
    }
    if (audioClip) {
      float factor = id == 6   ? jmin(1.f, w / 760.f, h / 390.f)
                     : id == 5 ? jmin(1.f, w / 710.f, h / 328.f)
                               : jmin(1.f, w / 606.f, h / 444.f);
      body.setTransform(AffineTransform::scale(factor));
      body.setBounds(0, 0, int(w / factor), int(h / factor));
      for (auto *child : body.getChildren())
        child->setBounds(body.getLocalBounds());
      return;
    }
    float sx = float(w) / logical(), sy = id == 1 ? jmin(.78f, float(h) / 546) : sx;
    if (id == 3)
      sy = jmin(sx, float(h) / 330);

    body.setBounds(0, 0, logical(), 125 + roundToInt(h / sy));
    body.setTransform(AffineTransform::translation(0, -125).scaled(sx, sy));
    if (geometryChanged) geometryChanged();
    if (id >= 2)
      for (auto c : body.getChildren())
        if (auto p = dynamic_cast<PatternEditor *>(c))
          p->setSize(logical(), jmax(90, body.getHeight() - p->getY()));
    if (!applying && reflow)
      reflow();
  }
  void showContextMenu() {
    if (effect) {
      PopupMenu m;
      int i = 0;
      for (auto label : {"Fit native view", "50%", "67%", "75%", "85%", "100%", "125%"})
        m.addItem(++i, label);
      if(presetAction){
        if(effect->crownStrings()){
          m.addSeparator();m.addItem(31,"Compose in Piano Roll");m.addItem(32,"Place pattern in Playlist");
        }
        m.addSeparator();
        m.addItem(11,"Store A");m.addItem(12,"Store B");
        m.addItem(13,"Recall A",compare[0].data.getSize()>0,comparing==1);
        m.addItem(14,"Recall B",compare[1].data.getSize()>0,comparing==2);
        m.addItem(15,"Undo / redo preset recall",priorState.data.getSize()>0);
        m.addItem(16,"Save user preset...");m.addItem(17,"Open file...");
        m.addItem(18,"User library / Favorites / Recent");
        m.addItem(19,"Import collection...");m.addItem(20,"Export user collection...");
        m.addSeparator();
        m.addItem(21,"Match stored RMS on A/B recall",true,gainMatch);
        m.addItem(22,"Reset comparison trim ("+String(effect->trimDb.load(),1)+" dB)");
        PopupMenu learn;
        auto* proc=effect->plugin.get();
        for(int j=0;proc&&j<proc->getParameters().size();++j){
          auto* param=proc->getHostedParameter(j);
          if(!param||!param->isAutomatable()||param->isMetaParameter()||param->getParameterID().isEmpty())continue;
          learn.addItem(1000+j,param->getName(60));
        }
        if(effect->desc.name=="KingKGuitar"){
          PopupMenu rigs;
          for(int k=1;k<=5;k++)rigs.addItem(100+k,"Learn footswitch for rig "+String(k));
          for(auto& binding:effect->rigTriggers)rigs.addItem(110000+binding.first,"Unlink rig "+String(binding.second)+" / ch "+String(1+binding.first/128)+" CC "+String(binding.first%128));
          learn.addSubMenu("Rig snapshots",rigs);
        }
        learn.addItem(23,"Cancel learn");learn.addItem(24,"Clear this insert's bindings",!effect->midiBindings.empty()||!effect->rigTriggers.empty());
        for(auto& pair:effect->midiBindings)learn.addItem(100000+pair.first,"Unlink ch "+String(1+pair.first/128)+" CC "+String(pair.first%128)+" / "+pair.second);
        m.addSubMenu("MIDI learn",learn);
        auto db=[](float x){return (x>=1?String("CLIP "):String())+String(Decibels::gainToDecibels(x),1);};
        m.addSectionHeader("In "+db(effect->inPeak.load())+"   Out "+db(effect->outPeak.load())+" dBFS");
        if(proc)m.addSectionHeader("Block CPU "+String(effect->cpuShare.load(),2)+"%   Latency "+String(proc->getLatencySamples())+" samples");
      }
      m.showMenuAsync(PopupMenu::Options(), [p = SafePointer<Internal>(this)](int n) {
        if (n && p) {
          if(n>10){if(p->presetAction)p->presetAction(n);return;}
          float scales[] = {0, 0, .5f, .67f, .75f, .85f, 1.f, 1.25f};
          p->maxim = false;
          p->requestedScale = scales[n];
          p->adapt();
        }
      });
      return;
    }
  }
  void startWindowDrag(const MouseEvent& e) {
    if (e.getNumberOfClicks() == 2) {
      maximize();
      return;
    }
    if (effect && maxim) {
      maxim = false;
      fit();
      setTopLeftPosition(jlimit(0, jmax(0, getParentWidth() - getWidth()), getX()), 0);
    }
    if (!maxim && !mini && getParentComponent()) {
      const auto pointer = getParentComponent()->getLocalPoint(nullptr, e.source.getScreenPosition()).roundToInt();
      dragOffset = pointer - getPosition();
    }
  }
  bool surfaceDragging=false;
  bool windowSurface(const MouseEvent& e) {
    auto* target=e.eventComponent;
    // Playlist dragging belongs to its title bar. The clip is a viewport,
    // never a window-drag surface over the editable grid.
    if(id==0&&!effect&&(target==this||target==&clip))
      return e.getEventRelativeTo(this).getPosition().y<27;
    if(target==this||target==&clip||target==&viewer||target==&editorHolder)return true;
    if(target!=&body)return false;
    // Painted arrangement and mixer regions remain available for editing.
    auto p=e.getEventRelativeTo(&body).getPosition();
    return id==2 || ((id==0||id==1||id==3)&&p.y<158);
  }
  void mouseDown(const MouseEvent &e) override {
    raise();
    surfaceDragging=false;
    if(effect&&e.eventComponent==this&&e.mods.isPopupMenu()){showContextMenu();return;}
    if(!e.mods.isLeftButtonDown()||!windowSurface(e))return;
    surfaceDragging=true;
    startWindowDrag(e.getEventRelativeTo(this));
  }
  void mouseDrag(const MouseEvent &e) override {
    if (surfaceDragging && !mini && !maxim && getParentComponent()) {
      // Screen coordinates stay valid while this component moves. Queued
      // events may still contain positions relative to its previous bounds.
      const auto pointer = getParentComponent()->getLocalPoint(nullptr, e.source.getScreenPosition()).roundToInt();
      limits.setBoundsForComponent(this, getBounds().withPosition(pointer - dragOffset), false, false, false, false);
      setTopLeftPosition(jlimit(0, jmax(0, getParentWidth() - getWidth()), getX()),
                         jlimit(0, jmax(0, getParentHeight() - getHeight()), getY()));
    }
  }
  void mouseUp(const MouseEvent &e) override {
    if (surfaceDragging) {
      surfaceDragging=false;
      if(limits.finish)limits.finish();
    }
  }
  // DAW-only backdrop compositor. Rasterize lower JUCE siblings, never the desktop
  // or native VST child surfaces. The translucent material is below all controls.
  std::function<int()> amount;
  std::function<bool()> movingAudio;
  inline static thread_local bool sampling=false;
  Image frost;
  uint32 lastFrame=0;
  int64 scene=0;
  int builds=0;
  bool glassAvailable=false;
  void updateBackdrop() {
    auto* stage=getParentComponent();
    const int intensity=amount?amount():0;
    if(sampling)return;
    glassAvailable=false;
    if(!stage||!intensity||getWidth()<40||getHeight()<20){frost={};scene=0;return;}
    auto region=getBounds();
    if(effect)region=region.withHeight(27);
    int64 key=region.toString().hashCode64()^int64(findColour(Slider::trackColourId).getARGB());
    bool any=false;
    for(auto* child:stage->getChildren()){
      if(child==this)break;
      auto* below=dynamic_cast<Internal*>(child);
      if(!below||!below->isVisible()||!region.intersects(below->getBounds()))continue;
      if(below->effect){frost={};scene=0;return;}
      any=true;
      key=key^(below->getBounds().toString()+String(below->id)+below->title).hashCode64();
    }
    if(!any){frost={};scene=0;return;}
    auto now=Time::getMillisecondCounter();
    const bool playback=active&&movingAudio&&movingAudio();
    if(!frost.isValid()||key!=scene||(playback&&now-lastFrame>=350)){
      if(frost.isValid()&&now-lastFrame<55){glassAvailable=true;return;}
      ScopedValueSetter<bool> samplingGuard(sampling,true);
      // Cap the working image even on ultra-wide displays.
      int w=jlimit(6,380,(region.getWidth()+6)/7),h=jlimit(4,210,(region.getHeight()+6)/7);
      Image layer(Image::ARGB,w,h,true,SoftwareImageType());
      if(!layer.isValid())return;
      {
        Graphics bg(layer);
        bg.fillAll(KksTheme::workspace(Colour(0xff141620)));
        for(auto* child:stage->getChildren()){
          if(child==this)break;
          if(!child->isVisible()||!region.intersects(child->getBounds()))continue;
          Graphics::ScopedSaveState guard(bg);
          bg.addTransform(AffineTransform::translation(float(child->getX()-region.getX()),float(child->getY()-region.getY())).scaled(float(w)/region.getWidth(),float(h)/region.getHeight()));
          bg.reduceClipRegion(child->getLocalBounds());
          child->paintEntireComponent(bg,true);
        }
      }
      ImageConvolutionKernel kernel(5);
      kernel.createGaussianBlur(1.35f);
      kernel.applyToImage(layer,layer,layer.getBounds());
      frost=layer;scene=key;lastFrame=now;++builds;
    }
    glassAvailable=frost.isValid();
  }
  void paint(Graphics &g) override {
    updateBackdrop();
    auto a=findColour(Slider::trackColourId);
    auto frame=getLocalBounds().toFloat().reduced(.5f);
    Path edge;edge.addRoundedRectangle(frame,4);
    Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(edge);
    g.fillAll(KksTheme::workspace(Colour(0xff181a23)));
    if(!effect&&!sampling&&glassAvailable){
      g.setImageResamplingQuality(Graphics::mediumResamplingQuality);
      g.setOpacity(float(amount())*.01f);
      g.drawImage(frost,0,0,getWidth(),effect?27:getHeight(),0,0,frost.getWidth(),frost.getHeight());
      g.setOpacity(1.f);
    }
    auto bar=Colour(KksTheme::palette(KksTheme::workspaceIndex()).frame).darker(active?0.f:.14f);
    auto shade=ColourGradient(bar.brighter(.12f).withAlpha(.97f),0,0,bar.darker(.15f).withAlpha(.94f),0,27,false);
    g.setGradientFill(shade);g.fillRect(0,0,getWidth(),27);
    g.setColour(Colour(0x403d414d));g.fillRect(1,26,getWidth()-2,1);
    g.setColour(active?a:Colour(0xff808698));g.fillRoundedRectangle(6.f,8.f,2.f,11.f,1.f);
    g.setColour(KksTheme::inkOn(bar));
    if(auto* style=dynamic_cast<Suite::Style*>(&getLookAndFeel()))g.setFont(style->font(15,true));
    else g.setFont(FontOptions(14).withStyle("Bold"));
    g.drawText(title,15,1,getWidth()-104,24,Justification::centredLeft);
    g.setColour(active?a.withAlpha(.52f):Colour(0xff424651));
    g.drawRoundedRectangle(frame,4.f,.75f);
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
float editorFraction=.78f;
int glass=28;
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
  w.amount=[this]{return glass;};
  w.movingAudio=[this]{return engine.playing.load()&&!recording()&&!job;};
  w.limits.adjust = [this, &w](R &r, const R &, bool t, bool l, bool b, bool a) {
    if(w.id==2&&(t||l||b||a)){beatManualSize=true;if(l||a)beatFactoryWidth=false;}
    magnetize(w, r, t, l, b, a);
  };
  w.limits.finish = [this, &w] {
    workspace.gx = workspace.gy = -1;
    workspace.repaint();
    if (!job && !w.effect)
      refreshPage();
  };
}
#include "ParameterEditor.h"
AudioProcessorEditor* editorFor(const Insert& fx){
  if(auto* ed=fx->plugin->createEditorIfNeeded())return ed;
  return new ParameterEditor(*fx->plugin);
}
void targetInstrument(String id){
  for(auto p:song.patterns){
    int i=0;
    for(auto c:p.getChildWithName("Channels")){
      if(c["instrument"].toString()==id){
        if(beat.pattern!=p)beat.choose(p);
        beat.selected=i;song.active=p["id"].toString();syncRoll();beat.repaint();
        message="Keyboard   /   "+c["name"].toString();return;
      }
      ++i;
    }
  }
}
bool requestKitReturns(std::function<bool(void*)> matches,int command){
  if(!matches||(command!=1&&command!=2)||recording()||job)return false;
  for(auto& w:editors){
    auto fx=w->effect;
    if(!fx||fx->desc.name!="KingKDrums"||!w->splitKit.onClick)continue;
    bool owns=false;
    auto visit=[&](auto&& self,Component& c)->void{
      if(auto* host=dynamic_cast<HWNDComponent*>(&c)){
        auto peer=host->getHWND();
        if(peer&&matches(peer))owns=true;
      }
      for(auto* sub:c.getChildren())self(self,*sub);
    };
    visit(visit,w->viewer);
    if(!owns)continue;
    for(int i=0;i<int(song.lanes.size());++i){
      auto rack=song.lanes[i].rack;
      if(rack->slots.empty()||rack->slots.front()!=fx)continue;
      chosen=bound=i;masterSelected=false;
      if(command==2&&!rack->split)chooseDrumOutputs();
      else if(command==1){if(rack->split){openView(1);message="This kit is already split.";}else splitDrums();} 
      else{auto run=w->splitKit.onClick;run();}
      return true;
    }
  }
  return false;
}
void queueThirdPreview(Internal& w,bool force=false){
  auto fx=w.effect;if(!fx||!thirdParty(fx->desc))return;
  auto id=Preferences09::key(fx->desc);
  if(force)thirdRequested.addIfNotAlreadyThere(id);
  if(!thirdRequested.contains(id)&&(thirdPreviewFile(id).existsAsFile()||thirdAttempted.contains(id)))return;
  thirdAttempted.addIfNotAlreadyThere(id);
  Timer::callAfterDelay(700,[desk=Component::SafePointer<Desk>(this),win=Component::SafePointer<Internal>(&w),id]{
    if(!desk||!win||!win->effect||Preferences09::key(win->effect->desc)!=id)return;
    auto* ed=win->activeEditor();
    if(!ed||!ed->isShowing()){desk->thirdAttempted.removeString(id);return;}
    auto im=capturePluginPreview(*ed);
    if(!usefulPluginPreview(im)){desk->message="Plugin preview unavailable for this editor";return;}
    auto file=desk->thirdPreviewFile(id);
    auto scaled=im.rescaled(jmin(800,im.getWidth()),jmax(1,roundToInt(im.getHeight()*jmin(1.0,800.0/im.getWidth()))),Graphics::highResamplingQuality);
    if(file.getParentDirectory().createDirectory().failed())return;
    TemporaryFile temp(file);
    {FileOutputStream out(temp.getFile());if(!out.openedOk()||!PNGImageFormat().writeImageToStream(scaled,out))return;}
    if(!temp.overwriteTargetFileWithTemporary())return;
    desk->thirdImages[id]=scaled;desk->thirdRequested.removeString(id);
    desk->message="Plugin preview saved";desk->repaint();
  });
}
void refreshThirdPreview(const PluginDescription& d){
  auto id=Preferences09::key(d);thirdRequested.addIfNotAlreadyThere(id);
  for(auto& w:editors)if(w->effect&&Preferences09::key(w->effect->desc)==id&&w->isShowing()&&w->activeEditor()){
    queueThirdPreview(*w,true);return;
  }
  message="Open the plugin to refresh its preview";
}
void openEditor(Insert fx) {
  if(fx&&fx->desc.isInstrument)for(auto& l:song.lanes)if(!l.rack->slots.empty()&&l.rack->slots.front()==fx){targetInstrument(l.rack->id);break;}
  if (!fx || !fx->plugin)
    return;
  for (auto &w : editors)
    if (w->effect == fx) {
      if (!w->activeEditor()) {
        auto *ed = editorFor(fx);
        if (!ed) {
          message = "No editor available";
          return;
        }
        w->attachEditor(ed);
      }
      w->show();
      queueThirdPreview(*w);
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
  if(fx->suiteEffect()||fx->desc.name=="KingKDrums"||fx->desc.name=="CrownBass"||fx->desc.name=="CrownGuitar"){
    fx->measure=true;
    w.presetAction=[this,safe=Component::SafePointer<Internal>(&w),fx](int cmd){
      if(!safe||!fx->plugin||job||recording())return;
      if((cmd==31||cmd==32)&&fx->crownStrings()){
        for(auto& l:song.lanes)if(!l.rack->slots.empty()&&l.rack->slots.front()==fx){
          targetInstrument(l.rack->id);
          if(beat.active()["instrument"].toString()!=l.rack->id)break;
          if(cmd==31)openView(3);else place(beat.pattern);
          return;
        }
        message="Select a Beat Rack instrument for composition";return;
      }
      if(cmd>=110000){fx->rigTriggers.erase(cmd-110000);dirty=true;return;}
      if(cmd>=101&&cmd<=105){learnRig=cmd-100;learnSlot=fx;message="Press a MIDI footswitch for rig "+String(learnRig);return;}
      if(cmd>=100000){fx->midiBindings.erase(cmd-100000);dirty=true;return;}
      if(cmd>=1000){
        if(auto* param=fx->plugin->getHostedParameter(cmd-1000)){
          learnRig=0;learnUid=param->getParameterID();learnSlot=fx;message="Move a MIDI controller for "+param->getName(40);
        }return;
      }
      if(cmd==23||cmd==24){learnSlot.reset();if(cmd==24){fx->midiBindings.clear();fx->rigTriggers.clear();dirty=true;}return;}
      if(cmd==21){safe->gainMatch=!safe->gainMatch;return;}
      if(cmd==22){fx->trimDb=0;dirty=true;return;}
      auto snapshot=[fx](){fx->save();return Internal::CompareState{fx->state,fx->controller,fx->outPower.load(),fx->trimDb.load()};};
      auto recall=[this,safe,fx](Internal::CompareState preset){
        if(!safe||job||recording()||!preset.data.getSize())return;
        fx->save();safe->priorState={fx->state,fx->controller,fx->outPower.load(),fx->trimDb.load()};
        fx->trimDb=preset.trim;
        engine.suspend();
        fx->plugin->setStateInformation(preset.data.getData(),int(preset.data.getSize()));
        fx->controller=preset.params;fx->parameters(true);fx->save();
        engine.resume();dirty=true;message="Preset loaded / "+fx->desc.name;
      };
      if(cmd==11||cmd==12){safe->compare[cmd-11]=snapshot();safe->comparing=cmd-10;return;}
      if(cmd==13||cmd==14){auto dest=safe->compare[cmd-13];
        if(safe->gainMatch)dest.trim=Slot::matchDb(safe->compare[0].power,dest.power);
        recall(dest);safe->comparing=cmd-12;return;}
      if(cmd==15){recall(safe->priorState);safe->comparing=0;return;}
      auto folder=sub("Crown presets").getChildFile(fx->desc.name);folder.createDirectory();
      auto identity=fx->desc.createIdentifierString();
      if(cmd==16){
        auto preset=snapshot();if(!preset.data.getSize())return;
        chooser=std::make_unique<FileChooser>("Save user preset",folder,"*.kkstate");
        chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[this,preset,identity](const FileChooser& dialog){
          auto f=dialog.getResult();if(f==File())return;
          auto dest=f.withFileExtension("kkstate");if(dest!=f&&dest.exists()){message="Select the full existing filename to replace";return;}
          XmlElement doc("CrownPreset");doc.setAttribute("plugin",identity);doc.setAttribute("data",preset.data.toBase64Encoding());
          for(auto& pair:preset.params){auto* e=doc.createNewChildElement("Control");e->setAttribute("key",pair.first);e->setAttribute("value",pair.second);}
          message=doc.writeTo(dest)?"Preset saved":"Could not save preset";
        });return;
      }
      auto open=[this,recall,identity,safe](File f){
        if(!safe||!f.existsAsFile())return;
        auto doc=parseXML(f);Internal::CompareState preset;
        if(!doc||!doc->hasTagName("CrownPreset")||doc->getStringAttribute("plugin")!=identity||
           !preset.data.fromBase64Encoding(doc->getStringAttribute("data"))){message="Invalid preset or different plug-in";return;}
        for(auto* node:doc->getChildIterator())preset.params[node->getStringAttribute("key")]=jlimit(0.f,1.f,float(node->getDoubleAttribute("value")));
        recall(preset);
      };
      if(cmd==18){
        auto shelf=std::make_unique<CrownShelf>(folder,identity,open);
        CallOutBox::launchAsynchronously(std::move(shelf),safe->getScreenBounds().withHeight(26),nullptr);return;
      }
      if(cmd==19||cmd==20){
        bool save=cmd==20;
        chooser=std::make_unique<FileChooser>(save?"Export user collection":"Import trusted user collection",folder,"*.kkcollection");
        chooser->launchAsync((save?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,[this,folder,identity,save](const FileChooser& d){
          auto f=d.getResult();if(f==File())return;
          if(save){
            auto path=f.withFileExtension("kkcollection");
            if(path!=f&&path.exists()){message="Select full filename to replace";return;}
            message=CrownShelf::pack(folder,identity,path)?"Collection exported":"Empty library or export failed";
          }else{
            int n=CrownShelf::unpack(f,identity,folder);message=n>0?String(n)+" presets imported":"Invalid collection or write failed";
          }
        });return;
      }
      chooser=std::make_unique<FileChooser>("Open matching user preset",folder,"*.kkstate");
      chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[open](const FileChooser& d){open(d.getResult());});
    };
  }
  if(fx->desc.name=="KingKDrums"&&fx->plugin->getBusCount(false)==13){
    // Native KKD owns the button. Keep the command for older editors and routing tests.
    w.splitKit.setVisible(false);
    w.splitKit.setTooltip("Send this kit to twelve individual mixer returns");
    w.splitKit.onClick=[this,fx]{
      if(recording()||job)return;
      for(int i=0;i<int(song.lanes.size());++i){
        auto rack=song.lanes[i].rack;
        if(rack->slots.empty()||rack->slots.front()!=fx)continue;
        chosen=bound=i;masterSelected=false;
        if(rack->split){openView(1);message="This kit is already split.";return;}
        splitDrums();
        return;
      }
    };
  }
  if (fx->desc.name == "KingKDrums")
    w.dismiss = [s=SafePointer<Desk>(this),fx] { fx->save();if(s)s->syncRoll(); };
  w.title = fx->desc.name + (fx->desc.version.isNotEmpty() ? "    v" + fx->desc.version : String());
  message = w.title;
  workspace.addAndMakeVisible(w);
  wire(w);
  if(fx->desc.isInstrument)w.focus=[this,fx]{
    for(auto& l:song.lanes)if(!l.rack->slots.empty()&&l.rack->slots.front()==fx){targetInstrument(l.rack->id);break;}
  };
  w.defaultFraction=fx->desc.name=="KingKDrums"?1.f:w.fullSizeInstrument()?1.f:w.scaledInstrument()?.96f:editorFraction;
  w.chrome.bind(fx->desc.name,fx->plugin.get());
  w.chrome.description=fx->desc;
  w.chrome.scaleEditor=[safe=Component::SafePointer<Internal>(&w)](float scale){
    if(safe){safe->requestedScale=scale;safe->adapt();}
  };
  auto channelFor=[this,fx]()->ValueTree{
    for(auto& l:song.lanes)if(!l.rack->slots.empty()&&l.rack->slots.front()==fx){
      for(auto p:song.patterns)for(auto c:p.getChildWithName("Channels"))
        if(c["instrument"].toString()==l.rack->id)return c;
    }
    return {};
  };
  w.chrome.supports=[channelFor](PluginChrome::Field f){
    return f==PluginChrome::Enabled || (channelFor().isValid()&&(f==PluginChrome::Pan||f==PluginChrome::Volume||f==PluginChrome::Route));
  };
  w.chrome.read=[this,fx,channelFor](PluginChrome::Field f)->double{
    auto c=channelFor();
    if(f==PluginChrome::Enabled)return c.isValid()?!bool(c.getProperty("mute",false)):!fx->bypass;
    if(f==PluginChrome::Pan)return double(c.getProperty("pan",0.));
    if(f==PluginChrome::Volume)return double(c.getProperty("volume",1.));
    if(f==PluginChrome::Route&&c.isValid())return beat.displayAssignment(c);
    return f==PluginChrome::Range?2:0;
  };
  w.chrome.write=[this,fx,channelFor](PluginChrome::Field f,double v){
    if(job||recording())return;
    auto c=channelFor();
    if(f==PluginChrome::Route&&c.isValid()){setAssignment(c,channelAt(jlimit(0,512,int(v))));return;}
    remember();
    if(f==PluginChrome::Enabled){if(c.isValid())c.setProperty("mute",!bool(v),nullptr);else fx->bypass=!bool(v);}
    else if(c.isValid()&&(f==PluginChrome::Pan||f==PluginChrome::Volume))c.setProperty(f==PluginChrome::Pan?"pan":"volume",v,nullptr);
    changed();
  };
  w.chrome.changed=[this,fx,safe=Component::SafePointer<Internal>(&w)]{
    if(!safe)return;
    fx->latencyOffset=safe->chrome.manualLatency;fx->save();changed();
  };
  fx->latencyOffset=w.chrome.manualLatency;
  w.chrome.extraMenu=[safe=Component::SafePointer<Internal>(&w)]{if(safe)safe->showContextMenu();};
  w.chrome.action=[this,fx,channelFor,safe=Component::SafePointer<Internal>(&w)](int n){
    if(!safe||job||recording())return;
    auto c=channelFor();
    if(n==1&&c.isValid()){targetInstrument(c["instrument"].toString());openView(3);return;}
    if(n==2&&c.isValid()){channelAction(c,99);return;}
    if(n==3&&c.isValid()){channelAction(c,2);return;}
    if(n==20&&c.isValid()){routeToFreeStrip(c);return;}
    if(n==17){rackMenu();return;}
    if(safe->presetAction){
      if(n==11||n==19)safe->presetAction(18);
      if(n==12||n==18)safe->presetAction(16);
    }else if((n==11||n==12||n==18||n==19)&&fx->plugin){
      bool save=n==12||n==18;
      chooser=std::make_unique<FileChooser>(save?"Save plugin state":"Load plugin state",sub("Plugin states"),"*.kkstate");
      chooser->launchAsync((save?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,
        [this,fx,save](const FileChooser& dialog){
          auto file=dialog.getResult();if(file==File())return;
          if(save){MemoryBlock data;fx->plugin->getStateInformation(data);message=file.withFileExtension("kkstate").replaceWithData(data.getData(),data.getSize())?"State saved":"State save failed";}
          else{MemoryBlock data;if(!file.loadFileAsData(data)||!data.getSize())return;
            remember();engine.suspend();fx->plugin->setStateInformation(data.getData(),int(data.getSize()));fx->save();engine.resume();changed();}
        });
    }
  };
  w.chrome.refresh();
  w.attachEditor(e);
  if(fx->windowState.bounds.isEmpty()){
    auto offset=18*(int(editors.size())-1)%110;
    w.normal.setPosition(jmax(0,(workspace.getWidth()-w.normal.getWidth())/2+offset),
                         jmax(0,(workspace.getHeight()-w.normal.getHeight())/2+offset));
  }
  w.show();
  queueThirdPreview(w);
  w.viewer.setViewPosition(0, 0);
  dirty = true;
}
void closeEditors() {
  closePlaylistSample();
  learnSlot.reset();
  for(auto &w:editors)w->rememberWindow();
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
  if(i==2||i==3){audioSource.clear();placement={};}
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
  beatManualSize=true;beatFactoryWidth=true;beatFitCount=-1;
  browser = true;
  guide = false;
  bw=jlimit(150,360,roundToInt(getWidth()*.14f));
  workspace.setBounds(bw+6,124,jmax(1,getWidth()-8-bw-6),jmax(1,getHeight()-172));
  basisX=jmax(1,workspace.getWidth());
  basisY=jmax(1,workspace.getHeight());
  for(auto& b:prior)b=R();
  header = 148;
  row = 62;
  zoom = 1;
  origin = 0;
  int beatW=PatternEditor::rackWindowWidth(16,beat.rackWidth),playlistX=roundToInt(basisX*.37);
  int half=roundToInt(basisY*.50),beatH=roundToInt(basisY*.30);
  R r[]={{playlistX,0,basisX-playlistX,half},{0,half,basisX,basisY-half},
         {0,0,beatW,beatH},{basisX/12,basisY/30,basisX*5/6,basisY*5/6}};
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
void saveLayout(File destination={}) {
  XmlElement doc("Workspace");
  doc.setAttribute("workspaceWidth", basisX);
  doc.setAttribute("workspaceHeight", basisY);
  doc.setAttribute("density", density);
  doc.setAttribute("snap", int(snapping));
  doc.setAttribute("velocitySize",roll.velocitySize);
  doc.setAttribute("editorFraction",double(editorFraction));doc.setAttribute("glass",glass);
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
  doc.setAttribute("front",page);
  doc.writeTo(destination==File()?layoutFile():destination);
}
bool readLayout(File sourceFile={}) {
  auto doc=parseXML(sourceFile==File()?layoutFile():sourceFile);
  if(!doc||!doc->hasTagName("Workspace"))return false;
  if(sourceFile!=File()){
    std::bitset<4> seen;
    for(auto key:{"workspaceWidth","workspaceHeight"})
      if(!isPositiveAndBelow(doc->getIntAttribute(key)-1,32768))return false;
    for(auto e:doc->getChildWithTagNameIterator("View")){
      int index=e->getIntAttribute("id",-1);if(!isPositiveAndBelow(index,4))continue;
      auto rect=R::fromString(e->getStringAttribute("bounds"));
      if(rect.isEmpty()||seen[index])return false;
      seen.set(index);
    }
    if(!seen.all())return false;
  }
  basisX = jmax(1, doc->getIntAttribute("workspaceWidth", 1023));
  basisY = jmax(1, doc->getIntAttribute("workspaceHeight", 548));
  for (auto &b : prior)
    b = R();
  beatManualSize=true;beatFactoryWidth=sourceFile==File();beatFitCount=-1;
  density = jlimit(0, 2, doc->getIntAttribute("density", 1));
  snapping = doc->getBoolAttribute("snap", true);
  roll.velocitySize=jlimit(4,8192,doc->getIntAttribute("velocitySize",68));
  glass=28;editorFraction=.78f;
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
    if(sourceFile!=File())w.normal=w.normal.withSize(jlimit(1,basisX,w.normal.getWidth()),jlimit(1,basisY,w.normal.getHeight())).constrainedWithin({0,0,basisX,basisY});
    w.mini = e->getBoolAttribute("mini");
    w.maxim = e->getBoolAttribute("max");
    w.closed = e->getBoolAttribute("closed");
    if(i==2&&beatFactoryWidth&&!w.maxim&&!w.mini)
      w.normal=w.normal.withWidth(jmin(workspace.getWidth(),PatternEditor::rackWindowWidth(16,beat.rackWidth)));
    if(i==2&&beatFactoryWidth&&!w.maxim&&!w.mini)
      w.normal=w.normal.withWidth(jmin(workspace.getWidth(),PatternEditor::rackWindowWidth(16,beat.rackWidth)));
    if(i==2&&beatFactoryWidth&&!w.maxim&&!w.mini)
      w.normal=w.normal.withWidth(jmin(workspace.getWidth(),PatternEditor::rackWindowWidth(16,beat.rackWidth)));
    w.fit();
    if (!w.closed)
      w.raise();
  }
  if(sourceFile!=File()){
    int front=doc->getIntAttribute("front",2);
    if(isPositiveAndBelow(front,4)&&!windows[front].closed)focusView(front);
  }
  return true;
}
int startupType=0;
bool preferWorkspace=false,showThumbnails=true;
File userWorkspace(){return root().getChildFile("user-workspace.xml");}
File preferencesFile(){return root().getChildFile("workspace-preferences.xml");}
void readPreferences(){
  auto doc=parseXML(preferencesFile());
  if(!doc||!doc->hasTagName("WorkspacePreferences"))return;
  startupType=jlimit(0,2,doc->getIntAttribute("startup"));
  preferWorkspace=doc->getBoolAttribute("user");
  showThumbnails=doc->getBoolAttribute("thumbnails",true);
}
bool writePreferences(){
  XmlElement doc("WorkspacePreferences");
  doc.setAttribute("startup",startupType);doc.setAttribute("user",int(preferWorkspace));
  doc.setAttribute("thumbnails",int(showThumbnails));
  return doc.writeTo(preferencesFile());
}
void applyWorkspace(bool custom){
  if(!custom||!readLayout(userWorkspace())){
    resetLayout();
    if(custom)message="No valid saved layout. Using factory layout.";
  }
  drawPage();repaint();
}
void workspaceOptions(){
  auto* a=new AlertWindow("Startup & Layout","A saved layout contains window settings only.",MessageBoxIconType::NoIcon,this);
  a->addComboBox("new",{"(Default)","Empty","User Layout"},"Startup project");
  a->addComboBox("thumb",{"On","Off"},"Show Plugin Thumbnails");
  a->getComboBoxComponent("thumb")->setSelectedItemIndex(showThumbnails?0:1);
  a->addComboBox("layout",{"Factory Layout","User Layout"},"Workspace");
  a->getComboBoxComponent("new")->setSelectedItemIndex(startupType);
  a->getComboBoxComponent("layout")->setSelectedItemIndex(preferWorkspace?1:0);
  a->addButton("Apply Preferences",1,KeyPress(KeyPress::returnKey));
  a->addButton("Save Current Layout",2);
  a->addButton("Restore Factory Layout",3);
  a->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
  a->enterModalState(true,ModalCallbackFunction::create([this,a,s=SafePointer<Desk>(this)](int cmd){
    if(!s||!cmd)return;
    if(cmd==2){saveLayout(userWorkspace());message="Current workspace saved";return;}
    if(cmd==1)showThumbnails=a->getComboBoxComponent("thumb")->getSelectedItemIndex()==0;
    if(cmd==1)startupType=a->getComboBoxComponent("new")->getSelectedItemIndex();
    preferWorkspace=cmd==1&&a->getComboBoxComponent("layout")->getSelectedItemIndex()==1;
    if(!writePreferences()){message="Unable to save workspace preferences";return;}
    applyWorkspace(preferWorkspace);
  }),true);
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
    if (i == 0)
      w.geometryChanged = [this] {
        // Keep hit testing, cursor zones and time conversion in the same
        // logical coordinates as the freshly resized Playlist body.
        x1 = windows[0].logical() - rail;
      };
    if (i == 1)
      w.reflow = [this] { refreshPage(); };
    w.focus = [this, i] { focusView(i); };
    w.body.draw = [this, i](Graphics &g) {
      if (i < 2)
        paintWindow(g, i);
    };
    if(i==1)w.body.mouse=[this](auto& e,int n){
      if(n==0&&!e.mods.isMiddleButtonDown()){
        int stripIndex=mixerStripAt(e.getPosition());
        if(stripIndex>=-1){
          if(e.mods.isRightButtonDown()){if(stripIndex<0)masterStripMenu();else mixerMenu(stripIndex);}
          else if(e.mods.isLeftButtonDown())selectMixerStrip(stripIndex);
        }
      }
      if(n==0&&e.mods.isMiddleButtonDown())panScroll=bankStart;
      if(n==1&&e.mods.isMiddleButtonDown()&&e.getDistanceFromDragStart()>=4){
        bankStart=jlimit(0,jmax(0,consoleCount()-visible),panScroll-e.getDistanceFromDragStartX()/jmax(1,strip));refreshPage();}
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
  beat.rackGeometryChanged=[this]{windows[2].fit();};
  windows[2].body.addAndMakeVisible(patName);
  windows[3].body.addAndMakeVisible(roll);
  roll.piano = true;
  roll.mode.setButtonText("Beat rack");
  roll.low = 48;
  roll.preview = beat.preview;
  roll.setTooltip("Slide on keys to audition. Alt-wheel changes key height, Ctrl-wheel zooms, Shift-wheel scrolls. Middle-click for stamps, scales and tools.");
  roll.listen=[this](int key,bool down){
    if(!notes.count(key))
      engine.pianoKey(key,down,engine.sampleTarget,engine.midiTarget,int(force.getValue()));
  };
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
  if(isLayer(channel)){
    ins=-2;
    route="layer:"+channel["layerID"].toString()+":"+channel["volume"].toString()+":"+channel["pan"].toString()+":"+channel["mute"].toString();
    for(auto c:layerChildren(channel)){
      for(auto key:{"instrument","dest","path","volume","pan","root","layerTune","layerVelocity"})
        route+="|"+c[key].toString();
      route+=":"+String(number(c["instrument"].toString()))+":"+String(number(c["dest"].toString()));
    }
  }
  if (channel != targetChannel || route != routeKey) {
    targetChannel = channel;
    routeKey = route;
    // Don't send a channel-wide panic to a playing instrument on idle route selection.
    bool release=!engine.playing||!notes.empty()||!held.empty()||roll.sounding>=0;
    if(!release){
      const ScopedLock guard(engine.devices.getAudioCallbackLock());
      release=engine.liveHeld.any()||engine.pedalling;
    }
    if(release)releaseKeys();
    Lane sample;
    if (File::isAbsolutePath(path)) {
      sample.file = File(path);
      if (lib.read(sample))
        sample.rate *= std::exp2((60 - jlimit(0, 127, int(channel.getProperty("root", 60)))) / 12.);
    }
    std::vector<LayerPart> parts;
    if(ins==-2&&!bool(channel["mute"]))for(auto c:layerChildren(channel)){
      LayerPart p;
      p.tune=LayerPart::transpose(c);p.velocity=LayerPart::strength(channel,c);
      p.gain=c.getProperty("volume",1.);
      p.pan=jlimit(-1.f,1.f,float(c["pan"])+float(channel["pan"]));
      p.target=number(c["instrument"].toString())-1;
      if(c["path"].toString().isNotEmpty()){
        Lane child;
        if(!File::isAbsolutePath(c["path"].toString()))continue;
        child.file=File(c["path"].toString());
        if(!lib.read(child))continue;
        p.sample=child.data;p.target=number(c["dest"].toString())-1;
        p.rate=child.rate*std::exp2((60-jlimit(0,127,int(c.getProperty("root",60))))/12.);
      }else if(p.target<0)continue;
      parts.push_back(std::move(p));
    }
    const ScopedLock guard(engine.devices.getAudioCallbackLock());
    engine.layerParts.swap(parts);
    engine.midiTarget = ins;
    engine.sampleTarget = sample;
    engine.sampleStrip = dest;
  }
  if (roll.pattern != beat.pattern)
    roll.choose(beat.pattern);
  roll.selected = beat.selected;

  roll.performance=isPositiveAndBelow(ins,int(song.lanes.size()))&&song.lanes[ins].sound.valid()&&patches[song.lanes[ins].sound.id].program<=-3;
  roll.drumMode=false;
  if(isPositiveAndBelow(ins,int(song.lanes.size()))){
    auto& slots=song.lanes[ins].rack->slots;
    if(!slots.empty()&&slots.front()->crownStrings())roll.performance=true;
    if(!slots.empty()&&slots.front()->desc.name=="KingKDrums"&&slots.front()->plugin){
      roll.drumMode=true;roll.performance=false;
      roll.drumNames=slots.front()->drumLabels;
    }
  }
  windows[3].title="Piano Roll    F7    /    "+roll.pattern["name"].toString()+"    /    "+roll.active()["name"].toString();
  windows[3].repaint(0,0,windows[3].getWidth(),27);
  roll.velocity = beat.velocity;

  roll.repaint();
}
void drawPage() {
  if (settings || job)
    return;
  if (instrumentWindow.isVisible())
    instrument.pull();
  layout();
  insertButtons.clear();
  controls.clear();
  bind();
  syncRoll();
  beat.setVisible(true);
  patName.setVisible(false);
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
    if(i==2&&beatFactoryWidth&&!w.maxim&&!w.mini){
      int compact=jmin(nw,PatternEditor::rackWindowWidth(16,beat.rackWidth));
      w.normal=w.normal.withWidth(compact).constrainedWithin({0,0,nw,nh});
    }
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
    if(i==2&&!beatManualSize&&!w.maxim&&!w.mini){
      int count=projectAudioMode&&beat.projectCount?beat.projectCount():beat.rackRows();
      if(count!=beatFitCount){
        beatFitCount=count;
        float scale=float(jmax(1,w.getWidth()-4))/w.logical();
        int height=31+roundToInt((99+33*count)*scale);
        w.normal.setHeight(jlimit(jmin(w.minHeight(),workspace.getHeight()),workspace.getHeight(),height));
        w.fit();
      }
    }
    x1 = w.logical();
    buildPanel(i == 3 ? 2 : i,i==3);
    for (; index < controls.size(); index++)
      w.body.addAndMakeVisible(controls[index]);
    if (i == 2)
      patName.setBounds(x1 >= 824 ? 661 : 438, 126, x1 - (x1 >= 824 ? 666 : 443), 27);
    w.fit();
  }
  roll.setBounds(0, 125, 814, 542);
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
ValueControl force;
TextButton pedal{"Hold"};
void initKeys() {
  addAndMakeVisible(force);
  force.parameter("Typing velocity"," vel");force.setDoubleClickReturnValue(true,108);force.setRange(1, 127, 1);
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
  toggle(typing,true);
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
    song.lanes[k].autoLabel=song.lanes[k].name = name;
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
  int base=12*(octave+1);
  if(isPositiveAndBelow(ix,int(song.lanes.size()))){
    auto& s=song.lanes[ix].sound;
    if(s.valid()&&patches[s.id].program<=-3)base=jlimit(24,72,base-(patches[s.id].program==-4?24:12));
  }
  return i < 0 ? -1 : base+i;
}
void drainKeyboard() {
  std::array<Engine::Incoming, 512> queue;
  int count;
  std::bitset<128> lights;
  {
    const ScopedLock guard(engine.devices.getAudioCallbackLock());
    for(auto& source:engine.lights)lights|=source.on;
    count = engine.inputCount;
    std::copy_n(engine.inputEvents.begin(), count, queue.begin());
    engine.inputCount = 0;
  }
  if(roll.live!=lights){roll.live=lights;roll.repaint(0,60,roll.left(),roll.getHeight()-60);}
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
  if (target == -1 && !engine.sampleTarget.data) {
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
  if(instrumentWindow.isVisible())instrumentWindow.repaint();
  roll.lit.insert(n);
  roll.repaint();
}
void releaseNote(int n, double stamp = 0) {
  if (!notes.count(n))
    return;
  auto h = notes.at(n);
  notes.erase(n);
  if(instrumentWindow.isVisible())instrumentWindow.repaint();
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
  roll.audition(-1);
  while (!notes.empty())
    releaseNote(notes.begin()->first);
  held.clear();
  toggle(pedal, false);
  engine.silenceKeys();
  roll.live.reset();roll.lit.clear();roll.follow(-1);roll.repaint();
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
