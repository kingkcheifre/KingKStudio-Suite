#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "../../Shared/ThemePalette.h"
#include "HdMenuStyle.h"
namespace Suite {
using namespace juce;
inline StringArray themes() {
  return KksTheme::names();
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
  return id >= 1 && id <= KksTheme::count ? id - 1 : fallback;
}
inline void save(String name, int index) {
  auto f = pref(name);
  f.getParentDirectory().createDirectory();
  f.replaceWithText(String(index + 1));
}
const Colour white(0xfff3f2fa), muted(0xffb8b7c6), base(0xff101015), well(0xff0b0c11), steel(0xff34343f);
struct Style : KksHd::MenuStyle {
  int visualTheme=0;
  Colour shade(Colour c) const {return KksTheme::surface(c,visualTheme);}
  Colour textInk(Colour c) const {return c;}
  void drawButtonText(Graphics& g,TextButton& b,bool hot,bool down) override {
    auto s=b.getButtonText();
    if(b.getComponentID()=="window-caption"){
      auto r=b.getLocalBounds().toFloat().reduced(7,5);float x=r.getCentreX(),y=r.getCentreY();
      g.setColour(b.isMouseOver()?accent:shade(white));Path p;int k=int(b.getProperties()["captionKind"]);
      if(k==0){p.startNewSubPath(x-4,y+2);p.lineTo(x+4,y+2);}
      else if(k==1){g.drawRect(Rectangle<float>(x-4,y-4,8.f,8.f),1.4f);return;}
      else{p.startNewSubPath(x-4,y-4);p.lineTo(x+4,y+4);p.startNewSubPath(x+4,y-4);p.lineTo(x-4,y+4);}
      g.strokePath(p,PathStrokeType(1.5f));return;
    }
    if(!s.endsWith("  >")){LookAndFeel_V4::drawButtonText(g,b,hot,down);return;}
    s=s.dropLastCharacters(3);
    auto r=b.getLocalBounds();g.setColour(b.findColour(b.getToggleState()?TextButton::textColourOnId:TextButton::textColourOffId));
    g.setFont(getTextButtonFont(b,b.getHeight()));
    g.drawFittedText(s,r.withTrimmedRight(17).reduced(3,0),Justification::centred,1,.8f);
    float x=float(r.getRight()-11),y=r.getCentreY()-1.f;
    Path p;p.startNewSubPath(x-4,y-1);p.lineTo(x,y+3);p.lineTo(x+4,y-1);
    g.strokePath(p,PathStrokeType(1.6f,PathStrokeType::curved,PathStrokeType::rounded));
  }
  void drawDocumentWindowTitleBar(DocumentWindow& w,Graphics& g,int width,int height,int titleX,int titleW,const Image*,bool) override {
    auto r=Rectangle<float>(0,0,float(width),float(height));
    finish(g,r,shade(Colour(0xff292b35)),4);
    g.setColour(accent);g.fillRect(0,height-2,width,1);
    g.setFont(font(16,true));g.setColour(shade(white));
    g.drawFittedText(w.getName(),titleX,0,titleW,height,Justification::centredLeft,1,.8f);
  }
  // Opaque hardware finish. No window or screen sampling in plug-ins.
  static void finish(Graphics& g,Rectangle<float> r,Colour body,float radius,bool pushed=false) {
    KksUi::finish(g,r,body,radius,pushed);
  }
  void drawButtonBackground(Graphics& g,Button& b,const Colour& c,bool hot,bool down) override {
    auto r=b.getLocalBounds().toFloat().reduced(1.f);
    bool on=b.getToggleState();
    auto body=c.isTransparent()?shade(steel):(b.isColourSpecified(TextButton::buttonColourId)||b.isColourSpecified(TextButton::buttonOnColourId)?shade(c):c);
    if(hot||down)body=body.interpolatedWith(accent,down?.23f:.115f);
    if(!b.isEnabled())body=body.darker(.65f);
    finish(g,r,body,4.5f,down);
    if(bool(b.getProperties()["crownStage"])){
      g.setColour((hot?accent:Colours::white).withAlpha(down?.08f:.24f));
      g.drawLine(5,2,r.getRight()-4,2,1);
      g.setColour(accent.withAlpha(hot?.85f:.25f));g.drawRoundedRectangle(r.reduced(.5f),4,1);
    }
    if(on||hot||b.hasKeyboardFocus(true)){
      KksUi::outline(g,r,accent.withAlpha(on?.88f:hot?.56f:.75f),4);
    }
  }
  void drawComboBox(Graphics& g,int w,int h,bool down,int,int,int,int,ComboBox& b) override {
    auto r=b.getLocalBounds().toFloat().reduced(1);
    finish(g,r,b.findColour(ComboBox::backgroundColourId),4,down);
    if(b.hasKeyboardFocus(true)||b.isMouseOver(true)){g.setColour(accent);g.drawRoundedRectangle(r,4,1);}
    float mid=w-13.f,cy=h*.5f;
    Path p;p.startNewSubPath(mid-4,cy-2);p.lineTo(mid,cy+2);p.lineTo(mid+4,cy-2);
    g.setColour(shade(b.isEnabled()?white:muted));g.strokePath(p,PathStrokeType(1.5f,PathStrokeType::curved,PathStrokeType::rounded));
  }
  void drawScrollbar(Graphics& g,ScrollBar&,int x,int y,int w,int h,bool vertical,int start,int size,bool hot,bool down) override {
    if(size<=0)return;
    Rectangle<float> r=vertical?Rectangle<float>(x,start,w,size):Rectangle<float>(start,y,size,h);
    g.setColour(shade(well));g.fillRoundedRectangle(Rectangle<float>(x,y,w,h).reduced(1),4);
    finish(g,r.reduced(1.5f),hot||down?accent.darker(.35f):shade(Colour(0xff70737f)),5,down);
  }

