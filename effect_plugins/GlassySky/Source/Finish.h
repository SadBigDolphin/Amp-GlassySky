#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <GlassySkyArt.h>

namespace sky::art
{
using namespace juce;
const Colour paper{0xffeff5fa}, ash{0xffa9b8c9}, ice{0xff91d7ff}, ink{0xff10161e}, hair{0xff3b4b5c};

inline Font type(float height,float tracking=0,bool italic=false)
{
    return Font(FontOptions(italic?"Georgia":"Segoe UI",height,italic?Font::italic:Font::plain)).withExtraKerningFactor(tracking);
}
inline void print(Graphics& g,String text,int x,int y,int width,int height,float size,Colour c=paper,
                  float spacing=.08f,int align=Justification::centred,bool italic=false)
{
    g.setColour(c); g.setFont(type(size,spacing,italic));
    g.drawText(text,x,y,width,height,align,true);
}
inline void haze(Graphics& g,Point<float> pt,float r,Colour c)
{
    g.setGradientFill(ColourGradient(c,pt.x,pt.y,c.withAlpha(0.f),pt.x+r,pt.y,true));
    g.fillEllipse(pt.x-r,pt.y-r,r*2,r*2);
}
inline void star(Graphics& g,float x,float y,float radius,Colour c)
{
    Path p;
    p.addStar({x,y},4,radius*.28f,radius);
    g.setColour(c); g.fillPath(p);
}

struct Hardware final : LookAndFeel_V4
{
    Colour tint=ice;
    Hardware()
    {
        setColour(ComboBox::textColourId,paper);
        setColour(PopupMenu::backgroundColourId,ink);
        setColour(PopupMenu::textColourId,paper);
        setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff284763));
        setColour(PopupMenu::highlightedTextColourId,Colours::white);
        setColour(TooltipWindow::backgroundColourId,ink);
        setColour(TooltipWindow::textColourId,paper);
        setColour(TooltipWindow::outlineColourId,hair);
    }
    void drawButtonBackground(Graphics&,Button&,const Colour&,bool,bool) override {}
    void drawButtonText(Graphics& g,TextButton& b,bool over,bool) override
    {
        int w=b.getWidth(),h=b.getHeight();
        auto text=b.getButtonText();
        auto bounds=b.getLocalBounds().toFloat().reduced(.5f);
        bool active=b.getToggleState();
        Colour light=over?Colours::white:active?tint:ash;
        if(text=="POWER")
        {
            Point<float> p(24.f,bounds.getCentreY());
            light=active?ash:over?paper:tint;
            if(!active) haze(g,p,23,tint.withAlpha(.21f));
            Path path; path.addCentredArc(p.x,p.y,10,10,0,.59f,5.69f,true);
            path.startNewSubPath(p.x,p.y-13); path.lineTo(p.x,p.y);
            g.setColour(light); g.strokePath(path,PathStrokeType(2));
            print(g,"POWER",43,0,75,h,14,light);
            return;
        }
        if(text=="<" || text==">")
        {
            float x=w*.5f,y=h*.5f,d=text=="<"?3.f:-3.f;
            Path p; p.startNewSubPath(x+d,y-6); p.lineTo(x-d,y); p.lineTo(x+d,y+6);
            g.setColour(light); g.strokePath(p,PathStrokeType(1.5f)); return;
        }
        if(b.getComponentID()=="tab")
        {
            if(active)
            {
                g.setGradientFill(ColourGradient(tint.withAlpha(0.f),0,0,tint.withAlpha(.13f),0,(float)h,false));
                g.fillAll(); g.setColour(tint); g.fillRect(0,h-2,w,2);
            }
            float x=w*.5f-10.f-3.9f*text.length(), y=h*.5f;
            haze(g,{x,y},14,light.withAlpha(active?.5f:0.f));
            g.setColour(active?tint:Colour(0xff424e5a)); g.fillEllipse(x-3,y-3,6,6);
            print(g,text,10,0,w-4,h,16,light,.13f);
            return;
        }
        if(active || over || text=="LOAD WAV" || b.getComponentID()=="switch")
        {
            g.setColour(light.withAlpha(active?.19f:.08f)); g.fillRoundedRectangle(bounds,4);
            g.setColour(light.withAlpha(active?.8f:.38f)); g.drawRoundedRectangle(bounds,4,1);
        }
        print(g,text,0,0,w,h,15,active?paper:light,.09f);
    }
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox& b) override
    {
        auto r=b.getLocalBounds().toFloat().reduced(.5f);
        bool preset=b.getName()=="Preset";
        if(!preset)
        {
            g.setColour(ink.withAlpha(.85f)); g.fillRoundedRectangle(r,4);
            g.setColour(b.isMouseOver(true)?tint:hair); g.drawRoundedRectangle(r,4,1);
        }
        float x=w-18.f,y=h*.5f;
        Path p; p.startNewSubPath(x-4,y-2); p.lineTo(x,y+2); p.lineTo(x+4,y-2);
        g.setColour(tint); g.strokePath(p,PathStrokeType(1.4f));
    }
    void positionComboBoxText(ComboBox& b,Label& label) override
    {
        bool preset=b.getName()=="Preset";
        label.setBounds(10,0,b.getWidth()-36,b.getHeight());
        label.setFont(type(preset?18.f:16.f,.035f));
        label.setJustificationType(preset?Justification::centred:Justification::centredLeft);
    }
    void drawRotarySlider(Graphics& g,int,int,int,int,float fraction,float,float,Slider& s) override
    {
        const bool large=s.getWidth()>=110;
        const float cx=s.getWidth()*.5f,cy=s.getHeight()*.5f;
        const float radius=large?38.f:18.f;
        const float angle=4.712389f*(fraction-.5f);
        auto pt=[&](float theta,float r){return Point<float>{cx+std::sin(theta)*r,cy-std::cos(theta)*r};};
        auto ring=[&](float r){return Rectangle<float>(cx-r,cy-r,r*2,r*2);};
        auto disk=[&](float r,Colour a,Colour b)
        {
            g.setGradientFill(ColourGradient(a,cx-r*.3f,cy-r,b,cx+r*.3f,cy+r,false));
            g.fillEllipse(ring(r));
        };
        bool over=s.isMouseOverOrDragging();
        for(int i=0;i<=30;++i)
        {
            float theta=4.712389f*(i/30.f-.5f);
            g.setColour(theta<=angle?tint:ash.withAlpha(.52f));
            g.drawLine({pt(theta,radius+6),pt(theta,radius+(i%5?8.f:12.f))},i%5?1.f:1.7f);
        }
        for(int i=0;i<7;++i)
        {
            g.setColour(Colours::black.withAlpha(.12f)); g.fillEllipse(ring(radius+i*.7f).translated(0,4));
        }
        disk(radius+2,Colour(0xff08080c),Colour(0xff56505a));
        disk(radius,Colour(0xff6d6670),Colour(0xff0a0a11));
        for(int i=0;i<90;++i)
        {
            float theta=i*MathConstants<float>::twoPi/90;
            g.setColour(Colours::black.withAlpha(.62f));
            g.drawLine({pt(theta,radius-6),pt(theta,radius)},1.25f);
        }
        float face=radius-5;
        disk(face+1,Colour(0xffe4eef8),Colour(0xff57515c));
        ColourGradient grad(large?Colour(0xffdfe8f0):Colour(0xff546173),cx-face,cy-face,
                            large?Colour(0xff788795):Colour(0xff192432),cx+face,cy+face,false);
        grad.addColour(.24,large?Colour(0xff9eaebb):Colour(0xff2a3038));
        grad.addColour(.52,large?Colour(0xfff7fbff):Colour(0xff535f69));
        grad.addColour(.74,large?Colour(0xffbdcdd8):Colour(0xff343d48));
        g.setGradientFill(grad); g.fillEllipse(ring(face));
        for(float i=2;i<face;i+=1.1f)
        {
            g.setColour(ink.withAlpha(.12f)); g.drawEllipse(ring(i),.4f);
        }
        g.setColour(large?ink:tint); g.drawLine({pt(angle,face*.35f),pt(angle,face-1)},3.f);
        auto tip=pt(angle,radius+3);
        haze(g,tip,over?16.f:10.f,tint.withAlpha(over?.84f:.57f));
        g.setColour(paper); g.fillEllipse(tip.x-2,tip.y-2,4,4);
    }
};
}
