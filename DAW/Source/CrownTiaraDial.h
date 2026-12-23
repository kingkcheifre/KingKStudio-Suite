#pragma once
// Circular, stationary housing and cap lighting with a separately moving pointer.
inline void drawTiaraDial(juce::Graphics& g,juce::Rectangle<float> bounds,float v,float start,float end,juce::Colour accent){
  using namespace juce;
  float d=jmin(bounds.getWidth(),bounds.getHeight()),cx=bounds.getCentreX(),cy=bounds.getCentreY(),r=d*.5f;
  if(r<2)return;
  auto disc=[&](float radius){return Rectangle<float>(cx-radius,cy-radius,2*radius,2*radius);};
  Graphics::ScopedSaveState saved(g);
  g.setColour(Colour(0xff080d10));g.fillEllipse(disc(r*.97f).translated(0,r*.035f));
  g.setGradientFill(ColourGradient(Colour(0xff657076),cx-r,cy-r,Colour(0xff11191d),cx+r,cy+r,false));g.fillEllipse(disc(r*.95f));
  g.setColour(Colour(0xff11191d));g.fillEllipse(disc(r*.88f));
  g.setGradientFill(ColourGradient(Colour(0xff586167),cx-r*.65f,cy-r*.8f,Colour(0xff20272c),cx+r*.7f,cy+r*.8f,false));g.fillEllipse(disc(r*.76f));
  {
    Graphics::ScopedSaveState clip(g);Path p;p.addEllipse(disc(r*.75f));g.reduceClipRegion(p);
    for(int i=0;i<24;++i){float radius=r*(.08f+i*.029f);
      g.setColour(Colours::white.withAlpha(.035f));g.drawEllipse(disc(radius),.55f);}
  }
  float a=start+jlimit(0.f,1.f,v)*(end-start);
  Path arc;arc.addCentredArc(cx,cy,r*.82f,r*.82f,0,start,a,true);
  g.setColour(accent.withAlpha(.25f));g.strokePath(arc,PathStrokeType(r*.11f,PathStrokeType::curved,PathStrokeType::rounded));
  g.setColour(accent);g.strokePath(arc,PathStrokeType(r*.045f,PathStrokeType::curved,PathStrokeType::rounded));
  g.setColour(accent);g.drawLine(cx+std::sin(a)*r*.34f,cy-std::cos(a)*r*.34f,
    cx+std::sin(a)*r*.66f,cy-std::cos(a)*r*.66f,jmax(1.f,r*.055f));
}
