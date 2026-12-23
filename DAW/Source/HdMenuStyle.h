#pragma once
namespace KksHd {
using namespace juce;
constexpr int menuBodyId=0x3f7001;
struct MenuStyle : LookAndFeel_V4 {
  bool followWorkspace=false;
  MenuStyle(){
    setColour(menuBodyId,Colour(0xff242630));
    setColour(PopupMenu::backgroundColourId,Colours::transparentBlack);
    setColour(PopupMenu::textColourId,Colour(0xfff3f2fa));
    setColour(PopupMenu::highlightedTextColourId,Colours::white);
    setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff634c88));
  }
  void drawPopupMenuBackground(Graphics& g,int w,int h) override{
    auto r=Rectangle<float>(0,0,float(w),float(h)).reduced(.7f);
    auto body=findColour(menuBodyId);
    g.setColour(Colours::black.withAlpha(.24f));g.fillRoundedRectangle(r.translated(0,.6f),7);
    g.setGradientFill(ColourGradient(body.brighter(.12f),0,0,body.darker(.08f),0,float(h),false));
    g.fillRoundedRectangle(r.reduced(.5f),7);
    g.setColour(Colours::white.withAlpha(.20f));g.drawRoundedRectangle(r.reduced(.5f),7,1);
  }
  void drawPopupMenuItem(Graphics& g,const Rectangle<int>& area,bool sep,bool active,bool hot,bool tick,
                         bool sub,const String& text,const String& shortcut,const Drawable* icon,const Colour* ink) override{
    if(hot&&active&&!sep){
      Graphics::ScopedSaveState saved(g);
      Path clip;clip.addRoundedRectangle(area.toFloat().reduced(1),5);
      g.reduceClipRegion(clip);
      LookAndFeel_V4::drawPopupMenuItem(g,area,sep,active,hot,tick,sub,text,shortcut,icon,ink);
    }else LookAndFeel_V4::drawPopupMenuItem(g,area,sep,active,hot,tick,sub,text,shortcut,icon,ink);
  }
  void preparePopupMenuWindow(Component& c) override{
    if(followWorkspace){
      setColour(menuBodyId,KksTheme::workspace(Colour(0xff242630)));
      setColour(PopupMenu::highlightedBackgroundColourId,KksTheme::accent(KksTheme::workspaceIndex()).darker(.7f));
    }
    c.getProperties().set("kksHdMenu",true);
    c.setAlpha(.9f);
    Component::SafePointer<Component> safe(&c);
    MessageManager::callAsync([safe]{if(auto* p=safe.getComponent())if(p->isVisible())
      Desktop::getInstance().getAnimator().animateComponent(p,p->getBounds(),1.f,75,false,1,1);});
  }
};
}
