#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
namespace Suite {
using namespace juce;
inline StringArray themes() {
  return {"Signature Gold", "Arctic Blue", "Crimson", "Amethyst", "Emerald", "Studio Silver"};
}
inline File pref(String name) {
  if (SystemStats::getEnvironmentVariable("KKS_PREVIEW", "") == "1")
    return File::getCurrentWorkingDirectory()
        .getChildFile("preview-settings")
        .getChildFile(name)
        .getChildFile("theme.txt");
  return File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile(name)
      .getChildFile("theme.txt");
}
inline int read(String name, int fallback) {
  auto f = pref(name);
  int id = f.loadFileAsString().getIntValue();
  return id >= 1 && id <= 6 ? id - 1 : fallback;
}
inline void save(String name, int index) {
  auto f = pref(name);
  f.getParentDirectory().createDirectory();
  f.replaceWithText(String(index + 1));
}
const Colour white(0xfff3f2fa), muted(0xffb8b7c6), base(0xff101015), well(0xff0b0c11), steel(0xff34343f);
struct Style : LookAndFeel_V4 {
  Typeface::Ptr main = Typeface::createSystemTypefaceFor(BinaryData::RussoOne_ttf,
                                                         BinaryData::RussoOne_ttfSize),
                text = Typeface::createSystemTypefaceFor(BinaryData::ChakraPetch_ttf,
                                                         BinaryData::ChakraPetch_ttfSize);
  Colour accent{0xffb78aff};
  Font font(float n, bool title = false) { return Font(FontOptions(title ? main : text).withHeight(n)); }
  void theme(int i) {
    const uint32 hues[] = {0xffe8be78, 0xff6dcaff, 0xffff637d, 0xffba8aff, 0xff62dcba, 0xffc6d2ea};
    accent = Colour(hues[i]);
    setColour(Slider::trackColourId, accent);
    setColour(Slider::rotarySliderFillColourId, accent);
    setColour(Slider::thumbColourId, white);
    setColour(TextEditor::focusedOutlineColourId, accent);
    setColour(TooltipWindow::backgroundColourId, well);
    setColour(TooltipWindow::textColourId, white);
    setColour(TooltipWindow::outlineColourId, accent);
    setColour(TextButton::buttonColourId, steel);
    setColour(TextButton::buttonOnColourId, accent.darker(.72f));
    setColour(ComboBox::outlineColourId, Colour(0xff484853));
    setColour(ComboBox::backgroundColourId, Colour(0xff22222b));
    setColour(PopupMenu::backgroundColourId, Colour(0xff202029));
    setColour(PopupMenu::highlightedBackgroundColourId, accent.darker(.7f));
    setColour(Slider::textBoxOutlineColourId, Colour(0xff41414f));
    setColour(Slider::textBoxBackgroundColourId, well);
    setColour(Slider::textBoxTextColourId, white);
  }
  Font getTextButtonFont(TextButton &, int) override { return font(15); }
  Font getComboBoxFont(ComboBox &) override { return font(16); }
  void drawRotarySlider(Graphics &g, int x, int y, int w, int h, float v, float start, float end,
                        Slider &) override {
    float a = start + (end - start) * v;
    float radius = jmin(49.f, jmin(w, h) * .48f);
    Point<float> c(x + w * .5f, y + h * .5f);
    auto r = Rectangle<float>(2 * radius, 2 * radius).withCentre(c);
    g.setColour(Colour(0xff08080a));
    g.fillEllipse(r.translated(2, 4));
    g.setColour(well);
    g.fillEllipse(r);
    auto mark = [&](float angle, float a1, float b, float sw) {
      g.drawLine(
          {c.getPointOnCircumference(a1 * radius, angle), c.getPointOnCircumference(b * radius, angle)},
          sw);
    };
    for (int j = 0; j <= 40; j++) {
      g.setColour(j <= 40 * v ? accent : Colour(0xff656574));
      mark(start + (end - start) * j / 40, j % 5 ? .91f : .86f, .98f, j % 5 ? 1.f : 1.7f);
    }
    auto disk = [&](float size, Colour light, Colour dark) {
      ColourGradient grad(light, r.getX(), r.getY(), dark, r.getRight(), r.getBottom(), false);
      grad.addColour(.38, light.interpolatedWith(dark, .25f));
      grad.addColour(.55, light.interpolatedWith(dark, .71f));
      grad.addColour(.86, light.interpolatedWith(dark, .5f));
      g.setGradientFill(grad);
      g.fillEllipse(r.reduced(radius * (1 - size)));
    };
    disk(.81f, Colour(0xffd5d6de), Colour(0xff16161c));
    disk(.76f, Colour(0xff404049), Colour(0xff08090e));
    disk(.62f, Colour(0xff9fa0ae), Colour(0xff181921));
    for (int j = 0; j < 55; j++) {
      g.setColour(Colour(0xff18181e));
      mark(j * .11424f, .66f, .735f, 1.1f);
    }
    for (int i = 1; i < 12; i++) {
      g.setColour(Colour(0x18ffffff));
      g.drawEllipse(r.reduced(radius * (.38f + .04f * i)), .5f);
    }
    g.setColour(well);
    mark(a, .2f, .79f, 5);
    g.setColour(accent.brighter(.3f));
    mark(a, .22f, .76f, 3);
  }

  Font getPopupMenuFont() override { return font(16); }
  Label *createSliderTextBox(Slider &s) override {
    auto *l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(font(15));
    return l;
  }
  void brand(Graphics &g, String product, String subtitle) {
    g.setFont(font(29, true));
    g.setColour(white);
    g.drawText("KINGK", 20, 7, 99, 34, Justification::centredLeft, false);
    g.setColour(accent);
    g.drawText(product, 119, 7, 118, 34, Justification::centredLeft, false);
    g.setFont(font(12).withExtraKerningFactor(.11f));
    g.setColour(muted);
    g.drawFittedText(subtitle.toUpperCase(), 21, 39, 203, 17, Justification::centredLeft, 1);
  }
  void footer(Graphics &g, String code, int y) {
    g.setFont(font(13));
    g.setColour(muted);
    g.drawText("KINGKSTUDIO    /    " + code, 20, y, 204, 21, Justification::centredLeft, false);
  }
};
} // namespace Suite
