#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "Desk.h"
#include "../tests/Checks.h"
#define NOMINMAX
#include <windows.h>
#undef MessageBox
using namespace juce;
struct StudioApp final : JUCEApplication {
  struct Splash : Component {
    Suite::Style skin;
    String stage;
    float amount = 0;
    void paint(Graphics &g) override {
      Colour gold(0xffefbd69);
      g.setGradientFill(ColourGradient(Colour(0xff292933), 0, 0, Colour(0xff0e0e14), 0, 276, false));
      g.fillAll();
      for (int i = 0; i < 276; i += 3) {
        g.setColour(Colour(0x08ffffff));
        g.drawHorizontalLine(i, 0, 540);
      }
      g.setColour(gold);
      Path crown;
      crown.startNewSubPath(240, 47);
      for (auto p : {Point<float>(257, 58), {270, 34}, {283, 58}, {300, 47}, {293, 70}, {247, 70}})
        crown.lineTo(p);
      crown.closeSubPath();
      g.fillPath(crown);
      g.fillRect(247, 73, 46, 3);
      g.setFont(skin.font(41, true));
      g.drawText("KINGK STUDIO", 0, 83, 540, 56, Justification::centred);
      g.setColour(Colours::white);
      g.setFont(skin.font(17));
      g.drawText("DIGITAL AUDIO WORKSTATION", 0, 139, 540, 24, Justification::centred);
      g.drawText(stage, 38, 201, 380, 26, Justification::centredLeft);
      g.drawText("v0.9.2", 400, 201, 102, 26, Justification::centredRight);
      g.setColour(Colour(0xff41414c));
      g.fillRect(38, 234, 464, 3);
      g.setColour(gold);
      g.fillRect(38, 234, int(464 * amount), 3);
    }
    void status(String s, float f) {
      stage = s;
      amount = f;
      repaint();
      if (auto peer = getPeer())
        peer->performAnyPendingRepaintsNow();
    }
  };
  void launch(bool live) {
    auto hold = std::make_shared<Splash>();
    auto &splash = *hold;
    splash.setSize(540, 276);
    splash.addToDesktop(ComponentPeer::windowIsTemporary);
    splash.centreWithSize(540, 276);
    splash.setVisible(true);
    splash.status("Loading audio engine and workspace", .2f);
    try {
      window = std::make_unique<Window>(live);
      splash.status("Restoring workspace focus", .9f);
      if (!live) {
        auto file = File::getCurrentWorkingDirectory().getChildFile("Verification/Splash.png");
        file.getParentDirectory().createDirectory();
        FileOutputStream out(file);
        out.setPosition(0);
        out.truncate();
        PNGImageFormat().writeImageToStream(splash.createComponentSnapshot(splash.getLocalBounds()),
                                            out);
      }
      window->frame->desk.grabKeyboardFocus();
      splash.status("Ready", 1);
      if (live) { splash.setAlwaysOnTop(true); Timer::callAfterDelay(1000, [hold]{ hold->setVisible(false); }); }
    } catch (...) {
      splash.setVisible(false);
      AlertWindow::showAsync(
          MessageBoxOptions()
              .withTitle("KingKStudio")
              .withMessage("Startup failed. Check audio device and project folder permissions.")
              .withButton("Exit"),
          [this](int) { quit(); });
    }
  }
  struct Window : DocumentWindow, KeyListener, Timer {
    // Native child windows are drawn above JUCE siblings. Clip them to the
    // visible part of their own viewport, including occlusion by raised panes.
    std::map<HWND, String> regions;
    void timerCallback() override {
      auto &d = frame->desk;
      auto &stage = d.workspace;
      std::map<HWND, String> next;
      for (auto &ptr : d.editors) {
        auto &pane = *ptr;
        if (!pane.viewer.isShowing())
          continue;
        pane.followEditor();
        auto visit = [&](auto &self, Component &node) -> void {
          if (auto *native = dynamic_cast<HWNDComponent *>(&node)) {
            auto h = static_cast<HWND>(native->getHWND());
            RECT rect{};
            if (!h || !GetWindowRect(h, &rect) || rect.right <= rect.left || rect.bottom <= rect.top)
              return;
            auto pixels = [&](Component &c) {
              auto r = c.getScreenBounds();
              auto p = Desktop::getInstance().getDisplays().logicalToPhysical(r);
              return p.translated(-rect.left, -rect.top);
            };
            auto visible = pixels(pane.viewer).getIntersection(pixels(stage));
            if (pane.viewer.getVerticalScrollBar().isVisible())
              visible = visible.withRight(pixels(pane.viewer.getVerticalScrollBar()).getX());
            if (pane.viewer.getHorizontalScrollBar().isVisible())
              visible = visible.withBottom(pixels(pane.viewer.getHorizontalScrollBar()).getY());
            RectangleList<int> parts(visible);
            bool above = false;
            for (auto *child : stage.getChildren()) {
              if (above && child->isVisible())
                parts.subtract(pixels(*child));
              if (child == &pane)
                above = true;
            }
            String key = String::toHexString(int64(reinterpret_cast<intptr_t>(&node))) + "|";
            for (auto r : parts)
              key += r.toString() + ";";
            next[h] = key;
            if (regions[h] != key) {
              HRGN mask = CreateRectRgn(0, 0, 0, 0);
              for (auto r : parts) {
                auto piece = CreateRectRgn(r.getX(), r.getY(), r.getRight(), r.getBottom());
                CombineRgn(mask, mask, piece, RGN_OR);
                DeleteObject(piece);
              }
              if (!SetWindowRgn(h, mask, TRUE))
                DeleteObject(mask);
            }
            return;
          }
          for (auto *child : node.getChildren())
            self(self, *child);
        };
        visit(visit, pane.viewer);
      }
      regions.swap(next);
    }

