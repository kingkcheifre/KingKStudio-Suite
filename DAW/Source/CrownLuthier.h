// Body plates are transparent 1024 x 512 cells. All hardware, animation and
// pointer coordinates use the same physical scale, in a 1200 x 420 frame.
struct Luthier {
  int count; bool bass;
  bool fixed()const{return !bass&&count==6;}
  float nut()const{return bass?984-(count-4)*8.f:fixed()?1015.f:1020.f;}
  float saddle()const{return bass?84.f:fixed()?197.f:189.f;}
  float fret(float n)const{return saddle()+(nut()-saddle())*std::exp2(-n/12.f);}
  float wire(int i,float x)const{
    float t=(nut()-x)/(nut()-saddle());
    return 210+(.5f*(count-1)-i)*(bass?9.2f+11.4f*t:8.15f+4.1f*t);
  }
  int finger(float x)const{for(int i=0;i<=24;i++)if(x>=fret(float(i)))return i;return -1;}
  int row(float x,float y)const{
    if(x<fret(24)||x>nut()+20)return -1;
    for(int i=0;i<count;i++)if(std::abs(y-wire(i,x))<=(wire(0,x)-wire(1,x))*.5f)return i;
    return -1;
  }
  template<class T> static int light(const T& engine,const typename T::Voice& v){
    double bend=engine.bend+engine.noteBend[v.note];
    if(v.art==12)bend+=.29*std::sin(35*v.age)*jmin(1.,v.age*7.);
    int age=jlimit(0,1023,int(v.age*200)),pitch=jlimit(0,255,128+roundToInt(bend*5));
    return (v.note+1)|(v.art<<8)|(age<<13)|(pitch<<23);
  }
  struct Hardware {int pickups=0,tuners=0,saddles=0,strings=0;};
  Hardware draw(Graphics& g)const{
    Hardware parts;
    const float s=saddle(),u=nut(),start=fret(24)-10;
    const int cell=bass?2:fixed()?0:1;
    auto plate=ImageCache::getFromMemory(BinaryData::CrownBodies_png,BinaryData::CrownBodies_pngSize)
      .getClippedImage({0,cell*512,1024,512});
    float ratio=bass?.737f:.79f;
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImageTransformed(plate,AffineTransform::scale(ratio).translated(15-(bass?87:fixed()?146:139)*ratio,210-(bass?244:fixed()?255:252)*ratio));
    Colour cream(0xffead29f),dark(0xff151516),alloy(0xffb4b6b3);
    auto metal=[&](float x,float y,float w,float h,float radius=2.f){
      ColourGradient m(KksTheme::workspace(Colour(0xff21212a)),x,y,KksTheme::workspace(Colour(0xff393835)),x+w*.2f,y+h,false);
      m.addColour(.15,alloy);m.addColour(.27,Colours::white);m.addColour(.45,KksTheme::workspace(Colour(0xff474849)));m.addColour(.76,Colour(0xffded8ca));
      g.setGradientFill(m);g.fillRoundedRectangle(x,y,w,h,radius);
      g.setColour(dark);g.drawRoundedRectangle(x,y,w,h,radius,.8f);
    };
    auto pin=[&](float x,float y,float r){
      g.setGradientFill(ColourGradient(Colours::white,x-r*.43f,y-r*.52f,dark,x+r*.63f,y+r*.65f,true));
      g.fillEllipse(x-r,y-r,r*2,r*2);g.setColour(alloy);g.drawEllipse(x-r,y-r,r*2,r*2,.7f);
    };
    float half=wire(0,u)-210+6;
    Path head;head.startNewSubPath(u-2,210-half);
    if(bass){
      head.cubicTo(u+19,210-half,u+23,154,u+39,157);
      head.lineTo(1158,191);head.cubicTo(1218,205,1183,284,1141,248);
      head.cubicTo(1118,219,u+64,283,u+27,250);
    }else if(fixed()){
      head.cubicTo(u+23,182,u+22,157,u+31,156);
      head.lineTo(1168,185);head.lineTo(1150,236);head.lineTo(u+31,264);
    }else{
      head.lineTo(u+24,153);head.quadraticTo(u+49,172,1153,169);
      head.cubicTo(1223,172,1172,244,u+48,263);head.lineTo(u+26,266);
    }
    head.quadraticTo(u+9,210+half,u-2,210+half);head.closeSubPath();
    Colour tint(bass?0xffebb35d:fixed()?0xff137a90:0xff18493e);
    g.setGradientFill(ColourGradient(tint.brighter(.4f),u,164,tint.darker(bass?.22f:1.6f),u+18,255,false));
    g.fillPath(head);g.setColour(cream);g.strokePath(head,PathStrokeType(2));
    g.setColour(bass?dark:cream);g.setFont(FontOptions(13.f,Font::bold));
    g.drawText("CROWN",int(u)+40,bass?219:202,80,17,Justification::centred);
    Path neck;neck.startNewSubPath(start,wire(count-1,start)-7);neck.lineTo(u,210-half);
    neck.lineTo(u,210+half);neck.lineTo(start,wire(0,start)+7);neck.closeSubPath();
    g.setGradientFill(ColourGradient(KksTheme::workspace(Colour(0xff241813)),start,160,Colour(0xff614334),start,246,false));g.fillPath(neck);
    {
      Graphics::ScopedSaveState guard(g);g.reduceClipRegion(neck);Random grain(6326);
      for(int i=0;i<450;i++){
        float x=start+grain.nextFloat()*(u-start),y=152+grain.nextFloat()*115;
        g.setColour((i%3?Colours::black:cream).withAlpha(.14f));g.drawLine(x,y,x+grain.nextFloat()*220,y+(210-y)*.14f,.71f);
      }
    }
    g.setColour(cream);g.strokePath(neck,PathStrokeType(bass?1.f:2.8f));
    g.setColour(Colour(0x995b3c2c));
    g.drawLine(start,wire(count-1,start)-5,u,210-half+2,1.5f);
    for(int f=0;f<=24;f++){
      float x=fret(f),y=wire(count-1,x)-5;
      metal(x-1,y,f?2.5f:6.f,420-2*y,.7f);
      g.setColour(Colour(0xffdbd6bf));g.drawLine(x,y,x,420-y,.92f);
      if(!f)continue;
      int octave=f%12;if(octave&&octave!=3&&octave!=5&&octave!=7&&octave!=9&&!(fixed()&&f==1))continue;
      float mid=(x+fret(f-1))*.5f;
      if(bass||!octave){
        for(int sign:{-1,1}){pin(mid,210+(octave?0:sign*11),4.8f);if(octave)break;}
      }else{
        float h=fixed()?(210-y)*.82f:10,w=jmin((fret(f-1)-x)*.38f,h*.42f);
        Path v;v.startNewSubPath(mid+w,210-h);v.lineTo(mid-w,210);v.lineTo(mid+w,210+h);v.lineTo(mid+.1f*w,210);v.closeSubPath();
        g.setColour(Colour(0xfff3edda));g.fillPath(v);
      }
    }
    for(float x:{s+(bass?84.f:65.f),start-(bass?35.f:34.f)}){
      float y=wire(count-1,x)-14;
      ++parts.pickups;
      g.setColour(KksTheme::workspace(Colour(0x90000000)));g.fillRoundedRectangle(x-(bass?11:27),y+4,bass?26:58,420-2*y,5);
      ColourGradient cover(KksTheme::workspace(Colour(0xff595759)),x,y,dark,x+6,420-y,false);
      cover.addColour(.12,KksTheme::workspace(Colour(0xff171616)));cover.addColour(.84,KksTheme::workspace(Colour(0xff302f30)));
      g.setGradientFill(cover);g.fillRoundedRectangle(x-(bass?13:29),y,bass?26:58,420-2*y,5);
      for(float sy:{y+6,414-y}){pin(x,sy,3);g.setColour(dark);g.drawLine(x-2,sy,x+2,sy,1);}
      g.setColour(alloy);g.drawRoundedRectangle(x-(bass?13:29),y,bass?26:58,420-2*y,5,1);
      for(int side:{-1,1}){
        float px=x+side*(bass?4:12);
        if(!bass){g.setColour(KksTheme::workspace(Colour(0xff28282a)));g.fillRoundedRectangle(px-11,y+5,22,410-2*y,8);}
        for(int i=0;i<count;i++)pin(px,wire(i,px),bass?2.6f:3.7f);
      }
    }

    float top=wire(count-1,s)-11;
    metal(s-(fixed()?10:bass?34:57),top,fixed()?22:bass?57:81,420-2*top,5);
    if(!bass&&!fixed()){
      metal(s-16,top-12,39,444-2*top,6);
      for(float y:{top-5,425-top})pin(s+14,y,6);
    }
    for(int i=0;i<count;i++){
      float y=wire(i,s),ny=wire(i,u);
      bool above=bass||i>=count/2;
      int index=above?count-1-i:i;
      float px=u+(bass?35.f:42.f)+index*(bass?((151.f+7.f*(count-4))/(count-1)):count==6?46.f:34.f);
      float py=bass?176+(px-u-35)*.189f:210+(above?-1:1)*(37-index*4.f);
      float end=py+(above?-32:32);
      metal(px-3,jmin(end,py),6,32);metal(px-11,end-6,22,12,5);
      if(bass){for(int j:{-1,1})pin(px+j*8,end-3,6.7f);pin(px,end-9,7);}
      ++parts.tuners;
      Path washer;washer.addPolygon({px,py},6,10.f,0.f);
      g.setColour(alloy);g.fillPath(washer);g.setColour(dark);g.strokePath(washer,PathStrokeType(1));
      pin(px,py,8);pin(px,py,5);
      ++parts.saddles;
      float height=bass?16.f:10.f;
      metal(s-(fixed()?7:16),y-height*.5f,fixed()?14:29,height);
      g.setColour(KksTheme::workspace(Colour(0xff323032)));g.drawLine(s-5,y,s+6,y,2);
      for(float offset:{-.28f,.28f})pin(s-3,y+height*offset,bass?2.4f:1.55f);
      if(bass)for(int j=0;j<5;j++)metal(s+13+j*1.8f,y-2,1.65f,4,.3f);
      if(!fixed())pin(s-(bass?24:44),y,5);
      float anchor=fixed()?s-74+i*1.6f:s-(bass?28:37);
      if(fixed())pin(anchor,y,5);
      float gauge=(bass?1.6f:.72f)+(count-1-i)*.29f;
      ++parts.strings;
      Path line;line.startNewSubPath(anchor,y);line.lineTo(s,y);line.lineTo(u,ny);line.lineTo(px,py);
      g.setColour(Colours::black.withAlpha(.76f));g.strokePath(line,PathStrokeType(gauge+1.2f));
      g.setColour(Colour(0xffe1dcd2));g.strokePath(line,PathStrokeType(gauge));
    }
    return parts;
  }
  void animate(Graphics& g,int i,int state,int f,Colour c)const{
    const int art=(state>>8)&31;
    float age=((state>>13)&1023)*.005f,bend=((state>>23)-128)*.2f;
    bool muted=(art>=1&&art<=3)||art==16||art==17;
    float pos=jmax(0.f,f-(art==9?3.f*jmax(0.f,1-age/.095f):0.f));
    float x=pos>0?fret(pos-.5f):nut()+6,y=wire(i,x)-jlimit(-6.f,6.f,bend*2.8f);
    float amp=(muted?2.f:4.f)*std::exp(-age*(muted?14.f:1.6f))*std::sin(43*age);
    Path string;string.startNewSubPath(saddle(),wire(i,saddle()));
    string.quadraticTo((saddle()+x)*.5f,(wire(i,saddle())+y)*.5f+amp*2,x,y);
    if(muted)c=Colour(0xffff905e);
    if(art==13)c=Colour(0xff85efff);
    g.setColour(c);g.strokePath(string,PathStrokeType(2.5f));
    if(muted)g.fillRoundedRectangle(saddle()+4,wire(i,saddle())-4,22,8,3);
    if(art==13)g.drawEllipse(x-10,y-10,20,20,2);
    g.setGradientFill(ColourGradient(c,x,y,c.withAlpha(0.f),x+21,y,true));g.fillEllipse(x-21,y-21,42,42);
    g.setColour(KksTheme::workspace(Colours::white));g.fillEllipse(x-5,y-5,10,10);
  }
};

