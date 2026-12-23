#pragma once
// Editor-only materials and instruments for the Crown Suite faceplates.
namespace Suite {
struct CrownFace : FxStyle {
  bool original=true;
  Image grain,cap;
  explicit CrownFace(int id):FxStyle(id),grain(Image::ARGB,128,128,true),cap(Image::ARGB,160,160,true){
    originalTheme();
    uint32 rng=0x9e3779b9u+uint32(id)*7919u;
    auto random=[&](){rng=1664525u*rng+1013904223u;return int((rng>>24)&255);};
    Image::BitmapData pixels(grain,Image::BitmapData::writeOnly);
    for(int y=0;y<128;++y){
      int row=random()-128;
      for(int x=0;x<128;++x){
        bool weave=id==5||id==6;
        int n=weave?(((x/3+y/3)&1)?8:-8)+(random()-128)/30:row/12+(random()-128)/24;
        pixels.setPixelColour(x,y,Colour::fromRGBA(n>0?255:0,n>0?255:0,n>0?255:0,juce::uint8(juce::jmin(35,std::abs(n)))));
      }
    }
    Image::BitmapData metal(cap,Image::BitmapData::writeOnly);
    bool bright=id==3||id==7||id==8||id==9;
    for(int y=0;y<160;++y)for(int x=0;x<160;++x){
      float dx=(x-79.5f)/79.5f,dy=(y-79.5f)/79.5f,rad=std::sqrt(dx*dx+dy*dy);
      if(rad>1){metal.setPixelColour(x,y,Colours::transparentBlack);continue;}
      float angle=std::atan2(dy,dx),reflect=std::cos(2*angle+.75f)*.15f+std::cos(4*angle-.35f)*.065f;
      float brush=(random()-128)*.00020f+std::sin(rad*390)*.008f;
      float lum=(bright?.70f:.29f)+reflect*(bright?1.f:.70f)+brush;
      if(rad>.93f)lum-=.15f*(rad-.93f)/.07f;
      float warm=bright&&(id==8||id==9)?.022f:0.f;
      metal.setPixelColour(x,y,Colour::fromFloatRGBA(jlimit(0.f,1.f,lum+warm),jlimit(0.f,1.f,lum),jlimit(0.f,1.f,lum-warm),1.f));
    }
  }
  void configure(const String& name){
    applyFxTheme(*this,name);
    original=KksTheme::mode(pref(name))==KksTheme::Mode::original || KksTheme::resolve(pref(name),read("KingKStudio DAW",0),0)==0;
    if(light()){
      setColour(TextButton::textColourOffId,ink());
      setColour(TextButton::textColourOnId,Colours::white);
      setColour(ComboBox::textColourId,ink());
      setColour(ComboBox::backgroundColourId,plate());
      setColour(Slider::textBoxBackgroundColourId,identity==8?Colour(0xff29241e):plate().darker(.05f));
      setColour(Slider::textBoxTextColourId,identity==8?Colour(0xfff6e4c6):ink());
      setColour(Slider::textBoxOutlineColourId,edge());
    }
  }
  bool light()const{return original&&(identity==3||identity==7||identity==8||identity==9);}
  Colour plate()const{
    if(!original)return KksTheme::surface(Colour(0xff252930),visualTheme);
    switch(identity){
      case 9:return Colour(0xffc49b80);
      case 8:return Colour(0xffd8cec1);
      case 3:return Colour(0xffe9e5df);
      case 7:return Colour(0xffbcc1d6);
      case 2:return Colour(0xff242019);
      case 1:return Colour(0xff211d1c);
      case 4:return Colour(0xff172628);
      case 5:return Colour(0xff192027);
      case 6:return Colour(0xff101e2b);
      case 10:return Colour(0xff172725);
      case 11:return Colour(0xff25211c);
      default:return Colour(0xff192327);
    }
  }
  Colour ink()const{return light()?Colour(0xff211b18):Colour(0xffe6e1d6);}
  Colour quiet()const{return light()?Colour(0xff51463c):Colour(0xffa9b1b0);}
  Colour edge()const{return light()?plate().darker(.62f):plate().brighter(.36f);}
  Colour glow()const{
    if(!original)return accent;
    switch(identity){
      case 0:return Colour(0xff55c9dc);
      case 1:return Colour(0xffb375ed);
      case 2:case 3:case 8:case 9:case 11:return Colour(0xffe8a14a);
      case 4:case 10:return Colour(0xff31d4c5);
      case 5:return Colour(0xff27a9f4);
      case 6:return Colour(0xff2c9aff);
      case 7:return Colour(0xfff16b85);
      default:return accent;
    }
  }
  void texture(Graphics& g,Rectangle<float> r,float opacity)const{
    if(r.isEmpty())return;
    Graphics::ScopedSaveState state(g);
    g.setTiledImageFill(grain,int(r.getX()),int(r.getY()),opacity);
    g.fillRoundedRectangle(r,7);
  }
  void screw(Graphics& g,float x,float y,float rad)const{
    auto r=Rectangle<float>(x-rad,y-rad,rad*2,rad*2);
    g.setColour(Colours::black.withAlpha(.55f));g.fillEllipse(r.translated(0,1));
    g.setGradientFill(ColourGradient(Colour(0xffc8b89f),x-rad,y-rad,Colour(0xff39322a),x+rad,y+rad,false));
    g.fillEllipse(r);g.setColour(Colour(0xff382c24));g.drawLine(x-rad*.55f,y+rad*.28f,x+rad*.55f,y-rad*.28f,1);
  }
  void face(Graphics& g,Rectangle<float> r)const{
    auto c=plate();
    ColourGradient finish(c.brighter(light()?.24f:.18f),r.getX(),r.getY(),c.darker(light()?.19f:.42f),r.getRight(),r.getBottom(),false);
    finish.addColour(.30,c.brighter(.07f));finish.addColour(.73,c.darker(.06f));
    g.setGradientFill(finish);g.fillRoundedRectangle(r,8);
    texture(g,r,identity==9||identity==8||identity==3?.55f:.45f);
    g.setColour(edge());g.drawRoundedRectangle(r.reduced(1),8,1.5f);
    g.setColour((light()?Colours::white:glow()).withAlpha(light()?.46f:.24f));g.drawRoundedRectangle(r.reduced(3),7,1);
    if(original&&identity==3){
      Path trim;trim.startNewSubPath(2,25);trim.quadraticTo(r.getWidth()*.12f,24,r.getWidth()*.22f,3);
      trim.startNewSubPath(r.getRight()-2,25);trim.quadraticTo(r.getWidth()*.88f,24,r.getWidth()*.78f,3);
      g.setColour(glow().withAlpha(.72f));g.strokePath(trim,PathStrokeType(1.6f));
    }
    if(original&&(identity==9||identity==8||identity==1||identity==2||identity==11)){
      for(auto p:{Point<float>(9,9),Point<float>(r.getRight()-9,9),Point<float>(9,r.getBottom()-9),Point<float>(r.getRight()-9,r.getBottom()-9)})screw(g,p.x,p.y,3.4f);
    }
  }
  void panel(Graphics& g,Rectangle<float> r,const String& title={})const{
    if(r.isEmpty())return;
    bool hardware=identity==1||identity==2||identity==8||identity==9||identity==11;
    float radius=identity==3?15.f:identity==7?12.f:hardware?8.f:4.f;
    auto c=plate().interpolatedWith(light()?Colours::white:Colours::black,light()?.17f:.30f);
    if(hardware||identity==3){
      g.setColour(Colours::black.withAlpha(light()?.22f:.55f));g.fillRoundedRectangle(r.translated(0,3),radius);
    }
    ColourGradient finish(c.brighter(.11f),r.getX(),r.getY(),c.darker(.13f),r.getX(),r.getBottom(),false);
    finish.addColour(.55,c);g.setGradientFill(finish);g.fillRoundedRectangle(r,radius);
    texture(g,r,identity==5||identity==6?.8f:.40f);
    g.setColour(edge().withAlpha(.9f));g.drawRoundedRectangle(r.reduced(.7f),radius,hardware?1.6f:1.f);
    g.setColour(Colours::white.withAlpha(light()?.50f:.13f));g.drawRoundedRectangle(r.reduced(2.2f),radius-1,1);
    if(hardware&&r.getWidth()>140&&r.getHeight()>135){
      screw(g,r.getRight()-7,r.getBottom()-7,2.5f);
      screw(g,r.getX()+7,r.getBottom()-7,2.5f);
    }
    if(title.isNotEmpty()){
      label(g,title,r.getX()+10,r.getY()+3,r.getWidth()-20,20,13,true);
      if(identity==3||identity==8||identity==9||identity==11){
        g.setColour(glow().withAlpha(.48f));g.drawLine(r.getX()+10,r.getY()+24,r.getRight()-10,r.getY()+24,.8f);
      }else if(identity==0||identity==4||identity==10){
        g.setColour(glow().withAlpha(.42f));g.drawLine(r.getX()+10,r.getY()+4,r.getX()+34,r.getY()+4,1.5f);
      }
    }
  }
  void label(Graphics& g,const String& s,float x,float y,float w,float h,float size=14,bool left=false)const{
    g.setColour(ink());g.setFont(Font("Segoe UI",size,Font::bold));
    g.drawFittedText(s,Rectangle<float>(x,y,w,h).toNearestInt(),left?Justification::centredLeft:Justification::centred,1,.78f);
  }
  void brandMark(Graphics& g,float x,float y,float w,float h,const String& title,const String& sub)const{
    Path crown;crown.startNewSubPath(x,y+h*.28f);crown.lineTo(x+w*.22f,y+h*.63f);
    crown.lineTo(x+w*.5f,y);crown.lineTo(x+w*.78f,y+h*.63f);crown.lineTo(x+w,y+h*.28f);
    crown.lineTo(x+w*.87f,y+h*.84f);crown.lineTo(x+w*.13f,y+h*.84f);crown.closeSubPath();
    auto gold=glow();g.setGradientFill(ColourGradient(gold.brighter(.65f),x,y,gold.darker(.62f),x+w,y+h,false));g.fillPath(crown);
    g.setColour(gold);g.drawLine(x+w*.13f,y+h*.94f,x+w*.87f,y+h*.94f,1.5f);
    g.fillEllipse(x+w*.46f,y-1,w*.08f,w*.08f);
    g.setColour(ink());g.setFont(Font(identity==7||identity==2?"Segoe UI":"Georgia",20.f,Font::plain));
    g.drawFittedText(title.toUpperCase(),Rectangle<float>(x+w+10,y-3,205,26).toNearestInt(),Justification::centredLeft,1,.72f);
    g.setFont(Font("Segoe UI",10.f,Font::bold).withExtraKerningFactor(.14f));g.setColour(quiet());
    g.drawFittedText(sub.toUpperCase(),Rectangle<float>(x+w+10,y+23,205,17).toNearestInt(),Justification::centredLeft,1,.75f);
  }
  Rectangle<int> at(Rectangle<int> r,float x,float y,float w,float h)const{
    return Rectangle<float>(r.getX()+r.getWidth()*x/1000,r.getY()+r.getHeight()*y/600,r.getWidth()*w/1000,r.getHeight()*h/600).toNearestInt();
  }
  void place(Component& c,Rectangle<int> r,float x,float y,float w,float h)const{c.setBounds(at(r,x,y,w,h));}
  void vu(Graphics& g,Rectangle<float> r,float db,String title="GAIN REDUCTION  /  dB")const{
    g.setColour(Colour(0xff161310));g.fillRoundedRectangle(r,9);
    auto q=r.reduced(7);g.setGradientFill(ColourGradient(Colour(0xffffd28a),q.getCentreX(),q.getBottom(),Colour(0xff91602d),q.getCentreX(),q.getY(),true));
    g.fillRoundedRectangle(q,5);texture(g,q,.28f);
    Graphics::ScopedSaveState state(g);g.reduceClipRegion(q.toNearestInt());
    float cx=q.getCentreX(),cy=q.getBottom()-14,rad=jmin(q.getWidth()*.46f,q.getHeight()*1.03f);
    auto pt=[&](float t,float radius){float a=-.98f+1.96f*t;return Point<float>(cx+std::sin(a)*radius,cy-std::cos(a)*radius*.72f);};
    Path scale;for(int i=0;i<=60;++i){auto p=pt(i/60.f,rad);if(i)scale.lineTo(p);else scale.startNewSubPath(p);}
    g.setColour(Colour(0xff993e1e));g.strokePath(scale,PathStrokeType(2.5f));
    g.setFont(Font("Segoe UI",12.f,Font::bold));
    for(int i=0;i<=12;++i){
      auto p=pt(i/12.f,rad),z=pt(i/12.f,rad-(i%3==0?11:6));
      g.setColour(Colour(0xff2b1b10));g.drawLine(Line<float>(p,z),1.5f);
      if(i%3==0){auto l=pt(i/12.f,rad+13);g.drawText(String(-24+i*2),int(l.x)-16,int(l.y)-8,32,16,Justification::centred);}
    }
    auto needle=pt(jlimit(0.f,1.f,(db+24)/24),rad-5);
    g.setColour(Colour(0xff392315));g.drawLine(cx,cy,needle.x,needle.y,2);g.fillEllipse(cx-4,cy-4,8,8);
    g.setFont(Font("Segoe UI",10.f,Font::bold));g.drawText(title,q.toNearestInt().removeFromBottom(18),Justification::centred);
    if(q.getWidth()>140)for(float x:{q.getX()+5,q.getRight()-5})screw(g,x,q.getY()+5,2.5f);
  }
  void fillUnder(Graphics& g,const Path& line,float baseline,Rectangle<float> plot,float opacity=.30f)const{
    if(line.isEmpty()||plot.isEmpty())return;
    Graphics::ScopedSaveState state(g);g.reduceClipRegion(plot.toNearestInt());
    Path fill(line);auto end=line.getCurrentPosition();fill.lineTo(end.x,baseline);fill.lineTo(line.getBounds().getX(),baseline);fill.closeSubPath();
    ColourGradient field(glow().withAlpha(opacity),0,plot.getY(),glow().withAlpha(.025f),0,plot.getBottom(),false);
    if(identity==7)field=ColourGradient(Colour(0xffa135df).withAlpha(opacity),0,plot.getY(),Colour(0xffff826e).withAlpha(opacity),0,plot.getBottom(),false);
    g.setGradientFill(field);g.fillPath(fill);
  }
  Font getComboBoxFont(ComboBox& box)override{return Font("Segoe UI",box.getWidth()<100?11.f:13.f,Font::plain);}
  void drawComboBox(Graphics& g,int w,int h,bool down,int,int,int,int,ComboBox& b)override{
    auto r=b.getLocalBounds().toFloat().reduced(1);auto c=plate().darker(light()?.05f:.20f);
    g.setGradientFill(ColourGradient(c.brighter(.13f),0,0,c.darker(.19f),0,float(h),false));g.fillRoundedRectangle(r,4);
    g.setColour((b.isMouseOver()?glow():edge()));g.drawRoundedRectangle(r,4,1);
    Path p;float x=w-12.f,y=h*.5f;p.startNewSubPath(x-4,y-2);p.lineTo(x,y+2);p.lineTo(x+4,y-2);
    g.setColour(ink());g.strokePath(p,PathStrokeType(1.5f));
  }
  void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool hot,bool down)override{
    auto r=b.getLocalBounds().toFloat().reduced(1);auto c=plate().interpolatedWith(light()?Colours::white:Colours::black,light()?.18f:.20f);
    if(b.getToggleState()||hot)c=c.interpolatedWith(glow(),b.getToggleState()?.38f:.14f);
    g.setColour(Colours::black.withAlpha(.23f));g.fillRoundedRectangle(r.translated(0,1),4);
    g.setGradientFill(ColourGradient(c.brighter(.12f),0,0,c.darker(.15f),0,r.getBottom(),false));g.fillRoundedRectangle(r,4);
    g.setColour((b.getToggleState()?glow():edge()).withAlpha(down?1.f:.8f));g.drawRoundedRectangle(r,4,1);
  }
  void drawButtonText(Graphics& g,TextButton& b,bool,bool)override{
    g.setFont(Font("Segoe UI",13.f,Font::bold));g.setColour(b.isEnabled()?ink():quiet());
    g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(3,0),Justification::centred,1,.78f);
  }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Slider& s)override{
    if(w<8||h<8)return;
    float d=jmin(float(w),float(h))*.78f,cx=x+w*.5f,cy=y+h*.5f,rad=d*.5f;
    auto a=(identity==0&&s.getTooltip().containsIgnoreCase("Band 2")?Colour(0xffefb863):glow()).withAlpha(s.isEnabled()?1.f:.35f);
    bool knurled=identity==8||identity==9||identity==11||identity==2;
    bool minimal=identity==4||identity==6||identity==7;
    for(int i=0;i<=12;++i){float t=start+(end-start)*i/12;
      g.setColour(quiet().withAlpha(i%3==0?.85f:.55f));g.drawLine(cx+std::sin(t)*(rad+3),cy-std::cos(t)*(rad+3),cx+std::sin(t)*(rad+(i%3==0?8:5)),cy-std::cos(t)*(rad+(i%3==0?8:5)),1);}
    Path arc;arc.addCentredArc(cx,cy,rad+1,rad+1,0,start,start+v*(end-start),true);
    g.setColour(a.withAlpha(.20f));g.strokePath(arc,PathStrokeType(4.5f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setColour(a);g.strokePath(arc,PathStrokeType(2.2f,PathStrokeType::curved,PathStrokeType::rounded));
    auto r=Rectangle<float>(cx-rad+3,cy-rad+3,d-6,d-6);
    g.setColour(Colours::black.withAlpha(.58f));g.fillEllipse(r.translated(0,3));
    g.setGradientFill(ColourGradient(Colour(0xffaaa39a),r.getX(),r.getY(),Colour(0xff201f1d),r.getRight(),r.getBottom(),false));g.fillEllipse(r);
    if(knurled){
      for(int i=0;i<48;++i){float t=float(i)*6.2831853f/48;
        g.setColour(Colour(0xff151311).withAlpha(.75f));g.drawLine(cx+std::sin(t)*(rad-5),cy+std::cos(t)*(rad-5),cx+std::sin(t)*(rad-9),cy+std::cos(t)*(rad-9),1.3f);}
    }
    r=r.reduced(knurled?6.f:3.f);
    g.drawImage(cap,r);
    g.setColour(Colours::white.withAlpha(.25f));g.drawEllipse(r.reduced(1),1);
    float t=start+v*(end-start);g.setColour(light()?Colour(0xff39291e):a);
    g.drawLine(cx+std::sin(t)*rad*.43f,cy-std::cos(t)*rad*.43f,cx+std::sin(t)*rad*.78f,cy-std::cos(t)*rad*.78f,2.8f);
  }
};
}
