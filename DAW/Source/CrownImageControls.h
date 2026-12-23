#pragma once
#include "CrownAssetFace.h"
namespace kks {
// A reference button retains its photographed bezel and surface. Only its
// centre lettering and selected state are replaced.
struct CrownImageButton final : Component {
  Image source;
  Rectangle<int> onArt,offArt,originalArt;
  bool originalSelected=false,replaceLabel=false;
  String text;
  bool selected=false;
  Colour accent=Colour(0xffffc679);
  bool keepOriginal=false,light=false,dimWhenOff=false,cleanSurface=false,segmented=false;
  int symbol=0;bool metalMode=false;  bool layeredSurface=false,comboSurface=false;bool useReferenceStates=false,hasIcon=false,lightSelectedText=false,darkCombo=false; bool twoWay=false,indicator=false,soloCircle=false;
  Image cleanedOn,cleanedOff,cleanedOriginal;
  std::function<void()> action;
  CrownImageButton() {setWantsKeyboardFocus(true);}
  void configure(Image image,Rectangle<int> on,Rectangle<int> off,String label){
    source=std::move(image);onArt=on;offArt=off;text=std::move(label);setTitle(text);
  }
  void useOriginalArt(Rectangle<int> art,bool changingLabel=false){
    originalArt=art;replaceLabel=changingLabel;
    originalSelected=onArt.getIntersection(art).getWidth()*onArt.getIntersection(art).getHeight()>
      art.getWidth()*art.getHeight()*.65f;
  }
  void setSelected(bool b){if(selected!=b){selected=b;repaint();}}
  // Remove only the printed label from the photographed button interior.
  // Keep the original bevel, highlights and edge lighting intact.
  Image cleanLabel(Rectangle<int> art,Image& cache){
    if(cache.isValid())return cache;
    if(!source.isValid()||!source.getBounds().contains(art))return {};
    cache=source.getClippedImage(art).createCopy();
    int w=cache.getWidth(),h=cache.getHeight();
    int left=jmax(2,roundToInt(w*(hasIcon?.30f:.12f))),right=jmin(w-3,roundToInt(w*.88f));
    if(right<=left)return cache;
    for(int y=jmax(1,roundToInt(h*.19f));y<jmin(h-1,roundToInt(h*.81f));++y){
      auto a=cache.getPixelAt(left,y),b=cache.getPixelAt(right,y);
      for(int x=left+1;x<right;++x)
        cache.setPixelAt(x,y,a.interpolatedWith(b,float(x-left)/float(right-left)));
    }
    return cache;
  }
  void paint(Graphics& g)override{
    auto r=getLocalBounds().toFloat();
    if(symbol){
      auto c=r.getCentre();
      g.setColour(selected?Colour(0xffef6254):Colour(0xff687180));
      if(symbol==1){
        float d=jmin(r.getWidth(),r.getHeight())*.42f;
        Path ring;ring.addCentredArc(c.x,c.y,d*.72f,d*.72f,0,.55f,5.73f,true);
        g.strokePath(ring,PathStrokeType(jmax(1.5f,d*.12f),PathStrokeType::curved,PathStrokeType::rounded));
        g.drawLine(c.x,c.y-d*.85f,c.x,c.y+d*.08f,jmax(1.5f,d*.12f));
      }else{
        float w=r.getWidth()*.40f,h=r.getHeight()*.31f;
        g.drawRoundedRectangle(Rectangle<float>(c.x-w*.95f,c.y-h*.5f,w,h),h*.5f,1.8f);
        g.drawRoundedRectangle(Rectangle<float>(c.x-w*.05f,c.y-h*.5f,w,h),h*.5f,1.8f);
        g.drawLine(c.x-w*.32f,c.y,c.x+w*.32f,c.y,1.8f);
      }
      return;
    }
    if(metalMode){
      auto b=r.reduced(1.5f);
      Colour top=selected?Colour(0xffe9c58c):Colour(0xffe1d9ce);
      Colour bottom=selected?Colour(0xffbd8c49):Colour(0xffb8ada0);
      g.setGradientFill(ColourGradient(top,0,b.getY(),bottom,0,b.getBottom(),false));
      g.fillRoundedRectangle(b,9);
      g.setColour(selected?Colour(0xffa56a22):Colour(0xff83786b));g.drawRoundedRectangle(b,9,1.4f);
      g.setColour(Colour(0xff35291d));g.setFont(Font("Segoe UI",jmax(10.f,r.getHeight()*.40f),Font::plain));
      g.drawFittedText(text,b.toNearestInt().reduced(3,1),Justification::centred,1);return;
    }
    if(twoWay){
      g.setColour(Colour(0xff172327));g.fillRoundedRectangle(r,12.f);
      g.setColour(Colour(0xff34474a));g.drawRoundedRectangle(r.reduced(1.f),12.f,1.5f);
      auto sw=r.withSizeKeepingCentre(r.getWidth()*.29f,r.getHeight()*.48f);
      g.setColour(Colour(0xff0b1518));g.fillRoundedRectangle(sw,sw.getHeight()*.5f);
      auto pill=sw.reduced(3.f);pill.setWidth(pill.getWidth()*.50f);
      if(selected)pill.setX(sw.getRight()-3.f-pill.getWidth());
      g.setColour(accent);g.fillRoundedRectangle(pill,pill.getHeight()*.5f);
      g.setColour(Colour(0xffe6efef));g.setFont(Font("Segoe UI",r.getHeight()*.29f,Font::plain));
      g.drawText("Modern",r.withWidth(r.getWidth()*.34f).translated(r.getWidth()*.06f,0),Justification::centred);
      g.drawText("Classic",r.withWidth(r.getWidth()*.30f).translated(r.getWidth()*.66f,0),Justification::centred);
      return;
    }
    if(indicator){
      g.setColour(Colour(0xff101b1e));g.fillRect(r);
      auto led=r.withWidth(r.getHeight()).reduced(r.getHeight()*.30f);
      g.setColour(selected?accent:Colour(0xff354449));g.fillEllipse(led);
      g.setColour(Colour(0xffe2e9e9));g.setFont(Font("Segoe UI",r.getHeight()*.48f,Font::plain));
      g.drawText(text,r.withTrimmedLeft(r.getHeight()),Justification::centredLeft);return;
    }
    if(soloCircle){
      auto circle=r.reduced(r.getWidth()*.04f);
      g.setColour(selected?accent:Colour(0xffa78953));g.fillEllipse(circle);
      g.setColour(Colour(0xffeeeae3));g.fillEllipse(circle.reduced(r.getWidth()*.08f));
      if(source.isValid()&&source.getBounds().contains(offArt)){
        Graphics::ScopedSaveState saved(g);Path p;p.addEllipse(circle.reduced(r.getWidth()*.20f));g.reduceClipRegion(p);
        g.drawImage(source.getClippedImage(offArt),circle.reduced(r.getWidth()*.14f));
      }
      return;
    }
    if(layeredSurface){
      crownLayerButton(g,r,text,selected,accent,light,segmented,isMouseOver(true)||hasKeyboardFocus(true),isMouseButtonDown());
      if(hasIcon&&source.isValid()&&!originalArt.isEmpty()){
        auto icon=originalArt.withWidth(jmax(1,originalArt.getWidth()/5));
        if(source.getBounds().contains(icon))
          g.drawImage(source.getClippedImage(icon),r.withWidth(r.getWidth()*.19f).reduced(2,3));
      }
      if(comboSurface){
        float x=r.getRight()-10.f,y=r.getCentreY();
        Path p;p.startNewSubPath(x-3,y-2);p.lineTo(x,y+1);p.lineTo(x+3,y-2);
        g.setColour(light?Colour(0xff273044):Colour(0xffd7e2e1));g.strokePath(p,PathStrokeType(1.3f));
      }
      return;
    }
    if(cleanSurface){
      if(source.isValid()&&source.getBounds().contains(offArt))
        g.drawImage(cleanLabel(offArt,cleanedOff),r);
      if(hasIcon&&!originalArt.isEmpty()&&source.getBounds().contains(originalArt)){
        auto icon=originalArt.withWidth(originalArt.getWidth()/5);
        g.drawImage(source.getClippedImage(icon),r.withWidth(r.getWidth()*.22f));
      }
      auto inner=r.reduced(jmax(1.f,r.getWidth()*.025f),jmax(1.f,r.getHeight()*.08f));
      float radius=segmented?2.f:jmin(12.f,inner.getHeight()*.26f);
      if(selected){
        g.setColour(accent.withAlpha(light?.28f:.24f));g.fillRoundedRectangle(inner,radius);
        g.setColour(accent);g.drawRoundedRectangle(inner,radius,1.6f);
      }
      g.setColour(light?Colour(0xff30271e):selected?accent:Colour(0xffe8d6bd));
      g.setFont(Font("Segoe UI",jlimit(9.f,20.f,r.getHeight()*.46f),Font::plain));
      auto label=getLocalBounds().reduced(3,1);if(hasIcon)label.removeFromLeft(label.getWidth()/5);
      g.drawFittedText(text,label,Justification::centred,1,.72f);
      return;
    }    if(useReferenceStates&&source.isValid()){
      auto art=selected?onArt:offArt;
      if(!source.getBounds().contains(art))return;
      g.drawImage(cleanLabel(art,selected?cleanedOn:cleanedOff),r);
      float left=hasIcon?.22f:.10f;
      if(hasIcon&&!originalArt.isEmpty()&&source.getBounds().contains(originalArt)){
        auto icon=originalArt.withWidth(jmax(1,originalArt.getWidth()/5));
        g.drawImage(source.getClippedImage(icon),r.withWidth(r.getWidth()*left));
      }
      auto label=r.withTrimmedLeft(r.getWidth()*left).withTrimmedRight(r.getWidth()*.06f).reduced(0,r.getHeight()*.24f);
      g.setColour(selected&&lightSelectedText?Colour(0xfffff4df):light?Colour(0xff30271e):(selected?accent:Colour(0xffe8d6bd)));
      g.setFont(Font("Segoe UI",jlimit(9.f,18.f,r.getHeight()*.46f),Font::plain));
      g.drawFittedText(text,label.toNearestInt().reduced(2,0),Justification::centred,1,.75f);
      return;
    }
    if(!originalArt.isEmpty()&&source.isValid()){
      auto art=source.getBounds().contains(originalArt)?originalArt:offArt;
      if(darkCombo){
        g.drawImage(source.getClippedImage(art),r);
        auto label=r.withTrimmedLeft(r.getWidth()*.045f).withTrimmedRight(r.getWidth()*.23f)
          .reduced(0,r.getHeight()*.17f);
        g.setColour(Colour(0xff182125));g.fillRect(label);
        g.setColour(Colour(0xffe3e8e7));g.setFont(Font("Segoe UI",jmax(10.f,r.getHeight()*.46f),Font::plain));
        g.drawFittedText(text,label.toNearestInt().reduced(2,0),Justification::centredLeft,1,.7f);return;
      }
      if(replaceLabel){
        g.drawImage(source.getClippedImage(art),r);
        auto label=r.withTrimmedLeft(r.getWidth()*.055f).withTrimmedRight(r.getWidth()*.19f)
          .reduced(0,r.getHeight()*.17f);
        int x=art.getX()+roundToInt(art.getWidth()*.82f);
        auto top=source.getPixelAt(x,art.getY()+art.getHeight()/4);
        auto bottom=source.getPixelAt(x,art.getY()+art.getHeight()*3/4);
        g.setGradientFill(ColourGradient(top,0,label.getY(),bottom,0,label.getBottom(),false));g.fillRect(label);
        g.setColour(light?Colour(0xff30271e):Colour(0xffe8d6bd));
        g.setFont(Font("Segoe UI",jlimit(9.f,18.f,r.getHeight()*.48f),Font::plain));
        g.drawFittedText(text,label.toNearestInt().reduced(2,0),Justification::centredLeft,1,.72f);return;
      }
      g.drawImage(source.getClippedImage(art),r);
      if(!replaceLabel){
        if(selected!=originalSelected){
          if(selected){
            g.setColour(accent.withAlpha(.13f));g.fillRoundedRectangle(r.reduced(2),3);
            g.setColour(accent.withAlpha(.82f));g.drawRoundedRectangle(r.reduced(1.5f),3,1.2f);
          }else{
            g.setColour((light?Colours::white:Colours::black).withAlpha(.24f));g.fillRoundedRectangle(r.reduced(2),3);
          }
        }
        if(isMouseOver()||hasKeyboardFocus(true)){
          g.setColour(accent.withAlpha(.65f));g.drawRoundedRectangle(r.reduced(1),3,1);
        }
        return;
      }
    }
    auto crop=selected?onArt:offArt;
    if(originalArt.isEmpty()&&source.isValid()&&source.getBounds().contains(crop)){
      g.drawImage(source.getClippedImage(crop),r);
      if(keepOriginal){if(dimWhenOff&&!selected){g.setColour(Colours::black.withAlpha(.40f));g.fillRoundedRectangle(r.reduced(2),3);}return;}
      auto centre=r.reduced(r.getWidth()*.075f,r.getHeight()*.16f);
      int x=crop.getX()+jmax(2,crop.getWidth()/16);
      auto top=source.getPixelAt(x,crop.getY()+crop.getHeight()/4);
      auto bottom=source.getPixelAt(x,crop.getY()+crop.getHeight()*3/4);
      g.setGradientFill(ColourGradient(top,0,centre.getY(),bottom,0,centre.getBottom(),false));
      g.fillRoundedRectangle(centre,2);
    }else if(originalArt.isEmpty()){g.setColour(Colour(0xff242528));g.fillRoundedRectangle(r,4);}
    if(!originalArt.isEmpty()&&(replaceLabel||(originalSelected&&!selected))){
      auto centre=r.reduced(r.getWidth()*.10f,r.getHeight()*.20f);
      auto sample=replaceLabel?originalArt:offArt;
      int x=sample.getX()+jmax(2,sample.getWidth()/16);
      auto a=source.getPixelAt(x,sample.getY()+sample.getHeight()/4);
      auto b=source.getPixelAt(x,sample.getY()+sample.getHeight()*3/4);
      g.setGradientFill(ColourGradient(a,0,centre.getY(),b,0,centre.getBottom(),false));g.fillRect(centre);
    }
    g.setColour(light?Colour(0xff30271e):Colour(0xffe8d6bd));g.setFont(Font("Segoe UI",jlimit(9.f,20.f,r.getHeight()*.49f),Font::plain));
    if(text=="⏻"){
      float x=r.getCentreX(),y=r.getCentreY(),d=jmin(r.getWidth(),r.getHeight())*.48f;
      Path p;p.addArc(x-d*.5f,y-d*.5f,d,d,.55f,6.2831853f-.55f,true);
      g.strokePath(p,PathStrokeType(1.5f));g.drawLine(x,y-d*.62f,x,y-d*.04f,1.5f);
    }else g.drawFittedText(text,getLocalBounds().reduced(3,1),Justification::centred,1,.7f);
    if(hasKeyboardFocus(true)||isMouseOver()){g.setColour(Colour(0xffe8b46d).withAlpha(.65f));g.drawRoundedRectangle(r.reduced(1),3,1);}
  }
  void mouseUp(const MouseEvent& e)override{if(contains(e.getPosition())&&action)action();}
  bool keyPressed(const KeyPress& k)override{
    if(k==KeyPress::returnKey||k==KeyPress::spaceKey){if(action)action();return true;}return false;
  }
};
}
