#pragma once
namespace hardware {
using namespace juce;
#define KKG_FACE(f) Typeface::createSystemTypefaceFor(BinaryData::f##_ttf, BinaryData::f##_ttfSize)
inline Typeface::Ptr face(int i)
{
    static Typeface::Ptr fonts[] = {
        KKG_FACE(MetalMania), KKG_FACE(BlackOpsOne), KKG_FACE(RussoOne), KKG_FACE(Rye),
        KKG_FACE(KaushanScript), KKG_FACE(BowlbyOneSC), KKG_FACE(ChakraPetch), KKG_FACE(Limelight),
        KKG_FACE(GreatVibes), KKG_FACE(Audiowide), KKG_FACE(AlfaSlabOne), KKG_FACE(CinzelDecorative),
        KKG_FACE(SairaStencilOne), KKG_FACE(Bungee), KKG_FACE(FasterOne), KKG_FACE(Shrikhand),
        KKG_FACE(Pacifico), KKG_FACE(Righteous), KKG_FACE(Lobster), KKG_FACE(UnicaOne), KKG_FACE(Monoton)
    };
    return fonts[i];
}
#undef KKG_FACE
inline void lettering(Graphics& g, int font, String name, Rectangle<float> box, bool warm, bool small=false)
{
    GlyphArrangement glyphs;
    glyphs.addLineOfText(Font(FontOptions(face(font)).withHeight(85)),name,0,0);
    Path mark;
    glyphs.createPath(mark);
    mark.applyTransform(mark.getTransformToScaleToFit(box,true));
    auto b=mark.getBounds();
    float depth=small ? .65f : jlimit(1.f,2.4f,b.getHeight()*.06f);
    g.setColour(Colour(0xff090907));
    g.strokePath(mark,PathStrokeType(depth*2,PathStrokeType::curved),AffineTransform::translation(0,depth));
    g.setColour(Colour(warm?0xff87582e:0xff676564));
    g.fillPath(mark,AffineTransform::translation(0,depth));
    ColourGradient metal(Colours::white,b.getX(),b.getY(),Colour(warm?0xffffdf9e:0xffeef2f5),b.getX(),b.getBottom(),false);
    metal.addColour(.52,Colour(warm?0xffefbd70:0xffc7cdd1));
    metal.addColour(.57,Colour(warm?0xffffe9bd:0xffffffff));
    g.setGradientFill(metal);
    g.fillPath(mark);
}
inline Image grille(const Image& art)
{
    auto clean=art.createCopy();
    Graphics g(clean);
    // Replace the entire baked-in inscription with matching mesh from the same enclosure.
    g.reduceClipRegion(59,71,852,144);
    auto mesh=art.getClippedImage({62,71,142,144});
    for(int i=0;i<6;i++)
        g.drawImageTransformed(mesh,AffineTransform::scale(i%2?-1.f:1.f,1.f)
            .translated(59.f+142.f*(i+i%2),71.f));
    ColourGradient shade(Colour(0xb5080706),485,135,Colour(0x00080706),810,135,true);
    g.setGradientFill(shade);
    g.fillAll();
    return clean;
}
inline void ampMark(Graphics& g, Rectangle<float> top, int model, String name)
{
    auto band=top.withTrimmedTop(top.getHeight()*.34f).withTrimmedBottom(top.getHeight()*.06f);
    constexpr float widths[]={.32f,.42f,.31f,.37f,.39f,.41f,.29f,.34f,.42f,.34f,.28f,.35f};
    auto box=band.withSizeKeepingCentre(top.getWidth()*widths[model],band.getHeight()*.59f);
    bool gold=model==3||model==4||model==5||model==11;
    if(model==1||model==6||model==9||model==11){
        auto plate=box.withHeight(jmin(box.getHeight(),box.getWidth()*.143f));
        plate.setCentre(box.getCentre());
        plate.expand(10,5);
        g.setColour(Colour(0xff131311)); g.fillRoundedRectangle(plate,4);
        g.setColour(Colour(gold?0xffc89e65:0xff989b9a)); g.drawRoundedRectangle(plate,4,1);
        for(float x:{plate.getX()+5,plate.getRight()-5}) g.fillEllipse(x-1,plate.getCentreY()-1,2,2);
        box=plate.reduced(11,5);
    }
    if(model==1||model==2||model==6||model==9) name=name.toUpperCase();
    lettering(g,model,name,box,gold);
}
inline void stomp(Graphics& g,Rectangle<float> r)
{
    float d=r.getWidth();
    g.setColour(Colour(0xff0e0e0f));g.fillEllipse(r.translated(0,d*.08f).expanded(1));
    for(int i=0;i<3;i++){
        auto b=r.reduced(i*d*.092f);
        ColourGradient steel(Colour(0xff393c40),b.getX(),b.getBottom(),Colour(0xff26282b),b.getRight(),b.getY(),false);
        steel.addColour(.18,Colour(0xffeceaea)); steel.addColour(.4,Colour(i==2?0xffacafb1:0xff55575a));
        steel.addColour(.68,Colour(0xfffafafa));steel.addColour(.79,Colour(0xffa3a5a8));
        g.setGradientFill(steel);g.fillEllipse(b);
        g.setColour(Colour(0xff343536));g.drawEllipse(b,.85f);
    }
}
}
