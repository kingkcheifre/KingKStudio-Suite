// Imperial's glass is drawn as a single calibrated assembly over the original housing.
inline void drawImperialGlass(Graphics& g,Rectangle<float> bounds,float reduction) {
  Graphics::ScopedSaveState state(g);
  g.addTransform(AffineTransform::scale(bounds.getWidth()/625.f,bounds.getHeight()/274.f)
    .translated(bounds.getX(),bounds.getY()));
  Path glass;glass.startNewSubPath(8,83);
  glass.cubicTo(8,40,173,8,312,8);glass.cubicTo(451,8,617,40,617,83);
  glass.lineTo(617,247);glass.quadraticTo(617,269,592,269);
  glass.lineTo(33,269);glass.quadraticTo(8,269,8,247);glass.closeSubPath();
  g.setGradientFill(ColourGradient(Colour(0xff75400e),312,8,Colour(0xffb86a19),312,269,false));
  g.fillPath(glass);
  {
    Graphics::ScopedSaveState clip(g);g.reduceClipRegion(glass);
    ColourGradient glow(Colour(0xffa96119),312,8,Colour(0xffffce75),312,269,false);
    glow.addColour(.30,Colour(0xffe9a34b));glow.addColour(.65,Colour(0xffffc66c));g.setGradientFill(glow);
    g.fillRect(8,8,609,261);
    ColourGradient shade(Colours::transparentBlack,312,150,Colour(0x88582d0d),312,405,true);
    shade.addColour(.65,Colours::transparentBlack);g.setGradientFill(shade);g.fillRect(8,8,609,261);
    const float cx=312,cy=411,r=310,angle=.78f;
    auto point=[&](float a,float radius){return Point<float>(cx+std::sin(a)*radius,cy-std::cos(a)*radius);};
    Path scale;scale.addCentredArc(cx,cy,r,r,0,-angle,angle,true);
    g.setColour(Colour(0xff9d5115));g.strokePath(scale,PathStrokeType(9.f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setGradientFill(ColourGradient(Colour(0xffa51910),70,0,Colour(0xfff6b64e),555,0,false));
    g.strokePath(scale,PathStrokeType(5.f,PathStrokeType::curved,PathStrokeType::rounded));
    for(int i=0;i<=12;++i){
      float a=-angle+2*angle*i/12;
      auto p=point(a,r+5),q=point(a,r+(i%3==0?20:11));
      g.setColour(Colour(0xff53300d));g.drawLine(p.x,p.y,q.x,q.y,i%3==0?2.f:1.3f);
    }
    const char* labels[]={"-48","-36","-24","-18","-12","-6","0"};
    const float positions[]={0,.25f,.5f,.625f,.75f,.875f,1};
    g.setFont(Font("Segoe UI",23.f,Font::bold));
    for(int i=0;i<7;++i){
      auto p=point(-angle+2*angle*positions[i],r+39);
      g.setColour(Colour(0xff39230e));g.drawText(labels[i],Rectangle<float>(p.x-28,p.y-12,56,24),Justification::centred);
    }
    // Crown, unit and caption remain stationary on the illuminated face.
    Path crown;crown.startNewSubPath(291,158);crown.lineTo(286,139);crown.lineTo(299,148);
    crown.lineTo(312,133);crown.lineTo(325,148);crown.lineTo(338,139);crown.lineTo(333,158);
    crown.closeSubPath();g.setColour(Colour(0xff71400f));g.fillPath(crown);
    g.setFont(Font("Segoe UI",27.f,Font::bold));g.drawText("dB",Rectangle<float>(270,163,84,31),Justification::centred);
    g.setFont(Font("Segoe UI",17.f,Font::plain).withExtraKerningFactor(.12f));
    g.drawText("GAIN REDUCTION",Rectangle<float>(174,226,276,24),Justification::centred);
    float a=angle-2*angle*jlimit(0.f,1.f,reduction/48.f);
    auto tip=point(a,r+1);
    g.setColour(Colour(0xff46301a));g.drawLine(cx,cy,tip.x,tip.y,2.f);
  }
  g.setColour(Colour(0xff754617));g.strokePath(glass,PathStrokeType(1.6f));
}
