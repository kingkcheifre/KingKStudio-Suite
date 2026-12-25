#pragma once

namespace KksUi {
using namespace juce;
inline void outline(Graphics& g, Rectangle<float> r, Colour colour, float radius) {
  Graphics::ScopedSaveState saved(g);
  g.setColour(colour);
  g.drawRoundedRectangle(r.reduced(.5f),radius,1.f);
}
inline void finish(Graphics& g, Rectangle<float> r, Colour body, float radius, bool pushed=false) {
  if(r.getWidth()<3||r.getHeight()<3)return;
  Graphics::ScopedSaveState saved(g);
  radius=jmin(radius,4.f,r.getHeight()*.35f,r.getWidth()*.35f);
  ColourGradient fill(body.interpolatedWith(Colours::white,pushed?.008f:.035f),r.getX(),r.getY(),
                      body.interpolatedWith(Colours::black,pushed?.10f:.065f),r.getX(),r.getBottom(),false);
  g.setGradientFill(fill);g.fillRoundedRectangle(r,radius);
  g.setColour(body.interpolatedWith(Colours::white,.13f));g.drawRoundedRectangle(r.reduced(.5f),radius,.8f);
}
inline void knob(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Colour well,Colour accent) {
  Graphics::ScopedSaveState saved(g);
  float radius=jmin(49.f,jmin(w,h)*.48f);
  if(radius<2)return;
  Point<float> c(x+w*.5f,y+h*.5f);
  auto r=Rectangle<float>(2*radius,2*radius).withCentre(c);
  auto mark=[&](float a,float inner,float outer,float thickness){
    g.drawLine({c.getPointOnCircumference(radius*inner,a),c.getPointOnCircumference(radius*outer,a)},thickness);
  };
  g.setColour(well);g.fillEllipse(r);
  for(int j=0;j<=20;++j){
    g.setColour(j<=20*v?accent:well.interpolatedWith(Colours::white,.20f));
    mark(start+(end-start)*j/20,j%5?.92f:.88f,.99f,j%5?.8f:1.25f);
  }
  auto face=r.reduced(radius*.19f);
  ColourGradient fill(well.interpolatedWith(Colours::white,.20f),c.x,c.y-radius*.75f,
                      well.interpolatedWith(Colours::white,.055f),c.x,c.y+radius*.75f,false);
  g.setGradientFill(fill);g.fillEllipse(face);
  g.setColour(well.interpolatedWith(Colours::white,.24f));g.drawEllipse(face,.8f);
  g.setColour(accent);mark(start+(end-start)*v,.29f,.66f,2.f);
}
}
