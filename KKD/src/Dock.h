#pragma once
struct Console : Component, Timer {
  View &view;
  Engine &p;
  int selected = 0, first = 0, width = 67;
  bool folded = false;
  TextButton keys05{"Keys"}, rec05{"Rec"};
  StepChoice velocity05;
  TextButton fold{"Mixer"}, compact{"Compact"}, left{"<"}, right{">"}, plus{"+ Bus"}, mode{"Stereo"};
  ComboBox route;
  Label title;
  Slider params04[6];
  int keys[6] = {Low, Air, OH, Room, -1, -2};
  int lastKit = -1, lastGroups = -1;
  int count() const { return 24 + p.groups; }
  int visible() const { return jmax(1, (getWidth() - 206) / width); }
  int channel(int n) const { return n == 0 ? 22 : n + first - 1 >= 22 ? n + first : n + first - 1; }
  Console(View &v) : view(v), p(v.p) {
    for (auto *b : {&fold, &compact, &left, &right, &plus, &mode})
      addAndMakeVisible(b);
    addAndMakeVisible(keys05);
    addAndMakeVisible(rec05);
    addAndMakeVisible(velocity05);
    velocity05.addItemList({"Soft 64", "Med 90", "Hard 108", "Full 127"}, 1);
    velocity05.setSelectedItemIndex(p.padStrength == 64    ? 0
                                    : p.padStrength == 90  ? 1
                                    : p.padStrength == 108 ? 2
                                                           : 3,
                                    dontSendNotification);
    velocity05.onChange = [this] {
      p.padStrength = std::array<int, 4>{64, 90, 108, 127}[velocity05.getSelectedItemIndex()];
    };
    keys05.onClick = [this] {
      view.perform(!p.keyboard);
      view.grabKeyboardFocus();
    };
    rec05.onClick = [this] {
      if (!view.recordingKeys) {
        view.lab.remember();
        view.recordStart = Time::getMillisecondCounterHiRes();
        p.keyboard = true;
      }
      view.recordingKeys = !view.recordingKeys;
      view.grabKeyboardFocus();
    };
    fold.onClick = [this] {
      folded = !folded;
      fold.setButtonText(folded ? "+ Mixer" : "- Mixer");
      getParentComponent()->resized();
    };
    compact.onClick = [this] {
      width = width == 67 ? 53 : 67;
      compact.setButtonText(width == 67 ? "Compact" : "Standard");
      resized();
    };
    left.onClick = [this] {
      first = jmax(0, first - visible() + 1);
      repaint();
    };
    right.onClick = [this] {
      first = jmin(jmax(0, count() - visible()), first + visible() - 1);
      repaint();
    };
    plus.onClick = [this] {
      if (p.groups == 8)
        return;
      {
        const ScopedLock lock(p.getCallbackLock());
        selected = 24 + p.groups++;
        p.mix[selected] = Strip{};
      }
      first = jmax(0, count() - visible());
      pull();
    };
    mode.onClick = [this] {
      p.outputs(p.stereoOnly || !multi());
      pull();
    };
    title.setEditable(false, true);
    title.onTextChange = [this] {
      const ScopedLock lock(p.getCallbackLock());
      p.mix[selected].name = title.getText();
    };
    addAndMakeVisible(title);
    addAndMakeVisible(route);
    route.onChange = [this] {
      int n = route.getSelectedId();
      if (!n)
        return;
      const ScopedLock lock(p.getCallbackLock());
      auto &ch = p.mix[selected];
      ch.group = n >= 100 ? n - 100 + 24 : -1;
      ch.bus = n >= 100 ? 0 : n - 1;
      p.stereoOnly = false;
    };
    for (int i = 0; i < 6; i++) {
      auto &s = params04[i];
      addAndMakeVisible(s);
      s.setTextBoxStyle(Slider::TextBoxRight, false, 49, 17);
      s.setRange(i < 2 ? -12. : 0., i < 2 ? 12. : 100., .1);
      s.setDoubleClickReturnValue(true, i == 5 ? 100. : 0.);
      s.onValueChange = [this, i] {
        const ScopedLock lock(p.getCallbackLock());
        auto &ch = p.mix[selected];
        auto val = float(params04[i].getValue());
        if (i < 4)
          ch.p[keys[i]] = i < 2 ? val : val * .01f;
        else if (i == 4)
          ch.start = jmin(ch.end - .001f, val * .01f);
        else
          ch.end = jmax(ch.start + .001f, val * .01f);
      };
    }
    pull();
    startTimerHz(20);
  }
  bool multi() const {
    for (auto &ch : p.mix)
      if (ch.bus)
        return true;
    return false;
  }
  String name(int i) const { return p.mix[i].name.isEmpty() ? (i<20?view.drums[i]:piece(i)) : p.mix[i].name; }
  void pull() {
    selected = jmin(count() - 1, selected);
    first = jlimit(0, jmax(0, count() - visible()), first);
    auto &ch = p.mix[selected];
    title.setText(name(selected), dontSendNotification);
    route.clear(dontSendNotification);
    for (int i = 0; i < 13; i++)
      route.addItem(String(i) + "  " + returns04[i], i + 1);
    if (selected < 22 || selected == 23)
      for (int i = 0; i < p.groups; i++)
        route.addItem(name(24 + i), 100 + i);
    route.setSelectedId(ch.group >= 24 ? 100 + ch.group - 24 : ch.bus + 1, dontSendNotification);
    route.setEnabled(selected != 22);
    for (int i = 0; i < 6; i++) {
      auto &s = params04[i];
      s.setEnabled(i < 2 || (i < 4 ? selected < 20 : selected < 20 || selected == 23));
      s.setValue(i < 4 ? ch.p[keys[i]] * (i < 2 ? 1 : 100) : 100 * (i == 4 ? ch.start : ch.end),
                 dontSendNotification);
    }
    repaint();
  }
  void timerCallback() override {
    keys05.setToggleState(p.keyboard, dontSendNotification);
    rec05.setToggleState(view.recordingKeys, dontSendNotification);
    if (selected >= count() || lastKit != p.kit || lastGroups != p.groups) {
      lastKit = p.kit;
      lastGroups = p.groups;
      pull();
    }
    mode.setButtonText(p.stereoOnly || !multi() ? "Stereo" : "Multi out");
    repaint();
  }
  void resized() override {
    int x = 0;
    for (auto *b : {&fold, &compact, &left, &right, &plus, &mode}) {
      int w = b == &left || b == &right ? 31 : 91;
      b->setBounds(x, 1, w - 2, 23);
      x += w;
    }
    keys05.setBounds(430, 1, 54, 23);
    rec05.setBounds(487, 1, 46, 23);
    velocity05.setBounds(536, 1, 98, 23);
    int a = getWidth() - 199;
    title.setBounds(a, 26, 192, 20);
    route.setBounds(a, 46, 192, 21);
    for (int i = 0; i < 6; i++)
      params04[i].setBounds(a + 47, 69 + i * (getHeight() - 69) / 6, 145, (getHeight() - 69) / 6);
    first = jmin(first, jmax(0, count() - visible()));
  }
  void paint(Graphics &g) override {
    g.fillAll(dark);
    g.setFont(view.skin.face(13));
    g.setColour(grey);
    if (getWidth() > 730)
      g.drawText(p.keyboard ? "Keys   /   " + view.padNames[view.selectedPad] + "   " +
                                  view.drums[p.pads[view.selectedPad]]
                            : "Settings   /   Pad mapping",
                 645, 0, getWidth() - 660, 24, Justification::centredLeft);
    if (folded)
      return;
    int bottom = getHeight() - 29;
    for (int j = 0; j < visible() && j + first < count(); j++) {
      int i = channel(j), x = j * width;
      auto &ch = p.mix[i];
      auto color = i == 22 ? view.red : Colour::fromHSV(.06f + .1f * float((i / 3) % 9), .5f, .88f, 1.f);
      auto base=i==selected?panel.interpolatedWith(view.red,.28f):panel;
      ColourGradient strip(base.brighter(.18f),float(x),26,base.darker(.7f),float(x+width),26,false);
      strip.addColour(.08,base);strip.addColour(.78,base.darker(.18f));
      g.setGradientFill(strip);
      g.fillRect(x, 26, width - 2, getHeight() - 26);
      g.setColour(color);
      g.fillRect(x, 26, width - 2, 3);
      auto txt = [&](String t, int y, int dx, int w, Colour c) {
        g.setColour(c);
        g.drawFittedText(t, x + dx, y, w, 17, Justification::centred, 1);
      };
      txt(name(i), 30, 1, width - 4, snow);
      g.setColour(grey);
      g.fillRect(x + 8, 54, width - 18, 1);
      g.setColour(color);
      g.fillEllipse(float(x + width / 2 - 4 + ch.p[Pan] * (width - 20) * .5), 50.f, 8.f, 8.f);
      int h = bottom - 83, cy = 63 + int((12 - ch.p[Gain]) * h / 72);
      g.setColour(dark);
      g.fillRect(x + width / 2 - 7, 63, 5, h);
      g.fillRect(x + width - 18, 63, 6, h);
      float level = Decibels::gainToDecibels(p.meters[i].load(), -60.f);
      int bars = int(jlimit(0.f, 1.f, (level + 60) / 60) * h);
      for(int db:{12,0,-12,-24,-36,-48,-60}){
        int y=63+(12-db)*h/72;
        g.setColour(db?grey.withAlpha(.55f):snow);
        g.drawHorizontalLine(y,float(x+width/2-15),float(x+width/2-9));
      }
      ColourGradient led(Colours::red,float(x),63,Colours::aquamarine,float(x),float(63+h),false);
      led.addColour(.08,Colours::orange);led.addColour(.23,Colours::aquamarine);g.setGradientFill(led);
      g.fillRect(x + width - 18, 63 + h - bars, 6, bars);
      g.setColour(Colours::black.withAlpha(.68f));g.fillRoundedRectangle(float(x+width/2-16),float(cy-5),23,14,3);
      ColourGradient cap(Colours::white,float(x),float(cy-6),Colours::darkgrey,float(x),float(cy+6),false);
      cap.addColour(.2,grey);cap.addColour(.5,dark);cap.addColour(.8,snow);g.setGradientFill(cap);
      g.fillRoundedRectangle(float(x + width / 2 - 15), float(cy - 6), 21, 12, 2);
      g.setColour(view.red);
      g.drawHorizontalLine(cy, float(x + width / 2 - 15), float(x + width / 2 + 6));
      g.setColour(dark);g.fillRoundedRectangle(float(x+5),float(bottom-18),float(width-10),17,3);
      txt(String(ch.p[Gain], 1), bottom - 18, 0, width - 2, snow);
      txt("M", bottom + 4, 0, width / 2, ch.mute ? Colours::orange : grey);
      txt("S", bottom + 4, width / 2, width / 2, ch.solo ? Colours::yellow : grey);
    }
    g.setColour(snow);
    for (int i = 0; i < 6; i++)
      g.drawText(StringArray{"Low", "Air", "OH %", "Rm %", "In %", "End %"}[i], getWidth() - 199,
                 69 + i * (getHeight() - 69) / 6, 46, (getHeight() - 69) / 6,
                 Justification::centredLeft);
  }
  int touch = 0;
  void mouseDown(const MouseEvent &e) override {
    touch = 0;
    int j = e.x / width;
    if (folded || e.y < 26 || j >= visible() || j + first >= count())
      return;
    selected = channel(j);
    pull();
    auto &ch = p.mix[selected];
    if (e.y >= getHeight() - 29) {
      const ScopedLock lock(p.getCallbackLock());
      if (e.x % width < width / 2)
        ch.mute = !ch.mute;
      else
        ch.solo = !ch.solo;
    } else if(e.y>=getHeight()-47){
      auto* dialog=new AlertWindow(name(selected),"Channel level and stereo position",MessageBoxIconType::NoIcon);
      dialog->addTextEditor("gain",String(ch.p[Gain],2),"Gain (dB, -60 to +12)");
      dialog->addTextEditor("pan",String(ch.p[Pan]*100,1),"Pan (-100 left to +100 right)");
      dialog->addButton("Apply",1,KeyPress(KeyPress::returnKey));dialog->addButton("Cancel",0,KeyPress(KeyPress::escapeKey));
      dialog->enterModalState(true,ModalCallbackFunction::create([s=SafePointer<Console>(this),dialog,i=selected](int ok){
        if(!s||!ok||i>=s->count())return;
        auto gain=dialog->getTextEditorContents("gain"),pan=dialog->getTextEditorContents("pan");
        auto valid=[](String v){return v.containsAnyOf("0123456789")&&v.containsOnly("-+.0123456789");};
        if(!valid(gain)||!valid(pan))return;
        const ScopedLock lock(s->p.getCallbackLock());
        s->p.mix[i].p[Gain]=jlimit(-60.f,12.f,gain.getFloatValue());
        s->p.mix[i].p[Pan]=jlimit(-1.f,1.f,pan.getFloatValue()*.01f);s->repaint();
      }),true);
    } else if (e.y >= 47) {
      touch = e.y < 61 ? 1 : 2;
      mouseDrag(e);
    }
  }
  void mouseDrag(const MouseEvent &e) override {
    if (!touch)
      return;
    const ScopedLock lock(p.getCallbackLock());
    auto &ch = p.mix[selected];
    if (touch == 1)
      ch.p[Pan] =
          jlimit(-1.f, 1.f, (e.x - e.getMouseDownX() / width * width - width / 2) * 2.f / (width - 20));
    else
      ch.p[Gain] = jlimit(-60.f, 12.f, 12.f - (e.y - 63) * 72.f / (getHeight() - 112));
  }
  void mouseWheelMove(const MouseEvent &, const MouseWheelDetails &w) override {
    first = jlimit(0, jmax(0, count() - visible()), first + (w.deltaY < 0 ? 1 : -1));
    repaint();
  }
};
