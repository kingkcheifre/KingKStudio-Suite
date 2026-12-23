#pragma once
// The mounting hardware stays fixed while the lever changes projection.
inline void paintCrownCircuitSwitch(juce::Graphics& g,int selected){
  using namespace juce;
  constexpr float cx=30,cy=40;
  auto circle=[](float x,float y,float r){return Rectangle<float>(x-r,y-r,2*r,2*r);};
  auto hex=[&](float r,float dy){Path p;for(int i=0;i<6;++i){float a=1.04719755f*i+.5235988f;
    float x=cx+std::cos(a)*r,y=cy+dy+std::sin(a)*r;if(i)p.lineTo(x,y);else p.startNewSubPath(x,y);}p.closeSubPath();return p;};
  g.setColour(Colour(0xff35261d).withAlpha(.65f));g.fillPath(hex(24,2));
  g.setGradientFill(ColourGradient(Colour(0xfff0d7b6),10,17,Colour(0xff644a36),51,64,false));g.fillPath(hex(23,0));
  g.setColour(Colour(0xff71543b));g.strokePath(hex(23,0),PathStrokeType(1.3f));
  g.setGradientFill(ColourGradient(Colour(0xff6d5039),10,19,Colour(0xffe9c394),49,61,false));g.fillPath(hex(19.5f,0));
  g.setColour(Colour(0xff38291f));g.fillEllipse(circle(cx,cy,16.4f));
  g.setGradientFill(ColourGradient(Colour(0xffe7c69d),15,24,Colour(0xff75563e),45,56,false));g.fillEllipse(circle(cx,cy,14.7f));
  g.setColour(Colour(0xff342820));g.fillEllipse(circle(cx,cy,10.5f));
  g.setGradientFill(ColourGradient(Colour(0xff9d7956),21,31,Colour(0xff37291e),39,49,false));g.fillEllipse(circle(cx,cy,8));
  int pos=selected<0?1:selected;
  float ty=cy+(pos==0?-19.f:pos==2?19.f:0.f),tx=cx+(pos==1?1.f:0.f);
  if(pos!=1){
    Path shaft;shaft.startNewSubPath(cx,cy);shaft.lineTo(tx,ty);
    g.setColour(Colour(0xff35271e));g.strokePath(shaft,PathStrokeType(10,PathStrokeType::curved,PathStrokeType::rounded));
    g.setGradientFill(ColourGradient(Colour(0xff78553a),cx-5,cy,Colour(0xfff0d3a8),cx+3,cy,false));
    g.strokePath(shaft,PathStrokeType(7.5f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setColour(Colour(0xfff4ddba));g.drawLine(cx-2,cy+(ty-cy)*.25f,tx-2,ty,1.2f);
  }
  float tip=pos==1?7.f:5.f;
  g.setColour(Colour(0xff493426));g.fillEllipse(circle(tx,ty+1,tip));
  g.setGradientFill(ColourGradient(Colour(0xfff5dfbe),tx-tip,ty-tip,Colour(0xff886144),tx+tip,ty+tip,false));g.fillEllipse(circle(tx,ty,tip));
  g.setColour(Colour(0xfff5daba).withAlpha(.65f));g.drawEllipse(circle(tx,ty,tip*.68f),.75f);
}
