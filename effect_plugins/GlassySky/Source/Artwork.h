#pragma once
#include "Finish.h"

namespace sky::art
{
inline void title(Graphics& g)
{
    // Render lettering separately so the full banner stays free of baked text.
    GlyphArrangement glyphs;
    auto face=Font(FontOptions("Freestyle Script",148.f,Font::plain));
    if(!face.getTypefacePtr()->getName().containsIgnoreCase("Freestyle"))
        face=type(116.f,-.04f,true);
    glyphs.addLineOfText(face,"Glassy Sky",0,0);
    Path badge;
    glyphs.createPath(badge);
    badge.applyTransform(badge.getTransformToScaleToFit(368,110,424,144,true));
    for(int y=5;y>=1;--y)
    {
        g.setColour(Colour(0x27102034));
        g.fillPath(badge,AffineTransform::translation(0.f,(float)y));
    }
    g.setGradientFill(ColourGradient(Colours::white,0,135,Colour(0xffdaecff),0,249,false));
    g.fillPath(badge);
    g.strokePath(badge,PathStrokeType(1.1f,PathStrokeType::curved));
    for(int sign:{-1,1})
    {
        star(g,580+sign*28.f,99,3,paper);
        g.setColour(paper.withAlpha(.74f));
        g.drawLine(580+sign*150.f,280,580+sign*182.f,280,.9f);
    }
    star(g,580,99,9,paper);
    print(g,"STEREO CLEAN AMPLIFIER",352,266,456,28,14.5f,paper,.29f);
}

inline Image faceplate()
{
    Image plate(Image::RGB,1160,584,true);
    Graphics g(plate);
    g.fillAll(ink);
    {
        Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(0,64,1160,272);
        auto sky=ImageCache::getFromMemory(GlassySkyArt::Above_png,GlassySkyArt::Above_pngSize);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(sky,Rectangle<float>(0,64,1160,272),RectanglePlacement::centred|RectanglePlacement::fillDestination);
        haze(g,{580,192},320,Colour(0x48102b50));
        g.setGradientFill(ColourGradient(ink.withAlpha(0.f),0,232,ink.withAlpha(.66f),0,336,false));
        g.fillRect(0,232,1160,104);
        title(g);
    }
    for(auto bounds:{Rectangle<int>(0,0,1160,64),Rectangle<int>(0,398,1160,186)})
    {
        int y=bounds.getY();
        g.setGradientFill(ColourGradient(Colour(0xff242e3a),0,(float)y,Colour(0xff10161f),0,(float)bounds.getBottom(),false));
        g.fillRect(bounds);
        Random noise(505);
        for(int i=0;i<bounds.getHeight()*130;++i)
        {
            g.setColour(noise.nextBool()?Colour(0x0cffffff):Colour(0x2302060b));
            g.fillRect(noise.nextInt(1160),y+noise.nextInt(bounds.getHeight()),1+noise.nextInt(3),1);
        }
    }
    for(int y:{63,336,397,399,582})
    {
        g.setColour(y==397?Colours::black:hair);
        g.drawHorizontalLine(y,0,1160);
    }
    for(float x:{16.f,1144.f}) for(float y:{415.f,567.f})
    {
        g.setGradientFill(ColourGradient(Colour(0xff070c12),x,y-6,Colour(0xff576979),x,y+7,false));
        g.fillEllipse(x-6,y-6,12,12);
        g.setColour(Colour(0xff18212c)); g.fillEllipse(x-4.5f,y-4.5f,9,9);
        g.setColour(Colour(0xff060b10)); g.drawLine(x-3,y+2,x+3,y-2,1.6f);
    }
    return plate;
}
}
