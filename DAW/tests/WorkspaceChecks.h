// Run only in an isolated profile with an actual JUCE window and offline audio.
int workspaceChecks() {
  auto &ui = window->frame->desk;
  auto folder = File::getCurrentWorkingDirectory().getChildFile("Verification");
  folder.createDirectory();
  auto log = folder.getChildFile("Workspace.txt");
  log.replaceWithText("");
  int failures = 0;
  auto check = [&](bool ok, String msg) {
    log.appendText(String(ok ? "PASS  " : "FAIL  ") + msg + "\n");
    if (!ok)
      ++failures;
  };
  auto event = [&](Component &c, int x, int y, int count = 1, int right = 0, bool dragged = false,
                   int dx = 0, int dy = 0) {
    auto now = Time::getCurrentTime();
    return MouseEvent(
        Desktop::getInstance().getMainMouseSource(), Point<float>(float(x), float(y)),
        ModifierKeys(right == 3   ? 0
                     : right == 4 ? (ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier)
                     : right == 2 ? ModifierKeys::middleButtonModifier
                     : right      ? ModifierKeys::rightButtonModifier
                                  : ModifierKeys::leftButtonModifier),
        0, 0, 0, 0, 0, &c, &c, now, Point<float>(float(x - dx), float(y - dy)), now, count, dragged);
  };
  ui.palette.setSelectedItemIndex(0, dontSendNotification);
  ui.themeChanged();
  ui.resetLayout();
  ui.install(false, {});
  ui.drawPage();
  ui.grabKeyboardFocus();
  auto &w = ui.windows;
  bool empty = ui.song.lanes.size() == 10 && ui.song.clips.empty() && !ui.engine.monitor &&
               ui.beat.channels().getNumChildren() == 4;
  for (auto ch : ui.beat.channels())
    empty &= ch.getNumChildren() == 0 && File(ch["path"].toString()).existsAsFile();
  check(empty && w[2].isShowing() && w[0].isShowing() && w[1].isShowing() && !w[3].isShowing(),
        "Blank project, four silent starter WAV channels and monitoring off");
  check(IsZoomed((HWND)window->getWindowHandle()) != 0, "Maximized startup");
  window->screen();
  check(window->kiosk && !(GetWindowLongPtr((HWND)window->getWindowHandle(), GWL_STYLE) & WS_CAPTION),
        "Fullscreen removes title bar");
  window->screen();
  check(!window->kiosk && IsZoomed((HWND)window->getWindowHandle()), "Return from fullscreen");
  for (int width : {3440, 2560, 1920, 1366}) {
    window->frame->setSize(width, width == 1366 ? 768 : width == 1920 ? 1080 : 1440);
    ui.drawPage();
    snapshot("Default-" + String(width));
    int normalCount = ui.visible;
    log.appendText("Standard " + String(width) + " visible inserts " + String(normalCount) + "\n");
    if (width == 1366 || width == 3440) {
      ui.density = 0;
      ui.drawPage();
      auto compactCount = ui.visible;
      snapshot("Compact-" + String(width));
      ui.density = 2;
      ui.drawPage();
      snapshot("Wide-" + String(width));
      check(compactCount > normalCount && normalCount > ui.visible, "Density options " + String(width));
      ui.density = 1;
      ui.drawPage();
      MouseWheelDetails lateral{};
      lateral.deltaX = -.25f;
      ui.scrollConsole(lateral);
      ui.drawPage();
      check(ui.bankStart == 3, "Horizontal bank scroll " + String(width));
      ui.bankStart = 0;
      ui.drawPage();
    }
    check(ui.workspace.getLocalBounds().contains(w[0].getBounds()) &&
              ui.workspace.getLocalBounds().contains(w[2].getBounds()),
          "Workspace fits " + String(width));
  }
  for (float scale : {1.25f, 1.5f, 1.75f}) {
    window->frame->setSize(roundToInt(1920 / scale), roundToInt(1080 / scale));
    check(ui.workspace.getLocalBounds().contains(w[1].getBounds()) && ui.beat.rows() >= 4,
          "Logical DPI layout " + String(int(scale * 100)) + "%");
  }
  window->frame->setSize(1366, 768);
  auto baseStrip = ui.strip, baseCount = ui.visible;
  auto original = w[1].getBounds();
  w[1].setSize(original.getWidth() + 202, original.getHeight() + 86);
  ui.drawPage();
  check(ui.visible > baseCount && ui.strip == baseStrip, "Resize adds strips without stretching");
  w[1].setBounds(original);
  ui.drawPage();
  auto sw = ui.workspace.getWidth();
  ui.mouseDown(event(ui, ui.bw, 240));
  ui.mouseDrag(event(ui, 128, 240, 1, false, true, -60, 0));
  ui.mouseUp(event(ui, 128, 240));
  check(ui.bw == 128 && ui.workspace.getWidth() > sw, "Narrow USER PACKS divider");
  ui.saveLayout();
  ui.resetLayout();
  ui.readLayout();
  ui.drawPage();
  check(ui.bw == 128, "Divider persists");
  ui.resetLayout();
  ui.drawPage();
  auto &rack = ui.beat;
  auto stroke = [&](int a, int b, bool right) {
    int x = rack.left() + rack.width() * a + 2, y = 72, end = rack.left() + rack.width() * b + 2;
    rack.mouseDown(event(rack, x, y, 1, right));
    rack.mouseDrag(event(rack, end, y, 1, right, true, end - x, 0));
    rack.mouseDrag(event(rack, x, y, 1, right, true, x - end, 0));
    rack.mouseUp(event(rack, x, y));
  };
  {
    using namespace kks;
    Song s;
    s.master = 0;
    s.lanes.resize(2);
    s.lanes[0].eq.bands[1].db = 6;
    s.eq.bands[1].db = -3;
    s.lanes[1].eq.bands[2].bypass = true;
    auto path = folder.getChildFile("EQ.kks");
    Song read;
    check(ui.lib.save(s, path) && ui.lib.load(path, read) && read.lanes.size() == 2 &&
              read.lanes[0].eq.bands[1].db == 6 && read.eq.bands[1].db == -3 &&
              read.lanes[1].eq.bands[2].bypass,
          "Separate channel and Master EQ recall");
    for (int sr : {44100, 48000, 96000}) {
      auto measure = [&](int channel) {
        MixGraph graph;
        graph.build(s, ui.lib);
        Buffer b(2, 512);
        float x[512];
        for (int i = 0; i < 512; i++)
          x[i] = .1f * std::sin(6283.185307 * i / sr);
        graph.render(b, 0, sr, 120, 512, false, channel, x, x, true);
        return Decibels::gainToDecibels(b.getRMSLevel(0, 320, 192) / .1f * 1.41421356f);
      };
      check(std::abs(measure(0) - 3) < .45 && std::abs(measure(1) + 3) < .45,
            "Monitor EQ isolation and Master cascade " + String(sr));
      s.lanes[0].eq.bands[1].bypass = true;
      s.eq.bypass = true;
      check(std::abs(measure(0)) < .45, "Independent and global bypass " + String(sr));
      s.lanes[0].eq.bands[1].bypass = false;
      s.eq.bypass = false;
    }
    auto &l = s.lanes[0];
    l.rate = 48000;
    l.data = std::make_shared<Buffer>(1, 4800);
    for (int i = 0; i < 4800; i++)
      l.data->setSample(0, i, float(.1 * std::sin(6283.185307 * i / 48000)));
    Export render(s, folder.getNonexistentChildFile("EqMix", "", false), false, 48000, 24, 0);
    render.run();
    Lane wav;
    wav.file = render.dir.getChildFile("00 Stereo mix.wav");
    check(ui.lib.read(wav) && std::abs(wav.data->getMagnitude(0, 2400, 1920) - .141254f) < .001,
          "Export WAV includes strip and Master EQ");
    for(int hz:{44100,48000,88200,96000})for(int bits:{16,24,32,0}){
      Export ex(s,folder.getNonexistentChildFile("Format"+String(hz)+"-"+String(bits),"",false),false,hz,bits?bits:16,0);
      ex.begin=.01;ex.finish=.09;ex.mono=hz==48000||hz==96000;ex.ogg=!bits;ex.normalize=true;
      for(int k=0;k<(bits?8:7);k++)ex.tag(k,"StudioTest"+String(k));
      ex.run();Lane a;a.file=ex.dir.getChildFile(bits?"00 Stereo mix.wav":"00 Stereo mix.ogg");
      check(ui.lib.read(a)&&a.rate==hz&&a.data->getNumChannels()==(ex.mono?1:2)&&std::abs(a.data->getNumSamples()-int(hz*.08))<3&&a.data->getMagnitude(0,a.data->getNumSamples())>.7f,"Normalized range and readback "+String(hz)+" / "+String(bits)+" "+ex.result.upToFirstOccurrenceOf("\n",false,false));
    }
    Desk::RenderOptions options(ui);
    check(options.format.getNumItems()==3&&options.depth.getNumItems()==3,"Export settings");
    auto mod=File::getCurrentWorkingDirectory().getChildFile("VST3/mda-vst3.vst3");
    if(mod.exists()){
      std::vector<PluginDescription> types;isolate(mod,&types);
      check(types.size()==2,"mda discovery");
      for(auto desc:types){
        auto instance=std::make_shared<Slot>();
        auto& fx=*instance;fx.desc=desc;
        if(!fx.load(48000)){check(false,fx.error);continue;}
        ui.openEditor(instance);
        bool first=!ui.editors.empty()&&ui.editors.back()->viewer.getViewedComponent();
        if(first)ui.editors.back()->hide();
        ui.openEditor(instance);
        check(first&&ui.editors.back()->viewer.getViewedComponent(),desc.name+" parameter editor opens and reopens");
        ui.closeEditors();
        Buffer b(2,512);MidiBuffer notes;float peak=0,diff=0;
        if(desc.isInstrument)notes.addEvent(MidiMessage::noteOn(1,60,.85f),0);
        for(int j=0;j<16;j++){
          b.clear();
          if(!desc.isInstrument)for(int i=0;i<512;i++)for(int c=0;c<2;c++)b.setSample(c,i,1.4f*std::sin(i*.12f));
          fx.plugin->processBlock(b,notes);notes.clear();
          peak=jmax(peak,b.getMagnitude(0,512));diff+=std::abs(b.getSample(0,12)-1.4f*std::sin(12*.12f));
        }
        fx.save();
        check(peak>.0001f&&peak<10&&diff>.001f&&fx.state.getSize()>0,desc.name+" output "+String(peak)+" state "+String(int(fx.state.getSize())));
      }
    }
  }
  {
    ui.openView(1);
    ui.drawPage();
    auto view = [&]() {
      for (auto *c : w[1].body.getChildren())
        if (auto *eq = dynamic_cast<kks::Desk::EQView *>(c))
          return eq;
      return static_cast<kks::Desk::EQView *>(nullptr);
    };
    auto *eq = view();
    check(eq != nullptr, "Integrated EQ visible");
    if (eq) {
      auto index = ui.chosen;
      int x = int(eq->px(1000)), y = int(eq->py(0));
      eq->mouseDown(event(*eq, x, y));
      eq->mouseDrag(event(*eq, x + 10, y - 12, 1, 0, true, 10, -12));
      eq->values[2].setValue(2.5, sendNotificationSync);
      check(ui.lane().eq.bands[1].db > 0 && ui.lane().eq.bands[1].hz > 1000 &&
                ui.lane().eq.bands[1].q == 2.5,
            "Drag EQ and edit bandwidth");
      eq->select[0].onClick();
      eq->values[1].setValue(-5, sendNotificationSync);
      snapshot("Channel-EQ");
      ui.masterSelected = true;
      ui.drawPage();
      eq = view();
      if (eq) {
        check(eq->settings().bands[1].db == 0, "Master independent selection");
        eq->enable[0].onClick();
        check(ui.song.eq.bands[0].bypass, "Band bypass control");
        eq->reset.onClick();
      }
      ui.masterSelected = false;
      ui.chosen = index;
      ui.drawPage();
      eq = view();
      if (eq) {
        check(eq->settings().bands[0].db == -5, "Channel EQ retained across selection");
        eq->reset.onClick();
        check(ui.lane().eq.bands[0].db == 0, "Channel EQ reset");
      }
      ui.past.clear();
      ui.future.clear();
      ui.openView(2);
    }
  }
  auto channel = rack.active();
  {
    auto before = rack.steps();
    int cols = rack.cols;
    rack.cols = 32;
    stroke(16, 19, false);
    check(rack.steps() == 20 && channel.getNumChildren() == 4, "Extend pattern into dormant pads");
    ui.bank.undo.undo();
    check(rack.steps() == before && !channel.getNumChildren(), "Undo step expansion");
    rack.cols = cols;
  }
  {
    using namespace kks;
    Song test;
    test.numerator = 7;
    test.denominator = 8;
    test.preRoll = true;
    test.lanes.resize(3);
    test.lanes[0].bus = test.lanes[2].rack->id;
    test.lanes[2].send = test.lanes[1].rack->id;
    test.lanes[2].wet = .25f;
    auto f = folder.getChildFile("Routing05.kks");
    Song copy;
    check(ui.lib.save(test, f) && ui.lib.load(f, copy) && copy.numerator == 7 && copy.denominator == 8 &&
              copy.preRoll && copy.lanes.size() == 3,
          "Meter and routing project recall");
    if (copy.lanes.size() == 3) {
      MixGraph g;
      g.build(copy, ui.lib);
      Buffer result(2, 128);
      float input[128];
      std::fill_n(input, 128, .2f);
      g.render(result, 0, 48000, 120, 128, false, 0, input, input, true);
      check(std::abs(result.getSample(0, 0) - .25f) < .0001f,
            "Live strip through exclusive destination and parallel send");
      copy.lanes[1].bus = copy.lanes[0].rack->id;
      MixGraph safe;
      safe.build(copy, ui.lib);
      check(safe.order.size() == 3 && std::any_of(safe.channels.begin(), safe.channels.end(),
                                                  [](auto &c) { return c->bus < 0 && c->send < 0; }),
            "Reject project routing cycle");
    }
  }
  stroke(0, 7, false);
  check(channel.getNumChildren() == 8, "Continuous paint with backtracking");
  stroke(2, 5, true);
  check(channel.getNumChildren() == 4, "Erase stroke");
  ui.bank.undo.undo();
  check(channel.getNumChildren() == 8, "One undo restores erased range");
  ui.bank.undo.undo();
  check(channel.getNumChildren() == 0, "One undo clears painted range");
  rack.mouseDown(event(rack, 170, 72, 1, true));
  check(Component::getCurrentlyModalComponent() != nullptr && rack.channels().getNumChildren() == 4,
        "Right click channel opens menu");
  PopupMenu::dismissAllActiveMenus();
  ui.channelEdit(channel, 34);
  ui.channelEdit(channel, 21);
  check(!channel.getNumChildren(), "Cut notes");
  ui.channelEdit(channel, 22);
  check(channel.getNumChildren() == 4, "Paste filled steps");
  channel.setProperty("layer", rack.channels().getChild(1)["path"], nullptr);
  ui.changed();
  check(ui.engine.graph.channels[0]->hits.size() == 8, "Two sample hits per programmed note");
  auto pcm = [&]() {
    kks::Buffer b(2, 512);
    ui.engine.graph.render(b, 0, 48000, ui.song.bpm, 512, true, -1, nullptr, nullptr, false);
    return b;
  };
  auto layered = pcm();
  snapshot("Rack-04");
  ui.channelEdit(channel, 26);
  auto dry = pcm();
  layered.addFrom(0, 0, dry, 0, 0, 512, -1);
  check(layered.getMagnitude(0, 0, 512) > .0001f, "Snare layer changes kick PCM");
  ui.channelEdit(channel, 23);
  ui.changed();
  check(ui.song.playlist.empty() && ui.song.clips.empty() && ui.mediaAt(0, 0) < 0,
        "Blank Playlist independent of ten mixer channels");
  auto smallRows = ui.beat.rows();
  auto rackSize = w[2].getBounds();
  w[2].setSize(800, 355);
  check(smallRows >= 4 && ui.beat.rows() > smallRows, "Resizing reveals more rack rows");
  w[2].setBounds(rackSize);
  auto ch = ui.beat.active();
  MouseWheelDetails wheel{};
  wheel.deltaY = .1f;
  for (int n = 0; n < 4; n++)
    ui.beat.mouseWheelMove(event(ui.beat, 120, 70), wheel);
  check(ui.beat.assignment(ch) == 5, "Kick to mixer 5");
  ui.beat.toggle(ch, 60, 0);
  ui.changed();
  ui.setMode(true);
  ui.grabKeyboardFocus();
  auto space = [&] { ui.keyPressed(KeyPress(KeyPress::spaceKey)); };
  space();
  check(ui.engine.playing, "Space starts pattern");
  ui.engine.seek(.2);
  ui.pauseBtn.onClick();
  check(!ui.engine.playing && std::abs(ui.engine.cursor.load() - .2) < .001, "Pause retains cursor");
  space();
  check(ui.engine.playing && ui.engine.cursor > .19, "Resume");
  space();
  check(!ui.engine.playing && ui.engine.cursor == 0, "Stop returns to origin");
  check(ui.engine.graph.channels[4]->hits.size() == 1, "Pattern cue routed to strip 5");
  ui.setMode(false);
  check(ui.engine.graph.channels[4]->hits.empty(), "Song ignores unplaced sequence");
  auto hit = event(w[0].body, ui.x0 + 6, ui.top + 18);
  ui.arrDown(hit);
  ui.arrDrag(event(w[0].body, ui.x0 + 180, ui.top + 18, 1, false, true, 172, 0));
  ui.arrUp(hit);
  check(ui.song.clips.size() == 2, "Paint by dragging");
  ui.removeClip(1);
  check(ui.song.clips.size() == 1, "Playlist placement");
  ui.arrDown(hit);
  ui.arrDrag(event(w[0].body, ui.x0 + 6, ui.top + 18 + ui.row, 1, false, true, 0, ui.row));
  ui.arrUp(hit);
  check(!ui.song.clips.empty() && ui.song.clips[0].track == 1 && ui.beat.assignment(ch) == 5,
        "Vertical drag retains mixer routing");
  if (!ui.song.clips.empty())
    ui.song.clips[0].track = 0;
  ui.stamp(ui.beat.pattern, 0, ui.song.period(ui.song.active));
  ui.changed();
  ui.drawPage();
  ui.song.playlist[18] = {"Bridge", 3, 88};
  ui.song.clips[1].track = 18;
  ui.ensureStrips(11);
  ui.requestRemoval(10, true);
  check(ui.song.clips[1].track == 18 && ui.heightOf(18) == 88 && ui.beat.assignment(ch) == 5,
        "Strip creation and removal preserve Track 19 placement and mixer route");
  snapshot("Placement");
  auto project = folder.getChildFile("Instances.kks");
  ui.store(project);
  kks::Song reread;
  check(ui.lib.load(project, reread) && reread.clips.size() == 2 && reread.clips[1].track == 18 &&
            reread.playlist[18].name == "Bridge" && reread.playlist[18].colour == 3 &&
            reread.playlist[18].height == 88 && reread.active == ui.song.active &&
            reread.patterns.getChildWithProperty("id", reread.active)
                    .getChildWithName("Channels")
                    .getChild(0)["dest"]
                    .toString() == reread.lanes[4].rack->id,
        "Instance, pattern selection and mixer ID recall");
  ui.engine.seek(.12);
  space();
  space();
  check(!ui.engine.playing && std::abs(ui.engine.cursor.load() - .12) < .001,
        "Song Space returns to nonzero start");
  ui.removeClip(1);
  auto snapBounds = w[2].getBounds();
  snapBounds.setPosition(5, 4);
  ui.snapping = true;
  ui.magnetize(w[2], snapBounds, false, false, false, false);
  check(snapBounds.getX() == 0 && snapBounds.getY() == 0, "Boundary snap");
  snapBounds.setPosition(w[2].getRight() + 3, 4);
  ui.magnetize(w[0], snapBounds, false, false, false, false);
  check(snapBounds.getX() == w[2].getRight(), "Window to window magnetic alignment");
  ui.magnet.onClick();
  snapBounds.setPosition(3, 4);
  ui.magnetize(w[2], snapBounds, false, false, false, false);
  check(snapBounds.getX() == 3 && snapBounds.getY() == 4, "Snap toggle disables guides and attraction");
  ui.magnet.onClick();
  ui.workspace.gx = ui.workspace.gy = -1;
  ui.beat.mouseDown(event(ui.beat, ui.beat.left() + 2, 70, 1, true));
  check(ch.getNumChildren() == 0, "Right click turns step off");
  ui.bank.undo.undo();
  check(ch.getNumChildren() == 1, "Undo step deletion");
  ui.syncRoll();
  ui.roll.low = 60;
  ui.roll.mouseDown(event(ui.roll, ui.roll.left() + 1, ui.roll.py(60) + 2, 1, true));
  check(ch.getNumChildren() == 0, "Piano Roll right click removes note");
  ui.arrDown(event(w[0].body, ui.x0 + 6, ui.top + 18, 1, true));
  check(ui.song.clips.empty(), "Right removal");
  ui.install(false, {});
  ui.song.lanes.clear();
  ui.setMode(false);
  ui.drawPage();
  auto drum = File(ui.beat.active()["path"].toString());
  auto sampleFolder = kks::packRoot().getChildFile("01 Studio/Acoustic");
  sampleFolder.createDirectory();
  auto wav = sampleFolder.getChildFile("Studio kick.wav");
  if (!wav.exists())
    drum.copyFileTo(wav);
  MidiFile mf;
  mf.setTicksPerQuarterNote(960);
  MidiMessageSequence seq;
  seq.addEvent(MidiMessage::noteOn(1, 60, uint8(105)));
  mf.addTrack(seq);
  auto mid = sampleFolder.getChildFile("Phrase.mid");
  if (!mid.exists()) {
    FileOutputStream stream(mid);
    mf.writeTo(stream);
  }
  ui.tree();
  auto find = [&](File f) {
    for (int i = 0; i < int(ui.entries.size()); i++)
      if (ui.entries[i].f == f)
        return i;
    return -1;
  };
  auto visit = [&](File f, int clicks) {
    int i = find(f);
    if (i < 0)
      return false;
    ui.scroll = i;
    ui.browserClick(event(ui, 36, 198, clicks));
    return true;
  };
  bool browse = visit(sampleFolder.getParentDirectory(), 1) && visit(sampleFolder, 1) &&
                find(mid) >= 0 && visit(wav, 1);
  kks::Buffer out(2, 512);
  auto render = [&] {
    for(int n=0;n<500 && ui.loads.getNumJobs();++n)Thread::sleep(4);
    ui.drainHear();
    ui.engine.audioDeviceIOCallbackWithContext(nullptr, 0, out.getArrayOfWritePointers(), 2, 512, {});
    return out.getMagnitude(0, 512);
  };
  float audition = render();
  check(browse && audition > .001f,
        "Expand nested USER PACKS, enumerate MIDI and single-click preview " + String(audition, 5));
  ui.silenceNow();check(!ui.engine.audition,"Stop preview clears audition");
  ui.search.setText("Studio kick", false);
  ui.tree(true);
  for(int i=0;i<500&&ui.indexing.getNumJobs();++i)Thread::sleep(4);
  ui.publishMatches();
  check(find(wav) >= 0 && find(mid) < 0, "Search actual file by name");
  ui.search.clear();
  ui.tree();
  ui.scroll = 0;
  auto factory = ui.factoryRoot();
  auto kicks = factory.getChildFile("Kicks");
  auto sounds = kicks.findChildFiles(File::findFiles, false, "*.wav");
  bool factoryOK = visit(factory, 1) && visit(kicks, 1) && sounds.size() == 16;
  if (factoryOK) {
    wav = sounds[0];
    factoryOK = visit(wav, 2) && render() > .0001f;
    visit(sounds[1],1);visit(wav,1);
    check(render()>.0001f && ui.engine.audition,"Sequential preview replacement");
    ui.silence.onClick();check(!ui.engine.audition,"Browser stop button");
    ui.engine.hear(kks::Lane{});
  }
  check(factoryOK, "Open installed factory folder and preview kick PCM");
  snapshot("Factory");
  ui.openView(2);
  ui.picked = wav;
  ui.dragging = true;
  auto pt = ui.getLocalPoint(&w[2], Point<int>{250, 103});
  ui.mouseDrag(event(ui,pt.x,pt.y,1,false,true,240,50));
  check(ui.draggingAudio&&ui.audioTarget(pt)==2,"Rack drag badge");
  snapshot("DropBadge");
  ui.mouseUp(event(ui, pt.x, pt.y, 1, false, true, 240, 50));
  check(ui.beat.channels().getNumChildren() == 5 &&
            ui.beat.active()["path"].toString() == wav.getFullPathName(),
        "Drag release over Beat Rack adds a sample");
  ui.openView(0);
  ui.picked = wav;
  ui.dragging = true;
  pt = ui.getLocalPoint(&w[0].body, Point<int>{ui.x0, 220});
  auto converted=w[0].body.getLocalPoint(&ui,pt);
  log.appendText("Drop "+converted.toString()+" header "+String(ui.x0)+" target "+String(ui.audioTarget(pt))+"\n");
  ui.mouseUp(event(ui, pt.x, pt.y, 1, false, true, 260, 22));
  check(ui.song.lanes.size() == 1 && ui.song.lanes[0].data, "Drag release over Playlist adds audio");
  ui.dragging=true;ui.picked=wav;
  ui.keyPressed(KeyPress(KeyPress::escapeKey));ui.mouseUp(event(ui,pt.x,pt.y,1,false,true,255,22));
  check(ui.song.lanes.size()==1&&!ui.dragging,"Escape cancels drag");
  ui.stamp(ui.beat.pattern, 0, 0);
  check(ui.mediaAt(0, 0) == 0 && ui.findClip(0, 0) == 0,
        "Audio and pattern coexist on same Playlist lane");
  ui.removeClip(0);
  ui.beat.selected = 0;
  ui.syncRoll();
  ui.grabKeyboardFocus();
  {
    auto& roll=ui.roll;roll.low=54;
    roll.mouseDown(event(roll,13,roll.py(60)+3));
    float a=render();
    roll.mouseDrag(event(roll,13,roll.py(62)+3,1,0,true,0,-40));
    float b=render();
    check(a>.00001f&&b>.00001f&&roll.sounding==62&&!ui.engine.liveHeld.test(60),"Piano slide selected sample and release previous key");
    roll.mouseUp(event(roll,13,roll.py(62)+3));
    check(!ui.engine.liveHeld.any()&&roll.sounding==-1,"Audition note-off");
  }
  ui.toggle(ui.typing, true);
  ui.toggle(ui.writeNotes, true);
  bool keyboard = ui.keyPressed(KeyPress('Q')) && ui.keyPressed(KeyPress('E')) && ui.notes.size() == 2;
  float peak = render();
  check(keyboard && peak > .001f && ui.roll.lit.size() == 2,
        "Typing chord into sample engine with key highlights, PCM peak " + String(peak, 6));
  {
    TemporaryFile tmp(folder.getChildFile("Typing.wav"));
    auto stream = tmp.getFile().createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(
        WavAudioFormat().createWriterFor(stream.get(), 48000, 2, 16, {}, 0));
    if (writer) {
      stream.release();
      for (int j = 0; j < 46; j++) {
        writer->writeFromAudioSampleBuffer(out, 0, 512);
        render();
      }
      writer.reset();
      tmp.overwriteTargetFileWithTemporary();
    }
  }
  ui.releaseKeys();
  check(ui.notes.empty() && ui.roll.lit.empty() && ui.beat.active().getNumChildren() == 2 &&
            render() == 0,
        "Note off, panic and MIDI recording");
  ui.search.grabKeyboardFocus();
  check(!ui.keyPressed(KeyPress(KeyPress::spaceKey)) && !ui.keyPressed(KeyPress('Z')) &&
            ui.notes.empty(),
        "Typing blocked in text input");
  ui.grabKeyboardFocus();
  ui.toggle(ui.writeNotes, false);
  auto &list = w[0].body;
  ui.arrDown(event(list, 115, ui.top + ui.row - 2));
  ui.arrDrag(event(list, 115, ui.top + ui.row + 15, 1, false, true, 0, 17));
  ui.arrUp(event(list, 115, ui.top + ui.row + 15));
  check(!ui.song.lanes.empty() && ui.song.playlist[0].height == ui.row + 17,
        "Individual track boundary drag");
  ui.arrDown(event(list, ui.x0, 210));
  ui.arrDrag(event(list, 188, 210, 1, false, true, 36, 0));
  ui.arrUp(event(list, 188, 210));
  ui.zin.onClick();
  check(ui.zoom > 1 && ui.header == 188, "Header drag and horizontal zoom");
  ui.arrDown(event(list, ui.x0 + 10, 220, 1, 2));
  auto modal = Component::getCurrentlyModalComponent() != nullptr;
  PopupMenu::dismissAllActiveMenus();
  ui.splitAt(.25);
  check(modal && ui.song.lanes.size() == 2,
        "Secondary menu opened and split command created second clip");
  ui.history(false);
  check(ui.song.lanes.size() == 1, "Slice undo");
  ui.history(true);
  for (int i = 0; i < 4; i++) {
    auto &v = w[i];
    ui.openView(i);
    if (v.maxim)
      v.maximize();
    v.setBounds(32 + 20 * i, 12 + 15 * i, 701 + i * 12, 329 + i * 15);
    auto bounds = v.getBounds();
    v.minimise();
    bool ok = v.mini && v.getHeight() == 28;
    v.show();
    ok &= v.getBounds() == bounds;
    v.maximize();
    ok &= v.maxim && v.getBounds() == ui.workspace.getLocalBounds();
    v.maximize();
    v.hide();
    ok &= !v.isVisible();
    ui.openView(i);
    check(ok && v.getBounds() == bounds && ui.song.lanes.size() == 2 &&
              ui.beat.active().getNumChildren() == 2,
          v.title + " move, resize, minimize, restore, maximize, close and reopen");
  }
  auto before = w[2].getBounds();
  ui.saveLayout();
  ui.resetLayout();
  ui.readLayout();
  ui.drawPage();
  check(before == w[2].getBounds() && ui.header == 188 && ui.zoom > 1 && w[0].isVisible() &&
            w[1].isVisible() && w[2].isVisible() && w[3].isVisible(),
        "Layout persistence with four simultaneous views");
  ui.install(true, {});
  ui.drawPage();
  ui.bind();
  for (int i = 0; i < 4; i++) {
    ui.beat.addChannel(
        kks::sub("Starter drums")
            .getChildFile(StringArray{"Kick.wav", "Snare.wav", "Clap.wav", "Hi-hat.wav"}[i]));
    for (int j = i; j < 16; j += i == 3 ? 2 : 4)
      ui.beat.toggle(ui.beat.active(), 60, j);
  }
  ui.beat.selected = 0;
  for (int j = 0; j < 8; j++)
    ui.bank.addNote(ui.beat.active(), 60 + (j % 4) * 2, j * .5, .4, 70 + 6 * j);
  ui.roll.low = 50;
  ui.syncRoll();
  ui.changed();
  ui.drawPage();
  w[0].maxim = true;
  w[0].fit();
  w[1].setBounds(16, 113, 819, 424);
  w[3].setBounds(292, 36, 755, 374);
  w[2].setBounds(36, 223, 765, 263);
  ui.openView(0);
  ui.openView(1);
  ui.openView(3);
  ui.openView(2);
  ui.message =
      "Keys    /    Q to U     |     Z to M one octave below     |     F5   F6   F7   F9 to focus";
  snapshot("Overlapping");
  ui.openView(1);
  snapshot("Mixer-front");
  ui.openView(3);
  snapshot("Piano-front");
  ui.openView(0);
  snapshot("Playlist-front");
  {
    ui.install(false,{});
    ui.setMode(false);
    ui.engine.seek(0);
    ui.addFile(wav,false,0);
    ui.drawPage();
    auto oldBounds=w[0].getBounds();
    w[0].setBounds(0,0,760,570);ui.drawPage();
    ui.first=0;ui.origin=0;ui.zoom=8;ui.setTool(0);
    auto& area=w[0].body;
    int audio=int(ui.song.lanes.size())-1;
    ui.song.lanes[audio].bus=ui.song.lanes[1].rack->id;
    auto a=ui.beat.pattern;
    auto b=ui.bank.addPattern("Placement B");
    ui.stamp(a,1,0);ui.stamp(b,2,0);
    auto tap=[&](int x,int y){auto evt=event(area,x,y);ui.arrDown(evt);ui.arrUp(evt);};
    auto pick=[&](int r){tap(ui.x0+6,ui.top+ui.row*r+15);};
    auto put=[&](int r){tap(ui.x0+(ui.x1-ui.x0)/2,ui.top+ui.row*r+15);};
    int count=int(ui.song.lanes.size());
    pick(1);pick(2);
    check(ui.song.clips.size()==2 && ui.beat.pattern==b,"Select pattern B without duplicating A or B");
    put(3);
    check(ui.song.clips.size()==3 && ui.song.clips.back().pattern==b["id"].toString(),"Pattern to pattern placement");
    pick(0);put(4);
    bool added=int(ui.song.lanes.size())==count+1;
    check(added && ui.song.lanes.back().data==ui.song.lanes[audio].data &&
      ui.song.lanes.back().bus==ui.song.lanes[audio].bus && ui.song.lanes.back().playlistRow==4 &&
      ui.song.lanes.back().rack->id!=ui.song.lanes[audio].rack->id,"Pattern to audio placement preserves routing and independent identity");
    if(added){
      ui.history(false);check(int(ui.song.lanes.size())==count,"Undo sample placement");
      ui.history(true);check(int(ui.song.lanes.size())==count+1,"Redo sample placement");
    }
    pick(0);pick(1);put(5);
    check(ui.song.clips.size()==4 && ui.song.clips.back().pattern==a["id"].toString(),"Audio to pattern placement");
    for(int n=0;n<8;n++){
      ui.setTool(n);
      bool unique=true;
      for(int other=0;other<n;other++)unique&=ui.modeCursor(other)!=ui.modeCursor(n);
      check(unique && ui.modeAt(ui.x0+10,ui.top+ui.row+15)==n,"Playlist tool cursor "+String(n));
    }
    ui.setTool(0);
    auto mid=event(area,ui.x0+(ui.x1-ui.x0)/2,ui.top+13);
    auto t=ui.secondsAt(mid.x);
    MouseWheelDetails wheel{};wheel.deltaY=1;
    ui.arrWheel(mid,wheel);
    check(ui.zoom>8 && std::abs(t-ui.secondsAt(mid.x))<1.e-7,"Wheel anchor in");
    wheel.deltaY=-1;ui.arrWheel(mid,wheel);
    check(std::abs(ui.zoom-8)<1.e-6 && std::abs(t-ui.secondsAt(mid.x))<1.e-7,"Wheel anchor out");
    ui.origin=0;
    for(int axis:{1,2}){
      auto c=ui.handle(axis).getCentre();
      ui.arrDown(event(area,c.x,c.y));
      int dx=axis==1?45:0,dy=axis==2?32:0;
      auto drag=event(area,c.x+dx,c.y+dy,1,0,true,dx,dy);
      ui.arrDrag(drag);ui.arrUp(drag);
      check(axis==1?ui.origin>0:ui.first>0,"Drag Playlist scrollbar "+String(axis));
    }
    ui.first=0;ui.origin=0;
    check(ui.modeAt(ui.x0,ui.top+14)==9 && ui.modeAt(ui.x0+25,ui.top+ui.row-1)==10,"Header and track boundary cursors");
    kks::Song reloaded;
    auto path101=folder.getChildFile("Playlist101.kks");
    check(ui.lib.save(ui.song,path101) && ui.lib.load(path101,reloaded) &&
          reloaded.clips.size()==4 && reloaded.lanes.size()==size_t(count+1) &&
          reloaded.lanes.back().data && reloaded.lanes.back().playlistRow==4 &&
          reloaded.lanes.back().bus==reloaded.lanes[1].rack->id &&
          reloaded.clips.back().pattern==ui.song.clips.back().pattern,"Playlist sources save, reopen and retain mixer route");
    ui.zoom=1;
    int edge=ui.x0+int(ui.song.length(ui.song.clips.front())*(ui.x1-ui.x0)/ui.span())-2;
    int y=ui.top+ui.row+15;
    check(ui.modeAt(edge,y)==9,"Pattern end cursor");
    ui.arrDown(event(area,edge,y));
    auto trim=event(area,edge-18,y,1,0,true,-18,0);
    ui.arrDrag(trim);ui.arrUp(trim);
    check(ui.song.clips.size()==4 && ui.song.clips.front().duration>0 &&
          ui.song.clips.front().duration<ui.song.period(ui.song.clips.front().pattern),"Pattern edge trim without duplication");
    auto total=ui.song.lanes.size();
    ui.arrDown(event(area,ui.x0+6,ui.top+15));
    auto shift=event(area,ui.x0+36,ui.top+15,1,0,true,30,0);
    ui.arrDrag(shift);ui.arrUp(shift);
    check(ui.song.lanes.size()==total && ui.song.lanes[audio].start>0,"Audio drag without duplication");
    w[0].setBounds(oldBounds);ui.drawPage();
  }

  {
    using namespace kks;
    ui.install(false, {});
    ui.setMode(false);
    ui.engine.seek(0);
    ui.addFile(wav, false, 0);
    ui.drawPage();
    int media = int(ui.song.lanes.size()) - 1;
    auto &view = ui.audioView;
    ui.tool = 0;
    ui.origin = 0;
    ui.first = 0;
    ui.zoom = 8;
    auto click = [&](int count, bool drag) {
      auto evt = event(w[0].body, ui.x0 + 6, ui.top + 15, count, 0, drag);
      ui.arrDown(evt);
      ui.arrUp(evt);
    };
    click(1, false);
    check(!ui.soundWindow.isVisible() && ui.chosen == media, "Single click selects imported audio");
    click(2, true);
    check(!ui.soundWindow.isVisible(), "Drag suppresses clip editor");
    click(2, false);
    check(ui.soundWindow.isVisible() && view.index() == media, "Double click imported WAV");
    if (view.current()) {
      view.choose(2);
      check(view.current()->bus == ui.song.lanes[1].rack->id && view.current()->playlistRow == 0,
            "Route imported audio independently of row");
    }
    ui.soundWindow.hide();
    Engine input;
    input.sr = 48000;
    input.route(0, 1);
    Buffer signal(2, 480), output(2, 480);
    bool began = input.begin(folder.getChildFile("ClipTakes"), "Vocal test", false, 0);
    for (int block = 0; block < 120; block++) {
      for (int j = 0; j < 480; j++) {
        double t = (block * 480 + j) / 48000.;
        signal.setSample(0, j, float(.25 * std::sin(6283.185307 * t) * (.7 + .3 * std::cos(18 * t))));
        signal.setSample(1, j, float(.15 * std::sin(3141.592654 * t)));
      }
      input.audioDeviceIOCallbackWithContext(signal.getArrayOfReadPointers(), 2,
                                             output.getArrayOfWritePointers(), 2, 480, {});
    }
    auto takes = input.finish(ui.lib);
    check(began && takes.size() == 1 && takes[0].data, "Recorded stereo WAV fixture");
    if (takes.size() == 1 && takes[0].data) {
      auto original = takes[0].file;
      MemoryBlock before;
      original.loadFileAsData(before);
      ui.song.lanes.push_back(takes[0]);
      auto &take = ui.song.lanes.back();
      take.playlistRow = 0;
      take.start = 0;
      click(2, false);
      check(view.current() == &take && view.channels == 2 && view.bits > 0,
            "Double click recorded stereo take");
      if (view.current()) {
        auto pcmForKnobs = [&] {
          auto &clip = *view.current();
          Buffer b(2, 57600);
          b.clear();
          MixGraph::mix(b, clip.data, clip.rate, 0, clip.length(), clip.offset,
                        Decibels::decibelsToGain(clip.clipGain), 0, 0, 48000, 57600, &clip, 110);
          return b;
        };
        for (int j = 0; j < 13; j++) {
          view.reset.onClick();
          if (j == 12)
            view.param[10].setValue(65, sendNotificationSync);
          auto &knob = view.param[j];
          auto initial = knob.getValue();
          auto beforeKnob = pcmForKnobs();
          int x = knob.getWidth() / 2, y = knob.getHeight() / 3;
          MouseWheelDetails wheel{};
          wheel.deltaY = .35f;
          knob.mouseWheelMove(event(knob, x, y, 1, 3), wheel);
          auto afterKnob = pcmForKnobs();
          afterKnob.addFrom(0, 0, beforeKnob, 0, 0, 57600, -1.f);
          afterKnob.addFrom(1, 0, beforeKnob, 1, 0, 57600, -1.f);
          bool changed = initial != knob.getValue() && afterKnob.getMagnitude(0, 57600) > .00001;
          knob.mouseDoubleClick(event(knob, x, y, 2));
          check(changed && std::abs(knob.getValue() - initial) < .0001,
                "Wheel changes playback and double click resets " + view.names[j]);
        }
        view.reset.onClick();
        auto &fine = view.param[0];
        auto dragGain = [&](int flags) {
          int x = fine.getWidth() / 2, y = 25;
          fine.mouseDown(event(fine, x, y, 1, flags));
          fine.mouseDrag(event(fine, x, y + 20, 1, flags, true, 0, 20));
          fine.mouseUp(event(fine, x, y + 20, 1, flags, true, 0, 20));
          double v = std::abs(fine.getValue());
          fine.mouseDoubleClick(event(fine, x, y, 2));
          return v;
        };
        double regular = dragGain(0), precise = dragGain(4);
        check(regular > 0 && precise > 0 && precise < regular * .15,
              "Shift drag fine adjustment " + String(regular) + " vs " + String(precise));
        for (int theme = 0; theme < 6; theme++) {
          ui.palette.setSelectedItemIndex(theme, dontSendNotification);
          ui.themeChanged();
          check(view.param[0].getSliderStyle() == Slider::RotaryHorizontalVerticalDrag &&
                    view.param[12].isVisible() && view.zoom.getSliderStyle() == Slider::LinearHorizontal,
                "Clip rotary controls and waveform navigation in theme " + String(theme + 1));
        }
        ui.palette.setSelectedItemIndex(0, dontSendNotification);
        ui.themeChanged();
        view.choose(2);
        view.param[0].setValue(-6, sendNotificationSync);
        view.param[1].setValue(-100, sendNotificationSync);
        view.param[6].setValue(.1, sendNotificationSync);
        view.param[7].setValue(.1, sendNotificationSync);
        view.param[8].setValue(.05, sendNotificationSync);
        view.param[9].setValue(.12, sendNotificationSync);
        view.param[10].setValue(50, sendNotificationSync);
        view.flags[4].onClick();
        view.zoom.setValue(1.1, sendNotificationSync);
        snapshot("Audio-Clip-Editor");
        view.play.onClick();
        check(ui.engine.previewSeconds == 0, "Clip preview start");
        view.play.onClick();
        check(ui.engine.previewSeconds < 0, "Clip preview stop");
        ui.history(false);
        check(view.current() && !view.current()->edit.sync, "Clip undo");
        ui.history(true);
        check(view.current() && view.current()->edit.sync, "Clip redo");
        auto f = folder.getChildFile("Editor.kks");
        Song restored;
        bool ok = ui.lib.save(ui.song, f) && ui.lib.load(f, restored) &&
                  restored.lanes.size() == ui.song.lanes.size();
        check(ok && restored.lanes.back().bus == restored.lanes[1].rack->id &&
                  restored.lanes.back().edit.sync && restored.lanes.back().edit.trem == .5,
              "Shared insert and modulation recall");
        if (ok) {
          auto &l = restored.lanes.back();
          restored.lanes[media].mute = true;
          restored.lanes[1].gain = -6;
          restored.master = 0;
          Export ex(restored, folder.getNonexistentChildFile("Edited", "", false), false, 48000, 24, 0);
          ex.run();
          Lane mix;
          mix.file = ex.dir.getChildFile("00 Stereo mix.wav");
          bool valid = ui.lib.read(mix) && mix.data->getNumSamples() >= 48000;
          double error = 0;
          if (valid)
            for (int j = 0; j < 48000; j++) {
              double t = j / 48000.;
              double expected =
                  l.data->getSample(0, j + 4800) * std::pow(10., -12. / 20) * jmin(1., t / .05) *
                  jmin(1., (1 - t) / .12) *
                  (.75 + .25 * std::sin(2 * MathConstants<double>::pi * 4 * t * restored.bpm / 60));
              error = jmax(error, std::abs(expected - mix.data->getSample(0, j)),
                           std::abs(double(mix.data->getSample(1, j))));
            }
          check(valid && error < .0001,
                "Recorded trim fades pan tremolo routed export error " + String(error, 7));
        }
        view.target.mouseDown(event(view.target, 15, 9, 2));
        check(ui.page == 1 && ui.chosen == 1 && w[1].isVisible(),
              "Double click destination locates mixer insert");
        auto saved = ui.soundWindow.getBounds();
        ui.soundWindow.setBounds(12, 10, 646, 398);
        ui.soundWindow.raise();
        snapshot("Knobs-Compact");
        check(view.getWidth() > 600 && view.getHeight() >= 340, "Resize clip editor");
        ui.soundWindow.setBounds(saved);
        view.choose(0);
        check(view.current()->bus.isEmpty(), "Route to Master");
        view.choose(2);
        auto probe = *view.current();
        probe.edit = {};
        probe.offset = probe.trim = probe.fadeIn = probe.fadeOut = probe.clipGain = 0;
        probe.data = std::make_shared<Buffer>(2, 48000);
        for (int i = 0; i < 48000; i++) {
          probe.data->setSample(0, i,
                                float(.3 * std::sin(MathConstants<double>::twoPi * 1000 * i / 48000)));
          probe.data->setSample(1, i, 0);
        }
        probe.analyse();
        auto process = [&]() {
          Buffer b(2, 4800);
          b.clear();
          MixGraph::mix(b, probe.data, 48000, 0, probe.length(), 0, 1, 0, .2, 48000, 4800, &probe);
          return b;
        };
        auto frequency = [&]() {
          auto b = process();
          int crossings = 0;
          for (int j = 1; j < 4800; j++)
            if (b.getSample(0, j - 1) <= 0 && b.getSample(0, j) > 0)
              crossings++;
          return crossings * 10;
        };
        probe.edit.speed = 2;
        check(probe.length() == .5 && std::abs(frequency() - 2000) <= 10,
              "Double speed halves duration and doubles frequency");
        probe.edit.speed = 1;
        probe.edit.pitch = 12;
        check(probe.length() == 1 && std::abs(frequency() - 2000) <= 10,
              "Octave shift preserves duration");
        probe.edit.pitch = 0;
        probe.edit.stretch = 2;
        check(probe.length() == 2 && std::abs(frequency() - 1000) <= 10,
              "Stretch doubles duration preserving test pitch");
        probe.edit = {};
        probe.edit.width = 0;
        auto mono = process();
        check(mono.getSample(1, 12) == mono.getSample(0, 12) && mono.getSample(0, 12) > .14,
              "Stereo width to mono");
        probe.edit = {};
        probe.edit.invert = probe.edit.normal = true;
        check(std::abs(process().getSample(0, 12) + .98) < .0001, "Inversion and peak normalization");
        probe.edit = {};
        probe.reverse = true;
        check(std::abs(process().getSample(0, 12) - probe.data->getSample(0, 48000 - 9600 - 13)) < .0001,
              "Reverse source mapping");
        probe.reverse = false;
        probe.edit.autoPan = 1;
        probe.edit.hz = 1;
        check(std::abs(process().getSample(0, 2412)) < .001, "Auto-pan depth at quarter cycle");
        view.flags[5].onClick();
        check(view.current()->edit.bypass, "Bypass edits");
        view.reset.onClick();
        check(view.current()->clipGain == 0 && view.current()->length() == 1.2, "Reset source span");
        MemoryBlock after;
        original.loadFileAsData(after);
        check(before == after, "Source WAV byte preservation");
        ui.soundWindow.hide();
      }
    }
  }
  {
    using namespace kks;
    ui.install(false, {});
    ui.drawPage();
    ui.expanded.addIfNotAlreadyThere("Factory Instruments");
    ui.expanded.addIfNotAlreadyThere("Keys");
    ui.tree();
    int found = 0;
    for (auto &e : ui.entries)
      if (e.factory >= 0)
        found++;
    check(found >= 4, "Browser keys category");
    TemporaryFile tmp(folder.getChildFile("Instruments.wav"));
    auto stream = tmp.getFile().createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(
        WavAudioFormat().createWriterFor(stream.get(), 48000, 2, 16, {}, 0));
    if (writer)
      stream.release();
    for (int i = 0; i < patchCount; i++) {
      Sound cfg;
      cfg.id = i;
      Player player(cfg);
      Buffer b(2, 96000);
      b.clear();
      MidiBuffer midi;
      for (int j = 0; j < 4; j++) {
        int key = (i >= 23 && i <= 25 ? 36 : 60) + std::array<int, 4>{0, 4, 7, 12}[j];
        midi.addEvent(MidiMessage::noteOn(1, key, uint8(95 - j * 5)), j * 7200);
        midi.addEvent(MidiMessage::noteOff(1, key), 48000);
      }
      player.process(b, midi, 96000, 48000);
      auto peak = b.getMagnitude(0, 48000);
      check(peak > .0001f && peak < 1.f && std::isfinite(peak) && b.getMagnitude(90000, 6000) < .001f,
            String(patches[i].name) + " chord and release " + String(peak, 4));
      if (writer)
        writer->writeFromAudioSampleBuffer(b, 0, 96000);
    }
    if (writer) {
      writer.reset();
      tmp.overwriteTargetFileWithTemporary();
    }
    ui.addFactory(0);
    ui.drawPage();
      ui.toggle(ui.typing, true);
    ui.force.setValue(87, sendNotificationSync);
    for (int view : {2, 0, 1, 3}) {
      ui.openView(view);
      ui.drawPage();
      ui.grabKeyboardFocus();
      bool played = ui.keyPressed(KeyPress('Q')) && ui.keyPressed(KeyPress('E')) && ui.notes.size() == 2;
      float peak = 0;
      for (int i = 0; i < 18; i++)
        peak = jmax(peak, render());
      check(played && peak > .0001f,
            "Live chord workspace " + String(view) + " peak " + String(peak, 5));
      ui.releaseKeys();
      render();
    }
    ui.setMode(true);
    ui.engine.play(true);
    ui.pressNote(60);
    ui.toggle(ui.pedal, true);
    ui.pedal.onClick();
    ui.releaseNote(60);
    float sustained = 0;
    for (int i = 0; i < 36; i++)
      sustained = render();
    check(sustained > .00001f, "Sustain during transport");
    ui.toggle(ui.pedal, false);
    ui.pedal.onClick();
    for (int i = 0; i < 50; i++)
      render();
    check(render() < .0001f, "Pedal up release");
    ui.engine.play(false);
    ui.releaseKeys();
    ui.toggle(ui.writeNotes, true);
    ui.recStart = 0;
    ui.pressNote(60);
    ui.pressNote(64);
    render();
    ui.releaseKeys();
    ui.engine.handleIncomingMidiMessage(nullptr, MidiMessage::noteOn(1, 67, uint8(96)));
    render();
    ui.engine.handleIncomingMidiMessage(nullptr, MidiMessage::noteOff(1, 67));
    ui.drainKeyboard();
    ui.toggle(ui.writeNotes, false);
    auto c = ui.beat.active();
    check(c.getNumChildren() == 3 && int(c.getChild(0)["velocity"]) == 87 &&
              int(c.getChild(2)["velocity"]) == 96,
          "Recorded typing chord plus simulated MIDI overdub");
    ui.setAssignment(c, 2);
    ui.channelAction(c, 5);
    ui.instrument.knobs[1].setValue(-30, sendNotificationSync);
    ui.drawPage();
    snapshot("Factory-Instruments");
    ui.stamp(ui.beat.pattern, 0, 0);
    auto project8 = folder.getChildFile("Instruments.kks");
    ui.store(project8);
    Song recalled;
    int idx = ui.number(c["instrument"].toString()) - 1;
    bool ok = ui.lib.load(project8, recalled) && isPositiveAndBelow(idx, int(recalled.lanes.size())) &&
              recalled.lanes[idx].sound.id == 0 && recalled.lanes[idx].sound.v[1] == -30 &&
              recalled.lanes[idx].bus == recalled.lanes[1].rack->id;
    check(ok, "Factory instrument and insert assignment recall");
    if (ok) {
      Export ex(recalled, folder.getNonexistentChildFile("FactoryMix", "", false), false, 48000, 24, 0);
      ex.run();
      Lane mix;
      mix.file = ex.dir.getChildFile("00 Stereo mix.wav");
      check(ui.lib.read(mix) && mix.data->getMagnitude(0, mix.data->getNumSamples()) > .0001f,
            "Recorded factory pattern rendered to WAV");
      if(File::getCurrentWorkingDirectory().getChildFile("VST3/KingKVox.vst3").exists()){
        Song production=recalled;
        production.guard.enabled=true;
        bool ready=true;
        for(auto name:{"KingKGuitar","KingKVox"}){
          Lane l;l.file=wav;l.name=String("Synthetic test / ")+name;l.playlistRow=int(production.lanes.size());l.gain=-12;
          auto slot=std::make_shared<Slot>();
          slot->desc=description(File::getCurrentWorkingDirectory().getChildFile("VST3/"+String(name)+".vst3"));
          ready &= ui.lib.read(l)&&slot->load(48000);
          l.rack->slots.push_back(slot);production.lanes.push_back(l);
        }
        Lane drums;drums.file=ui.factoryRoot().getChildFile("Kicks").findChildFiles(File::findFiles,false,"*.wav").getFirst();
        ready &= ui.lib.read(drums);
        drums.name="Factory kick";drums.start=.5;drums.playlistRow=3;production.lanes.push_back(drums);
        Envelope env;env.rack="MASTER";env.points={{0,.5},{.5,.3},{1,.5}};production.envelopes.push_back(env);
        Song copy;auto project=folder.getChildFile("Production.kks");
        ready &= ui.lib.save(production,project)&&ui.lib.load(project,copy);
        for(auto& l:copy.lanes)for(auto& slot:l.rack->slots)ready &= slot->load(48000);
        if(ready){
          Export render(copy,folder.getNonexistentChildFile("ProductionWAV","",false),false,48000,24,.5);
          render.run();Lane result;result.file=render.dir.getChildFile("00 Stereo mix.wav");
          ready=ui.lib.read(result)&&result.data->getMagnitude(0,result.data->getNumSamples())>.001f;
        }
        check(ready,"Factory MIDI, kick, synthetic KKG and KKV inputs, master automation and limiter recall and render");
      }
    }
    ui.pressNote(60);
    ui.addFactory(4, true);
    check(ui.notes.empty() && ui.song.lanes[idx].sound.id == 4, "Replace and panic");
    ui.channelEdit(ui.beat.active(), 24);
    check(ui.beat.active()["instrument"].toString() != c["instrument"].toString(),
          "Independent duplicate");
  }
  {
    using namespace kks;
    auto qa = File::getCurrentWorkingDirectory().getChildFile("KitQA05/VST3");
    if (qa.isDirectory()) {
      ui.install(false, {});
      ui.drawPage();
      ui.managePlugins();
      auto &mgr = *ui.manager;
      auto &pref = ui.prefs09;
      pref.dirs.clear();
      pref.off.clear();
      pref.failed.clear();
      pref.custom.clear();
      pref.add(qa);
      pref.add(qa);
      pref.add(qa.getParentDirectory());
      auto common =
          File::getSpecialLocation(File::globalApplicationsDirectory).getChildFile("Common Files/VST3");
      for (auto name : {"STL Tones", "Joey Sturgis Tones"})
        if (common.getChildFile(name).isDirectory())
          pref.add(common.getChildFile(name));
      auto invalid = qa.getChildFile("BrokenProbe.vst3");
      if (!invalid.exists())
        invalid.replaceWithText("Invalid fixture");
      mgr.directory(qa.getFullPathName());
      mgr.toggle.onClick();
      Desk::Preferences09 restored09;
      restored09.load();
      check(restored09.off.contains(qa.getFullPathName()) && restored09.dirs.size() == pref.dirs.size(),
            "Persist disabled scan location");
      mgr.toggle.onClick();
      auto finish = [&] {
        if (!ui.scan || !ui.scan->waitForThreadToExit(145000))
          return -1;
        int n = ui.scan->current;
        ui.poll();
        return n;
      };
      mgr.scan(0);
      int n = finish();
      check(n >= 4 && n <= 6 && pref.failed.contains(invalid.getFullPathName()),
            "Duplicate roots and failed probe isolation " + String(n));
      for (auto &row : mgr.rows)
        log.appendText("Probe " + row.values[0] + " " + row.values[5] + "\n");
      mgr.scan(1);
      check(finish() == 0, "New-only scan skips indexed and quarantined paths");
      mgr.query.setText("KingKDrums", false);
      mgr.refresh();
      if (!mgr.rows.empty()) {
        mgr.table.selectRow(0);
        restored09.load();
        check(restored09.get(mgr.rows[0].desc).fresh,"NEW persisted");
        mgr.star.onClick();
        check(root().getChildFile("favorites.txt").loadFileAsString().contains(mgr.rows[0].desc.fileOrIdentifier),"Favorite saved");
        mgr.table.selectRow(0);mgr.reviewed.onClick();restored09.load();
        check(!restored09.get(mgr.rows[0].desc).fresh,"Reviewed persisted");
        mgr.table.selectRow(0);
        mgr.category.setText("Live drums", false);
        mgr.tags.setText("Studio kit", false);
        mgr.save.onClick();
        restored09.load();
        check(restored09.get(mgr.rows[0].desc).tags == "Studio kit", "Category and tag persistence");
        mgr.table.selectRow(0);
        mgr.scan(3);
        check(finish() == 1, "Selected plug-in rescan");
      }
      mgr.query.setText("", false);
      mgr.refresh();
      mgr.table.selectRow(0);
      mgr.timerCallback();
      snapshot("Plugin-Manager");
      ui.managerWindow.hide();
      auto drag = [&](String name, int w) {
        for (int i = 0; i < int(ui.catalog.size()); i++)
          if (ui.catalog[i].name == name) {
            ui.openView(w);
            ui.drawPage();
            ui.windows[w].raise();
            ui.draggingFactory = -1;
            ui.draggingPlugin = i;
            ui.picked = File(ui.catalog[i].fileOrIdentifier);
            auto &body = ui.windows[w].body;
            auto drop = ui.getLocalPoint(&body, w == 2 ? Point<int>(138, 235)
                                                       : Point<int>(body.getWidth() - 170, 169));
            log.appendText("Drag " + name + " to " + drop.toString() + " target " +
                           String(int(ui.windows[w].isParentOf(ui.getComponentAt(drop)))) + "\n");
            ui.dropAt(drop);
            log.appendText(ui.message + "\n");
            return;
          }
      };
      drag("KingKDrums", 2);
      ui.closeEditors();
      bool instrument = ui.projectLoaded() && !ui.lane().rack->slots.empty();
      check(instrument, "Instrument drag into Beat Rack");
      if (instrument) {
        auto slot = ui.lane().rack->slots.front();
        auto file = folder.getChildFile("Manager09.kks");
        check(ui.musical(KeyPress::numberPad1) == 36 && ui.musical(KeyPress::numberPad9) == 51,
              "Selected KKD numpad mapping");
        auto midi05 = qa.getSiblingFile("Natural.mid");
        if (midi05.existsAsFile()) {
          for (int j : {0, 3}) {
            ui.openView(j);
            ui.drawPage();
            ui.windows[j].raise();
            ui.picked = midi05;
            ui.draggingPlugin = ui.draggingFactory = -1;
            int start = ui.song.patterns.getNumChildren();
            ui.dropAt(ui.getLocalPoint(&ui.windows[j], Point<int>(220, 166)));
            check(ui.song.patterns.getNumChildren() == start + 1 &&
                      ui.beat.active().getNumChildren() > 10 && (j != 0 || !ui.song.clips.empty()),
                  "KKD MIDI groove drop into " + String(j == 0 ? "Playlist" : "Piano Roll"));
          }
        }
        ui.store(file);
        auto oldBytes = slot->state;
        pref.custom[Desk::Preferences09::key(slot->desc)].blocked = true;
        ui.install(false, file);
        bool kept = false;
        for (auto &l : ui.song.lanes)
          for (auto &f : l.rack->slots)
            kept |= !f->plugin && f->state == oldBytes && oldBytes.getSize() > 0;
        check(kept, "Disabled plug-in retained saved binary state");
        pref.custom[Desk::Preferences09::key(slot->desc)].blocked = false;
        pref.save();
        ui.install(false, {});
        ui.chosen = 0;
        ui.masterSelected = false;
        ui.openView(1);
        ui.windows[1].maxim = true;
        ui.drawPage();
        drag("KingKVox", 1);
        ui.closeEditors();
        check(ui.projectLoaded() && !ui.lane().rack->slots.empty(), "Effect drop on mixer insert");
      }
    }
  }
  {
    ui.openView(1);ui.masterSelected=true;ui.drawPage();snapshot("Master-Limiter");
    ui.makeCurve(-1,0);ui.song.envelopes.back().points={{0,.5},{.33,.9},{.8,.2},{1,.5}};ui.drawPage();snapshot("Automation");
    kks::Song test;test.guard.enabled=true;test.guard.input=18;test.master=0;
    kks::Lane audio;audio.file=wav;
    if(ui.lib.read(audio)){
      test.lanes.push_back(audio);
      kks::Envelope env;env.rack=audio.rack->id;env.kind=1;env.points={{0,1},{1,1}};test.envelopes.push_back(env);
      auto outDir=folder.getChildFile(Uuid().toString());outDir.createDirectory();
      auto file=outDir.getChildFile("Limit.kks");
      kks::Song restored;
      check(ui.lib.save(test,file)&&ui.lib.load(file,restored)&&restored.guard.enabled&&restored.guard.input==18,"Master recall");
      kks::Export exportTest(restored,outDir.getChildFile("Render"),false,48000,24,.1);exportTest.run();
      kks::Lane mix;mix.file=exportTest.dir.getChildFile("00 Stereo mix.wav");
      bool ok=ui.lib.read(mix);float measured=0;
      if(ok)for(int c=0;c<2;c++)for(int i=16;i<mix.data->getNumSamples()-16;i++){
        auto* x=mix.data->getReadPointer(c)+i;
        measured=jmax(measured,std::abs(x[0]));
        if(std::abs(x[0])<.65f)continue;
        for(int phase=1;phase<8;++phase){
          double sum=0,weight=0;
          for(int j=-15;j<=16;j++){
            double a=(j-phase/8.)*MathConstants<double>::pi;
            double h=std::sin(a)/a*(.5+.5*std::cos(a/16));
            sum+=x[j]*h;weight+=h;
          }
          measured=jmax(measured,float(std::abs(sum/weight)));
        }
      }
      check(ok&&restored.envelopes.size()==1&&mix.data->getMagnitude(0,0,mix.data->getNumSamples())<.00001f&&mix.data->getMagnitude(1,0,mix.data->getNumSamples())>.1f,"Pan envelope save and export");
      check(ok&&measured>.65f&&measured<=.89126f,"Limited export dBTP "+String(Decibels::gainToDecibels(measured),4));
    }else check(false,"Limiter fixture");
  }
  log.appendText("Failures " + String(failures) + "\n");
  return failures;
}
