#pragma once
// Meter wells replace the illuminated faceplate pixels with independent stereo segments.
inline void drawTiaraMeters(juce::Graphics& g,const RoyalFX& fx){
  using namespace juce;
  for(int side=0;side<2;++side){
    float x=side?1475.f:1331.f;
    Rectangle<float> well(x,130,34,272);
    g.setColour(Colour(0xff0a1115));g.fillRoundedRectangle(well,4);
    g.setColour(Colour(0xff253239));g.drawRoundedRectangle(well.reduced(.6f),4,1);
    for(int ch=0;ch<2;++ch){
      float db=(side?fx.outputChannelDb[ch]:fx.inputChannelDb[ch]).load(std::memory_order_relaxed);
      int lit=roundToInt(40*jlimit(0.f,1.f,(db+60.f)/60.f));
      for(int i=0;i<40;++i){
        Rectangle<float> seg(x+3+ch*14,134+(39-i)*6.6f,12,5.1f);
        g.setColour(i<lit?Colour(0xff4bd1ee):Colour(0xff183039));g.fillRoundedRectangle(seg,1);
      }
    }
  }
}
