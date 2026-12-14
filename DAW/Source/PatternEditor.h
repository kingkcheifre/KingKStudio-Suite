#pragma once
#include <JuceHeader.h>
#include "Session.h"
namespace kks {
class PatternEditor : public juce::Component, public juce::FileDragAndDropTarget {
public:
  std::set<int> lit;
  std::function<void(ValueTree, int)> action;
  int playStep = -1;
  std::function<int(ValueTree)> assignment;
  std::function<void(ValueTree, int)> adjust;
  int low = 36, velocity = 100, first = 0, row0 = 0;
  double length = .25;
  Session &session;
  juce::ValueTree pattern;
  bool piano = false;
  int selected = 0;
  juce::TextButton add{"Add sample"}, mode{"Piano roll"}, place{"Place pattern"}, midi{"Export MIDI"};
  std::unique_ptr<juce::FileChooser> chooser;
  std::function<void()> changed;
  std::function<void(juce::ValueTree)> placed;
  juce::ValueTree channels() { return pattern.getChildWithName("Channels"); }
  juce::Rectangle<int> grid() const { return getLocalBounds().withTrimmedTop(48).reduced(8); }
  void toggle(juce::ValueTree channel, int pitch, int step) {
    session.undo.beginNewTransaction("Edit pattern");
    for (auto n : channel)
      if (n.hasType("Note") && int(n["pitch"]) == pitch &&
          std::abs(double(n["beat"]) - step * .25) < .001) {
        channel.removeChild(n, &session.undo);
        repaint();
        changed();
        return;
      }
    session.addNote(channel, pitch, step * .25, length, velocity);
    repaint();
    changed();
  }

public:
  PatternEditor(Session &s, std::function<void()> c, std::function<void(juce::ValueTree)> p)
      : session(s), changed(std::move(c)), placed(std::move(p)) {
    for (auto *b : {&add, &mode, &place, &midi})
      addAndMakeVisible(b);
    add.onClick = [this] {
      chooser = std::make_unique<juce::FileChooser>("Choose sample", packRoot(),
                                                    "*.wav;*.aiff;*.flac;*.ogg;*.mp3");
      chooser->launchAsync(
          juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
          [this](const juce::FileChooser &f) {
            if (!f.getResult().existsAsFile())
              return;
            ensure();
            juce::ValueTree ch("Channel");
            ch.setProperty("path", f.getResult().getFullPathName(), nullptr);
            ch.setProperty("name", f.getResult().getFileNameWithoutExtension(), nullptr);
            channels().addChild(ch, -1, &session.undo);
            selected = channels().getNumChildren() - 1;
            repaint();
            changed();
          });
    };
    mode.onClick = [this] {
      if (refresh)
        refresh();
      piano = !piano;
      row0 = 0;
      mode.setButtonText(piano ? "Beat rack" : "Piano roll");
      repaint();
    };
    place.onClick = [this] {
      ensure();
      placed(pattern);
    };
    midi.onClick = [this] {
      ensure();
      chooser = std::make_unique<juce::FileChooser>("Export MIDI", juce::File{}, "*.mid");
      chooser->launchAsync(juce::FileBrowserComponent::saveMode |
                               juce::FileBrowserComponent::canSelectFiles |
                               juce::FileBrowserComponent::warnAboutOverwriting,
                           [this](const juce::FileChooser &f) {
                             if (f.getResult() == juce::File{})
                               return;
                             juce::MidiMessageSequence seq;
                             int index = 0;
                             for (auto ch : channels()) {
                               int mc = juce::jlimit(1, 16, ++index);
                               for (auto n : ch) {
                                 double t = double(n["beat"]) * 960;
                                 auto on = juce::MidiMessage::noteOn(mc, int(n["pitch"]),
                                                                     juce::uint8(int(n["velocity"])));
                                 on.setTimeStamp(t);
                                 seq.addEvent(on);
                                 auto off = juce::MidiMessage::noteOff(mc, int(n["pitch"]));
                                 off.setTimeStamp(t + double(n["length"]) * 960);
                                 seq.addEvent(off);
                               }
                             }
                             seq.updateMatchedPairs();
                             juce::MidiFile mf;
                             mf.setTicksPerQuarterNote(960);
                             mf.addTrack(seq);
                             auto target = f.getResult().withFileExtension("mid");
                             if (target.existsAsFile() && f.getResult() != target)
                               return;
                             TemporaryFile temp(target);
                             auto out = temp.getFile().createOutputStream();
                             if (out) {
                               out->setPosition(0);
                               out->truncate();
                               if (mf.writeTo(*out)) {
                                 out.reset();
                                 temp.overwriteTargetFileWithTemporary();
                               }
                             }
                           });
    };
  }
  void ensure() {
    auto list = session.root.getChildWithName("Patterns");
    if (pattern.getParent() != list) {
      pattern = list.getChild(0);
      if (!pattern.isValid())
        pattern = session.addPattern("Pattern 1");
      if (!channels().isValid())
        pattern.addChild(juce::ValueTree("Channels"), -1, nullptr);
      selected = 0;
    }
  }

