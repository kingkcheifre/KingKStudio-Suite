#pragma once
#include <set>
#include "Demo.h"
#include "Suite.h"
#include "Export.h"
#include "PatternEditor.h"
namespace kks {
using R = Rectangle<int>;
inline Image crownLogo(){
  static auto img=ImageFileFormat::loadFrom(File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Crown.png"));
  return img;
}
#include "Mastering.h"
#include "CompView.h"
struct Desk : Component, Timer, FileDragAndDropTarget {
  struct Metal : Suite::Style {
    void drawButtonBackground(Graphics &g, Button &b, const Colour &col, bool hover,
                              bool down) override {
      if (b.getComponentID() == "strip") {
        if (hover || down || b.getToggleState()) {
          g.setColour(b.getToggleState() ? accent.darker(.7f) : Colour(0xff454852));
          g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(.5f), 2);
        }
        return;
      }
      if (b.getComponentID() == "menu" || b.getComponentID() == "workspace" ||
          b.getComponentID() == "transport") {
        auto area = b.getLocalBounds().toFloat().reduced(1);
        if (b.getToggleState() || hover || down || b.getComponentID() == "transport") {
          g.setColour(down                 ? accent.darker(.35f)
                      : b.getToggleState() ? accent.darker(.85f)
                      : hover              ? Colour(0xff42434e)
                                           : Colour(0xff252631));
          g.fillRoundedRectangle(area, 4);
        }
        if (b.getToggleState()) {
          g.setColour(accent);
          g.fillRect(4, b.getHeight() - 3, b.getWidth() - 8, 2);
        }
        return;
      }
      Suite::Style::drawButtonBackground(g, b, col, hover, down);
    }
    void drawButtonText(Graphics &g, TextButton &b, bool hover, bool down) override {
      auto s = b.getButtonText();
      int w = b.getWidth(), h = b.getHeight();
      if (b.getComponentID() == "strip") {
        g.setColour(b.getToggleState() ? Colours::white : ink);
        g.setFont(font(s.length() == 1 ? 14 : 13, true));
        g.drawFittedText(s, b.getLocalBounds().reduced(1, 0), Justification::centred, 1, .72f);
        return;
      }
      if (b.getComponentID() == "transport") {
        auto c = s == "Play" ? mint : ink;
        g.setColour(c);
        float y = h * .5f;
        if (s == "Play") {
          Path p;
          p.addTriangle(9, y - 6, 9, y + 6, 19, y);
          g.fillPath(p);
        } else if (s == "Pause") {
          g.fillRect(8.f, y - 5, 3.f, 10.f);
          g.fillRect(14.f, y - 5, 3.f, 10.f);
        } else if (s == "Record")
          g.fillEllipse(7, y - 5, 10, 10);
        else
          g.fillRect(8.f, y - 5, 10.f, 10.f);
        if (w < 45)
          return;
        g.setFont(font(14));
        g.drawText(s, 20, 0, w - 22, h, Justification::centred);
        return;
      }
      int index =
          StringArray{"Arrange", "Mixer", "Beat Rack", "Piano roll", "Packs", "Guide", "Export"}.indexOf(
              s);
      if (index < 0 || (w < 68 && b.getComponentID() != "workspace")) {
        Suite::Style::drawButtonText(g, b, hover, down);
        return;
      }
      if (w < 68)
        g.addTransform(AffineTransform::translation(6, 0));
      g.setColour(b.getToggleState() ? ink : accent);
      if (index == 0) {
        for (int i = 0; i < 3; i++)
          g.fillRect(7 + i % 2 * 4, 7 + 5 * i, 10 - i * 2, 3);
      }
      if (index == 1)
        for (int i = 0; i < 3; i++) {
          g.fillRect(8 + i * 5, 7, 1, 14);
          g.fillRect(7 + i * 5, 9 + 3 * (i % 2), 3, 5);
        }
      if (index == 2)
        for (int i = 0; i < 9; i++)
          g.fillRect(6 + i % 3 * 5, 7 + i / 3 * 5, 3, 3);
      if (index == 3) {
        for (int i = 0; i < 5; i++)
          g.fillRect(6 + i * 3, 7, 2, 13);
        g.setColour(Suite::base);
        for (int i : {1, 2, 4})
          g.fillRect(5 + i * 3, 7, 2, 7);
      }
      if (index == 4) {
        g.fillRect(7, 10, 14, 9);
        g.fillRect(7, 8, 6, 3);
      }
      if (index == 5) {
        g.drawEllipse(7, 7, 13, 13, 1.5f);
        g.fillEllipse(11, 11, 5, 5);
      }
      if (index == 6) {
        g.drawArrow(Line<float>(13, 6, 13, 17), 1.5f, 8, 4);
        g.fillRect(6, 19, 14, 2);
      }
      if (w < 68)
        return;
      g.setColour(ink);
      g.setFont(font(14));
      g.drawText(s, 22, 0, w - 24, h, Justification::centred);
    }

    void drawLinearSlider(Graphics &g, int x, int y, int w, int h, float p, float, float,
                          Slider::SliderStyle style, Slider &) override {
      if (style == Slider::LinearVertical) {
        float cx = x + w * .5f;
        g.setColour(Colour(0x507c8090));
        for (int n = 0; n < 21; n++) {
          float yy = y + h * n * .05f;
          g.drawHorizontalLine(int(yy), x, x + (n % 5 ? 3 : 6));
        }
        g.setColour(Suite::well);
        g.fillRoundedRectangle(cx - 4, y, 8, h, 3);
        g.setColour(accent);
        g.fillRect(cx - 1, p, 2.f, y + h - p);
        ColourGradient m(Colour(0xffeeeeef), 0, p - 13, Colour(0xff666671), 0, p + 13, false);
        m.addColour(.3, Colour(0xff737583));
        m.addColour(.65, Colours::white);
        g.setGradientFill(m);
        g.fillRoundedRectangle(cx - 13, p - 13, 26, 26, 3);
        g.setColour(Suite::base);
        g.fillRect(cx - 13, p - 2, 26.f, 4.f);
        g.setColour(accent);
        g.fillRect(cx - 13, p - 1, 26.f, 2.f);
        return;
      }
      float cy = y + h * .5f;
      g.setColour(Suite::well);
      g.fillRoundedRectangle(float(x), cy - 4, float(w), 8.f, 3.f);
      g.setColour(accent);
      g.fillRect(float(x), cy - 1.5f, jmax(0.f, p - x), 3.f);
      ColourGradient cap(Suite::white, p - 10, cy, Colour(0xff51515e), p + 10, cy, false);
      cap.addColour(.3, Colour(0xff767681));
      cap.addColour(.7, Colour(0xffe0e0e6));
      g.setGradientFill(cap);
      g.fillRoundedRectangle(p - 10, cy - 13, 20, 26, 3);
      g.setColour(Suite::base);
      g.fillRect(p - 2, cy - 12, 4.f, 24.f);
      g.setColour(accent);
      g.fillRect(p - 1, cy - 12, 2.f, 24.f);
    }
  } skin;
  Engine engine;
  Library lib;
  Song song;
  File session;
  std::vector<Song> past, future;
  TooltipWindow help{this, 500};
  std::unique_ptr<FileChooser> chooser;
  std::unique_ptr<AudioDeviceSelectorComponent> selector;
  Viewport ports;
  TextButton fresh{"New"}, open{"Open"}, save{"Save"}, as{"Save as"}, add{"+ Audio"}, example{"Demo"},
      prefs{"Audio setup"}, undo{"Undo"}, redo{"Redo"};
  struct ClickButton:TextButton{
    std::function<void()> volume;
    ClickButton():TextButton("Click"){}
    void mouseDown(const MouseEvent& e) override{if(e.mods.isRightButtonDown()){volume();return;}TextButton::mouseDown(e);}
  } metro;
  static int nearestBuffer(const Array<int>& sizes,int fallback){
    int best=fallback,gap=INT_MAX;for(int n:sizes)if(n>0&&std::abs(n-192)<gap){best=n;gap=std::abs(n-192);}return best;
  }
  void clickVolume(int percent){
    engine.clickLevel=jlimit(0,200,percent)*.01f;
    metro.setTooltip("Metronome "+String(percent)+"% / Right-click for volume");
  }
  TextButton play{"Play"}, stop{"Stop"}, record{"Record"}, loop{"Loop"}, minus{"-"},
      plus{"+"}, monitor{"Monitor"}, count{"Count in"}, start{"Record vocals"}, fit{"Fit"}, zin{"+"},
      zout{"-"}, erase{"Remove"}, link{"Relink"}, folder{"Takes"}, done{"Use these settings"};
  ComboBox palette, source, kind;
  struct WheelTempo : TextEditor {
    std::function<void(int)> change;
    void mouseWheelMove(const MouseEvent &, const MouseWheelDetails &d) override {
      if (change && d.deltaY)
        change(d.deltaY > 0 ? 1 : -1);
    }
  } tempo;
  TextButton tap{"Tap"}, signature{"4/4"};
  double lastTap = 0;
  Slider gain, pan, master;
  Label trackName;
  String message = "Drop an audio file on the timeline or choose Demo.";
  String deviceName, details;
  StringArray inputs;
  bool dirty = false, settings = false, hardware = false, ready = false;
  int chosen = -1, first = 0, tint = 0, latency = 0, outCount = 0;
  double zoom = 1, origin = 0;
  float meters[3]{}, hold[3]{};
  int lanes = 8, top = 184, row = 60, x0 = 364, x1 = 1272;
  static inline const Colour panel{0xff1d1d25}, bg{0xff101015}, dim{0xffb8b7c6}, ink{0xfff3f2fa},
      mint{0xff69d8b0}, red{0xffff7289};
  bool projectLoaded() const { return isPositiveAndBelow(chosen, int(song.lanes.size())); }
  bool recording() const { return engine.rec != nullptr; }
  void themeChanged() {
    skin.theme(palette.getSelectedItemIndex());
    start.setColour(TextButton::buttonColourId, skin.accent.darker(.85f));
    sendLookAndFeelChange();
    repaint();
  }
  void btn(TextButton &b, R r, String tip, std::function<void()> fn, bool toggle = false) {
    addAndMakeVisible(b);
    b.setBounds(r);
    b.setTooltip(tip);
    b.setClickingTogglesState(toggle);
    b.onClick = [this, fn] {
      fn();
      grabKeyboardFocus();
      repaint();
    };
  }
  void toggle(Button &b, bool on) { b.setToggleState(on, dontSendNotification); }
  void knob(Slider &s, int x, int y, double lo, double hi, String units, double reset,
            std::function<void(float)> fn) {
    addAndMakeVisible(s);
    s.setBounds(x, y, 79, 90);
    s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    s.setRange(lo, hi, .1);
    s.setTextBoxStyle(Slider::TextBoxBelow, false, 76, 21);
    s.setTextValueSuffix(units);
    s.setDoubleClickReturnValue(true, reset);
    s.setVelocityModeParameters(.7, 1, 0, true, ModifierKeys::shiftModifier);
    s.setTooltip("Type a value, Shift-drag for fine control or double-click to reset");
    s.onDragStart = [this] { remember(); };
    s.onValueChange = [this, &s, fn] {
      if (!s.isMouseButtonDown())
        remember();
      fn(float(s.getValue()));
      changed();
    };
  }
#include "Panels.h"
#include "TrackTools.h"
#include "WritePanel.h"
#include "CompPanel.h"
#include "AssistPanel.h"
  Desk(bool useHardware) : hardware(useHardware) {
    roll.rangeAction=[this](int cmd){
      if(recording()||job)return;
      if(cmd==4){roll.saveHighlight(0,0);return;}
      auto cue=patternCue();
      if(cmd==3){renderMenu(&cue);return;}
      beat.pattern.setProperty("rangeOnce",cmd==1,nullptr);
      setMode(true);engine.seek(cue.inPoint);returnPoint=cue.inPoint;started=true;engine.play(true);
    };
    setSize(1280, 720);
    setWantsKeyboardFocus(true);
    packs();
    initPages();
    dock();
    initWindows();
    seed();
    for (auto b : {&play, &stop, &record})
      b->setComponentID("transport");
    int theme = Suite::read("KingKStudio DAW", 0);
    skin.theme(theme);
    setLookAndFeel(&skin);
    addAndMakeVisible(palette);
    palette.setBounds(981, 16, 144, 34);
    palette.addItemList(Suite::themes(), 1);
    palette.setSelectedItemIndex(theme, dontSendNotification);
    palette.onChange = [this] {
      themeChanged();
      Suite::save("KingKStudio DAW", palette.getSelectedItemIndex());
    };
    btn(fresh, {249, 16, 55, 34}, "Start an empty project", [this] { replace(false); });
    btn(open, {310, 16, 64, 34}, "Open a .kks session", [this] { browse(0); });
    btn(save, {380, 16, 61, 34}, "Save with a versioned backup", [this] { store(); });
    btn(as, {447, 16, 76, 34}, "Save the session under another name", [this] { browse(1); });
    btn(example, {529, 16, 69, 34}, "Open After Hours, an original four-track song",
        [this] { replace(true); });
    btn(undo, {629, 16, 63, 34}, "Undo the last track change", [this] { history(false); });
    btn(redo, {698, 16, 63, 34}, "Redo the last change", [this] { history(true); });
    btn(folder, {769, 16, 65, 34}, "Show recorded WAV files", [] { sub("Recordings").revealToUser(); });
    btn(prefs, {1135, 16, 125, 34}, "Choose driver, channels and latency", [this] { setup(!settings); });
    btn(play, {20, 82, 77, 42}, "Play or resume", [this] { playNow(); });
    btn(stop, {103, 82, 70, 42}, "Finish a take or return to the beginning", [this] { halt(); });
    btn(record, {179, 82, 87, 42}, "Record dry audio using the right panel", [this] { capture(); });
    record.setColour(TextButton::buttonColourId, Colour(0xff92364b));
    btn(minus, {516, 86, 28, 34}, "Reduce tempo by one", [this] { setTempo(song.bpm - 1); });
    btn(plus, {620, 86, 28, 34}, "Increase tempo by one", [this] { setTempo(song.bpm + 1); });
    tempo.change = [this](int d) {
      if (!recording())
        setTempo(song.bpm + d);
    };
    btn(tap, {555, 51, 39, 28}, "Tap tempo", [this] {
      double t = Time::getMillisecondCounterHiRes();
      if (!recording() && t - lastTap >= 200 && t - lastTap <= 2000)
        setTempo(std::round(60000 / (t - lastTap)));
      lastTap = t;
    });
    btn(signature, {726, 51, 56, 28}, "Time signature and count-in", [this] {
      if (recording())
        return;
      PopupMenu m;
      m.addItem(1, "Count in one bar", true, song.preRoll);
      for (int d : {2, 4, 8, 16}) {
        PopupMenu sub;
        for (int n = 1; n <= 16; n++)
          sub.addItem(d * 100 + n, String(n) + "/" + String(d), true,
                      n == song.numerator && d == song.denominator);
        m.addSubMenu("Beats of 1/" + String(d), sub);
      }
      menu(m, [this](int id) {
        remember();
        if (id == 1)
          song.preRoll = !song.preRoll;
        else {
          song.numerator = id % 100;
          song.denominator = id / 100;
        }
        sync();
        changed();
      });
    });
    addAndMakeVisible(tempo);
    tempo.setBounds(548, 86, 68, 34);
    tempo.setFont(skin.font(18));
    tempo.setJustification(Justification::centred);
    tempo.setInputRestrictions(6, "0123456789.");
    tempo.setSelectAllWhenFocused(true);
    tempo.onReturnKey = [this] { grabKeyboardFocus(); };
    tempo.onFocusLost = [this] {
      auto n = tempo.getText().getDoubleValue();
      setTempo(n > 0 ? n : song.bpm);
    };
    btn(
        metro, {700, 86, 67, 34}, "Metronome / not printed to audio",
        [this] {
          song.click = metro.getToggleState();
          changed();
        },
        true);
    auto prefsClick=root().getChildFile("click-volume.txt");clickVolume(prefsClick.existsAsFile()?prefsClick.loadFileAsString().getIntValue():100);
    metro.volume=[this,prefsClick]{PopupMenu m;m.addSectionHeader("Metronome volume");
      for(int n:{0,10,20,30,40,50,60,70,80,90,100,125,150,175,200})m.addItem(n+1,String(n)+"%",true,n==roundToInt(engine.clickLevel.load()*100));
      menu(m,[this,prefsClick](int n){if(n){clickVolume(n-1);prefsClick.replaceWithText(String(n-1));}});};
    btn(
        loop, {774, 86, 66, 34}, "Repeat the full song on playback",
        [this] {
          song.rangeOnly=false;song.loop = loop.getToggleState();
          changed();
        },
        true);
    btn(add, {20, 151, 95, 33}, "Import WAV, FLAC, AIFF, MP3 or OGG at the cursor",
        [this] { browse(2); });
    btn(erase, {122, 151, 84, 33}, "Remove the selected lane without deleting the audio", [this] {
      if (projectLoaded()) {
        requestRemoval(chosen);
      }
    });
    btn(link, {795, 152, 68, 31}, "Replace the selected track's media reference", [this] { browse(3); });
    btn(zout, {873, 152, 29, 31}, "Zoom out", [this] {
      zoom = jmax(1., zoom / 1.6);
      origin = 0;
    });
    btn(fit, {906, 152, 39, 31}, "Show the whole project", [this] {
      zoom = 1;
      origin = 0;
      first = 0;
    });
    btn(zin, {950, 152, 29, 31}, "Zoom to cursor", [this] {
      zoom = jmin(128., zoom * 1.6);
      origin = jmax(0., engine.cursor.load() - span() * .25);
    });
    addAndMakeVisible(kind);
    kind.setBounds(1020, 188, 223, 33);
    kind.addItemList({"Vocals", "Guitar", "Bass", "Audio"}, 1);
    kind.setSelectedId(1, dontSendNotification);
    kind.onChange = [this] {
      start.setButtonText("Record " + kind.getText().toLowerCase());
      engine.monitor = false;
      toggle(monitor, false);
    };
    addAndMakeVisible(source);
    source.setBounds(1020, 248, 223, 33);
    source.onChange = [this] { configure(); };
    btn(
        monitor, {1020, 348, 106, 33}, "Enable live input only with headphones",
        [this] { engine.monitorStrip=engine.armed.load();engine.monitor = monitor.getToggleState(); }, true);
    btn(
        count, {1134, 348, 109, 33}, "One bar before the take",
        [this] {
          song.preRoll = count.getToggleState();
          changed();
        },
        true);
    btn(start, {1020, 391, 223, 39}, "Create a new numbered track and record dry audio",
        [this] { capture(); });
    addAndMakeVisible(trackName);
    trackName.setBounds(1016, 488, 232, 30);
    trackName.setEditable(false, true);
    trackName.setFont(skin.font(19, true));
    trackName.onTextChange = [this] {
      if (projectLoaded()) {
        remember();
        song.lanes[chosen].name = trackName.getText().trim().substring(0, 80);
        changed();
      }
    };
    knob(gain, 1038, 543, -60, 12, " dB", 0, [this](float x) {
      if (projectLoaded())
        song.lanes[chosen].gain = x;
    });
    knob(pan, 1143, 543, -100, 100, " %", 0, [this](float x) {
      if (projectLoaded())
        song.lanes[chosen].pan = x / 100;
    });
    knob(master, 1172, 624, -60, 6, " dB", -3, [this](float x) { song.master = x; });
    master.setSliderStyle(Slider::LinearHorizontal);
    master.setTextBoxStyle(Slider::TextBoxRight, false, 77, 22);
    master.setBounds(1017, 665, 229, 36);
    master.setMouseDragSensitivity(200);
    master.onDragEnd = [this] { refreshPage(); };
    themeChanged();
    source.setTextWhenNothingSelected("Choose input in setup");
    btn(done, {961, 641, 252, 39}, "Return to arrangement", [this] { setup(false); });
    done.setVisible(false);
    addChildComponent(ports);
    ports.setBounds(54, 182, 720, 505);
    if (hardware) {
      auto xml = parseXML(root().getChildFile("devices.xml"));
      auto err = engine.devices.initialise(2, 2, xml.get(), true);
      if(!xml&&err.isEmpty())if(auto* dev=engine.devices.getCurrentAudioDevice()){
        auto prior=engine.devices.getAudioDeviceSetup(),wanted=prior;
        if(dev->getAvailableSampleRates().contains(44100.0))wanted.sampleRate=44100.;
        wanted.bufferSize=nearestBuffer(dev->getAvailableBufferSizes(),prior.bufferSize);
        if(engine.devices.setAudioDeviceSetup(wanted,false).isNotEmpty()){
          wanted.bufferSize=0;if(engine.devices.setAudioDeviceSetup(wanted,false).isNotEmpty())engine.devices.setAudioDeviceSetup(prior,false);
        }
      }
      engine.devices.addAudioCallback(&engine);
      if (err.isNotEmpty())
        message = err;
      refreshDevice();
      if (!outCount && err.isEmpty()) finishSwitch();
      if (!outCount || err.isNotEmpty())
        setup(true);
      else if (!xml)
        message = "Ready    /    Choose Audio setup to change the device or input channels.";
    }
    setMode(true);
    sync();
    drawPage();
    startTimerHz(25);
  }
  ~Desk() override {
    stopTimer();
    releaseKeys();
    closeEditors();
    if (hardware)
      saveLayout();
    if (recording())
      halt();
    if (hardware)
      saveDevice();
    ports.setViewedComponent(nullptr, false);
    selector.reset();
    setLookAndFeel(nullptr);
  }
  using DeviceSetup = AudioDeviceManager::AudioDeviceSetup;
  DeviceSetup workingSetup, entrySetup;
  String workingDriver, entryDriver;
  bool restoreMonitor = false;
  int entrySource = 0;
  double verifyUntil = 0;
  bool outputReady() {
    auto* d = engine.devices.getCurrentAudioDevice();
    return d && d->isOpen() && d->isPlaying() && !d->getActiveOutputChannels().isZero()
           && d->getCurrentSampleRate() > 0 && d->getCurrentBufferSizeSamples() > 0;
  }
  void rememberOutput() {
    if (!outputReady() || !engine.outputReceived) return;
    workingDriver = engine.devices.getCurrentAudioDeviceType();
    workingSetup = engine.devices.getAudioDeviceSetup();
    workingSetup.useDefaultOutputChannels = workingSetup.useDefaultInputChannels = false;
  }
  // Run only on the message thread, after the selector has released the device.
  void finishSwitch(bool stalled = false) {
    auto& dm = engine.devices;
    verifyUntil = 0;
    if (!stalled && !outputReady()) {
      auto wanted = dm.getAudioDeviceSetup();
      if (wanted.outputDeviceName.isNotEmpty()) {
        // JUCE remembers zero requested outputs even across device types.
        if (wanted.outputChannels.isZero()) wanted.outputChannels.setRange(0, 2, true);
        wanted.useDefaultOutputChannels = false;
        dm.closeAudioDevice();
        dm.setAudioDeviceSetup(wanted, true);
      }
    }
    if ((stalled || !outputReady()) && workingDriver.isNotEmpty()) {
      dm.closeAudioDevice();
      dm.setCurrentAudioDeviceType(workingDriver, false);
      dm.closeAudioDevice();
      if (dm.setAudioDeviceSetup(workingSetup, true).isEmpty() && outputReady())
        message = "Audio change failed. Restored previous output.";
    }
    refreshDevice();
    if (!outputReady()) {
      restoreMonitor = false;
      message = "Output unavailable. Choose a working output in Audio setup.";
      return;
    }
    const auto now = dm.getAudioDeviceSetup();
    // Never enable a live mic automatically on a different pair of speakers.
    if (restoreMonitor && entryDriver == dm.getCurrentAudioDeviceType()
        && now.outputDeviceName == entrySetup.outputDeviceName && now.outputChannels == entrySetup.outputChannels
        && now.inputDeviceName == entrySetup.inputDeviceName && now.inputChannels == entrySetup.inputChannels
        && entrySource && !inputs.isEmpty()) {
      source.setSelectedId(entrySource, dontSendNotification);
      configure();
      engine.monitor = true;
    }
    restoreMonitor = false;
    if (engine.outputReceived) {
      rememberOutput();
      saveDevice();
    } else if (!stalled) {
      verifyUntil = Time::getMillisecondCounterHiRes() + 2000;
    }
  }
  void saveDevice() {
    if (!outputReady() || !engine.outputReceived) return;
    if (auto xml = engine.devices.createStateXml())
      xml->writeTo(root().getChildFile("devices.xml"));
  }
  void setup(bool show) {
    releaseKeys();
    if (recording())
      return;
    const bool leaving = settings && !show;
    if (show && !settings) {
      verifyUntil = 0;
      rememberOutput();
      restoreMonitor = engine.monitor && outputReady();
      entrySetup = engine.devices.getAudioDeviceSetup();
      entryDriver = engine.devices.getCurrentAudioDeviceType();
      entrySource = source.getSelectedId();
    }
    engine.play(false);
    engine.monitor = false;
    toggle(monitor, false);
    settings = show;
    if (show) {
      selector = std::make_unique<AudioDeviceSelectorComponent>(engine.devices, 0, 2, 2, 2, true, true,
                                                                false, false);
      selector->setSize(686, 520);
      ports.setViewedComponent(selector.get(), false);
    } else {
      ports.setViewedComponent(nullptr, false);
      selector.reset();
      if (leaving) finishSwitch();
      else refreshDevice();
    }
    for (auto *child : getChildren())
      if(child!=writer.get()&&child!=compPanel.get()&&child!=studio.get())child->setVisible(!show);
    ports.setVisible(show);
    done.setVisible(show);
    prefs.setVisible(true);
    palette.setVisible(true);
    prefs.setButtonText(show ? "Back" : "Audio setup");
    cancelJob.setVisible(false);
    beat.setVisible(true);
    sync();
    repaint();
  }
  void refreshDevice() {
    auto *d = engine.devices.getCurrentAudioDevice();
    StringArray names;
    deviceName = d ? d->getName() : "No device open";
    outCount = 0;
    latency = 0;
    details = "Open Audio setup to select a driver";
    if (d && d->isOpen()) {
      auto mask = d->getActiveInputChannels();
      auto list = d->getInputChannelNames();
      for (int i = 0; i < list.size(); i++)
        if (mask[i])
          names.add(String(i + 1) + "  /  " + list[i]);
      outCount = d->getActiveOutputChannels().countNumberOfSetBits();
      latency = d->getInputLatencyInSamples() + d->getOutputLatencyInSamples();
      details = d->getTypeName() + "    /    " + String(d->getCurrentSampleRate() / 1000., 1) +
                " kHz    /    " + String(d->getCurrentBufferSizeSamples()) + " frames    /    " +
                String(latency * 1000 / jmax(1., d->getCurrentSampleRate()), 1) + " ms I/O";
    }
    if (names != inputs || !ready) {
      ready = true;
      inputs = names;
      source.clear(dontSendNotification);
      source.addItemList(names, 1);
      if (names.size() >= 2) {
        source.addItem("Stereo pair", 30);
        source.addItem("Split to two tracks", 31);
      }
      if (names.size())
        source.setSelectedId(1, dontSendNotification);
      else
        source.setTextWhenNothingSelected("Choose input in setup");
      configure();
    }
  }
  void configure() {
    int id = source.getSelectedId();
    engine.route(id >= 30 ? 0 : jmax(0, id - 1), id == 31 ? 2 : id == 30 ? 1 : 0);
    toggle(monitor, false);
  }
  void setTempo(double value) {
    value = jlimit(30., 300., value);
    if (song.bpm != value) {
      for (auto &t : song.lanes)
        if (t.pattern.isNotEmpty())
          t.trim *= song.bpm / value;
      for (auto &c : song.clips) {
        c.start *= song.bpm / value;
        c.duration *= song.bpm / value;
      }
      song.bpm = value;
      changed();
    }
    tempo.setText(String(song.bpm, song.bpm == int(song.bpm) ? 0 : 2), false);
  }
  void changed() {
    refreshNames();
    beat.barSteps = roll.barSteps = song.numerator * 16 / song.denominator;
    song.active = beat.pattern["id"].toString();
    syncRoll();
    dirty = true;
    publish();
    repaint();
  }
  void remember() {
    if (past.size() >= 24)
      past.erase(past.begin());
    past.push_back(song);
    past.back().patterns = song.patterns.createCopy();
    future.clear();
  }
  void history(bool redoAction) {
    auto &src = redoAction ? future : past;
    auto &dst = redoAction ? past : future;
    if (src.empty() || recording())
      return;
    releaseKeys();
    closeEditors();
    engine.armed = -1;
    dst.push_back(song);
    dst.back().patterns = song.patterns.createCopy();
    picks.clear();song = std::move(src.back());
    src.pop_back();
    audioView.pull();
    bound = -1;
    selectedClip = -1;
    bind();
    if (auto p = song.patterns.getChildWithProperty("id", song.active); p.isValid())
      beat.choose(p);
    sync();
    changed();
  }
  void sync() {
    beat.barSteps = roll.barSteps = song.numerator * 16 / song.denominator;
    song.assignMedia();
    refreshPage();
    chosen = jlimit(-1, int(song.lanes.size()) - 1, chosen);
    if (chosen < 0 && !song.lanes.empty())
      chosen = 0;
    first = jlimit(0, trackCount() - 1, first);
    bool ok = projectLoaded();
    gain.setEnabled(ok);
    pan.setEnabled(ok);
    trackName.setEnabled(ok);
    trackName.setText(ok ? song.lanes[chosen].name : "No selection", dontSendNotification);
    gain.setValue(ok ? song.lanes[chosen].gain : 0, dontSendNotification);
    pan.setValue(ok ? song.lanes[chosen].pan * 100 : 0, dontSendNotification);
    master.setValue(song.master, dontSendNotification);
    setTempo(song.bpm);
    signature.setButtonText(String(song.numerator) + "/" + String(song.denominator));
    toggle(count, song.preRoll);
    toggle(metro, song.click);
    toggle(loop, song.loop);
    publish();
    repaint();
  }
  void selectLast() {
    chosen = int(song.lanes.size()) - 1;
    sync();
  }

  void capture() {
    engine.previewSeconds = -1;
    releaseKeys();
    if (patternMode)
      setMode(false);
    if (recording()) {
      halt();
      return;
    }
    refreshDevice();
    if (inputs.isEmpty() || !source.getSelectedId()) {
      setup(true);
      return;
    }
    if (!engine.begin(sub("Recordings"), kind.getText(), count.getToggleState(), latency))
      message = "Cannot start. Check free space and the recording folder.";
    else
      message = "Recording dry WAV / Stop finishes this take.";
  }
  void halt() {
    bool taking = recording();
    engine.play(false);
    auto tracks = engine.finish(lib);
    toggle(monitor, false);
    if (!tracks.empty()) {
      remember();
      for (auto &l : tracks) {
        if (isPositiveAndBelow(engine.armed.load(), int(song.lanes.size()))) {
          auto &target = song.lanes[engine.armed.load()];
          if (target.kind == "strip" || target.kind == "bus" || target.kind == "audio")
            l.bus = target.rack->id;
          else {
            l.rack = target.rack;
            cloneRack(l);
          }
        }
        l.colour = int(song.lanes.size() % 6);
        song.lanes.push_back(std::move(l));
      }
      engine.armed = -1;
      selectLast();
      changed();
      message = engine.drops ? "Take incomplete / inspect the WAV in Takes"
                             : "Take saved / click the ruler to start a new pass.";
    }
    if (!taking) {
      engine.seek(started ? returnPoint : 0);
      origin = jmax(0., engine.cursor.load() - span() * .1);
    }
    paused = started = false;
  }
  void replace(bool demoMode, File file = {}) {
    if (recording())
      return;
    if (dirty) {
      auto opts = MessageBoxOptions()
                      .withTitle("Unsaved project")
                      .withMessage("Save before switching? Your recorded WAV files remain in Takes.")
                      .withButton("Save")
                      .withButton("Discard edits")
                      .withButton("Cancel")
                      .withAssociatedComponent(this);
      AlertWindow::showAsync(opts, [w = SafePointer<Desk>(this), demoMode, file](int r) {
        if (!w)
          return;
        if (r == 1)
          w->store();
        else if (r == 2)
          w->install(demoMode, file);
      });
      return;
    }
    install(demoMode, file);
  }
  void install(bool demoMode, File file) {
    releaseKeys();
    halt();
    engine.seek(0);
    songCursor = 0;
    engine.monitor = false;
    engine.hear(Lane{});
    Song next;
    if (file != File() && !lib.load(file, next)) {
      message = "Could not read this session. Current project kept.";
      return;
    }
    if (demoMode)
      next = demo(lib);
    else if(file==File())next.guard.enabled=true;
    closeEditors();
    selectedClip = -1;
    page = 0;
    bound = -1;
    engine.armed = -1;
    audioSource.clear();placement={};
    picks.clear();cpPatterns.clear();cpCurves.clear();cpAudio.clear();song = std::move(next);
    session = file;recentProject(file);
    soundWindow.hide();
    instrumentWindow.hide();
    dirty = false;
    past.clear();
    future.clear();
    chosen = -1;
    first = selectedRow = 0;
    origin = 0;
    message = demoMode ? "After Hours   /   Eight bars / press Space to play."
                       : "Click the ruler to position the playhead.";
    for (auto &t : song.lanes)
      if (t.file != File() && !t.data)
        message = "Missing audio / select its lane and choose Relink.";
    if (!demoMode && file == File()) {
      seed();
      const bool showRecording = guide;
      resetLayout();
      guide = showRecording;
    } else
      openView(0);
    for (auto &t : song.lanes)
      activate(t);
    bind();
    if (auto p = song.patterns.getChildWithProperty("id", song.active); p.isValid())
      beat.choose(p);
    if(auto pat=beat.pattern;pat.isValid()){
      auto target=pat["selectedRack"].toString();
      int row=int(pat.getProperty("selectedChannel",0));
      if(target.isNotEmpty()){
        auto channel=beat.channels().getChildWithProperty("instrument",target);
        if(channel.isValid())row=beat.channels().indexOf(channel);
      }
      if(isPositiveAndBelow(row,beat.channels().getNumChildren())){
        beat.selected=row;beat.row0=jmax(0,row-jmax(1,beat.rows())+1);
      }
    }
    syncRoll();
    setMode(!demoMode && file == File());
    sync();
  }
  void store(File file = {}) {
    if (recording())
      return;
    if (file == File())
      file = session;
    if (file == File()) {
      browse(1);
      return;
    }
    if(beat.pattern.isValid()&&beat.active().isValid()){
      song.active=beat.pattern["id"].toString();
      beat.pattern.setProperty("selectedChannel",beat.selected,nullptr);
      beat.pattern.setProperty("selectedRack",beat.active()["instrument"].toString(),nullptr);
    }
    auto before = song.title;
    song.title = file.getFileNameWithoutExtension();
    engine.suspend();
    auto saved = lib.save(song, file);
    engine.resume();
    if (!saved) {
      song.title = before;
      message = "Save failed. Check the destination and free space.";
      return;
    }
    session = file;
    recentProject(file);
    dirty = false;
    message = "Saved   /   " + file.getFileName();
  }
  void browse(int action) {
    if (recording())
      return;
    chooser = std::make_unique<FileChooser>(
        StringArray{"Open project", "Save project", "Import audio", "Relink audio"}[action],
        sub("Projects"), action < 2 ? "*.kks" : "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync(
        FileBrowserComponent::canSelectFiles |
            (action == 1 ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                         : FileBrowserComponent::openMode),
        [this, action](const FileChooser &f) {
          auto dest = f.getResult();
          if (dest == File())
            return;
          if (action == 0)
            replace(false, dest);
          if (action == 1) {
            auto path = dest.withFileExtension(".kks");
            if (path != dest && path.existsAsFile()) {
              message = "Select the existing .kks file to confirm replacement.";
              return;
            }
            store(path);
          }
          if (action >= 2)
            addFile(dest, action == 3);
        });
  }
  void addFile(File file, bool relink = false, int targetRow = -1) {
    Lane l;
    l.playlistRow = targetRow;
    l.file = file;
    l.name = file.getFileNameWithoutExtension();
    l.start = engine.cursor;
    l.colour = int(song.lanes.size() % 6);
    if (!lib.read(l)) {
      message = "Could not decode file. Use a supported audio file up to 130 million frames.";
      return;
    }
    remember();
    if (relink && projectLoaded()) {
      auto &a = song.lanes[chosen];
      a.data = l.data;
      a.rate = l.rate;
      a.sourcePeak = l.sourcePeak;
      a.file = l.file;
      a.peaks = std::move(l.peaks);
      sync();
    } else {
      song.lanes.push_back(std::move(l));
      selectLast();
    }
    changed();
    message = "Linked " + file.getFileName() + " / keep the source file available.";
  }
  bool isInterestedInFileDrag(const StringArray &) override { return !job && !settings && !recording(); }
  void filesDropped(const StringArray &files, int x, int y) override {
    for (auto &path : files) {
      picked = File(path);
      dropAt({x, y});
    }
  }
  bool keyPressed(const KeyPress &key) override {
    if(dragging && key==KeyPress::escapeKey){ dragging=false;draggingFactory=draggingPlugin=-1;repaint();return true; }
    if (job)
      return true;
    auto *c = Component::getCurrentlyFocusedComponent();
    if (settings || Component::getCurrentlyModalComponent() ||
        (c && (dynamic_cast<TextEditor *>(c) || c->findParentComponentOfClass<TextEditor>())))
      return false;
    if(!recording()&&(page==0||page==3)){
      bool ctrl=key.getModifiers().isCommandDown();
      if(ctrl&&page==3&&key.isKeyCode('L')){roll.legato();return true;}
      int op=key==KeyPress::deleteKey?704:!ctrl?0:key.isKeyCode('A')?700:key.isKeyCode('C')?701:key.isKeyCode('X')?702:key.isKeyCode('V')?703:key.isKeyCode('Y')?706:key.isKeyCode('Z')?(key.getModifiers().isShiftDown()?706:705):0;
      if(op){
        if(page==0)arrangeCommand(op);
        else if(op>=705){if(op==706)bank.undo.redo();else bank.undo.undo();roll.group.clear();changed();roll.repaint();}
        else {if(op==702)roll.groupEdit(51);roll.groupEdit(op==700?50:op==701?51:op==703?52:56);}
        return true;
      }
    }
    if (canType() && !key.getModifiers().isAnyModifierKeyDown()) {
      int code = key.getKeyCode();
      if(code>='a'&&code<='z')code-=32;
      int n=musical(code);
      if(n<0&&CharacterFunctions::isLetter(key.getTextCharacter())){
        code=int(CharacterFunctions::toUpperCase(key.getTextCharacter()));n=musical(code);
      }
      if (n >= 0) {
        if (!held.count(code)) {
          held[code] = n;
          pressNote(n);
        }
        return true;
      }
    }
    if (!recording() && key.isKeyCode(KeyPress::F5Key)) {
      tabs[0].triggerClick();
      return true;
    }
    if (!recording() && key.isKeyCode(KeyPress::F6Key)) {
      tabs[2].triggerClick();
      return true;
    }
    if (!recording() && key.isKeyCode(KeyPress::F7Key)) {
      nav[2].triggerClick();
      return true;
    }
    if (!recording() && key.isKeyCode(KeyPress::F9Key)) {
      tabs[1].triggerClick();
      return true;
    }
    if (!recording() && page >= 2 && key.getModifiers().isCommandDown() && key.isKeyCode('Z') &&
        (key.getModifiers().isShiftDown() ? bank.undo.canRedo() : bank.undo.canUndo())) {
      if (key.getModifiers().isShiftDown())
        bank.undo.redo();
      else
        bank.undo.undo();
      beat.ensure();
      beat.repaint();
      changed();
      return true;
    }
    if (key == KeyPress::spaceKey) {
      run();
      return true;
    }
    if (key.getModifiers().isCommandDown()) {
      if(key.isKeyCode('Y')){if(page==2&&bank.undo.canRedo()){bank.undo.redo();changed();}else history(true);return true;}
      if (key.isKeyCode('S')) {
        store();
        return true;
      }
      if (key.isKeyCode('Z')) {
        history(key.getModifiers().isShiftDown());
        return true;
      }
    }
    return false;
  }
  // Placement is a reference to a live clip, never a cached copy of its audio or plug-ins.
  String audioSource;
  int sourceLane() const {
    if (audioSource.isNotEmpty())
      for (int j=0;j<int(song.lanes.size());++j) {
        auto& l=song.lanes[j];
        if (l.data && l.rack->id==audioSource) return j;
      }
    return -1;
  }
  static constexpr int rail=16;
  int scrolling=0, thumbOffset=0;
  bool trimming=false;
  double originalLength=0, dragSpan=0;
  int arrFloor() const { return windows[0].body.getHeight()-rail; }
  int lastFirst() {
    int y=0, k=trackCount();
    while(k>0 && y+heightOf(k-1)<=arrFloor()-top) y+=heightOf(--k);
    return jmin(trackCount()-1,k);
  }
  double pageLimit() const {
    return jmax(span()*zoom*2.,span()*4.)-span();
  }
  R railRect(int axis) const {
    return axis==1 ? R(x0,arrFloor(),x1-x0,rail) : R(x1,top,rail,jmax(1,arrFloor()-top));
  }
  R handle(int axis) {
    R r=railRect(axis);
    bool h=axis==1;
    int len=h?r.getWidth():r.getHeight();
    double ratio=h?span()/(span()+pageLimit()):double(trackCount()-lastFirst())/trackCount();
    int size=jmin(len,jmax(24,roundToInt(len*ratio)));
    int pos=roundToInt((len-size)*jlimit(0.,1.,h?origin/pageLimit():double(first)/jmax(1,lastFirst())));
    return h?R(r.getX()+pos,r.getY(),size,rail):R(r.getX(),r.getY()+pos,rail,size);
  }
  void scrollPlaylist(const MouseEvent& e) {
    bool h=scrolling==1;
    R r=railRect(scrolling), t=handle(scrolling);
    int distance=h?r.getWidth()-t.getWidth():r.getHeight()-t.getHeight();
    double p=jlimit(0.,1.,double((h?e.x-r.getX():e.y-r.getY())-thumbOffset)/jmax(1,distance));
    if(h) origin=p*pageLimit(); else first=roundToInt(p*lastFirst());
    windows[0].body.repaint();
  }
  void zoomAt(int x,double factor) {
    double fraction=jlimit(0.,1.,double(x-x0)/jmax(1,x1-x0));
    double anchor=origin+fraction*span();
    zoom=jlimit(1.,128.,zoom*factor);
    origin=jmax(0.,anchor-fraction*span());
    windows[0].body.repaint();
  }
  bool tailAt(int x,double end) const {
    double gap=(end-origin)*(x1-x0)/span()-(x-x0);
    return x>x0+5 && gap>=-2 && gap<=8;
  }
  int modeAt(int x,int y) {
    if(x>=x1 || y>=arrFloor())return 8;
    if(std::abs(x-x0)<5)return 9;
    int i=laneAt(y);
    if(i<0)return 0;
    int b=top;
    for(int k=first;k<=i;++k)b+=heightOf(k);
    if(b-y<=5 && (x<x0 || findClip(i,secondsAt(x))<0))return 10;
    if(x<x0)return 0;
    if(tool==0){
      auto at=secondsAt(x);
      int c=findClip(i,at), m=mediaAt(i,at);
      if(c>=0){auto& inst=song.clips[c];if(tailAt(x,inst.start+song.length(inst)))return 9;}
      else if(m>=0){auto& l=song.lanes[m];if(fadeHit(l,x,y-b+heightOf(i)))return 9;if(l.data && tailAt(x,l.start+l.length()))return 9;}
    }
    return tool;
  }
  MouseCursor modeCursor(int kind){
    using M=MouseCursor;
    if(kind==0)return M::NormalCursor;
    if(kind==8)return M::PointingHandCursor;
    if(kind==9)return M::LeftRightResizeCursor;
    if(kind==10)return M::UpDownResizeCursor;
    if(kind==6)return M::DraggingHandCursor;
    // Draw native-size contrasting tool glyphs with the precision point at the top left.
    static std::map<int,M> cache;
    if(auto it=cache.find(kind);it!=cache.end())return it->second;
    Image im(Image::ARGB,32,32,true);
    Graphics g(im);
    for(float w:{4.f,2.f}){
      g.setColour(w>2?Colours::black:Colours::white);
      auto line=[&](float a,float b,float c,float d){g.drawLine(a,b,c,d,w);};
      line(2,2,10,2);line(2,2,2,10);line(2,2,11,11);
      switch(kind){
        case 1: line(11,24,24,11);line(14,27,27,14);line(24,11,27,14);line(11,24,10,28);line(10,28,14,27);break;
        case 2: line(11,11,23,22);line(11,25,23,14);g.drawEllipse(22,9,6,6,w);g.drawEllipse(22,21,6,6,w);break;
        case 3: line(10,21,20,11);line(20,11,27,18);line(27,18,18,27);line(18,27,10,21);line(15,16,22,23);break;
        case 4: g.drawRect(11.f,11.f,16.f,7.f,w);line(27,15,29,15);line(29,15,29,21);line(29,21,19,21);line(19,21,19,29);break;
        case 5: line(11,18,18,12);line(18,12,18,26);line(18,26,11,20);line(21,16,28,23);line(21,23,28,16);break;
        case 7: g.drawEllipse(10,10,13,13,w);line(21,21,28,28);line(13,16,20,16);line(16,13,16,20);break;
      }
    }
    return cache.emplace(kind,M(im,2,2)).first->second;
  }
  void refreshCursor(){
    auto& body=windows[0].body;
    auto p=body.getMouseXYRelative();
    body.setMouseCursor(modeCursor(modeAt(p.x,p.y)));
  }
  void setTool(int n){ tool=n;refreshCursor();windows[0].body.repaint(); }
  double span() const { return dragSpan>0 ? dragSpan : jmax(16 * 240 / song.bpm / 4, song.end() * 1.025) / zoom; }
  double grabAt = 0;
  int dragLane = -1;
  bool moved = false;
  int sizing = -1, oldHeight = 0;
  double oldOffset = 0, paintUntil = 0;
  int trackCount() const { return 512; }
  int heightOf(int i) {
    auto it = song.playlist.find(i);
    return it != song.playlist.end() && it->second.height ? it->second.height : row;
  }
  int laneAt(int y) {
    if (y < top || y >= arrFloor())
      return -1;
    for (int i = first; i < trackCount(); i++) {
      if (y < top + heightOf(i))
        return i;
      y -= heightOf(i);
    }
    return -1;
  }
  double secondsAt(int x) { return jmax(0., origin + (x - x0) * span() / (x1 - x0)); }
  void splitAt(double at) {
    if (!projectLoaded())
      return;
    auto &t = lane();
    double cut = at - t.start;
    if (!t.data || t.reverse || cut <= 0 || cut >= t.length()) {
      message = "Choose a point inside a forward audio clip.";
      return;
    }
    remember();
    Lane b = t;
    b.offset += cut * t.ratio();
    b.trim = t.length() - cut;
    b.start = at;
    t.trim = cut;
    cloneRack(b);
    song.lanes.push_back(b);
    sync();
    changed();
  }
  void toolsAt(double at) {
    PopupMenu m;
    int id = 0;
    for (auto name : {"Select", "Draw", "Cut / Slice", "Erase", "Paint", "Mute", "Slip", "Zoom"}) {
      ++id;
      m.addItem(id, name, true, tool == id - 1);
    }
    if (projectLoaded()) {
      m.addSeparator();
      m.addItem(11, "Duplicate");
      m.addItem(12, "Delete");
      m.addItem(13, "Rename");
      m.addItem(14, "Split here",
                lane().data && !lane().reverse && at > lane().start &&
                    at < lane().start + lane().length());
      m.addItem(15, "Clip settings");
    }
    menu(m, [this, at](int n) {
      if (n < 10) {
        setTool(n - 1);
        return;
      }
      if (!projectLoaded())
        return;
      if (n == 11) {
        remember();
        Lane b = lane();
        b.start += b.length();
        cloneRack(b);
        song.lanes.push_back(b);
        selectLast();
        changed();
      }
      if (n == 12)
        erase.triggerClick();
      if (n == 13) {
        guide = true;
        drawPage();
        trackName.showEditor();
      }
      if (n == 14)
        splitAt(at);
      if (n == 15)
        clipMenu();
    });
  }
  void paintAt(double at) {
    if (!beat.channels().getNumChildren())
      return;
    Lane b;
    b.kind = "pattern";
    b.name = beat.pattern["name"].toString();
    assign(b, beat.pattern);
    b.start = at;
    paintUntil = at + b.trim;
    song.lanes.push_back(b);
    changed();
  }
  int doubleAudio = -1;
#include "ArrangeEdit.h"
#include "PlaylistTools.h"
#include "Automation.h"
  Path clipArrow(int x,int y){
    Path p;p.addTriangle(x+5.f,y+8.f,x+14.f,y+8.f,x+9.5f,y+13.f);return p;
  }
  void audioDropdown(int index){
    chosen=index;sync();
    auto id=lane().rack->id;
    PopupMenu m;
    m.addItem(1,"Edit sample");
    m.addItem(2,"Time stretch / Pitch shift / Fades");
    m.addItem(3,"Reverse",true,lane().reverse);
    m.addItem(4,"Normalize",true,lane().edit.normal);
    m.addItem(5,"Mute",true,lane().mute);
    m.addItem(6,"Duplicate");
    chopMenu(m);
    m.addItem(7,"Trim / Gain");
    m.addItem(8,"Delete");editActions(m,1,index);
    for(int j=0;j<6;++j)m.addColouredItem(10+j,"Colour "+String(j+1),tintFor(j));
    menu(m,[this,id](int n){
      if(n>=700){arrangeCommand(n);return;}
      if(!n||!projectLoaded()||lane().rack->id!=id)return;
      if(n>=600&&n<604){chop(true,chosen,n-600);return;}
      if(n<=2){showAudio(chosen);return;}
      if(n==7){clipMenu();return;}
      if(n==8){erase.triggerClick();return;}
      remember();
      if(n==3)lane().reverse=!lane().reverse;
      if(n==4)lane().edit.normal=!lane().edit.normal;
      if(n==5)lane().mute=!lane().mute;
      if(n==6){Lane copy=lane();copy.start+=copy.length();cloneRack(copy);song.lanes.push_back(copy);selectLast();}
      if(n>=10)lane().colour=n-10;
      changed();
    });
  }
  bool panMoved=false;std::unique_ptr<MouseEvent> middleEvent;
  bool erasePending=false,eraseActive=false,erased=false;
  Point<int> lastErase;
  std::unique_ptr<MouseEvent> eraseDown;
  void eraseAt(Point<int> pt){
    if(pt.x<x0||pt.x>=x1||pt.y<top||pt.y>=arrFloor())return;
    int line=laneAt(pt.y);if(line<0)return;double t=secondsAt(pt.x);
    auto saveGesture=[&]{if(!erased){remember();erased=true;picks.clear();selectedClip=-1;soundWindow.hide();}};
    for(int i=int(song.envelopes.size());--i>=0;){auto& a=song.envelopes[i];if(a.row==line&&a.start<=t&&t<a.start+a.duration){saveGesture();song.envelopes.erase(song.envelopes.begin()+i);return;}}
    if(int j=findClip(line,t);j>=0){saveGesture();song.clips.erase(song.clips.begin()+j);return;}
    if(int j=mediaAt(line,t);j>=0){auto& l=song.lanes[j];if(l.data&&l.start<=t&&t<l.start+l.length()){
      saveGesture();l.file=File{};l.data.reset();l.peaks.clear();l.trim=0;l.playlistRow=-1;
    }}
  }
  void eraseLine(Point<int> p){
    int n=jmax(1,std::abs(p.x-lastErase.x),std::abs(p.y-lastErase.y));
    for(int j=0;j<=n;++j)eraseAt(lastErase+Point<int>((p.x-lastErase.x)*j/n,(p.y-lastErase.y)*j/n));
    lastErase=p;repaint();
  }
  Highlight arrangeRange;
  double snappedRuler(int x){return jlimit(0.,song.end(),snapTime(secondsAt(jlimit(x0,x1,x))));}
  void rangeCommand(int cmd){
    if(!cmd||job||recording()||song.outPoint<=song.inPoint)return;
    if(cmd==3){renderMenu(&song);return;}
    if(patternMode)setMode(false);
    remember();
    song.loop=cmd==2;song.rangeOnly=cmd==1;
    if(cmd==4)song.inPoint=song.outPoint=0;
    toggle(loop,song.loop);changed();
    if(cmd!=4){engine.seek(song.inPoint);returnPoint=song.inPoint;started=true;engine.play(true);}
  }
  void arrDown(const MouseEvent &e,bool click=false) {
    if(!job&&!settings&&!recording()&&tool==0&&e.x>=x0&&e.x<x1&&e.y>=158&&e.y<top){
      if(e.mods.isPopupMenu()&&song.outPoint>song.inPoint){
        Highlight::menu(this,[s=SafePointer<Desk>(this)](int cmd){if(s)s->rangeCommand(cmd);});return;
      }
      if(e.mods.isLeftButtonDown()){
        arrangeRange.begin(snappedRuler(e.x),song.inPoint,song.outPoint,6*span()/(x1-x0));return;
      }
    }
    if(!click&&!job&&!settings&&!recording()&&e.mods.isRightButtonDown()&&e.x>=x0&&e.x<x1&&e.y>=top&&e.y<arrFloor()){
      eraseDown=std::make_unique<MouseEvent>(e);erasePending=true;eraseActive=erased=false;lastErase=e.getPosition();return;
    }
    if(!click&&e.mods.isMiddleButtonDown()){middleEvent=std::make_unique<MouseEvent>(e);panMoved=false;panList=true;panTime=origin;panRow=first;return;}
    boxing=multiDrag=false;
    brushSource=fadeDrag=-1;
    doubleAudio = -1;
    scrolling=0;
    trimming=false;
    dragSpan=0;
    dragClip=-1;
    dragLane = -1;
    moved = false;
    sizing = -1;
    if (job || settings || recording())
      return;
    grabKeyboardFocus();
    for(int axis:{1,2}) if(railRect(axis).contains(e.getPosition())){
      auto thumb=handle(axis);
      scrolling=axis;
      thumbOffset=thumb.contains(e.getPosition()) ? (axis==1?e.x-thumb.getX():e.y-thumb.getY()) :
        (axis==1?thumb.getWidth():thumb.getHeight())/2;
      scrollPlaylist(e);
      return;
    }
    if(e.y>=arrFloor() || e.x>=x1)return;
    auto at = secondsAt(e.x);
    int i = laneAt(e.y);
    int media = mediaAt(i, at);
    if(tool==0&&i>=0&&media>=0&&e.x>=x0&&e.mods.isLeftButtonDown()&&findClip(i,at)<0){
      int y=top;for(int k=first;k<i;++k)y+=heightOf(k);
      auto& l=song.lanes[media];
      if(int side=fadeHit(l,e.x,e.y-y)){
        fadeDrag=media;fadeRight=side==2;
        fadeOrigin=jmax(0.,fadeRight?l.fadeOut-l.fadeTrail:l.fadeIn-l.fadeLead);
        doubleAudio=-1;dragSpan=span();return;
      }
    }
    if(i>=0&&e.x>=x0&&tool==0&&!e.mods.isRightButtonDown()&&(click||e.mods.isLeftButtonDown())){
      placeRow=i;placeTime=snapTime(at);
      auto all=items();int kind=-1,idx=-1;
      for(auto p:all)if(p.row==i&&at>=p.start&&at<p.end){kind=p.type;idx=p.index;}
      int bottom=top;for(int k=first;k<=i;k++)bottom+=heightOf(k);
      if(kind<0&&media<0&&findClip(i,secondsAt(e.x-2))<0&&e.y<bottom-5&&!click){
        boxing=true;boxStart=boxEnd=e.getPosition();picks.clear();return;
      }
      if(kind>=0){
        if(picks.size()>1&&pickedItem(kind,idx)&&!click){
          std::erase_if(all,[&](auto p){return !pickedItem(p.type,p.index);});picks=all;multiDrag=true;return;
        }
        picks.clear();selectItem(kind,idx);
      }
    }
    automationDrag=-1;if(curveDown(e,i,at))return;
    int hitIndex = i>=0 && e.x>=x0 ? findClip(i,at) : -1;
    if(hitIndex<0&&i>=0&&tool==0&&e.x>=x0&&media<0&&e.mods.isLeftButtonDown()){
      int prev=findClip(i,secondsAt(e.x-2));
      if(prev>=0&&tailAt(e.x,song.clips[prev].start+song.length(song.clips[prev]))){hitIndex=prev;boxing=false;}
    }
    if(i>=0&&e.x>=x0&&e.mods.isLeftButtonDown()&&e.getNumberOfClicks()==1&&(hitIndex>=0||media>=0)){
      int y=top;for(int k=first;k<i;++k)y+=heightOf(k);
      double begin=hitIndex>=0?song.clips[hitIndex].start:song.lanes[media].start;
      double len=hitIndex>=0?song.length(song.clips[hitIndex]):song.lanes[media].length();
      double pixels=(x1-x0)/span();int left=int(x0+(begin-origin)*pixels);
      if(hitIndex<0)left=jmax(x0,left);
      if(e.x>=left+2&&e.x<left+17&&e.y>=y+2&&e.y<y+15&&len*pixels>=22){
        if(hitIndex>=0)instanceMenu(hitIndex);else if(song.lanes[media].data)audioDropdown(media);
        return;
      }
    }
    if (hitIndex<0 && media >= 0 && e.x >= x0 + 5 && song.lanes[media].data && e.getNumberOfClicks() == 2 &&
        e.mods.isLeftButtonDown()) {
      doubleAudio = chosen = dragLane = media;
      audioSource=lane().rack->id;selectedClip=-1;
      dragClip = -1;
      grabAt = lane().start;
      oldOffset = lane().offset;
      sync();
      return;
    }
    if (i >= 0 && e.x < x0 - 5) {
      selectedRow = i;
      if (e.mods.isRightButtonDown() || e.mods.isMiddleButtonDown() || e.getNumberOfClicks() > 1) {
        trackOptions(i);
        return;
      }
    }
    dragClip = -1;

    if (e.mods.isMiddleButtonDown()) {
      if (hitIndex >= 0) {
        instanceMenu(hitIndex);
        return;
      }
      if (media >= 0) {
        chosen = media;
        sync();
      }
      toolsAt(at);
      return;
    }
    if (e.mods.isRightButtonDown()) {
      if (hitIndex >= 0)
        removeClip(hitIndex);
      else if (e.x >= x0 && media >= 0) {
        auto &l = song.lanes[media];
        if (at >= l.start && at < l.start + l.length()) {
          remember();
          l.file = File{};
          l.data.reset();
          l.peaks.clear();
          l.trim = 0;
          l.pattern.clear();
          changed();
        }
      }
      return;
    }
    if (tool==7 && i>=0 && e.x>=x0){ zoomAt(e.x,e.mods.isShiftDown()?.625:1.6);return; }
    if(i>=0 && std::abs(e.x-x0)<5){sizing=-2;return;}
    if (hitIndex >= 0) {
      if (tool == 3) {
        removeClip(hitIndex);
        return;
      }
      auto &c = song.clips[hitIndex];
      if (tool == 5) {
        remember();
        c.muted = !c.muted;
        changed();
        return;
      }
      selectedClip = dragClip = hitIndex;
      grabAt = c.start;
      originalLength=song.length(c);resizeOrigin=origin;
      trimming=tool==0&&(tailAt(e.x,c.start+originalLength)||(e.x>=x1-9&&c.start+originalLength>=origin+span()));
      if(trimming)Component::beginDragAutoRepeat(55);
      activatePattern(song.patterns.getChildWithProperty("id", c.pattern));
      placement=c;
      if(tool==4)dragClip=-1;
      else setTool(0);
      return;
    }

    if (std::abs(e.x - x0) < 5) {
      sizing = -2;
      return;
    }
    if (e.x >= x0 && e.y >= 158 && e.y < top) {
      if (patternMode)
        setMode(false);
      placeTime=snapTime(at);engine.seek(at);
      if (!engine.playing)
        started = paused = false;
      return;
    }
    if (e.y < top)
      return;
    if (i < 0)
      return;
    int bottom = top;
    for (int j = first; j <= i; j++)
      bottom += heightOf(j);
    if (bottom - e.y <= 5) {
      sizing = i;
      oldHeight = heightOf(i);
      remember();
      return;
    }
    if (e.x < x0) {
      repaint();
      return;
    }
    bool hasAudio = media >= 0;
    if (e.x >= x0 && !hasAudio && (tool == 0 || tool == 1 || tool == 4)) {
      double grid = 15. / song.bpm;
      double start=beat.snap?std::floor(at/grid)*grid:at;
      if(tool==4 || tool==0){
        beginPaint(sourceLane(),i,start);
        return;
      }
      remember();
      stamp(beat.pattern, i, start);
      moved = true;
      return;
    }
    if (media < 0)
      return;
    chosen = media;
    auto &l = lane();
    bool hit = e.x >= x0 && at >= l.start && at < l.start + l.length();
    if (e.x >= x0 - 47 && e.x < x0) {
      remember();
      if (e.x < x0 - 25)
        l.mute = !l.mute;
      else
        l.solo = !l.solo;
      changed();
    }

    if (hit && tool == 5) {
      remember();
      l.mute = !l.mute;
      changed();
    }
    if (hit && tool == 3) {
      erase.triggerClick();
      return;
    }
    if (hit && tool == 2) {
      splitAt(at);
      return;
    }

    if(hit && tool==4 && l.data){audioSource=l.rack->id;selectedClip=-1;sync();return;}
    if (hit && (tool == 0 || tool == 6)) {
      if(tool==0 && l.data){
        audioSource=l.rack->id;
        selectedClip=-1;
        originalLength=l.length();
        trimming=tailAt(e.x,l.start+originalLength);
      }
      dragLane = media;
      grabAt = l.start;
      oldOffset = l.offset;
    }
    sync();
  }
  void arrDrag(const MouseEvent &e) {
    if(arrangeRange.editing){arrangeRange.move(snappedRuler(e.x));repaint();return;}
    if(erasePending){if(eraseActive||e.getDistanceFromDragStart()>=4){eraseActive=true;eraseLine(e.getPosition());}return;}
    if(panList){if(e.getDistanceFromDragStart()<4)return;panMoved=true;origin=jlimit(0.,pageLimit(),panTime-e.getDistanceFromDragStartX()*span()/(x1-x0));first=jlimit(0,lastFirst(),panRow-e.getDistanceFromDragStartY()/jmax(1,row));repaint();return;}
    if(boxing){boxEnd=e.getPosition();int y=laneAt(e.y);if(y>=0)selectRange(jmin(placeRow,y),jmax(placeRow,y),secondsAt(jmin(boxStart.x,e.x)),secondsAt(jmax(boxStart.x,e.x)));repaint();return;}
    if(multiDrag){if(e.getDistanceFromDragStart()<4)return;if(!moved){remember();moved=true;dragSpan=span();}
      movePicks(snapTime(secondsAt(e.x))-placeTime,jmax(0,laneAt(e.y))-placeRow);repaint();return;}
    if(automationDrag>=0){moveCurve(e);return;}
    if (job || settings || recording())
      return;
    if(brushSource!=-1){if(tool==4)extendPaint(secondsAt(jlimit(x0,x1,e.x)));return;}
    if(fadeDrag>=0){
      if(!e.getDistanceFromDragStartX()) {if(!moved)return;}
      if(!moved){remember();moved=true;}
      auto& l=song.lanes[fadeDrag];
      double value=fadeOrigin+(fadeRight?-1.:1.)*e.getDistanceFromDragStartX()*span()/(x1-x0);
      value=jlimit(0.,l.length(),value);
      if(value*(x1-x0)/span()<.51)value=0;
      if(fadeRight){l.fadeOut=value;l.fadeTrail=0;}
      else {l.fadeIn=value;l.fadeLead=0;}
      {
        const ScopedLock guard(engine.devices.getAudioCallbackLock());
        int idx=engine.graph.index(l.rack->id);
        if(idx>=0){
          auto& current=engine.graph.channels[idx]->lane;
          current.fadeIn=l.fadeIn;current.fadeOut=l.fadeOut;
          current.fadeLead=l.fadeLead;current.fadeTrail=l.fadeTrail;
        }
      }
      repaint();return;
    }
    if(scrolling){scrollPlaylist(e);return;}
    if((dragClip>=0||dragLane>=0)&&dragSpan==0)dragSpan=span();
    if (sizing == -2) {
      x0 = header = jlimit(148, 360, e.x);
      repaint();
      return;
    }
    if (sizing >= 0 && sizing < trackCount()) {
      song.playlist[sizing].height = jlimit(36, 220, oldHeight + e.getDistanceFromDragStartY());
      dirty = true;
      repaint();
      return;
    }
    if (dragClip >= 0 && dragClip < int(song.clips.size()) && e.mouseWasDraggedSinceMouseDown()) {
      if (!moved) {
        remember();
        moved = true;
      }
      auto &c = song.clips[dragClip];
      if(trimming){
        resizeInstance(c,e.getDistanceFromDragStartX(),e.x);placement=c;
        repaint();return;
      }
      c.start = snapTime(grabAt + e.getDistanceFromDragStartX() * span() / (x1 - x0));
      int t = laneAt(e.y);
      if (t >= 0)
        c.track = t;
      repaint();
      return;
    }
    if (dragLane < 0 && moved && e.x <= x1 && secondsAt(e.x) >= paintUntil) {
      int t = laneAt(e.y);
      if (t >= 0)
        for (int n = 0; n < 128 && secondsAt(e.x) >= paintUntil; n++) {
          auto prev = paintUntil;
          stamp(beat.pattern, t, paintUntil);
          if (paintUntil <= prev)
            break;
        }
      return;
    }
    if (dragLane != chosen || !projectLoaded() || !e.mouseWasDraggedSinceMouseDown())
      return;
    if (!moved) {
      remember();
      moved = true;
    }
    double delta = e.getDistanceFromDragStartX() * span() / (x1 - x0);
    if(trimming){
      auto& t=lane();
      double end=grabAt+originalLength+delta;
      t.trim=jlimit(.00001,jmax(.00001,(t.duration()-t.offset)/t.ratio()),(e.mods.isShiftDown()?end:snapTime(end))-grabAt);
      repaint();return;
    }
    if (tool == 6) {
      auto &t = lane();
      if (t.data) {
        t.trim = t.length();
        t.offset = jlimit(0., jmax(0., t.data->getNumSamples() / t.rate - t.trim * t.ratio()),
                          oldOffset - delta * t.ratio());
      }
      return;
    }
    double v = jmax(0., grabAt + delta), step = 15 / song.bpm;
    if (int target = laneAt(e.y); target >= 0)
      lane().playlistRow = target;
    lane().start = (!beat.snap || e.mods.isShiftDown()) ? v : std::round(v / step) * step;
    repaint();
  }
  void arrUp(const MouseEvent &e) {
    if(arrangeRange.editing){
      arrangeRange.editing=false;
      if(!recording()&&!job){
        if(patternMode)setMode(false);
        if(e.getDistanceFromDragStart()>=3&&arrangeRange.to>arrangeRange.from){
          remember();song.inPoint=arrangeRange.from;song.outPoint=arrangeRange.to;
          song.rangeOnly=false;changed();message=String(song.inPoint,4)+" - "+String(song.outPoint,4)+" s";
        }else{
          song.rangeOnly=false;publish();placeTime=snapTime(secondsAt(e.x));engine.seek(secondsAt(e.x));
          if(!engine.playing)started=paused=false;
        }
      }
      repaint();return;
    }
    if(brushSource!=-1||fadeDrag>=0){
      brushSource=fadeDrag=-1;dragSpan=0;
      if(moved){changed();audioView.pull();}
      moved=false;refreshCursor();return;
    }
    if(erasePending){erasePending=false;if(!eraseActive){arrDown(*eraseDown,true);automationDrag=-1;}else if(erased)changed();eraseDown.reset();return;}
    if(trimming)Component::beginDragAutoRepeat(0);
    if(panList){panList=false;if(!panMoved)arrDown(*middleEvent,true);middleEvent.reset();return;}
    if(boxing){boxing=false;if(e.getDistanceFromDragStart()<4){picks.clear();arrDown(e.withNewPosition(boxStart.toFloat()),true);}repaint();}
    multiDrag=false;
    brushSource=-1;
    if(automationDrag>=0){automationDrag=-1;changed();return;}
    scrolling=0;
    trimming=false;
    dragSpan=0;
    refreshCursor();
    if (doubleAudio >= 0 && !moved && !e.mouseWasDraggedSinceMouseDown())
      showAudio(doubleAudio);
    doubleAudio = -1;
    if (moved)
      changed();
    moved = false;
    dragLane = dragClip = sizing = -1;
  }
  void arrWheel(const MouseEvent &e, const MouseWheelDetails &w) {
    if(scrolling||dragClip>=0||dragLane>=0||sizing!=-1)return;
    if(e.mods.isShiftDown()||std::abs(w.deltaX)>std::abs(w.deltaY))
      origin=jlimit(0.,pageLimit(),origin-(e.mods.isShiftDown()?w.deltaY:w.deltaX)*span());
    else if(w.deltaY!=0)zoomAt(e.x,w.deltaY>0?1.25:.8);
    refreshCursor();
    repaint();
  }
  int packRows() const { return jmax(1, (getHeight() - 270) / 23); }
  void mouseMove(const MouseEvent &e) override {
    bool edge = browser && e.y > 124 && e.y < getHeight() - 47 && std::abs(e.x - bw) <= 5;
    setMouseCursor(edge ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
    if (browser && e.x < bw && e.y >= 190) {
      int i = scroll + (e.y - 190) / 23;
      if (isPositiveAndBelow(i, int(entries.size())))
        message = entries[i].f.getFileName();
    }
  }
  void mouseDown(const MouseEvent &e) override {
    if(browser&&e.x<bw&&e.mods.isMiddleButtonDown()){panBrowser=true;panScroll=scroll;return;}
    draggingAudio=false;
    draggingFactory = draggingPlugin = -1;
    dragging = false;
    splitter = 0;
    if (job || settings || recording())
      return;
    grabKeyboardFocus();
    if (browser && e.y >= 125 && e.y < getHeight() - 47 && e.x <= bw + 5) {
      if (e.x >= bw - 4)
        splitter = 1;
      else
        browserClick(e);
    }
  }
  Point<int> badge;
  bool draggingAudio=false;
  int rackRow(Point<int> pt){
    auto p=beat.getLocalPoint(this,pt);
    if(p.y<60||!beat.getLocalBounds().contains(p))return -1;
    int ix=beat.row0+(p.y-60)/33;return beat.channels().getChild(ix).isValid()?ix:-1;
  }
  bool targetDrop(Point<int> pt){
    int ix=rackRow(pt);if(ix<0)return false;
    beat.selected=ix;syncRoll();return true;
  }
  bool swapGenerator(const PluginDescription& d){
    auto c=beat.active();int i=number(c["instrument"].toString())-1;
    if(i<0||!d.isInstrument||blocked(d))return false;
    auto f=std::make_shared<Slot>();f->desc=d;
    if(!f->load(engine.sr)||(song.lanes[i].rack->split&&!f->split())){message="Incompatible replacement. Original kept.";return true;}
    releaseKeys();remember();closeEditors();chosen=bound=i;forkRack();
    auto& l=lane();auto& slots=l.rack->slots;
    if(!slots.empty()&&slots.front()->desc.isInstrument)slots.front()=f;else slots.insert(slots.begin(),f);
    if(d.name=="KingKDrums")f->save();
    libraryUsed(Preferences09::key(d));
    l.sound={};if(l.name==l.autoLabel)l.name=l.autoLabel=d.name;
    c.setProperty("name",d.name,nullptr);sync();changed();return true;
  }
  int sampleRow(Point<int> p){
    auto b=beat.getLocalPoint(this,p);
    if(b.x<139||b.x>=239||b.y<60)return -1;
    int i=beat.row0+(b.y-60)/33;
    auto c=beat.channels().getChild(i);
    return c.isValid()&&c["instrument"].toString().isEmpty()?i:-1;
  }
  int audioTarget(Point<int> p){
    auto *hit=getComponentAt(p);
    if(!hit)return -1;
    if(windows[2].body.isParentOf(hit)||hit==&windows[2].body)return 2;
    auto local=windows[0].body.getLocalPoint(this,p);
    if(windows[0].isParentOf(hit) && local.x>=x0-1 && local.x<x1 && local.y>=top && local.y<arrFloor() && laneAt(local.y)>=0)return 0;
    return -1;
  }
  int mixerDrop(Point<int> pt){
    if(masterSelected||!projectLoaded())return -1;
    auto* hit=getComponentAt(pt);
    if(!hit||!windows[1].isParentOf(hit))return -1;
    for(auto* c=hit;c&&c!=this;c=c->getParentComponent()){
      auto tag=c->getComponentID();
      if(!tag.startsWith("insert:"))continue;
      int slot=tag.substring(7).getIntValue();
      auto& slots=lane().rack->slots;
      if(slot<int(slots.size())&&slots[slot]->desc.isInstrument)return -1;
      return slot;
    }
    return -1;
  }
  void paintOverChildren(Graphics &g) override {
    if(!dragging || !draggingAudio)return;
    int dest=audioTarget(badge);
    R b(jlimit(0,jmax(0,getWidth()-226),badge.x+12),jlimit(0,jmax(0,getHeight()-32),badge.y+10),224,30);
    bool plugin=isPositiveAndBelow(draggingPlugin,int(catalog.size())),native=draggingFactory>=0;
    String hint;
    if(plugin||native){
      if(native||catalog[draggingPlugin].isInstrument){
        dest=dest==2?2:-1;
        auto row=rackRow(badge);
        hint=(row>=0&&beat.channels().getChild(row).hasProperty("instrument")?"Replace  /  ":"+ Rack  /  ")+
             (native?String(patches[draggingFactory].name):catalog[draggingPlugin].name);
      }else{
        dest=mixerDrop(badge);
        hint="Insert "+String(dest+1)+"  /  "+catalog[draggingPlugin].name;
      }
      if(dest<0)hint=native||catalog[draggingPlugin].isInstrument?"Drop on Beat Rack":"Drop on mixer FX slot";
    }
    g.setColour(Colour(0xff181a20));g.fillRoundedRectangle(b.toFloat(),5);
    g.setColour(dest<0?Colours::salmon:skin.accent);g.drawRoundedRectangle(b.toFloat(),5,2);
    if(hint.isNotEmpty()){g.drawFittedText(hint,b.reduced(6,0),Justification::centredLeft,1);return;}
    if(waveFile==picked){
      g.setColour(ink.withAlpha(.24f));
      for(int i=0;i<int(wave.size());i++)g.drawVerticalLine(b.getX()+4+i,float(b.getCentreY()-wave[i]),float(b.getCentreY()+wave[i]));
      g.setColour(dest<0?Colours::salmon:skin.accent);
    }
    g.drawText(String(dest<0?"X   ":dest==2?(sampleRow(badge)>=0?"Replace   ":"+ Rack   "):"+ Playlist   ")+picked.getFileName(),b.reduced(6,0),Justification::centredLeft);
  }
  void mouseDrag(const MouseEvent &e) override {
    if(panBrowser){scroll=jlimit(0,jmax(0,int(entries.size())-packRows()),panScroll-e.getDistanceFromDragStartY()/23);repaint();return;}
    if(dragging && (draggingFactory>=0||draggingPlugin>=0||picked.hasFileExtension("wav;aif;aiff;mp3;flac;ogg")) && e.mouseWasDraggedSinceMouseDown()){
      draggingAudio=true;badge=e.getPosition();repaint();
    }
    if (splitter) {
      bw = jlimit(116, jmin(540, getWidth() - (guide ? 752 : 510)), e.x);
      drawPage();
      repaint();
    }
  }
  void dropAt(Point<int> pt) {
    if (draggingFactory >= 0) {
      auto *target = getComponentAt(pt);
      if (target && windows[2].isParentOf(target))
        addFactory(draggingFactory,targetDrop(pt)&&beat.active().hasProperty("instrument"));
      draggingFactory = -1;
      return;
    }
    if (isPositiveAndBelow(draggingPlugin, int(catalog.size())) && picked.hasFileExtension("vst3;dll")) {
      auto d = catalog[draggingPlugin];
      draggingPlugin = -1;
      auto *target = getComponentAt(pt);
      if (!target)
        return;
      if (d.isInstrument && windows[2].isParentOf(target)) {
        if(targetDrop(pt)&&swapGenerator(d))return;
        remember();
        insertFx(d);
      } else if (!d.isInstrument && windows[1].isParentOf(target) && projectLoaded()) {
        int j=mixerDrop(pt);
        if (j>=0)
          installEffect(j, d);
        else
          message = "Drop on an insert slot";
      } else
        message = d.isInstrument ? "Drop into Beat Rack" : "Drop on a Mixer insert";
      return;
    }
    if (picked.hasFileExtension("mid;midi")) {
      auto *under = getComponentAt(pt);
      if (!under)
        return;
      bool playlist = windows[0].isParentOf(under);
      if (!playlist && !windows[2].isParentOf(under) && !windows[3].isParentOf(under))
        return;
      if(!playlist)targetDrop(pt);
      auto old = beat.active();
      if (!old.isValid()) {
        message = "Select a Beat Rack instrument";
        return;
      }
      MidiFile file;
      FileInputStream input(picked);
      if (!input.openedOk() || !file.readFrom(input) || file.getTimeFormat() <= 0) {
        message = "Expected a PPQ MIDI file";
        return;
      }
      int ppq = file.getTimeFormat();
      auto length = file.getLastTimestamp() / ppq;
      if (length > 262144) {
        message = "MIDI arrangement is too long";
        return;
      }
      ValueTree ch=old,pat=beat.pattern;
      if(playlist){
        remember();pat=bank.addPattern(picked.getFileNameWithoutExtension());beat.choose(pat);
        ch=old.createCopy();ch.removeAllChildren(nullptr);beat.channels().addChild(ch,-1,nullptr);
      }
      auto* undoMidi=playlist?nullptr:&bank.undo;
      bank.undo.beginNewTransaction("Import MIDI");
      int stepsMidi=jmax(int(pat["steps"]),int(std::ceil(length*4)));
      int importedNotes=0;
      for (int j = 0; j < file.getNumTracks(); j++) {
        auto *t = file.getTrack(j);
        std::map<std::tuple<double,int,int>,int> techniques;
        for(int k=0;k<t->getNumEvents();++k){
          auto& m=t->getEventPointer(k)->message;
          if(!m.isTextMetaEvent())continue;
          auto tokens=StringArray::fromTokens(m.getTextFromTextMetaEvent(),"/","");
          if(tokens.size()>=4&&tokens[0]=="KKS.Tech")techniques[{m.getTimeStamp(),tokens[1].getIntValue(),tokens[2].getIntValue()}]=jlimit(0,19,tokens[3].getIntValue())+32*(tokens.size()>4?jlimit(0,2,tokens[4].getIntValue()):0);
        }
        for (int k = 0; k < t->getNumEvents(); k++) {
          auto *e = t->getEventPointer(k);
          auto &msg = e->message;
          if(msg.isNoteOn()){
            ValueTree note("Note");double at=msg.getTimeStamp()/ppq;
            double len=e->noteOffObject?jmax(.001,(e->noteOffObject->message.getTimeStamp()-msg.getTimeStamp())/ppq):.125;
            note.setProperty("pitch",msg.getNoteNumber(),nullptr);note.setProperty("beat",at,nullptr);
            note.setProperty("length",len,nullptr);note.setProperty("velocity",int(msg.getVelocity()),nullptr);
            auto tech=techniques.find({msg.getTimeStamp(),msg.getChannel(),msg.getNoteNumber()});if(tech!=techniques.end()){note.setProperty("technique",tech->second%32,nullptr);note.setProperty("stroke",tech->second/32,nullptr);}
            ch.addChild(note,-1,undoMidi);++importedNotes;
            stepsMidi=jmax(stepsMidi,int(std::ceil((at+len)*4)));
          }
        }
      }
      pat.setProperty("steps",stepsMidi,undoMidi);bank.undo.beginNewTransaction();
      message=String(importedNotes)+" notes merged from "+String(file.getNumTracks())+" MIDI tracks";
      bound = chosen;
      syncRoll();
      changed();
      if (playlist) {
        auto local = windows[0].body.getLocalPoint(this, pt);
        stamp(pat, laneAt(local.y), secondsAt(local.x));
        setMode(false);
        openView(0);
      } else
        openView(3);
      return;
    }
    if (!picked.hasFileExtension("wav;aif;aiff;mp3;flac;ogg"))
      return;
    auto hit = getComponentAt(pt);
    if (!hit || audioTarget(pt)<0)
      return;
    for (auto &w : windows)
      if (hit == &w || w.isParentOf(hit)) {
        if (w.id == 2) {
          Lane test;test.file=picked;
          if(!lib.read(test)){message="Sample unavailable";return;}
          if(int rowIndex=sampleRow(pt);rowIndex>=0&&ModifierKeys::currentModifiers.isShiftDown()&&!beat.channels().getChild(rowIndex).hasProperty("instrument")){
            auto c=beat.channels().getChild(rowIndex);
            bank.undo.beginNewTransaction("Replace sample");
            c.setProperty("path",picked.getFullPathName(),&bank.undo);
            c.setProperty("name",picked.getFileNameWithoutExtension(),&bank.undo);
            beat.selected=rowIndex;changed();beat.repaint();
          }else beat.addChannel(picked);
          syncRoll();
          openView(2);
        }
        if (w.id == 0) {
          auto local = w.body.getLocalPoint(this, pt);
          engine.seek(snapTime(secondsAt(jmax(x0,local.x))));
          addFile(picked, false, laneAt(local.y));
          openView(0);
        }
        return;
      }
  }
  void mouseUp(const MouseEvent &e) override {
    if(panBrowser){panBrowser=false;return;}
    if (splitter && e.x < 70) {
      browser = false;
      drawPage();
    }
    splitter = 0;
    if (dragging && !job && !recording() && e.mouseWasDraggedSinceMouseDown())
      dropAt(e.getPosition());
    dragging = draggingAudio = false;repaint();
  }
  void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) override {
    if (browser && e.x <= bw) {
      scroll = jlimit(0, jmax(0, int(entries.size()) - packRows()), scroll + (w.deltaY < 0 ? 3 : -3));
      repaint();
    }
  }
  void timerCallback() override {
    drainKeyboard();
    pollBindings();
    if(instrument.isShowing()&&instrument.stringsMode)instrument.stage.repaint();
    if ((!notes.empty() || pedal.getToggleState()) && !Process::isForegroundProcess())
      releaseKeys();
    if (!held.empty()) {
      if (!canType() || !Process::isForegroundProcess())
        releaseKeys();
      else
        keyStateChanged(false);
    }
    poll();
    if (job) {
      repaint();
      return;
    }
    if(!recording()&&!engine.playing&&!Component::getCurrentlyModalComponent()&&engine.graph.latencyChanged())publish();
    for (auto c : controls)
      c->setEnabled(!recording());
    beat.setEnabled(!recording());
    roll.setEnabled(!recording());
    if (engine.interrupted.exchange(false)) {
      halt();
      message = "Device stopped or recorder reached capacity. Check the take and Audio setup.";
    }
    if (settings)
      refreshDevice();
    else if (verifyUntil && !recording() && !job) {
      if (outputReady() && engine.outputReceived) {
        verifyUntil = 0;
        rememberOutput();
        saveDevice();
      } else if (Time::getMillisecondCounterHiRes() >= verifyUntil)
        finishSwitch(true);
    }
    bool rec = recording();
    for (Button *b : std::initializer_list<Button *>{&open, &save, &as, &fresh, &prefs, &add, &example,
                                                     &count, &loop, &minus, &plus})
      b->setEnabled(!rec);
    undo.setEnabled(!past.empty() && !rec);
    redo.setEnabled(!future.empty() && !rec);
    erase.setEnabled(projectLoaded() && !rec);
    link.setEnabled(projectLoaded() && !rec);
    tempo.setEnabled(!rec);
    source.setEnabled(!rec);
    kind.setEnabled(!rec);
    monitor.setEnabled(outCount && !inputs.isEmpty());
    toggle(monitor, engine.monitor);
    play.setButtonText(rec ? "Finish" : "Play");
    toggle(play, engine.playing);
    toggle(pauseBtn, paused);
    double nowRoll=engine.cursor.load(),localRoll=-1;
    if(patternMode&&!recording())localRoll=nowRoll;
    else if(roll.pattern.isValid()){
      auto id=roll.pattern["id"].toString();
      for(auto& c:song.clips)if(!c.muted&&c.pattern==id&&nowRoll>=c.start&&nowRoll<c.start+song.length(c))
        localRoll=nowRoll-c.start+c.phaseBeats*60./song.bpm;
      if(localRoll<0)for(auto& l:song.lanes)if(l.trim>0&&l.pattern==id&&nowRoll>=l.start&&nowRoll<l.start+l.trim)
        localRoll=nowRoll-l.start;
    }
    roll.follow(localRoll<0?-1.:std::fmod(localRoll*song.bpm/15.,double(roll.steps())));
    beat.playStep = roll.playStep =
        engine.playing ? int(engine.cursor * song.bpm / 15) % beat.steps() : -1;
    if (engine.playing) {
      beat.repaint();
      roll.repaint();
    }
    if (started && !paused && !engine.playing && !recording()) {
      started = false;
      engine.seek(returnPoint);
    }
    record.setButtonText(rec ? "Finish" : "Record");
    start.setButtonText(rec ? "Finish take" : "Record " + kind.getText().toLowerCase());
    float values[] = {engine.inPeak.exchange(0), engine.left.exchange(0), engine.right.exchange(0)};
    for (int i = 0; i < 3; i++) {
      meters[i] = jmax(meters[i] * .81f, values[i]);
      hold[i] = values[i] >= .9999f ? 32.f : jmax(0.f, hold[i] - 1);
    }
    double t = engine.cursor;
    if (!trimming&&!panList&&!scrolling && engine.playing && (t < origin || t > origin + span()))
      origin = jmax(0., t - span() * .12);
    repaint();
  }
  void paint(Graphics &g) override {
    if (job) {
      g.fillAll(bg);
      g.setColour(ink);
      g.setFont(skin.font(26));
      g.drawText("Rendering audio   " + String(int(job->progress * 100)) + "%", 0, 270, 1280, 60,
                 Justification::centred);
      return;
    }
    auto a = skin.accent;
    auto text = [&](String str, R r, float size = 16, Colour colour = ink, bool bold = false,
                    bool centre = false) {
      g.setColour(colour);
      g.setFont(skin.font(size, bold));
      g.drawText(str, r, centre ? Justification::centred : Justification::centredLeft, true);
    };
    auto box = [&](R r, Colour c, float radius = 6) {
      g.setColour(c);
      g.fillRoundedRectangle(r.toFloat(), radius);
    };
    auto meter = [&](R r, int index) {
      box(r, Suite::well, 2);
      int n = (r.getWidth() + 2) / 6;
      auto db = Decibels::gainToDecibels(meters[index], -60.f);
      for (int i = 0; i < n; i++) {
        bool lit = i < n * (1 + db / 60);
        g.setColour(i == n - 1 && hold[index] ? red
                    : lit                     ? (i > n * .91 ? a : mint)
                                              : Colour(0xff33343f));
        g.fillRect(r.getX() + i * 6, r.getY() + 1, 4, r.getHeight() - 2);
      }
    };
    g.fillAll(bg);
    ColourGradient railFinish(Colour(0xff363843),0,0,bg,0,54,false);
    railFinish.addColour(.3,Colour(0xff272934));railFinish.addColour(.7,Colour(0xff191b22));
    g.setGradientFill(railFinish);g.fillRect(0,0,getWidth(),43);
    for(int y=1;y<41;y+=2){g.setColour(Colour(y%3?0x06ffffff:0x0a000000));g.drawHorizontalLine(y,0,float(getWidth()));}
    g.setGradientFill(ColourGradient(Colour(0xff20222b),0,44,bg,0,125,false));g.fillRect(0,44,getWidth(),80);
    g.drawImageWithin(crownLogo(),7,3,35,35,RectanglePlacement::centred);
    text("KINGK", {45, 3, 73, 37}, 18, ink, true);
    text("STUDIO", {119, 3, 96, 37}, 18, a, true);
    const int versionX = 119 + GlyphArrangement::getStringWidthInt(skin.font(18, true), "STUDIO") + 5;
    g.setColour(ink.withAlpha(0.72f));
    g.setFont(skin.font(13));
    g.drawFittedText("v" JUCE_APPLICATION_VERSION_STRING, versionX, 5, 222 - versionX, 36,
                     Justification::centredLeft, 1);
    g.setColour(a);
    g.fillRect(0, 41, getWidth(), 2);
    if (settings) {
      text("AUDIO SETUP", {46, 85, 425, 38}, 27, a, true);
      text("Select your driver first, then the physical inputs and outputs.", {46, 124, 820, 28}, 18);
      Suite::Style::finish(g,{36,167,750,538},panel,7);
      Suite::Style::finish(g,{805,167,441,538},panel,7);
      text("GET CONNECTED", {833, 194, 380, 32}, 20, a, true);
      StringArray lines = {"01    Choose Windows Audio or native ASIO.",
                           "        Windows Audio uses WASAPI. If ASIO fails,",
                           "        use shared mode and the same interface.",
                           "02    Select the Focusrite or your audio interface.",
                           "        Enable your input(s) and stereo outputs.",
                           "03    Start with 44.1 or 48 kHz and 256 frames.",
                           "        Increase the buffer if you hear dropouts.",
                           "04    Choose the mic or instrument in the rack.",
                           "        Verify by meter. Use headphones before",
                           "        switching on input monitoring."};
      int y = 238;
      for (auto line : lines) {
        text(line, {831, y, 394, 26}, 16, line.startsWith("0") ? ink : dim);
        y += 28;
      }
      text(deviceName, {831, 538, 380, 27}, 17, outCount ? mint : red, true);
      text(String(inputs.size()) + " inputs   /   " + String(outCount) + " outputs   /   Monitoring off",
           {831, 565, 386, 25}, 15);
      text(details, {831, 591, 397, 25}, 14, dim);
      skin.footer(g, String("DAW    /    v") + JUCE_APPLICATION_VERSION_STRING, 717);
      return;
    }
    box({5, 44, getWidth() - 10, 42}, panel, 3);
    double time = engine.cursor;
    int beats = int(time * song.bpm * song.denominator / 240.);
    box({224, 48, 200, 34}, Suite::well, 3);
    text(String(int(time / 60)).paddedLeft('0', 2) + ":" + String(int(time) % 60).paddedLeft('0', 2) +
             "." + String(int(time * 100) % 100).paddedLeft('0', 2),
         {235, 48, 121, 34}, 21, a, true);
    text(String(1 + beats / song.numerator) + " . " + String(beats % song.numerator + 1),
         {356, 48, 63, 34}, 16, ink, true);
    meter({789, 52, getWidth() - 1186, 10}, 1);
    meter({789, 66, getWidth() - 1186, 10}, 2);
    text(hold[1] || hold[2] ? "CLIP" : "MASTER", {getWidth() - 386, 49, 75, 33}, 14,
         hold[1] || hold[2] ? red : dim, true);
    text(recording()      ? "REC"
         : engine.playing ? "PLAY"
                          : "STOP",
         {getWidth() - 96, 50, 85, 32}, 15,
         recording()      ? red
         : engine.playing ? mint
                          : a,
         true, true);
    text(String(octave), {getWidth() - 390, 9, 23, 28}, 14, a, true, true);

    g.setColour(Suite::steel);
    for (int sx : {206, 542, 736, 832, 982})
      g.drawVerticalLine(sx, 94, 116);
    if (browser) {
      Suite::Style::finish(g,R(6,125,bw-6,getHeight()-174).toFloat(),panel,5);
      text(bw < 185 ? "Packs" : "PACKS  /  Refresh", {12, 127, bw - 70, 26}, 13, a, true);
      text("Plugins", {bw - 63, 127, 62, 26}, 13, mint, true);
      for (int i = 0; i < packRows() && scroll + i < int(entries.size()); i++) {
        auto &ent = entries[scroll + i];
        auto f = ent.f;
        int y = 190 + 23 * i, u = 14 + jmin(bw / 4, ent.depth * 10);
        if (ent.factory >= 0) {
          if(ent.group=="Native"){
            if(patches[ent.factory].program<=-3)g.drawImageWithin(crownLogo(),u,y+2,18,18,RectanglePlacement::centred);
            else {g.setColour(mint);for(int key=0;key<4;key++)g.fillRect(u+key*4,y+6,3,11);}
            text(String(stars.contains(nativeKey(ent.factory))?"* ":"")+patches[ent.factory].name,{u+22,y,bw-u-25,22},14,mint);
            continue;
          }
          text(String(ent.group=="Preset"?"Preset > ":"> ") + patches[ent.factory].name, {u, y, bw - u - 4, 22}, 14, mint);
          continue;
        }
        if(ent.group=="No matching plugins"){text(ent.group,{u,y,bw-u-4,22},13,dim);continue;}
        if(ent.group=="Registered"||ent.group=="Missing"){
          auto& desc=catalog.at(ent.plugin);
          auto colour=ent.group=="Missing"?red:desc.isInstrument?mint:a;
          text(ent.group=="Missing"?"!":desc.isInstrument?"IN":"FX",{u,y,22,22},12,colour,true);
          text(String(stars.contains(desc.fileOrIdentifier)?"* ":"")+desc.name,{u+24,y,bw-u-28,22},14,colour);
          continue;
        }
        if (ent.group.isNotEmpty()) {
          String label = ent.plugin < 0
                             ? (expanded.contains(ent.group) ? "-  " : "+  ") + ent.group
                             : (stars.contains(f.getFullPathName()) ? "* " : "") +
                                   String(ent.group=="Instrument"?(f.hasFileExtension("dll")?"VST2  ":"VST3  "):"")+catalog.at(ent.plugin).name + "  v" + catalog.at(ent.plugin).version;
          text(label, {u, y, bw - u - 4, 22}, 14, ent.plugin < 0 ? a : mint);
          continue;
        }
        if (f == File()) {
          text("Empty folder", {u, y, bw - u - 4, 22}, 13, dim);
          continue;
        }
        bool dir = f.isDirectory();
        if (picked == f)
          box({9, y, bw - 12, 22}, a.darker(2.f), 2);
        if (dir) {
          g.setColour(a);
          g.fillRoundedRectangle(u, y + 7, 13, 10, 1);
          g.fillRect(u, y + 5, 7, 4);
          text(expanded.contains(f.getFullPathName()) ? "-" : "+", {u, y + 4, 13, 14}, 13, bg, true,
               true);
        } else {
          g.setColour(mint);
          for (int k = 0; k < 5; k++) {
            int h = 2 + (k * 7) % 6;
            g.drawVerticalLine(u + k * 3, y + 11 - h, y + 11 + h);
          }
        }
        text((stars.contains(f.getFullPathName()) ? "* " : "") + f.getFileName(),
             {u + 20, y, bw - u - 24, 22}, 14, dir ? ink : dim);
      }
      box({bw, 125, 5, getHeight() - 174}, splitter ? a : Suite::steel, 1);
      g.setColour(a);
      for (int k = -1; k <= 1; k++)
        g.fillEllipse(bw + 1, getHeight() / 2 + k * 6, 3, 3);
    }
    if (guide) {
      Graphics::ScopedSaveState state(g);
      g.addTransform(AffineTransform::translation(float(getWidth() - 1280), 0));
      box({1036, 125, 236, 546}, panel, 3);
      text("RECORDING", {1047, 130, 145, 30}, 17, a, true);
      text("PHYSICAL INPUT", {1047, 205, 215, 28}, 13, dim, true);
      meter({1047, 278, 215, 14}, 0);
      text(hold[0]            ? "CLIP   /   Reduce level"
           : meters[0] < .001 ? "Waiting for input"
                              : Decibels::toString(Decibels::gainToDecibels(meters[0])),
           {1047, 295, 216, 26}, 14, hold[0] ? red : mint);
      text("SELECTED CHANNEL", {1046, 428, 218, 27}, 14, a, true);
      text("GAIN", {1062, 504, 80, 24}, 13, dim, true, true);
      text("PAN", {1166, 504, 80, 24}, 13, dim, true, true);
      text("Double-click name to rename", {1047, 633, 216, 25}, 13, dim);
    }
    int footer = getHeight() - 43;
    box({5, footer, getWidth() - 10, 39}, panel, 3);
    text(deviceName, {15, footer + 2, 290, 18}, 13, mint, true);
    text(beat.active()["name"].toString() + "    /    " + details, {313, footer + 2, 655, 18}, 13, dim);
    text(message, {15, footer + 19, 985, 18}, 14, ink);
    text("CPU  " + String(engine.devices.getCpuUsage() * 100, 1) + "%    XRUN  " +
             String(jmax(0, engine.devices.getXRunCount())),
         {getWidth() - 250, footer + 3, 230, 30}, 14, dim, true, true);
  }
  void paintWindow(Graphics &g, int page) {
    ScopedValueSetter<int> restore(x1, windows[page].logical()-(page==0?rail:0));
    int floorY = windows[page].body.getHeight();
    auto a = skin.accent;
    auto text = [&](String str, R r, float size = 16, Colour colour = ink, bool bold = false,
                    bool centre = false) {
      g.setColour(colour);
      g.setFont(skin.font(size, bold));
      g.drawText(str, r, centre ? Justification::centred : Justification::centredLeft, true);
    };
    auto box = [&](R r, Colour c, float radius = 6) {
      g.setColour(c);
      g.fillRoundedRectangle(r.toFloat(), radius);
    };

    double time = engine.cursor;
    if (page == 1) {
      int extra = jmax(0, floorY - 671);
      text("MIXER     " + String(bankStart + 1) + " - " + String(bankStart + visible) + "   /   " +
               String(consoleCount()),
           {L() + 84, 126, 225, 27}, 15, a, true);
      Suite::Style::finish(g,R(x1-282,155,281,516+extra).toFloat(),panel,5);
      if (masterSelected || !projectLoaded()) {
        int y=202;
        for(auto label:{"Input","Threshold","Ceiling","Attack","Release"}){
          text(label,{x1-273,y,78,31},14,ink,true);y+=37;
        }
        float gr=engine.reduction.load();
        text("GR   "+String(gr,1)+" dB",{x1-273,394,114,23},14,a,true);
        box({x1-157,401,146,8},panel,2);
        if(gr>.01f)box({x1-157,401,jlimit(1,146,int(gr*6)),8},a,2);
        text("MASTER   /   4x   /   "+String(song.guard.enabled?jlimit(33,510,32+roundToInt(engine.sr*song.guard.attack*.001)):0)+" samples",{x1-273,423,266,27},13,dim,true,true);
      } else {
        float db = Decibels::gainToDecibels(meters[0], -72.f);
        box({x1 - 275, 450, int(64 * (db + 72) / 72), 7}, db >= -.3f ? red : mint, 1);
        text(String(db, 1) + " dBFS", {x1 - 210, 441, 82, 23}, 13, ink, true);
        String bus = "Master";
        for (auto &t : song.lanes)
          if (t.rack->id == lane().bus)
            bus = t.name;
        text("OUT    /    " + bus, {x1 - 130, 441, 128, 24}, 14, mint, true);
      }
      auto layout=mixerLayout();
      for (int j = 0; j <= visible; j++) {
        int pos=bankStart+j-1;
        int i=j==0?-1:pos<int(layout.size())?layout[pos]:pos;
        auto t = i < 0 || i >= int(song.lanes.size()) ? nullptr : &song.lanes[i];
        int x = L() + j * strip;
        auto c = i >= 0 ? tintFor(t&&t->mixerColour>=0?t->mixerColour:i) : a;
        bool sel = masterSelected ? i < 0 : i == chosen;
        auto tone=sel?c.darker(1.65f):i<0?a.darker(3.f):j%2?panel.brighter(.07f):panel;
        ColourGradient layer(tone.brighter(.18f),0,159,tone.darker(.36f),0,float(floorY),false);
        layer.addColour(.2,tone);layer.addColour(.68,tone.darker(.22f));
        g.setGradientFill(layer);g.setOpacity(1.f);
        g.fillRect(x+1,159,strip-2,511+extra);
        g.setColour(Colour(0xff5e606d));
        g.drawVerticalLine(x, 159, floorY);
        if (sel) {
          g.setColour(a);
          g.drawRect(x + 1, 158, strip - 2, 512 + extra, 2);
        }
        for (int mark : {0, -12, -24, -48})
          text(String(mark), {x + 2, 311 + int((226 + extra) * (-mark / 60.f)), 22, 14}, 11, dim);
        box({x, 159, strip - 2, 27}, c.darker(.85f), 2);
        text(i >= 0 ? String(i + 1).paddedLeft('0', 2) : "SUM", {x, 159, strip - 2, 27}, 15, ink, true,
             true);
        float peak = 0;
        for (int b = 0; b < 2; b++) {
          float v = t ? t->rack->stereo[b].load() : i < 0 ? meters[1 + b] : 0.f;
          peak = jmax(peak, v);
          int bars = (226 + extra) / 4;
          for (int k = 0; k < bars; k++) {
            auto col = k > bars * .93 ? red : k > bars * .78 ? a : mint;
            box({x + strip - 17 + 8 * b, 542 + extra - k * 4, 6, 3},
                k < bars * (1 + Decibels::gainToDecibels(v, -60.f) / 60) ? col : Colour(0xff353741), 0);
          }
        }
        text(peak >= 1        ? "CLIP"
             : peak < .00001f ? String("-inf")
                              : String(Decibels::gainToDecibels(peak), 1),
             {x, 291, strip, 20}, 12, peak >= 1 ? red : mint, false, true);
        if (i >= 0)
          text(engine.armed == i ? (recording() ? "REC" : "ARMED")
               : t ? (t->bus.isEmpty() ? String("MAIN") : String("> ") + String(number(t->bus))) +
                         (t->send.isEmpty() ? "" : " +")
                   : "FREE",
               {x, 642 + extra, strip, 22}, 12, engine.armed == i ? red : c, true, true);
      }
      return;
    }
    if (W() >= 756)
      text(StringArray{"Select", "Draw", "Slice", "Erase", "Paint", "Mute", "Slip", "Zoom"}[tool] +
               "   /   " + String(song.clips.size()) + " PATTERNS",
           {L() + 609, 126, W() - 612, 27}, 14, a, true);
    floorY-=rail;
    first=jlimit(0,lastFirst(),first);
    Graphics::ScopedSaveState playlistClip(g);
    g.reduceClipRegion(0,0,x1+rail,floorY+rail);
    box({L(), 158, x0, floorY - 158}, panel, 1);
    box({x0, 158, x1 - x0, floorY - 158}, Colour(0xff151720).withAlpha(windows[0].glassAvailable?.36f:1.f), 0);
    text("PLAYLIST   /   TRACKS", {L() + 10, 158, 142, 26}, 13, dim, true);
    double scale = (x1 - x0) / span(), bar = 240. * song.numerator / song.denominator / song.bpm;
    auto pixel = [&](double t) { return x0 + (t - origin) * scale; };
    double grid = bar;
    while (grid * scale < 45)
      grid *= 2;
    for (double t = std::floor(origin / grid) * grid; t < origin + span(); t += grid) {
      int px = int(pixel(t));
      if (px >= x0)
        text(String(int(t / bar + .01) + 1), {px + 4, 158, 40, 24}, 13, ink, true);
      for (int b = 0; b < song.numerator * 4; b++) {
        int x = int(pixel(t + b * grid / (song.numerator * 4)));
        if (x >= x0 && x < x1) {
          g.setColour(Colour(!b ? 0xff454958 : b % 4 ? 0xff1b1e28 : 0xff2a2f3c));
          g.drawVerticalLine(x, 183, floorY);
        }
      }
    }
    {
      int l=jmax(x0,int(pixel(arrangeRange.editing?arrangeRange.from:song.inPoint)));
      int r=jmin(x1,int(pixel(arrangeRange.editing?arrangeRange.to:song.outPoint)));
      if(r>l){box({l,158,r-l,floorY-158},mint.withAlpha(.13f),0);box({l,158,r-l,4},mint,0);}
    }
    int m = 0;
    for (auto t : song.markers) {
      m++;
      int x = int(pixel(t));
      if (x >= x0 && x < x1) {
        g.setColour(a);
        g.drawVerticalLine(x, 160, floorY);
        int tag = jlimit(x0, x1 - 29, x - 29);
        box({tag, 162, 28, 18}, a, 2);
        text("M" + String(m), {tag, 162, 28, 18}, 12, bg, true, true);
      }
    }
    for (int j = 0, y = top; y < floorY && first + j < trackCount(); y += heightOf(first + j), j++) {
      int i = first + j, row = heightOf(i);
      g.setColour(Suite::steel);
      g.drawHorizontalLine(y, L(), x1);
      auto it = song.playlist.find(i);
      auto meta = it == song.playlist.end() ? PlaylistRow{} : it->second;
      auto colour = meta.colour < 0 ? dim : tintFor(meta.colour);
      box({L(), y + 1, header - 2, row - 2}, i == selectedRow ? colour.darker(1.95f) : panel, 1);
      box({L(), y + 1, 3, row - 2}, colour, 0);
      text(meta.name.isEmpty() ? "Track " + String(i + 1) : meta.name,
           {L() + 10, y + 3, header - 17, 24}, 15, meta.colour < 0 ? ink : colour, true);
      for (auto &l : song.lanes) {
        if (l.playlistRow != i)
          continue;
        auto c = l.mute ? dim.darker() : tintFor(l.colour);
        if (!l.data && l.file != File()) {
          text("Missing audio   /   Relink", {x0 + 8, y, 245, 30}, 14, red);
          continue;
        }
        int x = jmax(x0, int(pixel(l.start))), end = jmin(x1, int(pixel(l.start + l.length())));
        if (end <= x)
          continue;
        if(end<=x+4){g.setColour(c);g.fillRect(x,y+2,end-x,row-4);continue;}
        box({x + 1, y + 2, end - x - 2, row - 4}, c.darker(2.6f), 3);
        box({x + 1, y + 2, end - x - 2, 16}, c.darker(.85f), 2);
        if(end-x>=22){g.setColour(ink);g.fillPath(clipArrow(x,y));}
        text(l.name, {x + 18, y + 2, jmax(1,end - x - 19), 16}, 12, ink, true);
        g.setColour(c);
        if (!l.data) {
          auto p = song.patterns.getChildWithProperty("id", l.pattern);
          for (auto ch : p.getChildWithName("Channels"))
            for (auto n : ch) {
              int xx = int(pixel(l.start + double(n["beat"]) * 60 / song.bpm));
              if (xx >= x && xx < end)
                g.fillRect(xx, y + 20 + (127 - int(n["pitch"])) % jmax(1, row - 25),
                           jmin(end - xx, jmax(3, int(double(n["length"]) * scale * 60 / song.bpm))), 3);
            }
          continue;
        }
        int n = int(l.peaks.size());
        for (int xx = x + 2; xx < end - 1 && n; xx++) {
          auto idx = [&](int px) {
            double s = (px - pixel(l.start)) / scale;
            return jlimit(
                0, n - 1,
                int((l.offset + (l.reverse && !l.edit.bypass ? l.length() - s : s) * l.ratio()) * n *
                    l.rate / l.data->getNumSamples()));
          };
          float value = 0;
          for (int b = jmin(idx(xx), idx(xx + 1)); b <= jmax(idx(xx), idx(xx + 1)); b++)
            value = jmax(value, l.peaks[b]);
          int h = jmax(0, roundToInt(std::sqrt(jmin(1.f, value)) * (row - 23) * .5 * l.envelope((xx-pixel(l.start))/scale))), mid = y + (row + 16) / 2;
          g.drawVerticalLine(xx, mid - h, mid + h);
        }
        if(end-x>=9)drawFades(g,l,x,end,y,row,a);
        if (l.ramp != 0) {
          g.setColour(a);
          g.drawLine(x, y + row * .53f, end, y + row * (l.ramp < 0 ? .94f : .34f), 2);
          text("GAIN", {x + 3, y + row - 17, 58, 16}, 12, a, true);
        }
      }
    }
    for (int y = top, i = first; y < floorY && i < trackCount(); y += heightOf(i), i++)
      drawInstances(g, i, y, heightOf(i));
    paintCurves(g);drawPick(g);
    if (song.lanes.empty() && song.clips.empty() && song.envelopes.empty())
      text("Drop audio here   /   + Track for instruments and guided recording   /   Demo",
           {x0 + 15, 336, x1 - x0 - 30, 54}, 16, dim, false, true);
    if (pixel(time) >= x0 && pixel(time) < x1) {
      g.setColour(a);
      float p = float(pixel(time));
      g.fillRect(p, 180.f, 1.5f, float(floorY - 180));
      g.fillRoundedRectangle(p - 4, 175, 9, 9, 2);
    }
    g.setColour(bg);
    g.fillRect(0,floorY,x1+rail,rail);
    g.fillRect(x1,158,rail,floorY-158);
    for(int axis:{1,2}){
      g.setColour(Suite::steel);
      g.fillRoundedRectangle(railRect(axis).reduced(1).toFloat(),4);
      g.setColour(scrolling==axis?a:a.interpolatedWith(ink,.28f));
      g.fillRoundedRectangle(handle(axis).reduced(3).toFloat(),4);
    }
  }
};
struct Frame : Component {
  Desk desk;
  Frame(bool live) : desk(live) {
    addAndMakeVisible(desk);
    setSize(1200, 701);
  }
  void paint(Graphics &g) override { g.fillAll(Suite::base); }
  void resized() override {
    if (!getWidth() || !getHeight())
      return;
    float z = jmin(1.f, getWidth() / 1280.f, getHeight() / 720.f);
    desk.setTransform(AffineTransform::scale(z));
    desk.setSize(roundToInt(getWidth() / z), roundToInt(getHeight() / z));
    desk.drawPage();
    desk.repaint();
  }
};
} // namespace kks
