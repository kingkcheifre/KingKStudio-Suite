#pragma once
#include <BinaryData.h>
#include "../../Shared/HostedTextFocus.h"
#include "../../Shared/ThemePalette.h"
namespace Suite {
using namespace juce;
inline StringArray themes(){return KksTheme::names();}
inline File pref(String name){
 if(SystemStats::getEnvironmentVariable("KKS_PREVIEW","")=="1")return File::getCurrentWorkingDirectory().getChildFile("preview-settings").getChildFile(name).getChildFile("theme.txt");
 if(name=="KingKStudio DAW")return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("KingKStudio Crown 2").getChildFile(name).getChildFile("theme.txt");
 return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile(name).getChildFile("theme.txt");
}
inline int read(String name,int fallback){
 auto f=pref(name);int id=f.loadFileAsString().getIntValue();
 return id>=1&&id<=KksTheme::count?id-1:fallback;
}
inline void save(String name,int index){
 auto f=pref(name);f.getParentDirectory().createDirectory();f.replaceWithText(String(index+1));
}
const Colour white(0xfff3f2fa),muted(0xffb8b7c6),base(0xff101015),well(0xff0b0c11),steel(0xff34343f);

// JUCE scales the complete control tree, keeping pointer hit tests in design coordinates.
inline void initialSize(AudioProcessorEditor& e,int w,int h,String product) {
  auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay();
  double fit=display?jmin(.87,display->userArea.getWidth()*.76/w,(display->userArea.getHeight()-50)*.76/h):.82;
  // Keep the 1200 x 760 design coordinates and scale the complete surface.
  // Both guitar and bass open 25% larger on displays with room for it.
  double scale=jlimit(.24,1.,fit)*1.25;
  if(display)scale=jmin(scale,display->userArea.getWidth()*.98/w,
                        (display->userArea.getHeight()-55)*.98/h);
  if(juce::JUCEApplicationBase::isStandaloneApp()){
    double remembered=pref(product).getSiblingFile("editor-scale-rc1.txt").loadFileAsString().getDoubleValue();
    if(remembered>=.24&&remembered<=2.)scale=display?jmin(remembered,display->userArea.getWidth()*.98/w,(display->userArea.getHeight()-55)*.98/h):remembered;
  }
  e.setResizable(true,false);e.setResizeLimits(w/5,h/5,w*2,h*2);
  e.getConstrainer()->setFixedAspectRatio(double(w)/h);
  e.setSize(roundToInt(w*scale),roundToInt(h*scale));
}
inline void storeSize(const Component& c,int w,String product){
  if(JUCEApplicationBase::isStandaloneApp()&&c.getWidth()>0){
    auto f=pref(product).getSiblingFile("editor-scale-rc1.txt");
    f.getParentDirectory().createDirectory();f.replaceWithText(String(double(c.getWidth())/w,6));
  }
}
template<class Surface,int W,int H> struct InstrumentFrame final:AudioProcessorEditor {
  Surface surface;
  KksHostedText::Tracker textFocus{*this};
  String name;
  template<class P> InstrumentFrame(P& p,String n):AudioProcessorEditor(p),surface(p),name(n){
    setOpaque(true);addAndMakeVisible(surface);surface.setSize(W,H);
    initialSize(*this,W,H,name);
  }
  void paint(Graphics& g) override {g.fillAll(base);}
  void resized() override {
    float k=jmin(getWidth()/float(W),getHeight()/float(H));
    if(k>0)surface.setTransform(AffineTransform::scale(k).translated((getWidth()-k*W)*.5f,(getHeight()-k*H)*.5f));
  }
  ~InstrumentFrame() override {storeSize(*this,W,name);}
};
struct Style:LookAndFeel_V4 {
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
    g.setColour(shade(b.isEnabled()?white:muted));g.strokePath(p,PathStrokeType(1.5f,PathStrokeType::curved,PathStrokeType::rounded));
  }
  void drawScrollbar(Graphics& g,ScrollBar&,int x,int y,int w,int h,bool vertical,int start,int size,bool hot,bool down) override {
    if(size<=0)return;
    Rectangle<float> r=vertical?Rectangle<float>(x,start,w,size):Rectangle<float>(start,y,size,h);
    g.setColour(shade(well));g.fillRoundedRectangle(Rectangle<float>(x,y,w,h).reduced(1),4);
    finish(g,r.reduced(1.5f),hot||down?accent.darker(.35f):Colour(0xff70737f),5,down);
  }
  void drawPopupMenuBackground(Graphics& g,int w,int h) override {
    g.fillAll(shade(well));finish(g,Rectangle<float>(0,0,w,h).reduced(.6f),shade(Colour(0xff242630)),5);
  }
  void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,Slider::SliderStyle style,Slider& slider) override {
    if(style!=Slider::LinearVertical){LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,lo,hi,style,slider);return;}
    float cx=x+w*.5f, span=jmin(14.f,w*.45f),cap=jmin(15.f,h*.18f);
    g.setColour(shade(well));g.fillRoundedRectangle(cx-3,y,6,h,3);
    g.setColour(accent.darker(.6f));g.fillRect(cx-1,pos,2.f,jmax(0.f,y+h-pos));
    auto r=Rectangle<float>(cx-span,pos-cap,span*2,cap*2);
    finish(g,r,Colour(0xffa9acb5),3);
    g.setColour(shade(well));g.fillRect(cx-span,pos-2,span*2,4.f);
    g.setColour(accent);g.fillRect(cx-span,pos-.8f,span*2,1.6f);
  }

 Typeface::Ptr main=Typeface::createSystemTypefaceFor(BinaryData::RussoOne_ttf,BinaryData::RussoOne_ttfSize),
 text=Typeface::createSystemTypefaceFor(BinaryData::ChakraPetch_ttf,BinaryData::ChakraPetch_ttfSize);
 int visualTheme=0;
 Colour shade(Colour c)const{return KksTheme::surface(c,visualTheme);}
 Colour accent{0xffb78aff};
 Font font(float n,bool title=false){return Font(FontOptions(title?main:text).withHeight(n));}
 void theme(int i){
  visualTheme=i;KksTheme::setWorkspace(i);
  accent=KksTheme::accent(i);
  setColour(Slider::trackColourId,accent);setColour(Slider::rotarySliderFillColourId,accent);
  setColour(Slider::thumbColourId,shade(white));setColour(TextEditor::focusedOutlineColourId,accent);
  setColour(TooltipWindow::backgroundColourId,shade(well));setColour(TooltipWindow::textColourId,shade(white));setColour(TooltipWindow::outlineColourId,accent);
  setColour(TextButton::buttonColourId,shade(steel));setColour(TextButton::buttonOnColourId,accent.darker(.72f));
  setColour(ComboBox::outlineColourId,shade(Colour(0xff484853)));setColour(ComboBox::backgroundColourId,shade(Colour(0xff22222b)));
  setColour(PopupMenu::backgroundColourId,shade(Colour(0xff202029)));setColour(PopupMenu::highlightedBackgroundColourId,accent.darker(.7f));
  setColour(Slider::textBoxOutlineColourId,shade(Colour(0xff41414f)));setColour(Slider::textBoxBackgroundColourId,shade(well));
  setColour(Slider::textBoxTextColourId,shade(white));
  setColour(TextButton::textColourOffId,shade(white));setColour(TextButton::textColourOnId,white);
  setColour(ComboBox::textColourId,shade(white));setColour(Label::textColourId,shade(white));setColour(PopupMenu::textColourId,shade(white));
 }
 Font getTextButtonFont(TextButton&,int)override{return font(15);}
 Font getComboBoxFont(ComboBox&)override{return font(16);}
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Slider& slider) override {
    KksUi::knob(g,x,y,w,h,v,start,end,shade(well),accent);
  }

 Font getPopupMenuFont()override{return font(16);}
 Label* createSliderTextBox(Slider& s)override{auto* l=LookAndFeel_V4::createSliderTextBox(s);l->setFont(font(15));return l;}
 void brand(Graphics& g,String product,String subtitle){
  auto crown=ImageCache::getFromMemory(BinaryData::Crown_png,BinaryData::Crown_pngSize);
  g.drawImageWithin(crown,16,12,37,37,RectanglePlacement::centred);
  g.setFont(font(23,true));g.setColour(shade(white));g.drawText("KINGK",57,7,79,32,Justification::centredLeft,false);
  g.setColour(accent);g.drawText(product,136,7,101,32,Justification::centredLeft,false);
  g.setFont(font(12).withExtraKerningFactor(.11f));g.setColour(shade(muted));
  g.drawFittedText(subtitle.toUpperCase(),58,37,170,17,Justification::centredLeft,1);
 }
 void footer(Graphics& g,String code,int y){
  g.setFont(font(13));g.setColour(shade(muted));
  g.drawText("KINGKSTUDIO    /    "+code,20,y,204,21,Justification::centredLeft,false);
 }
};
}
