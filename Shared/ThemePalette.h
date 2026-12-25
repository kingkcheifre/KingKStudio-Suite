#pragma once
#include "ModernControls.h"

// Shared by the DAW and native instruments. All changes here are UI-only.
namespace KksTheme {
using namespace juce;
inline StringArray names() {
  return {"Signature Gold", "Arctic Blue", "Crimson", "Amethyst", "Emerald", "Studio Silver",
          "REAPER Inspired", "Logic Inspired", "Reason Inspired", "Pro Tools Inspired", "Cubase Inspired", "Ableton Inspired", "FL Studio Inspired", "GarageBand Inspired"};
}
inline constexpr int count = 14;
struct Palette {
  uint32 base, panel, raised, accent, frame, arrangement, strip, header;
};
inline Palette palette(int i) {
  static constexpr Palette values[] = {
    {0xff100f12, 0xff29262a, 0xff554942, 0xffe8be78, 0xff292529, 0xff121116, 0xff392f27, 0xff5c4b38}, // Gold
    {0xff081522, 0xff183449, 0xff395671, 0xff6dcaff, 0xff254963, 0xff102438, 0xff20384a, 0xff325978}, // Arctic
    {0xff190e14, 0xff32212a, 0xff623541, 0xffff637d, 0xff421825, 0xff1e1118, 0xff30252a, 0xff6e3040}, // Crimson
    {0xff130e20, 0xff30253e, 0xff5f497a, 0xffba8aff, 0xff3c2d54, 0xff191326, 0xff312a42, 0xff584271}, // Amethyst
    {0xff081917, 0xff173531, 0xff35584a, 0xff62dcba, 0xff143931, 0xff0c211f, 0xff213731, 0xff30584b}, // Emerald
    {0xff15181f, 0xff333943, 0xff596371, 0xffc6d2ea, 0xff626a77, 0xff1d222b, 0xff414854, 0xff566170}, // Silver
    {0xff101112, 0xff232426, 0xff46484a, 0xff14efa0, 0xff202123, 0xffccd0d6, 0xffa4a8ac, 0xffb1b5b8}, // REAPER
    {0xff141920, 0xff262e38, 0xff495669, 0xff378fff, 0xffb0bbc9, 0xff191e24, 0xff272e38, 0xff343e4d}, // Logic
    {0xff1b1511, 0xff39302a, 0xff685446, 0xfff5aa60, 0xff574033, 0xff261d16, 0xff3e352e, 0xff674735}, // Reason
    {0xff090a0b, 0xff232426, 0xff424548, 0xff00c5eb, 0xff202123, 0xff303136, 0xff25292e, 0xff415665}, // Pro Tools
    {0xff101c29, 0xff273a50, 0xff465c76, 0xff58d4eb, 0xff253955, 0xff142337, 0xff243447, 0xff335572}, // Cubase
    {0xff252525, 0xff424242, 0xff686868, 0xffffda13, 0xff949494, 0xff252525, 0xff595959, 0xffdddddd}, // Ableton
    {0xff19232b, 0xff34434e, 0xff52616a, 0xffe4a45e, 0xff35434b, 0xff1b262d, 0xff30424a, 0xff44585c}, // FL Studio
    {0xff181818, 0xff303032, 0xff505052, 0xffd1d1d2, 0xff676769, 0xff232325, 0xff29292b, 0xff454547}, // GarageBand
  };
  static_assert(sizeof(values)/sizeof(values[0]) == count);
  return values[jlimit(0,count-1,i)];
}
inline Colour accent(int i) { return Colour(palette(i).accent); }
inline Colour inkOn(Colour c) {
  auto linear=[](float x){return x<=.04045f?x/12.92f:std::pow((x+.055f)/1.055f,2.4f);};
  float y=.2126f*linear(c.getFloatRed())+.7152f*linear(c.getFloatGreen())+.0722f*linear(c.getFloatBlue());
  return y>.179f?Colours::black:Colours::white;
}
struct Channel { Colour header, strip, enabled, bypassed, empty; };
inline Channel channel(int theme,int position,Colour assigned={}) {
  static constexpr uint32 spectrum[]={0xffe1e6f0,0xff76cdf4,0xffd7ec42,0xff28ef43,0xffffea28,
                                      0xffffa064,0xfface759,0xff42eee3,0xffdc7fee,0xffffba83};
  auto p=palette(theme);
  bool custom=!assigned.isTransparent(), coloured=custom||theme==11;
  auto key=custom?assigned:theme==11?Colour(position<0?0xffdddddd:spectrum[position%10]):Colour(p.accent);
  auto neutral=Colour(p.base).interpolatedWith(Colour(p.panel),.55f);
  return {coloured?key:Colour(p.header),Colour(p.strip).interpolatedWith(key,coloured?.21f:.035f),
          key,neutral.interpolatedWith(key,.38f),neutral};
}
// UI surface mapping leaves chromatic track, signal, and recording colors alone.
inline Colour surface(Colour c,int i) {
  if(i<0||i>=count)return c;
  int hi=jmax(int(c.getRed()),int(c.getGreen()),int(c.getBlue()));
  int lo=jmin(int(c.getRed()),int(c.getGreen()),int(c.getBlue()));
  if(hi-lo>36)return c;
  auto p=palette(i);
  if(hi>145)return c;
  float v=float(hi)/255.f;
  auto base=Colour(p.base),mid=Colour(p.panel),top=Colour(p.raised);
  auto result=v<.20f?base.interpolatedWith(mid,jlimit(0.f,1.f,(v-.035f)/.165f)):
                       mid.interpolatedWith(top,jlimit(0.f,1.f,(v-.20f)/.37f));
  return result.withAlpha(c.getFloatAlpha());
}
inline Colour playback(int i,Colour fallback){return i==9?Colour(0xff44fa64):i==12||i==13?Colour(0xff79c995):fallback;}
inline Colour note(int i,Colour fallback){return i==12?Colour(0xff91d5a1):i>=0&&i<count?accent(i):fallback;}
inline int& workspaceIndex(){static int index=0;return index;}
inline void setWorkspace(int i){workspaceIndex()=jlimit(0,count-1,i);}
inline Colour workspace(Colour c){return surface(c,workspaceIndex());}
enum class Mode { follow, independent, original };
inline File modeFile(const File& palette) { return palette.getSiblingFile("theme-mode.txt"); }
inline Mode mode(const File& palette) {
  if(!modeFile(palette).existsAsFile()) return palette.existsAsFile()?Mode::independent:Mode::follow;
  auto text=modeFile(palette).loadFileAsString().trim();
  return text=="independent"?Mode::independent:text=="original"?Mode::original:Mode::follow;
}
inline int own(const File& palette,int fallback) {
  int n=palette.loadFileAsString().getIntValue();
  return n>=1&&n<=count?n-1:jlimit(0,count-1,fallback);
}
inline int resolve(const File& palette,int daw,int original) {
  auto m=mode(palette);
  return m==Mode::follow?jlimit(0,count-1,daw):m==Mode::original?original:own(palette,original);
}
inline void menu(ComboBox& box,const File& palette,int original) {
  auto m=mode(palette);
  box.clear(dontSendNotification);
  box.addItem("Follow DAW Theme",1);box.addItem("Independent Theme",2);box.addItem("Original Theme",3);
  box.addSectionHeading("Independent palettes");
  auto list=names();for(int i=0;i<list.size();++i)box.addItem(list[i],10+i);
  box.setSelectedId(m==Mode::follow?1:m==Mode::original?3:10+own(palette,original),dontSendNotification);
  box.setTooltip("Plugin appearance");
}
inline void bind(ComboBox& box,File palette,int original,std::function<void()> changed) {
  menu(box,palette,original);
  box.onChange=[&box,palette,original,changed] {
    int id=box.getSelectedId();if(id<=0)return;
    auto file=modeFile(palette);file.getParentDirectory().createDirectory();
    if(id>=10&&id<10+count){palette.replaceWithText(String(id-10+1));file.replaceWithText("independent");}
    else if(id==2){if(!palette.existsAsFile())palette.replaceWithText(String(original+1));file.replaceWithText("independent");}
    else if(id==1||id==3)file.replaceWithText(id==1?"follow":"original");
    else return;
    menu(box,palette,original);if(changed)changed();
  };
}
}