  void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,Slider::SliderStyle style,Slider& slider) override {
    if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,lo,hi,style,slider);return;}
    bool console=bool(slider.getProperties()["consoleStrip"]);
    float cx=x+w*.5f,span=console?jmin(32.f,w*.46f):jmin(14.f,w*.45f),cap=jmin(console?19.f:15.f,h*.18f);
    float track=console?9.f:6.f;
    g.setColour(shade(well));g.fillRoundedRectangle(cx-track/2,y,track,h,track/2);
    g.setColour(accent.darker(.6f));g.fillRect(cx-1,pos,console?3.f:2.f,jmax(0.f,y+h-pos));
    auto r=Rectangle<float>(cx-span,pos-cap,span*2,cap*2);
    finish(g,r,shade(steel).interpolatedWith(Colours::white,.22f),3);
    g.setColour(accent);g.fillRoundedRectangle(cx-span+2,pos-.8f,span*2-4,1.6f,.8f);
  }

  Typeface::Ptr main = Typeface::createSystemTypefaceFor(BinaryData::RussoOne_ttf,
                                                         BinaryData::RussoOne_ttfSize),
                text = Typeface::createSystemTypefaceFor(BinaryData::ChakraPetch_ttf,
                                                         BinaryData::ChakraPetch_ttfSize);
  Colour accent{0xffb78aff};
  Font font(float n, bool title = false) { return Font(FontOptions(title ? main : text).withHeight(n)); }
  void theme(int i, Colour overrideAccent = {}) {
    visualTheme=i;
    accent = overrideAccent.isTransparent() ? KksTheme::accent(i) : overrideAccent;
    setColour(Slider::trackColourId, accent);
    setColour(Slider::rotarySliderFillColourId, accent);
    setColour(Slider::thumbColourId, shade(white));
    setColour(TextEditor::focusedOutlineColourId, accent);
    setColour(TooltipWindow::backgroundColourId, shade(well));
    setColour(TooltipWindow::textColourId, shade(white));
    setColour(TooltipWindow::outlineColourId, accent);
    setColour(TextButton::buttonColourId, shade(steel));
    setColour(TextButton::textColourOffId, shade(white));
    setColour(TextButton::textColourOnId, white);
    setColour(ComboBox::textColourId, shade(white));
    setColour(Label::textColourId, shade(white));
    setColour(PopupMenu::textColourId, shade(white));
    setColour(TextButton::buttonOnColourId, accent.darker(.72f));
    setColour(ComboBox::outlineColourId, shade(Colour(0xff484853)));
    setColour(ComboBox::backgroundColourId, shade(Colour(0xff22222b)));
    setColour(KksHd::menuBodyId, shade(Colour(0xff242630)));
    setColour(PopupMenu::backgroundColourId,Colours::transparentBlack);
    setColour(PopupMenu::highlightedBackgroundColourId, accent.darker(.7f));
    setColour(Slider::textBoxOutlineColourId, shade(Colour(0xff41414f)));
    setColour(Slider::textBoxBackgroundColourId, shade(well));
    setColour(Slider::textBoxTextColourId, shade(white));
  }
  Font getTextButtonFont(TextButton &b, int) override { return bool(b.getProperties()["crownStage"])?font(14.f).withExtraKerningFactor(.025f):font(15); }
  Font getComboBoxFont(ComboBox &) override { return font(16); }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Slider& slider) override {
    Graphics::ScopedSaveState saved(g);
    if(bool(slider.getProperties()["stripKnob"])){
      auto a=slider.localPointToGlobal(Point<float>(0,0)),b=slider.localPointToGlobal(Point<float>(100,100));
      float ratio=jlimit(.25f,1.f,(b.y-a.y)/jmax(.1f,b.x-a.x));
      g.addTransform(AffineTransform::scale(ratio,1.f,x+w*.5f,y+h*.5f));
    }
    KksUi::knob(g,x,y,w,h,v,start,end,shade(well),accent);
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
// Used only by the Royal and Crown effect editors, independently of host chrome.
struct FxStyle : Style {
  int identity;
  explicit FxStyle(int id):identity(id){}
  Colour identityColour() const {
    // Variations of the established violet, blue, crimson and emerald palettes.
    static constexpr uint32 palette[]={0xffb78aff,0xffef86ac,0xff62dcba,0xff6dcaff,
      0xffba8aff,0xff64d6c6,0xff79aaff,0xffdc86cc,0xff6dcaff,
      0xffa492ef,0xff62c6a5,0xff829fff};
    return Colour(palette[jlimit(0,11,identity)]);
  }
  void theme(int dawTheme) {
    Style::theme(dawTheme);
    Style::theme(dawTheme);
    setColour(ComboBox::backgroundColourId,panelBody());
    setColour(TextButton::buttonColourId,panelBody());
  }
  void originalTheme() {
    Style::theme(0,identityColour());
    setColour(ComboBox::backgroundColourId,panelBody());
    setColour(TextButton::buttonColourId,panelBody());
  }
  Colour tint() const {
    return Colour::fromHSV(accent.getHue(),.52f,.36f,1.f);
  }
  Colour panelBody() const {
    return visualTheme>=6?shade(Colour(0xff34343f)):Colour(0xff25272f).interpolatedWith(tint(),.32f);
  }
  void fillUnder(Graphics& g,const Path& line,float baseline,Rectangle<float> plot,float opacity=.30f) const {
    if(line.isEmpty()||plot.isEmpty())return;
    Graphics::ScopedSaveState state(g);g.reduceClipRegion(plot.toNearestInt());
    Path fill(line);auto end=line.getCurrentPosition();
    fill.lineTo(end.x,baseline);fill.lineTo(line.getBounds().getX(),baseline);fill.closeSubPath();
    g.setGradientFill(ColourGradient(accent.withAlpha(opacity),0,plot.getY(),
                                     accent.withAlpha(.025f),0,plot.getBottom(),false));
    g.fillPath(fill);
  }
  void surface(Graphics& g,Rectangle<float> r,float radius=0,bool panel=false) const {
    if(r.isEmpty())return;
    Graphics::ScopedSaveState state(g);
    auto charcoal=shade(panel?Colour(0xff24262e):Colour(0xff181a20));
    if(visualTheme>=6){
      ColourGradient gradient(charcoal,r.getX(),r.getY(),shade(Colour(0xff34343f)),r.getRight(),r.getBottom(),false);
      g.setGradientFill(gradient);g.fillRoundedRectangle(r,radius);return;
    }
    auto deep=charcoal.interpolatedWith(tint(),panel?.43f:.48f).darker(.10f);
    ColourGradient gradient(charcoal,r.getX(),r.getY(),deep,r.getRight(),r.getBottom(),false);
    gradient.addColour(.48,charcoal.interpolatedWith(tint(),.20f));
    g.setGradientFill(gradient);g.fillRoundedRectangle(r,radius);
  }
  void drawButtonBackground(Graphics& g,Button& b,const Colour& c,bool hot,bool down) override {
    Style::drawButtonBackground(g,b,c,hot,down);
    Graphics::ScopedSaveState state(g);auto r=b.getLocalBounds().toFloat().reduced(2);
    if(r.isEmpty())return;
    g.setGradientFill(ColourGradient(tint().withAlpha(.10f),r.getX(),r.getY(),
                                    tint().withAlpha(.22f),r.getRight(),r.getBottom(),false));
    g.fillRoundedRectangle(r,3);
  }
};
inline void applyFxTheme(FxStyle& style,const String& name) {
  auto file=pref(name);
  if(KksTheme::mode(file)==KksTheme::Mode::original)style.originalTheme();
  else style.theme(KksTheme::resolve(file,read("KingKStudio DAW",0),0));
}
} // namespace Suite
#include "CrownFace.h"
