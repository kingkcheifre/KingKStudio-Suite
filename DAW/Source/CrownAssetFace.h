#pragma once
#include "Suite.h"
#include "CrownLayerPaint.h"
#include "CrownTiaraDial.h"
namespace kks {
using namespace juce;

// Reference faceplate, with independent hit targets and live displays above it.
struct CrownAssetFace final : Suite::CrownFace {
  struct Caption { Rectangle<int> bounds; String text; };
  std::vector<Caption> captions;
  int number=0,sourceHeight=768;
  var layout;
  Image faceImage,rim,cap,source,neutralSource,dialSource;
  mutable Image cachedFace,cachedFaceSource;
  mutable int cachedFaceW=0,cachedFaceH=0;
  bool showArt=true;
  explicit CrownAssetFace(int identity,int n):Suite::CrownFace(identity),number(n) {
    int size=0;
    if(auto* p=BinaryData::getNamedResource("CrownArtLayouts_json",size)) {
      auto all=JSON::parse(String::fromUTF8(p,size));
      if(auto* a=all.getArray())for(auto& item:*a)
        if(int(item["n"])==number){layout=item;sourceHeight=int(item["h"]);break;}
    }
    auto load=[&](const char* suffix){
      String key="CrownArt"+String(number).paddedLeft('0',2)+suffix+"_png";
      int bytes=0;auto* p=BinaryData::getNamedResource(key.toRawUTF8(),bytes);
      return p?ImageFileFormat::loadFrom(p,bytes):Image();
    };
    faceImage=load("Face");rim=load("Rim");cap=load("Cap");source=load("Source");dialSource=source;
    if(number==9&&source.isValid()){
      // Remove only the blue illumination in the rotary rims.
      neutralSource=source.createCopy();
      int n=0;if(auto* data=BinaryData::getNamedResource("CrownRoyalLayouts_json",n)){
        auto controls=JSON::parse(String::fromUTF8(data,n))[Identifier("9")]["controls"];
        if(auto* list=controls.getArray())for(auto& c:*list)if(c["k"].toString()=="d"){
          int cx=int(c["x"]),cy=int(c["y"]),rad=int(c["r"]);
          for(int y=jmax(0,cy-rad);y<jmin(source.getHeight(),cy+rad);++y)
            for(int x=jmax(0,cx-rad);x<jmin(source.getWidth(),cx+rad);++x){
              float d=std::hypot(float(x-cx),float(y-cy))/rad;if(d<.77f||d>1.f)continue;
              auto col=source.getPixelAt(x,y);
              if(col.getBlue()>col.getRed()+15&&col.getBlue()>col.getGreen()+3){
                auto grey=col.getBrightness();neutralSource.setPixelAt(x,y,Colour::fromFloatRGBA(grey*.45f,grey*.45f,grey*.45f,col.getFloatAlpha()));
              }
            }
        }
      }
    }
  }
  static int at(const var& a,int i){return int(a[i]);}
  Rectangle<int> box(int x,int y,int w,int h,Rectangle<int> bounds)const {
    auto xx=[&](int v){return bounds.getX()+roundToInt(bounds.getWidth()*v/1536.);};
    auto yy=[&](int v){return bounds.getY()+roundToInt(bounds.getHeight()*v/double(sourceHeight));};
    return {xx(x),yy(y),jmax(1,xx(x+w)-xx(x)),jmax(1,yy(y+h)-yy(y))};
  }
  Rectangle<int> box(const var& a,Rectangle<int> bounds)const {
    return box(at(a,0),at(a,1),at(a,2),at(a,3),bounds);
  }
  void drawFace(Graphics& g,Rectangle<int> bounds)const{
    if(!faceImage.isValid()){face(g,bounds.toFloat());return;}
    Graphics::ScopedSaveState saved(g);
    float scale=jmax(1.f,g.getInternalContext().getPhysicalPixelScaleFactor());
    int w=jmin(faceImage.getWidth(),jmax(1,roundToInt(bounds.getWidth()*scale)));
    int h=jmin(faceImage.getHeight(),jmax(1,roundToInt(bounds.getHeight()*scale)));
    if(w!=cachedFaceW||h!=cachedFaceH||cachedFaceSource!=faceImage){
      cachedFace=faceImage.rescaled(w,h,Graphics::highResamplingQuality);
      cachedFaceSource=faceImage;cachedFaceW=w;cachedFaceH=h;
    }
    g.setImageResamplingQuality(Graphics::mediumResamplingQuality);
    g.drawImage(cachedFace,bounds.toFloat());
    if(!original){
      // Retain artwork luminance while following the selected theme accent.
      g.setColour(glow().withAlpha(.10f));g.fillRect(bounds);
    }
  }
  void primary(Rectangle<int> bounds,std::function<Component*(int,bool)> control,
               std::function<String(int)> name){
    captions.clear();
    auto add=[&](const var& item,bool dial){
      int id=at(item,0);auto* c=control(id,dial);if(!c)return;
      Rectangle<int> r;
      if(dial){
        int x=at(item,1),y=at(item,2),rad=at(item,3),outer=rad+jmin(12,roundToInt(rad*.15));
        r=box(x-outer,y-outer,2*outer,2*outer,bounds);
        auto* slider=dynamic_cast<Slider*>(c);
        if(slider){
          auto& p=slider->getProperties();
          p.set("assetLinear",false);slider->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
          // These adapted parameters occupy areas that contained switches or
          // sliders in the reference. Use a genuine same-faceplate dial crop
          // so the control never picks up fragments of those graphics.
          bool alternate=(number==5&&(id==6||id==7))||
                         (number==6&&id==6)||(number==10&&id==6);
          auto art=(number==12&&id==3)?layout["d"][2]:alternate?layout["d"][0]:item;
          p.set("artX",at(art,1));p.set("artY",at(art,2));p.set("artR",at(art,3));
          p.set("artAngle",art.size()>4?art[4]:var(0));
        }
        // Reserve a value line beneath the actual artwork's knob centre.
        r.setHeight(r.getHeight()+17);
      }else r=box(at(item,1),at(item,2),at(item,3),at(item,4),bounds);
      c->setBounds(r);c->setVisible(true);
      if(!(number==4&&id==1))
        captions.push_back({{r.getX()-8,r.getY()-17,r.getWidth()+16,16},name(id)});
    };
    if(auto* a=layout["d"].getArray())for(auto& v:*a)add(v,true);
    if(auto* a=layout["c"].getArray())for(auto& v:*a)add(v,false);
    if(auto* a=layout["l"].getArray())for(auto& v:*a){
      int id=at(v,0);auto* c=control(id,true);auto* s=dynamic_cast<Slider*>(c);
      if(!s)continue;
      s->getProperties().set("assetLinear",true);s->setSliderStyle(Slider::LinearHorizontal);
      auto r=box(at(v,1),at(v,2),at(v,3),at(v,4),bounds);r.setHeight(r.getHeight()+17);
      s->setBounds(r);s->setVisible(true);captions.push_back({{r.getX(),r.getY()-17,r.getWidth(),16},name(id)});
    }
  }
  void advanced(Rectangle<int> bounds,int count,std::function<Component*(int,bool)> control,
                std::function<String(int)> name){
    captions.clear();int cols=4,rows=(count+cols-1)/cols;
    int top=54,cw=bounds.getWidth()/cols,ch=(bounds.getHeight()-top-8)/jmax(1,rows);
    for(int i=0;i<count;++i){
      auto* c=control(i,false);if(!c)continue;
      if(auto* s=dynamic_cast<Slider*>(c)){
        s->getProperties().set("assetLinear",false);s->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
      }
      int x=(i%cols)*cw,y=top+(i/cols)*ch;
      captions.push_back({{x+3,y,cw-6,18},name(i)});
      if(dynamic_cast<Slider*>(c))c->setBounds(x+8,y+19,cw-16,jmax(20,ch-21));
      else c->setBounds(x+12,y+23,cw-24,jmin(32,ch-24));
      c->setVisible(true);
    }
  }
  void drawCaptions(Graphics& g)const{
    g.setFont(Font("Segoe UI",11.f,Font::bold));
    g.setColour(original&&light()?Colour(0xff30271f):Colour(0xffe9dfd0));
    for(auto& c:captions)g.drawFittedText(c.text.toUpperCase(),c.bounds,Justification::centred,1,.72f);
  }
  void header(Rectangle<int> bounds,Component& bank,Component& save,Component& bypass,Component& more){
    bank.setBounds(box(layout["header"],bounds));
    auto r=box(layout["actions"],bounds);
    save.setBounds(r.removeFromLeft(r.getWidth()/3).reduced(2));
    bypass.setBounds(r.removeFromLeft(r.getWidth()/2).reduced(2));
    more.setBounds(r.reduced(2));
  }
  void advancedHeader(Rectangle<int> b,Component& bank,Component& save,Component& bypass,
                      Component& more,Component& theme){
    bank.setBounds(12,8,b.getWidth()/3,32);
    save.setBounds(b.getWidth()/3+18,8,60,32);
    bypass.setBounds(b.getWidth()/3+84,8,70,32);
    more.setBounds(b.getWidth()-220,8,92,32);
    theme.setBounds(b.getWidth()-124,8,120,32);
  }
  Slider::SliderLayout getSliderLayout(Slider& s)override{
    if(showArt&&bool(s.getProperties().getWithDefault("layeredDial",false))){
      Slider::SliderLayout l;auto b=s.getLocalBounds();
      if(bool(s.getProperties().getWithDefault("assetLinear",false))){
        int pad=jmax(3,roundToInt(b.getHeight()*.27f));
        l.sliderBounds=b.reduced(pad,0);
      }else l.sliderBounds=b;
      l.textBoxBounds={};return l;
    }
    if(!showArt||!bool(s.getProperties().getWithDefault("assetDial",false)))
      return Suite::CrownFace::getSliderLayout(s);
    auto b=s.getLocalBounds();Slider::SliderLayout l;
    if(bool(s.getProperties().getWithDefault("exactArt",false))){
      l.sliderBounds=b;
      if(bool(s.getProperties().getWithDefault("assetLinear",false))){
        auto& p=s.getProperties();
        int tw=int(p.getWithDefault("thumbW",0)),sw=int(p.getWithDefault("trackW",1));
        int pad=tw>0?jmax(1,roundToInt(b.getWidth()*.5*tw/sw)):0;
        l.sliderBounds=b.reduced(pad,0);
      }
      l.textBoxBounds={};return l;
    }
    int textH=jmin(17,b.getHeight()/4);
    int d=jmin(b.getWidth(),jmax(1,b.getHeight()-textH));
    l.sliderBounds=bool(s.getProperties().getWithDefault("assetLinear",false))
      ?Rectangle<int>(9,0,jmax(1,b.getWidth()-18),b.getHeight()-textH)
      :Rectangle<int>((b.getWidth()-d)/2,0,d,d);
    int tw=jmin(b.getWidth(),90);
    l.textBoxBounds={(b.getWidth()-tw)/2,b.getHeight()-textH,tw,textH};
    return l;
  }
  void drawLabel(Graphics& g,Label& l)override{
    auto* s=dynamic_cast<Slider*>(l.getParentComponent());
    if(!showArt||!s||!bool(s->getProperties().getWithDefault("assetDial",false))){
      Suite::CrownFace::drawLabel(g,l);return;
    }
    if(l.isBeingEdited())return;
    g.setColour(original&&light()?Colour(0xff28211c):Colour(0xffeee2d2));
    g.setFont(Font("Segoe UI",11.f,Font::bold));
    g.drawFittedText(l.getText(),l.getLocalBounds().reduced(2,0),Justification::centred,1,.75f);
  }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float start,float end,Slider& s)override{
    if(showArt&&bool(s.getProperties().getWithDefault("layeredDial",false))){
      auto& p=s.getProperties();
      float ratio=float(p.getWithDefault("dialRatio",1.f));
      float d=jmin(float(w),float(h))*ratio;
      auto area=Rectangle<float>(x+(w-d)*.5f,y+(h-d)*.5f,d,d);
      if(number==3){
        static constexpr uint32 colours[]={0xffc58ae8,0xff52cadf,0xffe6c574,0xffe6a65d,0xffe77fa9};
        int band=int(s.getProperties().getWithDefault("tiaraBand",-1));
        drawTiaraDial(g,area,v,start,end,band>=0&&band<5?Colour(colours[band]):glow());
      }else if(number==9&&int(p.getWithDefault("artX",0))==813){
        Graphics::ScopedSaveState saved(g);
        g.setGradientFill(ColourGradient(Colour(0xff26323a),area.getX(),area.getY(),Colour(0xff0b151c),area.getRight(),area.getBottom(),false));
        g.fillEllipse(area);g.setColour(Colour(0xff526774));g.drawEllipse(area.reduced(1),2);
        float a=start+v*(end-start),cx=area.getCentreX(),cy=area.getCentreY(),r=d*.5f;
        Path arc;arc.addCentredArc(cx,cy,r*.92f,r*.92f,0,start,a,true);
        g.setColour(glow());g.strokePath(arc,PathStrokeType(jmax(1.f,r*.07f),PathStrokeType::curved,PathStrokeType::rounded));
        g.setColour(Colour(0xffdce8ef));g.setFont(Font("Segoe UI",d*.12f,Font::plain));
        g.drawFittedText(String(float(p.getWithDefault("liveReduction",0)),1)+" dB",
          area.withHeight(d*.25f).withY(cy-d*.07f).toNearestInt(),Justification::centred,1);
        g.setFont(Font("Segoe UI",d*.085f,Font::plain));
        g.drawFittedText(String(float(p.getWithDefault("liveSpeed",0)),1)+" s",
          area.withHeight(d*.15f).withY(cy+d*.20f).toNearestInt(),Justification::centred,1);
      }else crownLayerDial(g,area,v,start,end,dialSource,int(p["artX"]),int(p["artY"]),int(p["artR"]),float(p["artAngle"]),glow());
      return;
    }
    if(!showArt||!rim.isValid()||!cap.isValid()||!bool(s.getProperties().getWithDefault("assetDial",false))){
      Suite::CrownFace::drawRotarySlider(g,x,y,w,h,v,start,end,s);return;
    }
    float d=float(jmin(w,h)),cx=x+w*.5f,cy=y+h*.5f;
    auto r=Rectangle<float>(cx-d*.5f,cy-d*.5f,d,d);
    if(number==9&&neutralSource.isValid()&&int(s.getProperties().getWithDefault("artX",0))!=813&&bool(s.getProperties().getWithDefault("exactArt",false))){
      auto& p=s.getProperties();int sx=int(p["artX"]),sy=int(p["artY"]),rad=int(p["artR"]);
      auto crop=neutralSource.getClippedImage({sx-rad,sy-rad,rad*2,rad*2});
      Graphics::ScopedSaveState state(g);Path disc;disc.addEllipse(r);g.reduceClipRegion(disc);
      g.drawImage(crop,r);
      {
        Graphics::ScopedSaveState capState(g);Path cp;cp.addEllipse(r.reduced(d*.115f));g.reduceClipRegion(cp);
        g.addTransform(AffineTransform::rotation(start+v*(end-start)-float(p["artAngle"]),cx,cy));
        g.drawImage(crop,r);
      }
      float radius=d*.445f;
      Path arc;arc.addCentredArc(cx,cy,radius,radius,0,start,start+v*(end-start),true);
      g.setColour(Colour(0xff28aaff).withAlpha(.25f));g.strokePath(arc,PathStrokeType(d*.055f,PathStrokeType::curved,PathStrokeType::rounded));
      g.setColour(Colour(0xff28aaff));g.strokePath(arc,PathStrokeType(d*.028f,PathStrokeType::curved,PathStrokeType::rounded));
      return;
    }
    if(number==9&&int(s.getProperties().getWithDefault("artX",0))==813){
      // This control is a stationary readout inside a rotary ring. Keep the
      // lettering upright while the indicator follows the parameter.
      auto crop=faceImage.getClippedImage({677,410,272,272});
      Graphics::ScopedSaveState saved(g);Path disc;disc.addEllipse(r);g.reduceClipRegion(disc);
      g.drawImage(crop,r);
      float a=start+s.valueToProportionOfLength(s.getValue())*(end-start);
      g.setColour(glow());g.drawLine(cx+std::sin(a)*d*.43f,cy-std::cos(a)*d*.43f,
        cx+std::sin(a)*d*.48f,cy-std::cos(a)*d*.48f,2.5f);
      g.setColour(Colour(0xffe2eff7));g.setFont(Font("Segoe UI",d*.125f,Font::plain));
      g.drawFittedText(String(float(s.getProperties().getWithDefault("liveReduction",0)),1)+" dB",
        r.withY(cy-d*.12f).withHeight(d*.24f).reduced(d*.12f,0).toNearestInt(),Justification::centred,1);
      g.setFont(Font("Segoe UI",d*.085f,Font::plain));
      g.drawFittedText(String(float(s.getProperties().getWithDefault("liveSpeed",0)),1)+" s",
        r.withY(cy+d*.21f).withHeight(d*.14f).toNearestInt(),Justification::centred,1);
      return;
    }
    if(bool(s.getProperties().getWithDefault("exactArt",false))&&source.isValid()){
      auto& p=s.getProperties();int sx=int(p["artX"]),sy=int(p["artY"]),rad=int(p["artR"]);
      auto crop=source.getClippedImage({sx-rad,sy-rad,2*rad,2*rad});
      Graphics::ScopedSaveState saved(g);Path rimPath;rimPath.addEllipse(r);g.reduceClipRegion(rimPath);
      g.drawImage(crop,r);
      Path cap;cap.addEllipse(r.reduced(d*.10f));g.reduceClipRegion(cap);
      g.addTransform(AffineTransform::rotation(start+v*(end-start)-float(p["artAngle"]),cx,cy));
      g.drawImage(crop,r);return;
    }
    if(source.isValid()&&s.getProperties().contains("artR")){
      auto& p=s.getProperties();
      int sx=int(p["artX"]),sy=int(p["artY"]),rad=int(p["artR"]),outer=rad+jmin(12,roundToInt(rad*.15));
      auto crop=source.getClippedImage({sx-outer,sy-outer,2*outer,2*outer});
      if(crop.isValid()){
        Graphics::ScopedSaveState all(g);
        Path disc;disc.addEllipse(r);g.reduceClipRegion(disc);
        g.drawImage(crop,r);
        float cr=d*.5f*(.78f*rad/outer);
        Path capClip;capClip.addEllipse(cx-cr,cy-cr,cr*2,cr*2);
        g.reduceClipRegion(capClip);
        g.addTransform(AffineTransform::rotation(start+v*(end-start)-float(p["artAngle"]),cx,cy));
        g.drawImage(crop,r);
        return;
      }
    }
    g.drawImage(rim,r);
    static constexpr float angles[]={0,.65f,-.22f,0,0,-.25f,.65f,0,0,.6f,.6f,.65f,.65f};
    {
      Graphics::ScopedSaveState state(g);
      float angle=start+v*(end-start)-angles[number];
      g.addTransform(AffineTransform::rotation(angle,cx,cy));g.drawImage(cap,r);
    }
    if(!s.isEnabled()){g.setColour(Colours::black.withAlpha(.35f));g.fillEllipse(r.reduced(d*.12f));}
  }
  void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,
                        Slider::SliderStyle style,Slider& s)override{
    if(showArt&&number==12&&bool(s.getProperties().getWithDefault("assetLinear",false))){
      auto track=Rectangle<float>(float(x),y+h*.30f,float(w),jmax(4.f,h*.40f));
      g.setColour(Colour(0xff31261c));g.fillRoundedRectangle(track,track.getHeight()*.45f);
      g.setColour(Colour(0xff88715a));g.drawRoundedRectangle(track,track.getHeight()*.45f,1.2f);
      auto fill=track.withWidth(jlimit(0.f,track.getWidth(),pos-x));
      if(fill.getWidth()>0){Graphics::ScopedSaveState clip(g);Path p;p.addRoundedRectangle(track,track.getHeight()*.45f);g.reduceClipRegion(p);
        g.setGradientFill(ColourGradient(Colour(0xffffd47e),0,track.getY(),Colour(0xffad671c),0,track.getBottom(),false));g.fillRect(fill);}
      auto thumb=Rectangle<float>(pos-jmax(3.f,h*.12f),y+1,jmax(6.f,h*.24f),jmax(4.f,h-2.f));
      g.setGradientFill(ColourGradient(Colour(0xffe3d6c4),thumb.getX(),0,Colour(0xff796a56),thumb.getRight(),0,false));
      g.fillRoundedRectangle(thumb,2.5f);g.setColour(Colour(0xff6c5b46));g.drawRoundedRectangle(thumb,2.5f,1);
      return;
    }
    if(showArt&&bool(s.getProperties().getWithDefault("layeredDial",false))){
      auto track=Rectangle<float>(float(x),y+h*.25f,float(w),jmax(3.f,h*.50f));
      g.setColour(Colour(0xff0a1519));g.fillRoundedRectangle(track,track.getHeight()*.45f);
      g.setColour(Colour(0xff425459));g.drawRoundedRectangle(track,track.getHeight()*.45f,1);
      auto fill=track.withWidth(jlimit(0.f,track.getWidth(),pos-x));
      if(fill.getWidth()>1){g.setColour(glow());g.fillRoundedRectangle(fill,track.getHeight()*.4f);}
      float tw=jmax(5.f,h*.28f);
      auto thumb=Rectangle<float>(pos-tw*.5f,y+1,tw,jmax(3.f,h-2.f));
      g.setGradientFill(ColourGradient(Colour(0xffdce1df),thumb.getX(),thumb.getY(),Colour(0xff66777a),thumb.getRight(),thumb.getBottom(),false));
      g.fillRoundedRectangle(thumb,2);return;
    }
    if(showArt&&source.isValid()&&bool(s.getProperties().getWithDefault("exactArt",false))){
      auto& p=s.getProperties();
      int tx=int(p.getWithDefault("thumbX",0)),ty=int(p.getWithDefault("thumbY",0));
      int tw=int(p.getWithDefault("thumbW",0)),th=int(p.getWithDefault("thumbH",0));
      int sx=int(p["trackX"]),sy=int(p["trackY"]),sw=int(p["trackW"]),sh=int(p["trackH"]);
      if(tw>0&&th>0&&sw>tw&&sh>0){
        float cy=y+h*.5f,hh=jmin(float(h),float(sh)*w/(sw-tw));
        auto track=Rectangle<float>(float(x),cy-hh*.5f,float(w),hh);
        if(number==11||number==12){
          auto groove=track.reduced(0.f,hh*.15f);
          if(number==11)groove=groove.withLeft(0.f).withRight(float(s.getWidth()));
          g.setColour(number==11?Colour(0xff717989):Colour(0xff241b13));
          g.fillRoundedRectangle(groove,hh*.35f);
          auto fill=groove.withWidth(jlimit(0.f,groove.getWidth(),pos-groove.getX()));
          if(number==11&&int(p.getWithDefault("parameterId",0))==105)
            fill=groove.withLeft(jlimit(groove.getX(),groove.getRight(),pos));
          if(fill.getWidth()>0){
            Graphics::ScopedSaveState clip(g);Path p;p.addRoundedRectangle(groove,hh*.35f);g.reduceClipRegion(p);
            Colour low=number==11?Colour(0xffdf424f):Colour(0xffb36d22);
            Colour high=number==11?Colour(0xffff8386):Colour(0xffffd47d);
            g.setGradientFill(ColourGradient(high,fill.getCentreX(),fill.getY(),low,fill.getCentreX(),fill.getBottom(),false));
            g.fillRect(fill);
          }
        }else{
          auto empty=source.getClippedImage({sx+2,sy,2,sh});
          auto filled=source.getClippedImage({sx+sw-3,sy,2,sh});
          g.drawImage(empty,track);
          if(pos>x)g.drawImage(filled,track.withWidth(jmin(float(w),pos-x)));
        }
        float ww=float(tw)*w/(sw-tw),height=jmin(float(h),ww*th/tw);
        auto thumb=Rectangle<float>(pos-ww*.5f,cy-height*.5f,ww,height);
        Graphics::ScopedSaveState state(g);Path shape;if(number==12||number==11)shape.addEllipse(thumb);else shape.addRoundedRectangle(thumb,3.f);g.reduceClipRegion(shape);
        g.drawImage(source.getClippedImage({tx,ty,tw,th}),thumb);return;
      }
    }    if(!showArt||!source.isValid()||!bool(s.getProperties().getWithDefault("assetLinear",false))){
      Suite::CrownFace::drawLinearSlider(g,x,y,w,h,pos,0,0,style,s);return;
    }
    auto empty=source.getClippedImage(number==12?Rectangle<int>(423,671,77,12):Rectangle<int>(308,684,49,16));
    auto fill=source.getClippedImage(number==12?Rectangle<int>(157,671,195,12):Rectangle<int>(85,684,160,16));
    auto thumb=source.getClippedImage(number==12?Rectangle<int>(357,653,44,45):Rectangle<int>(262,674,28,37));
    float cy=y+h*.5f,tw=jmin(14.f,h*.7f);
    g.drawImage(empty,Rectangle<float>(float(x),cy-h*.2f,float(w),h*.4f));
    if(pos>x)g.drawImage(fill,Rectangle<float>(float(x),cy-h*.2f,jmin(float(w),pos-x),h*.4f));
    g.drawImage(thumb,Rectangle<float>(pos-tw*.5f,cy-h*.44f,tw,h*.88f));
  }
};

inline void assetDial(Slider& s){
  s.getProperties().set("assetDial",true);
  s.setTextBoxStyle(Slider::TextBoxBelow,false,80,16);
}
}
