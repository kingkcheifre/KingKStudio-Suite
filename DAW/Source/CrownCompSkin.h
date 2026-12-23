#pragma once
// Reference-derived artwork for the compressor's Original appearance.
struct CrownCompSkin final : Suite::CrownFace {
  Image faceImage=load("CrownCompFace_png"),rim=load("CrownCompRim_png"),
        capImage=load("CrownCompCap_png"),pointer=load("CrownCompPointer_png"),
        metalImage=load("CrownCompMetal_png"),switchImage=load("CrownCompSwitch_png");
  Image baseImage=load("CrownCompBase_png");
  static Image removeMeterText(Image image){
    if(!image.isValid()||image.getWidth()!=1536||image.getHeight()!=512)return image;
    auto clean=image.createCopy();
    for(int y=150;y<=176;++y){
      auto l=image.getPixelAt(680,y),r=image.getPixelAt(850,y);
      for(int x=681;x<850;++x)clean.setPixelAt(x,y,l.interpolatedWith(r,float(x-680)/170.f));
    }
    return clean;
  }
  CrownCompSkin():Suite::CrownFace(9){faceImage=removeMeterText(faceImage);baseImage=removeMeterText(baseImage);}
  static Image load(const char* key){
    int n=0;auto* bytes=BinaryData::getNamedResource(key,n);
    return bytes?ImageFileFormat::loadFrom(bytes,n):Image();
  }
  Slider::SliderLayout getSliderLayout(Slider& s)override{
    if(rim.isValid()&&bool(s.getProperties().getWithDefault("compFace",false))){
      auto b=s.getLocalBounds();Slider::SliderLayout l;
      int d=jmin(b.getWidth(),96);
      l.sliderBounds={ (b.getWidth()-d)/2,0,d,d };
      l.textBoxBounds={ (b.getWidth()-78)/2,b.getHeight()-19,78,18 };
      return l;
    }
    return Suite::CrownFace::getSliderLayout(s);
  }
  void drawLabel(Graphics& g,Label& label)override{
    auto* slider=dynamic_cast<Slider*>(label.getParentComponent());
    if(!rim.isValid()||!slider||!bool(slider->getProperties().getWithDefault("compFace",false))){
      Suite::CrownFace::drawLabel(g,label);return;
    }
    if(label.isBeingEdited())return;
    auto r=label.getLocalBounds().toFloat();
    g.setColour(Colour(0xff5b3827).withAlpha(slider->isEnabled()?.55f:.25f));
    g.drawHorizontalLine(roundToInt(r.getY()+1),r.getX()+10,r.getRight()-10);
    g.setColour(Colour(0xff4a3022).withAlpha(slider->isEnabled()?1.f:.45f));
    g.setFont(Font("Segoe UI",11.f,Font::bold));
    g.drawFittedText(label.getText(),label.getLocalBounds(),Justification::centred,1,.8f);
  }
  void drawButtonBackground(Graphics& g,Button& b,const Colour& c,bool hot,bool down)override{
    if(original&&bool(b.getProperties().getWithDefault("compAdvanced",false))){
      if(hot||down){g.setColour(Colour(0xff67452e).withAlpha(down?.20f:.10f));g.fillRoundedRectangle(b.getLocalBounds().toFloat(),3);}
      return;
    }
    Suite::CrownFace::drawButtonBackground(g,b,c,hot,down);
  }
  void drawButtonText(Graphics& g,TextButton& b,bool hot,bool down)override{
    if(original&&bool(b.getProperties().getWithDefault("compAdvanced",false))){
      g.setColour(Colour(0xff4a3022));g.setFont(Font("Segoe UI",11.f,Font::bold));
      g.drawFittedText(b.getButtonText()+ (b.getButtonText()=="Advanced"?"  ›":""),b.getLocalBounds(),Justification::centred,1,.8f);return;
    }
    Suite::CrownFace::drawButtonText(g,b,hot,down);
  }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Slider& s)override{
    if(!bool(s.getProperties().getWithDefault("compFace",false))||!rim.isValid()){
      Suite::CrownFace::drawRotarySlider(g,x,y,w,h,v,start,end,s);return;
    }
    float cx=x+w*.5f,cy=y+h*.5f,d=jmin(w,h)*.88f;
    auto area=Rectangle<float>(cx-d*.5f,cy-d*.5f,d,d);
    Graphics::ScopedSaveState state(g);
    if(!s.isEnabled())g.setOpacity(.45f);
    g.drawImage(rim,area);
    g.drawImage(capImage,area);
    float angle=start+v*(end-start);
    g.setColour(Colour(0xffffe1b7));
    g.drawLine(cx+std::sin(angle)*d*.20f,cy-std::cos(angle)*d*.20f,
      cx+std::sin(angle)*d*.34f,cy-std::cos(angle)*d*.34f,jmax(1.5f,d*.023f));
    Path arc;arc.addCentredArc(cx,cy,d*.48f,d*.48f,0,start,angle,true);
    g.setColour(Colour(0xffffa43e).withAlpha(.35f));g.strokePath(arc,PathStrokeType(d*.065f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setColour(Colour(0xffffa43e));g.strokePath(arc,PathStrokeType(d*.032f,PathStrokeType::curved,PathStrokeType::rounded));
  }
};