    bool kiosk = false;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    LONG_PTR style{};
    void screen() {
      auto hwnd = (HWND)getWindowHandle();
      if (!hwnd)
        return;
      if (!kiosk) {
        GetWindowPlacement(hwnd, &saved);
        style = GetWindowLongPtr(hwnd, GWL_STYLE);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        auto b = monitor.rcMonitor;
        ShowWindow(hwnd, SW_RESTORE);
        SetWindowLongPtr(hwnd, GWL_STYLE,
                         style & ~LONG_PTR(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE | WS_MINIMIZE));
        SetWindowPos(hwnd, HWND_TOP, b.left, b.top, b.right - b.left, b.bottom - b.top,
                     SWP_FRAMECHANGED);
        kiosk = true;
      } else {
        SetWindowLongPtr(hwnd, GWL_STYLE, style & ~LONG_PTR(WS_MAXIMIZE | WS_MINIMIZE));
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        SetWindowPlacement(hwnd, &saved);
        kiosk = false;
      }
    }
    bool keyPressed(const KeyPress &k, Component *) override {
      if (k.isKeyCode(KeyPress::F11Key)) {
        screen();
        return true;
      }
      return false;
    }
    ~Window() override {
      stopTimer();
      removeKeyListener(this);
    }
    kks::Frame *frame;
    Window(bool live = true) : DocumentWindow("KingKStudio DAW", Suite::base, allButtons) {
      setUsingNativeTitleBar(true);
      setResizable(true, true);
      setResizeLimits(940, 552, 16384, 10000);
      setContentOwned(frame = new kks::Frame(live && !kks::suiteProbe), true);
      auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
      auto z = jmin(1.f, float(area.getWidth() - 30) / 1280, float(area.getHeight() - 62) / 748);
      centreWithSize(int(z * 1280), int(z * 748));
      addKeyListener(this);
      setVisible(true);
      setFullScreen(true);
      startTimerHz(30);
      frame->desk.grabKeyboardFocus();
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
  };
  std::unique_ptr<Window> window;
  const String getApplicationName() override { return "KingKStudio DAW"; }
  const String getApplicationVersion() override { return "0.9.2"; }
  bool moreThanOneInstanceAllowed() override { return true; }
  void initialise(const String &args) override {
    if (args == "--fit-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      auto path = SystemStats::getEnvironmentVariable("KKS_REVIEW_VST3", "");
      if (!File::isAbsolutePath(path) || !File(path).hasFileExtension("vst3")) {
        setApplicationReturnValue(3);
        quit();
        return;
      }
      auto trace = File::getCurrentWorkingDirectory().getChildFile("Verification/FitStage.txt");
      trace.replaceWithText("Launch");
      launch(false);
      auto &desk = window->frame->desk;
      trace.appendText(" / Inspect VST3");
      shot = std::make_shared<kks::Slot>();
      shot->desc = kks::description(File(path));
      trace.appendText(" / Instantiate");
      if (shot->desc.name.isEmpty() || !shot->load(48000)) {
        setApplicationReturnValue(5);
        quit();
        return;
      }
      trace.appendText(" / Editor");
      desk.openEditor(shot);
      trace.appendText(" / Open");
      if (desk.editors.empty()) {
        setApplicationReturnValue(6);
        quit();
        return;
      }
      Timer::callAfterDelay(2200, [this] {
        measureFit("Open");
        auto &pane = *window->frame->desk.editors.back();
        pane.maximize();
        Timer::callAfterDelay(700, [this] {
          measureFit("Max");
          auto &pane = *window->frame->desk.editors.back();
          pane.maximize();
          pane.hide();
          window->frame->desk.openEditor(shot);
          Timer::callAfterDelay(1050, [this] {
            measureFit("Reopen");
            window->frame->desk.closeEditors();
            shot.reset();
            quit();
          });
        });
      });
      return;
    }
    if (args == "--editor-review" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      kks::suiteProbe = true;
      launch(false);
      auto &d = window->frame->desk;
      auto path = SystemStats::getEnvironmentVariable("KKS_REVIEW_VST3", "");
      if (File::isAbsolutePath(path) && File(path).hasFileExtension("vst3")) {
        d.installEffect(-1, kks::description(File(path)));
        d.dirty = false;
        return;
      }
      d.installEffect(-1, kks::description(kks::standard("KingKVox")));
      d.installEffect(-1, kks::description(kks::standard("KingKGuitar")));
      d.dirty = false;
      return;
    }
    if (args == "--ui-review" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      launch(false);
      auto path = SystemStats::getEnvironmentVariable("KKS_CLIP_REVIEW", "");
      if (File::isAbsolutePath(path) && File(path).existsAsFile() &&
          File(path).hasFileExtension("wav")) {
        auto &d = window->frame->desk;
        d.setMode(false);
        d.addFile(File(path), false, 0);
        if (d.projectLoaded() && d.lane().data)
          d.showAudio(d.chosen);
        d.dirty = false;
      }
      return;
    }
    if (args == "--workspace-check" && SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1" &&
        File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", ""))) {
      launch(false);
      Timer::callAfterDelay(600, [this] {
        if (window) {
          setApplicationReturnValue(workspaceChecks());
          quit();
        }
      });
      return;
    }
    if (args.startsWith("--probe ")) {
      SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
      setApplicationReturnValue(
          kks::scanWorker(File(args.fromFirstOccurrenceOf("--probe ", false, false).unquoted())));
      quit();
      return;
    }
    if (args == "--suite-host" || args == "--suite-snapshot") {
      if (!File::isAbsolutePath(SystemStats::getEnvironmentVariable("KKS_DAW_TEST_HOME", "")) ||
          SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") != "1") {
        setApplicationReturnValue(3);
        quit();
        return;
      }
      kks::suiteProbe = true;
      if (args == "--suite-host") {
        setApplicationReturnValue(kks::hostCheck());
        quit();
        return;
      }
      File::getCurrentWorkingDirectory().getChildFile("Verification").createDirectory();
      window = std::make_unique<Window>();
      auto &d = window->frame->desk;
      d.install(false, {});
      d.guide = false;
      d.browser = false;
      editors(0);
      return;
    }
    if (args == "--host") {
      setApplicationReturnValue(kks::hostCheck());
      quit();
      return;
    }
    if (args.contains("--test") || args.contains("--devices")) {
      setApplicationReturnValue(kks::checks(args));
      quit();
      return;
    }
    launch(true);
  }
  std::shared_ptr<kks::Slot> shot;
  void measureFit(String phase) {
    auto &desk = window->frame->desk;
    if (desk.editors.empty()) {
      setApplicationReturnValue(8);
      return;
    }
    auto &p = *desk.editors.back();
    auto *ed = dynamic_cast<AudioProcessorEditor *>(p.viewer.getViewedComponent());
    if (!ed) {
      setApplicationReturnValue(9);
      return;
    }
    auto area = desk.workspace.getLocalBounds(), view = p.viewer.getLocalBounds(),
         actual = ed->getLocalBounds();
    bool scroll =
        p.viewer.getHorizontalScrollBar().isVisible() || p.viewer.getVerticalScrollBar().isVisible();
    bool ok =
        area.contains(p.getBounds()) &&
        (scroll ? (actual.getWidth() > area.getWidth() - 4 || actual.getHeight() > area.getHeight() - 31)
                : (view == actual && p.viewer.getViewPosition() == Point<int>()));
    auto file = File::getCurrentWorkingDirectory().getChildFile("Verification/EditorFit.txt");
    file.getParentDirectory().createDirectory();
    auto dims = [](auto b) { return String(b.getWidth()) + "x" + String(b.getHeight()); };
    file.appendText(String(ok ? "PASS " : "FAIL ") + p.effect->desc.name + " " + phase + " display " +
                    dims(Desktop::getInstance().getDisplays().getPrimaryDisplay()->totalArea) +
                    " workspace " + dims(area) + " editor " + dims(actual) + " view " + dims(view) +
                    " resize " + String(int(ed->isResizable())) + " scroll " + String(int(scroll)) +
                    " scale " + String(p.lastScale, 3) + "\n");
    if (!ok)
      setApplicationReturnValue(7);
  }
  void editors(int i) {
    if (i == 3) {
      shot.reset();
      quit();
      return;
    }
    auto name = StringArray{"KingKVox", "KingKGuitar", "KingKDrums"}[i];
    auto desc = kks::description(kks::standard(name));
    if (kks::suiteProbe) {
      auto &d = window->frame->desk;
      if (i < 2) {
        kks::Lane t;
        t.name = i ? "Guitar" : "Vocals";
        d.song.lanes.push_back(t);
        d.selectLast();
      }
      d.insertFx(desc);
      if (!d.projectLoaded() || d.lane().rack->slots.empty()) {
        setApplicationReturnValue(2);
        quit();
        return;
      }
      shot = d.lane().rack->slots.front();
      d.drawPage();
      d.message = "VST3    /    " + desc.name + "    /    v" + desc.version + "    /    Isolated suite";
      snapshot("Mixer-" + name);
    } else {
      shot = std::make_shared<kks::Slot>();
      shot->desc = desc;
      shot->load(48000);
    }
    auto &host = window->frame->desk;
    host.openEditor(shot);
    if (host.editors.empty()) {
      setApplicationReturnValue(4);
      quit();
      return;
    }
    host.editors.back()->followEditor();
    Timer::callAfterDelay(1300, [this, i, name] {
      measureFit("Suite");
      auto hwnd = (HWND)window->getWindowHandle();
      RECT r{};
      GetClientRect(hwnd, &r);
      int w = r.right, h = r.bottom;
      auto dc = GetDC(hwnd);
      auto mem = CreateCompatibleDC(dc);
      auto bm = CreateCompatibleBitmap(dc, w, h);
      auto prev = SelectObject(mem, bm);
      if (PrintWindow(hwnd, mem, 3)) {
        SelectObject(mem, prev);
        BITMAPINFO info{};
        auto &b = info.bmiHeader;
        b.biSize = sizeof(b);
        b.biWidth = w;
        b.biHeight = -h;
        b.biPlanes = 1;
        b.biBitCount = 32;
        std::vector<uint32> pixels(size_t(w) * h);
        GetDIBits(mem, bm, 0, h, pixels.data(), &info, DIB_RGB_COLORS);
        Image im(Image::RGB, w, h, true);
        for (int y = 0; y < h; y++)
          for (int x = 0; x < w; x++)
            im.setPixelAt(x, y, Colour(pixels[y * w + x] | 0xff000000u));
        FileOutputStream stream(
            File::getCurrentWorkingDirectory().getChildFile("Verification/Hosted-" + name + ".png"));
        stream.setPosition(0);
        stream.truncate();
        PNGImageFormat().writeImageToStream(im, stream);
      } else
        SelectObject(mem, prev);
      DeleteObject(bm);
      DeleteDC(mem);
      ReleaseDC(hwnd, dc);
      window->frame->desk.closeEditors();
      editors(i + 1);
    });
  }
#include "../tests/WorkspaceChecks.h"
  void snapshot(String name) {
    auto image = window->frame->createComponentSnapshot(window->frame->getLocalBounds());
    auto out =
        File::getCurrentWorkingDirectory().getChildFile("Verification").getChildFile(name + ".png");
    FileOutputStream stream(out);
    stream.setPosition(0);
    stream.truncate();
    PNGImageFormat().writeImageToStream(image, stream);
  }
  void systemRequestedQuit() override {
    if (!window) {
      quit();
      return;
    }
    auto &desk = window->frame->desk;
    if (desk.job) {
      desk.job->signalThreadShouldExit();
      return;
    }
    desk.halt();
    if (!desk.dirty) {
      quit();
      return;
    }
    AlertWindow::showAsync(
        MessageBoxOptions()
            .withTitle("Save your session?")
            .withMessage("Recorded WAV files stay in Takes even if you discard the arrangement.")
            .withButton("Save and stay")
            .withButton("Discard and quit")
            .withButton("Cancel")
            .withAssociatedComponent(window.get()),
        [this](int choice) {
          if (choice == 1 && window)
            window->frame->desk.store();
          if (choice == 2)
            quit();
        });
  }
  void shutdown() override { window.reset(); }
  void anotherInstanceStarted(const String &) override {
    if (window)
      window->toFront(true);
  }
};
START_JUCE_APPLICATION(StudioApp)
