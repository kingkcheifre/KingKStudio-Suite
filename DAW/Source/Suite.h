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
      .getChildFile("KingKStudio Crown 2").getChildFile(name)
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
  // Opaque hardware finish. No window or screen sampling in plug-ins.
  static void finish(Graphics& g, Rectangle<float> r, Colour body, float radius, bool pushed=false) {
    if(r.getWidth()<3||r.getHeight()<3)return;
    Graphics::ScopedSaveState save(g);
    float x=r.getX(), y=r.getY(), h=r.getHeight();
    radius=jmin(radius,h*.42f,r.getWidth()*.42f);
    g.setColour(Colour(0xff0a0b10));g.fillRoundedRectangle(r.translated(0,.8f),radius);
    auto light=body.interpolatedWith(Colours::white,pushed?.07f:.15f);
    ColourGradient grad(pushed?body.darker(.6f):light,x,y,body.darker(pushed?.08f:.42f),x,y+h,false);
    grad.addColour(.12,pushed?body.darker(.3f):body.brighter(.14f));
    grad.addColour(.50,body);grad.addColour(.53,body.darker(.09f));
    grad.addColour(.96,body.darker(.32f));
    g.setGradientFill(grad);g.fillRoundedRectangle(r,radius);
    g.setGradientFill(ColourGradient(Colour(0x5cffffff),x,y,Colour(0x20101319),x,y+h,false));
    g.drawRoundedRectangle(r.reduced(.45f),radius,.9f);
  }
  void drawButtonBackground(Graphics& g,Button& b,const Colour& c,bool hot,bool down) override {
    auto r=b.getLocalBounds().toFloat().reduced(1.f);
    bool on=b.getToggleState();
    auto body=c.isTransparent()?steel:c;
    if(hot||down)body=body.interpolatedWith(accent,down?.23f:.115f);
    if(!b.isEnabled())body=body.darker(.65f);
    finish(g,r,body,4.5f,down);
    if(bool(b.getProperties()["crownStage"])){
      g.setColour((hot?accent:Colours::white).withAlpha(down?.08f:.24f));
      g.drawLine(5,2,r.getRight()-4,2,1);
      g.setColour(accent.withAlpha(hot?.85f:.25f));g.drawRoundedRectangle(r.reduced(.5f),4,1);
    }
    if(on||hot||b.hasKeyboardFocus(true)){
      g.setColour(accent.withAlpha(on?.88f:hot?.56f:.75f));
      g.drawRoundedRectangle(r.reduced(.5f),4,1.f);
    }
  }
  void drawComboBox(Graphics& g,int w,int h,bool down,int,int,int,int,ComboBox& b) override {
    auto r=b.getLocalBounds().toFloat().reduced(1);
    finish(g,r,b.findColour(ComboBox::backgroundColourId),4,down);
    if(b.hasKeyboardFocus(true)||b.isMouseOver(true)){g.setColour(accent);g.drawRoundedRectangle(r,4,1);}
    float mid=w-13.f,cy=h*.5f;
    Path p;p.startNewSubPath(mid-4,cy-2);p.lineTo(mid,cy+2);p.lineTo(mid+4,cy-2);
    g.setColour(b.isEnabled()?white:muted);g.strokePath(p,PathStrokeType(1.5f,PathStrokeType::curved,PathStrokeType::rounded));
  }
  void drawScrollbar(Graphics& g,ScrollBar&,int x,int y,int w,int h,bool vertical,int start,int size,bool hot,bool down) override {
    if(size<=0)return;
    Rectangle<float> r=vertical?Rectangle<float>(x,start,w,size):Rectangle<float>(start,y,size,h);
    g.setColour(well);g.fillRoundedRectangle(Rectangle<float>(x,y,w,h).reduced(1),4);
    finish(g,r.reduced(1.5f),hot||down?accent.darker(.35f):Colour(0xff70737f),5,down);
  }
  void drawPopupMenuBackground(Graphics& g,int w,int h) override {
    g.fillAll(well);finish(g,Rectangle<float>(0,0,w,h).reduced(.6f),Colour(0xff242630),5);
  }
  void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,Slider::SliderStyle style,Slider& slider) override {
    if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,lo,hi,style,slider);return;}
    float cx=x+w*.5f, span=jmin(14.f,w*.45f),cap=jmin(15.f,h*.18f);
    g.setColour(well);g.fillRoundedRectangle(cx-3,y,6,h,3);
    g.setColour(accent.darker(.6f));g.fillRect(cx-1,pos,2.f,jmax(0.f,y+h-pos));
    auto r=Rectangle<float>(cx-span,pos-cap,span*2,cap*2);
    finish(g,r,Colour(0xffa9acb5),3);
    g.setColour(well);g.fillRect(cx-span,pos-2,span*2,4.f);
    g.setColour(accent);g.fillRect(cx-span,pos-.8f,span*2,1.6f);
  }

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
  Font getTextButtonFont(TextButton &b, int) override { return bool(b.getProperties()["crownStage"])?font(14.f).withExtraKerningFactor(.025f):font(15); }
  Font getComboBoxFont(ComboBox &) override { return font(16); }
  void drawRotarySlider(Graphics &g, int x, int y, int w, int h, float v, float start, float end,
                        Slider &slider) override {
    Graphics::ScopedSaveState saved(g);
    if(bool(slider.getProperties()["stripKnob"])){
      auto a=slider.localPointToGlobal(Point<float>(0,0)), b=slider.localPointToGlobal(Point<float>(100,100));
      float ratio=jlimit(.25f,1.f,(b.y-a.y)/jmax(.1f,b.x-a.x));
      g.addTransform(AffineTransform::scale(ratio,1.f,x+w*.5f,y+h*.5f));
    }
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
      g.setColour(Colour(0x23ffffff));
      g.drawEllipse(r.reduced(radius * (.38f + .04f * i)), .5f);
    }
    g.setColour(well);
    if(bool(slider.getProperties()["crownStage"])){
      auto face=r.reduced(radius*.40f);
      g.setGradientFill(ColourGradient(Colour(0x61ffffff),c.x,c.y-radius*.6f,Colour(0x03000000),c.x,c.y+radius*.4f,false));
      g.fillEllipse(face);g.setColour(Colour(0x88ced0d6));g.drawEllipse(face,.75f);
      Path arc;arc.addCentredArc(c.x,c.y,radius*.9f,radius*.9f,0,start,a,true);
      g.setColour(accent);g.strokePath(arc,PathStrokeType(1.4f));
      g.setColour(well);
    }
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
