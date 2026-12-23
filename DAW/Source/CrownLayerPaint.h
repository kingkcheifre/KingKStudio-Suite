#pragma once
namespace kks {
using namespace juce;
// Draw the housing, cap and illumination independently. The source crop contains
// only the cap surface, clipped inside the stationary housing.
inline void crownLayerDial(Graphics& g,Rectangle<float> area,float v,float start,float end,
                           const Image& art,int x,int y,int radius,float sourceAngle,Colour accent) {
  float d=jmin(area.getWidth(),area.getHeight()),cx=area.getCentreX(),cy=area.getCentreY(),r=d*.5f;
  if(r<2)return;
  auto body=Rectangle<float>(cx-r,cy-r,d,d);
  g.setColour(Colour(0xff080d10).withAlpha(.75f));g.fillEllipse(body.translated(0,r*.035f));
  g.setGradientFill(ColourGradient(Colour(0xff3e494d),cx-r,cy-r,Colour(0xff10191c),cx+r,cy+r,false));
  g.fillEllipse(body);
  g.setColour(Colour(0xff070e11));g.drawEllipse(body.reduced(r*.025f),jmax(1.f,r*.055f));
  auto cap=body.reduced(r*.20f);
  {
    Graphics::ScopedSaveState saved(g);Path clip;clip.addEllipse(cap);g.reduceClipRegion(clip);
    if(art.isValid()&&radius>0&&art.getBounds().contains(Rectangle<int>(x-radius,y-radius,radius*2,radius*2))){
      g.addTransform(AffineTransform::rotation(start+v*(end-start)-sourceAngle,cx,cy));
      g.drawImage(art.getClippedImage({x-radius,y-radius,radius*2,radius*2}),body);
    }else{
      g.setGradientFill(ColourGradient(Colour(0xffa9b0b2),cx-r,cy-r,Colour(0xff363c40),cx+r,cy+r,false));
      g.fillEllipse(cap);
      float a=start+v*(end-start);g.setColour(Colour(0xffe4e8e8));
      g.drawLine(cx+std::sin(a)*r*.45f,cy-std::cos(a)*r*.45f,
                 cx+std::sin(a)*r*.74f,cy-std::cos(a)*r*.74f,jmax(1.f,r*.055f));
    }
  }
  Path arc;float ar=r*.925f;
  if(v>0){arc.addCentredArc(cx,cy,ar,ar,0,start,start+v*(end-start),true);
    g.setColour(accent.withAlpha(.23f));g.strokePath(arc,PathStrokeType(r*.13f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setColour(accent);g.strokePath(arc,PathStrokeType(r*.065f,PathStrokeType::curved,PathStrokeType::rounded));}
}
inline void crownLayerButton(Graphics& g,Rectangle<float> r,const String& text,bool selected,
                             Colour accent,bool light,bool segmented,bool hover,bool down) {
  auto b=r.reduced(1.f);float rad=segmented?2.f:jmin(10.f,b.getHeight()*.24f);
  Colour top=light?Colour(0xffd0d4df):Colour(0xff263338);
  Colour bottom=light?Colour(0xffaeb4c5):Colour(0xff101b20);
  if(selected){top=top.interpolatedWith(accent,.32f);bottom=bottom.interpolatedWith(accent,.22f);}
  if(down){top=top.darker(.14f);bottom=bottom.darker(.14f);}
  g.setGradientFill(ColourGradient(top,b.getX(),b.getY(),bottom,b.getX(),b.getBottom(),false));
  g.fillRoundedRectangle(b,rad);
  g.setColour(selected?accent:(light?Colour(0xff777f94):Colour(0xff41535a)));
  g.drawRoundedRectangle(b.reduced(.5f),rad,selected?1.8f:1.f);
  if(hover){g.setColour(accent.withAlpha(.55f));g.drawRoundedRectangle(b.reduced(2.f),rad,1.f);}
  g.setColour(light?Colour(0xff273044):(selected?accent:Colour(0xffd7e2e1)));
  g.setFont(Font("Segoe UI",jlimit(9.f,19.f,b.getHeight()*.44f),Font::plain));
  g.drawFittedText(text,b.toNearestInt().reduced(3,1),Justification::centred,1,.72f);
}
}