  bool isInterestedInFileDrag(const StringArray &files) override {
    for (auto f : files)
      if (File(f).hasFileExtension("mid;midi"))
        return false;
    return isEnabled() && isShowing();
  }
  void addChannel(File f) {
    ensure();
    ValueTree ch("Channel");
    ch.setProperty("path", f.getFullPathName(), nullptr);
    ch.setProperty("name", f == File() ? "MIDI" : f.getFileNameWithoutExtension(), nullptr);
    channels().addChild(ch, -1, &session.undo);
    selected = channels().getNumChildren() - 1;
    changed();
    repaint();
  }
  void filesDropped(const StringArray &files, int, int) override {
    for (auto f : files)
      addChannel(File(f));
  }
  void choose(ValueTree pat) {
    pattern = pat;
    if (!channels().isValid())
      pattern.addChild(ValueTree("Channels"), -1, nullptr);
    selected = row0 = first = 0;
    repaint();
  }

  int barSteps = 16;
  int rackWidth = 20;
  int cols = 16, drag = 0, anchor = 0, baseKey = 0;
  double initial = 0;
  ValueTree focus;
  bool snap = true;
  std::function<void(File)> preview;
  std::function<void()> refresh;
  std::function<void(ValueTree)> route;
  int steps() { return jlimit(1, 256, int(pattern["steps"])); }
  void resized() override {
    auto r = getLocalBounds().removeFromTop(34);
    for (auto *b : {&add, &mode, &place, &midi})
      b->setBounds(r.removeFromLeft(109).reduced(2));
  }
  int left() { return piano ? 76 : 249; }
  int width() { return piano ? jmax(3, (getWidth() - left() - 6) / cols) : rackWidth; }
  int rows() { return jmax(1, piano ? (getHeight() - 151) / 15 : (getHeight() - 60) / 33); }
  int px(double t) { return left() + int((t * 4 - first) * width()); }
  int py(int pitch) { return 60 + 15 * (low + rows() - 1 - pitch); }
  ValueTree active() { return channels().getChild(selected); }
  void paint(Graphics &g) override {
    if (!pattern.isValid())
      return;
    if (!piano)
      cols = jlimit(1, 256, (getWidth() - left() - 6) / rackWidth);
    auto a = findColour(Slider::trackColourId);
    auto w = width();
    int end = 60 + rows() * (piano ? 15 : 33);
    auto label = [&](String s, int x, int y, int wid, int h, Colour c) {
      g.setColour(c);
      g.setFont(getLookAndFeel()
                    .getTextButtonFont(add, piano ? 16 : 25)
                    .withHeight(piano ? 13.f : 17.f)
                    .boldened());
      g.drawText(s, x, y, wid, h, Justification::centred);
    };
    label(pattern["name"].toString() + "    /    " + active()["name"].toString(), 440, 1,
          getWidth() - 444, 31, a);
    g.setColour(Colour(0xff101117));
    g.fillRect(0, 36, getWidth(), getHeight() - 36);
    if (piano)
      label("KEYS", 0, 36, left(), 23, Colours::silver);
    else {
      label("M   S", 2, 36, 47, 23, Colours::silver);
      label("V    P", 50, 36, 54, 23, Colours::silver);
      label("FX", 107, 36, 32, 23, a);
      label("CHANNEL", 141, 36, 98, 23, Colours::silver);
    }
    for (int i = 0; i < cols; i++) {
      int x = left() + w * i;
      if (i % 4 == 0)
        label(String(1 + (first + i) / barSteps) + "." + String(1 + ((first + i) % barSteps) / 4), x, 36,
              jmax(29, w), 23, a);
    }
    if (!piano) {
      for (int j = 0; j < rows(); j++) {
        int k = j + row0, y = 60 + j * 33;
        auto ch = channels().getChild(k);
        if (!ch.isValid()) {
          if (k == channels().getNumChildren())
            label("+   Drop samples here", 8, y, 220, 30, Colours::silver);
          break;
        }
        auto c = ch.hasProperty("colour")
                     ? Colour(uint32(int(ch["colour"])))
                     : Colour::fromHSV(std::fmod(.42f + .139f * k, 1.f), .43f, .96f, 1.f);
        g.setColour(selected == k ? Colour(0xff383943) : Colour(0xff242530));
        g.fillRect(0, y, getWidth(), 32);
        if (selected == k) {
          g.setColour(a);
          g.fillRoundedRectangle(1, y + 3, 3, 26, 1);
          g.fillRoundedRectangle(left() - 7, y + 4, 4, 24, 1);
        }
        for (int b = 0; b < 2; b++) {
          g.setColour(bool(ch[b ? "solo" : "mute"]) ? (b ? a : Colours::salmon) : Colour(0xff545564));
          g.fillEllipse(7 + 21 * b, y + 9, 14, 14);
          float v = b ? (float(ch.getProperty("pan", 0.)) + 1) / 2
                      : float(ch.getProperty("volume", 1.)) / 1.5f;
          getLookAndFeel().drawRotarySlider(g, 50 + b * 26, y + 3, 26, 26, v, 3.9f, 8.66f, dummy);
        }
        g.setColour(c.darker(1.65f));
        g.fillRoundedRectangle(107, y + 3, 132, 26, 3);
        g.setColour(c);
        g.fillRect(107, y + 4, 3, 24);
        g.setColour(Colour(0xff15161e));
        g.fillRoundedRectangle(111, y + 4, 27, 24, 2);
        if (assignment)
          label(String(assignment(ch)), 109, y + 2, 28, 27, Colours::white);
        label((ch.hasProperty("layer") ? "+ " : "") + ch["name"].toString(), 139, y + 2, 98, 27, c);
        for (int i = 0; i < cols && first + i < 256; i++) {
          int x = left() + i * w;
          int vel = 0;
          for (auto n : ch)
            if (int(double(n["beat"]) * 4 + .001) == first + i)
              vel = int(n["velocity"]);
          auto tint = first + i >= steps() ? Colour((first + i) / 4 % 2 ? 0xff353038 : 0xff292b32)
                      : vel                ? c
                                           : Colour((first + i) / 4 % 2 ? 0xff635052 : 0xff444959);
          int pad = jmax(2, w - (i % 4 == 3 ? 5 : 2));
          g.setColour(Colour(0xff0b0c12));
          g.fillRoundedRectangle(x, y + 4, pad + 1, 25, 4);
          g.setGradientFill(
              ColourGradient(tint.brighter(.14f), 0, y + 5, tint.darker(.42f), 0, y + 28, false));
          g.fillRoundedRectangle(x + 1, y + 5, pad, 22, 3);
          g.setColour(Colours::white.withAlpha(vel ? .58f : .22f));
          g.fillRect(x + 3, y + 6, jmax(1, w - 9), 1);
          if (playStep == first + i) {
            g.setColour(a);
            g.fillRect(x + 1, y + 28, w - 3, 2);
          }
          if (vel) {
            g.setColour(Colour(0xff232631));
            g.fillRect(x + 3, y + 21, jmax(1, (w - 9) * vel / 127), 3);
          }
        }
      }
      return;
    }
    for (int j = 0; j < rows(); j++) {
      int key = low + rows() - 1 - j, y = 60 + j * 15;
      bool black = MidiMessage::isMidiNoteBlack(key);
      g.setColour(black ? Colour(0xff1e202b) : Colour(0xff292d39));
      g.fillRect(0, y, getWidth(), 14);
      g.setColour(lit.count(key)  ? Colours::orange
                  : black         ? Colour(0xff101117)
                  : key % 12 == 0 ? a
                                  : Colour(0xffc9ced8));
      g.fillRect(0, y, black ? 53 : 73, 14);
      label(MidiMessage::getMidiNoteName(key, true, true, 4), 4, y, 43, 14,
            black ? Colours::white : Colours::black);
    }
    label("Velocity", 0, end + 8, 74, 24, a);
    for (int i = 0; i <= cols; i++) {
      g.setColour(Colour((first + i) % barSteps == 0 ? 0xff777580
                         : i % 4 == 0                ? 0xff4b5060
                                                     : 0xff181924));
      g.drawVerticalLine(left() + i * w, 60, getHeight());
    }
    for (int pass = 0; pass < 2; pass++)
      for (auto ch : channels())
        if ((ch == active()) == bool(pass))
          for (auto n : ch) {
            int x = px(n["beat"]), y = py(n["pitch"]), r = px(double(n["beat"]) + double(n["length"]));
            if (r <= left() || x >= getWidth())
              continue;
            Colour c = pass ? (focus == n ? a : Colour(0xff73d6bf)) : Colour(0xff565968);
            if (y >= 60 && y < end) {
              g.setColour(c);
              g.fillRoundedRectangle(jmax(x, left()) + 1, y + 1, jmax(2, r - jmax(x, left()) - 2), 13,
                                     2);
              if (pass && r - x > 38)
                label(MidiMessage::getMidiNoteName(n["pitch"], true, true, 4), jmax(left(), x), y, 38,
                      14, Colours::black);
            }
            if (pass && x >= left()) {
              int h = int(n["velocity"]) * 68 / 127;
              g.setColour(c);
              g.fillRect(x + 2, getHeight() - 8 - h, 3, h);
              g.fillEllipse(x, getHeight() - 11 - h, 7, 7);
            }
          }
  }
  Slider dummy;
  void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &m) override {
    int d = m.deltaY > 0 ? 1 : -1;
    if (!piano && e.x >= 106 && e.x < 139 && e.y >= 60 && adjust) {
      auto c = channels().getChild(row0 + (e.y - 60) / 33);
      if (c.isValid())
        adjust(c, d);
      return;
    }
    if (e.mods.isCtrlDown() && !piano)
      rackWidth = jlimit(13, 32, rackWidth + d);
    else if (e.mods.isCtrlDown())
      cols = jlimit(8, 64, d > 0 ? cols / 2 : cols * 2);
    else if (e.mods.isShiftDown())
      first = jlimit(0, jmax(0, steps() - cols), first - 4 * d);
    else if (piano)
      low = jlimit(0, 128 - rows(), low + 3 * d);
    else
      row0 = jlimit(0, jmax(0, channels().getNumChildren() - rows()), row0 - d);
    repaint();
  }
  int paintFrom = 0;
  std::set<int> touched;
  bool brush(int s) {
    if (s < 0 || s >= 256 || (s >= steps() && drag == 7) || !touched.insert(s).second)
      return false;
    auto ch = active();
    if (!ch.isValid())
      return false;
    if (s >= steps())
      pattern.setProperty("steps", 4 * (1 + s / 4), &session.undo);
    bool found = false;
    for (int j = ch.getNumChildren(); --j >= 0;) {
      auto n = ch.getChild(j);
      if (n.hasType("Note") && int(double(n["beat"]) * 4 + .001) == s) {
        found = true;
        if (drag == 7)
          ch.removeChild(j, &session.undo);
      }
    }
    if (!found && drag == 6)
      session.addNote(ch, ch["path"].toString().isEmpty() ? 36 : 60, s * .25, length, velocity);
    return found == (drag == 7);
  }
  void mouseUp(const MouseEvent &) override {
    if (drag >= 6)
      session.undo.beginNewTransaction();
    drag = 0;
    touched.clear();
  }
  void mouseDown(const MouseEvent &e) override {
    drag = 0;
    ensure();
    int x = e.x, y = e.y;
    if (y < 60)
      return;
    int step = first + (x - left()) / width();
    session.undo.beginNewTransaction();
    if (!piano) {
      int k = row0 + (y - 60) / 33;
      auto ch = channels().getChild(k);
      if (!ch.isValid())
        return;
      selected = k;
      if (refresh)
        refresh();
      if (action && x < left() && x >= 106) {
        action(ch, e.mods.isMiddleButtonDown()  ? 1
                   : e.mods.isRightButtonDown() ? 1
                   : x < 139                    ? (e.getNumberOfClicks() > 1 ? 4
                                                   : e.mods.isShiftDown()    ? 6
                                                                             : 11)
                   : e.getNumberOfClicks() > 1  ? 5
                                                : 0);
        return;
      }
      if (x < 50) {
        auto id = x < 26 ? "mute" : "solo";
        ch.setProperty(id, !bool(ch[id]), &session.undo);
      } else if (x < 106) {
        drag = x < 78 ? 1 : 2;
        initial = ch.getProperty(drag == 1 ? "volume" : "pan", drag == 1 ? 1. : 0.);
      } else if (x < left()) {
        if (x < 139 && route) {
          route(ch);
          return;
        }
        if (e.getNumberOfClicks() > 1) {
          mode.triggerClick();
          return;
        }
        auto file = ch["path"].toString();
        if (preview && File::isAbsolutePath(file))
          preview(File(file));
      } else if (step < 256 && step < first + cols) {
        drag = e.mods.isRightButtonDown() ? 7 : 6;
        touched.clear();
        paintFrom = step;
        brush(step);
      }
    } else {
      if (e.mods.isMiddleButtonDown()) {
        PopupMenu m;
        m.addItem(1, "Snap to grid", true, snap);
        m.addItem(2, "Beat Rack");
        m.showMenuAsync(PopupMenu::Options().withParentComponent(this),
                        [s = SafePointer<PatternEditor>(this)](int n) {
                          if (s && n == 1)
                            s->snap = !s->snap;
                          if (s && n == 2)
                            s->mode.triggerClick();
                        });
        return;
      }
      if (!active().isValid() || x < left() || step >= steps())
        return;
      int key = low + rows() - 1 - (y - 60) / 15;
      bool vel = key < low;
      focus = {};
      for (auto n : active())
        if ((vel || int(n["pitch"]) == key) && x >= px(n["beat"]) &&
            x < px(double(n["beat"]) + double(n["length"]))) {
          focus = n;
          break;
        }
      if (focus.isValid() && e.mods.isRightButtonDown()) {
        active().removeChild(focus, &session.undo);
        focus = {};
      } else if (e.mods.isRightButtonDown())
        return;
      else if (vel) {
        drag = 5;
        mouseDrag(e);
      } else if (!focus.isValid()) {
        session.addNote(active(), key, step * .25, length, velocity);
        focus = active().getChild(active().getNumChildren() - 1);
        drag = 4;
      } else
        drag = x >= px(double(focus["beat"]) + double(focus["length"])) - 7 ? 4 : 3;
      if (focus.isValid()) {
        initial = focus["beat"];
        baseKey = focus["pitch"];
      }
    }
    changed();
    repaint();
  }
  void mouseDrag(const MouseEvent &e) override {
    if (drag >= 6) {
      int target =
          jlimit(first, jmax(first, jmin(first + cols, 256) - 1), first + (e.x - left()) / width());
      bool update = false;
      while (paintFrom != target) {
        paintFrom += target > paintFrom ? 1 : -1;
        update |= brush(paintFrom);
      }
      if (update) {
        repaint();
        changed();
      }
      return;
    }
    if (drag == 1 || drag == 2)
      active().setProperty(drag == 1 ? "volume" : "pan",
                           jlimit(drag == 1 ? 0. : -1., drag == 1 ? 1.5 : 1.,
                                  initial - e.getDistanceFromDragStartY() * .01),
                           &session.undo);
    else if (focus.isValid() && drag >= 3) {
      auto q = [&](double t) { return snap ? std::round(t * 4) * .25 : t; };
      if (drag == 3) {
        focus.setProperty("beat",
                          jlimit(0., steps() * .25 - .0625,
                                 q(initial + e.getDistanceFromDragStartX() / (4. * width()))),
                          &session.undo);
        focus.setProperty("pitch", jlimit(0, 127, baseKey - e.getDistanceFromDragStartY() / 15),
                          &session.undo);
      }
      if (drag == 4)
        focus.setProperty("length",
                          jmax(.0625, q((first + (e.x - left()) / double(width())) * .25 - initial)),
                          &session.undo);
      if (drag == 5)
        focus.setProperty("velocity", jlimit(1, 127, (getHeight() - 8 - e.y) * 127 / 68), &session.undo);
    } else
      return;
    changed();
    repaint();
  }
};
} // namespace kks