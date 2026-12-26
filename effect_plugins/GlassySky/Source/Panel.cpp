#include "Panel.h"
#include "Artwork.h"
#include "Presets.h"

namespace sky
{
using namespace art;

class Panel final : public Component, private Timer
{
    Hardware hardware;
    Bindings& params;
    Display& display;
    Image face=faceplate();
    std::array<Slider,count> knobs;
    std::array<ComboBox,count> choices;
    TextButton power{"POWER"},brilliance{"BRIGHT"},amp{"AMP"},drawer{"CAB + MICS"};
    TextButton load{"LOAD WAV"},invert{"INV B"},prev{"<"},next{">"};
    TextButton modes[3];
    ComboBox preset;
    std::vector<std::unique_ptr<State::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> combos;
    std::vector<std::unique_ptr<State::ButtonAttachment>> buttons;
    std::unique_ptr<FileChooser> browser;
    bool open=false;
    String fileName;
    int errorTicks=0,lastPatch=0,shownPatch=-2,lastMode=-1;
    float inLevel=0,outLevel=0;
    int clipTicks[2]{};
    TooltipWindow hints{this,650};
    static constexpr int centres[]={90,248,406,564,722,884,1042};
    static constexpr Key large[]={volume,treble,middle,bass,spring,speed,depth};

    void addKnob(Key k,int x,int y,int size)
    {
        auto& s=knobs[k];
        addAndMakeVisible(s);
        s.setName(specs[k].name);
        s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        s.setRotaryParameters(juce::degreesToRadians(225.f),juce::degreesToRadians(495.f),true);
        s.setTextBoxStyle(Slider::NoTextBox,false,0,0);
        s.setBounds(x-size/2,y-size/2,size,size);
        s.setTooltip(specs[k].info);
        sliders.push_back(std::make_unique<State::SliderAttachment>(params.state,specs[k].id,s));
        s.setDoubleClickReturnValue(true,specs[k].initial);
        s.onValueChange=[this,&s]{ repaint(s.getBounds().expanded(90,25)); };
    }
    void addChoice(Key k,int x,int y,int w)
    {
        auto& c=choices[k];
        addAndMakeVisible(c); c.setName(specs[k].name);
        c.setBounds(x,y,w,32);
        c.addItemList(specs[k].options,1);
        c.setTooltip(specs[k].info);
        combos.push_back(std::make_unique<State::ComboBoxAttachment>(params.state,specs[k].id,c));
        c.onChange=[this]{repaint();};
    }
    void addSwitch(Key k,Button& button,Rectangle<int> bounds)
    {
        addAndMakeVisible(button);
        button.setBounds(bounds);
        button.setClickingTogglesState(true);
        button.setName(specs[k].name);
        button.setTooltip(specs[k].info);
        buttons.push_back(std::make_unique<State::ButtonAttachment>(params.state,specs[k].id,button));
    }

    void action(TextButton& button,Rectangle<int> rect,std::function<void()> fn)
    {
        addAndMakeVisible(button);
        button.setBounds(rect);
        button.setMouseCursor(MouseCursor::PointingHandCursor);
        button.onClick=std::move(fn);
    }
    void showCab(bool show)
    {
        open=show;
        for(auto k:large) knobs[k].setVisible(!show);
        for(Key k:{positionA,positionB,distanceA,distanceB,blend}) knobs[k].setVisible(show);
        for(Key k:{micA,micB,cabinet}) choices[k].setVisible(show);
        invert.setVisible(show);
        load.setVisible(show);
        choices[sensitivity].setVisible(!show);
        brilliance.setVisible(!show);
        for(auto& m:modes) m.setVisible(!show);
        amp.setToggleState(!show,dontSendNotification);
        drawer.setToggleState(show,dontSendNotification);
        repaint();
    }
    void sync()
    {
        auto settings=params.read();
        int j=matchPatch(settings);
        if(j!=shownPatch)
        {
            shownPatch=j;
            if(j>=0) lastPatch=j;
            preset.setSelectedId(j+1,dontSendNotification);
        }
        auto mod=roundToInt(settings[modulation]);
        if(lastMode!=mod)
        {
            lastMode=mod;
            for(int i=0;i<3;++i) modes[i].setToggleState(i==mod,dontSendNotification);
            for(Key k:{speed,depth}) knobs[k].setAlpha(mod==2?1.f:.58f);
            repaint();
        }
    }
    void recallPatch(int j)
    {
        constexpr int n=(int)std::size(patches);
        applyPatch(params,(j+n)%n);
        sync();
    }
    void chooseFile()
    {
        browser=std::make_unique<FileChooser>("Load cabinet impulse",File(),"*.wav");
        browser->launchAsync(FileBrowserComponent::canSelectFiles|FileBrowserComponent::openMode,
            [safe=SafePointer<Panel>(this)](const FileChooser& f)
            {
                auto file=f.getResult();
                if(safe && file.existsAsFile())
                {
                    safe->errorTicks=safe->display.import(file)?0:125;
                    safe->fileName=safe->display.filename();
                    safe->repaint();
                }
            });
    }
    void timerCallback() override
    {
        auto update=[](float& peak,std::atomic<float>& incoming,int& hold)
        {
            auto old=peak;
            peak=std::max(peak*.885f,incoming.exchange(0));
            auto held=hold;
            hold=peak>=1?25:std::max(0,hold-1);
            if(peak<.0001f) peak=0;
            return peak!=old || (held>0 && !hold);
        };
        bool redraw=update(inLevel,display.inputPeak,clipTicks[0]);
        if(update(outLevel,display.outputPeak,clipTicks[1])||redraw) {repaint(75,0,150,64); repaint(935,0,150,64);}
        sync();
        if(open)
        {
            auto name=display.filename();
            if(name!=fileName || (errorTicks>0 && --errorTicks==0)) {fileName=name; repaint();}
        }
    }
    String value(Key k) const
    {
        auto x=knobs[k].getValue();
        return String(x,k==speed?2:1)+(specs[k].unit.isEmpty()?String():" "+specs[k].unit);
    }
    void meter(Graphics& g,float peak,int x,bool clipped)
    {
        float level=Decibels::gainToDecibels(peak,-60.f);
        for(int i=0;i<22;++i)
        {
            float cut=i==21?0.f:-48.f+2.25f*i;
            g.setColour(i==21 && clipped?Colour(0xffff7765):level<cut?Colour(0xff475566):i>=19?Colour(0xfff2cb8a):ice);
            g.fillRect(x+6*i,39,4,9);
        }
    }

    void dial(Graphics& g,int x,Key k,const String& name)
    {
        bool dim=(k==speed || k==depth) && lastMode!=2;
        print(g,name,x-70,411,140,22,16,dim?ash:paper,.115f);
        print(g,value(k),x-66,544,132,24,16,dim?ash:ice,.035f);
    }
    void paintCab(Graphics& g)
    {
        print(g,"SOURCE",296,347,98,40,14,ash,.1f);
        auto id=choices[cabinet].getSelectedId();
        String source=id==3?"Direct  /  Cabinet off":id==2?(fileName.isEmpty()?"No IR  /  Open 2x12":fileName):"Open back   /   Dual microphone";
        print(g,errorTicks?"Invalid WAV  /  500 ms max":source,573,347,385,40,15,
              errorTicks?Colours::salmon:ice,.025f);
        for(int i:{0,1})
        {
            int x=90+i*407;
            print(g,i?"MIC B":"MIC A",x-66,411,132,22,15,paper,.125f);
            dial(g,x+132,i?positionB:positionA,"POSITION");
            dial(g,x+261,i?distanceB:distanceA,"DISTANCE");
        }
        dial(g,935,blend,"MIC BLEND");
        print(g,"POLARITY",1005,411,132,22,15,paper,.125f);
        g.setColour(hair);
        for(int x:{418,835}) g.drawVerticalLine(x,419,560);
    }
public:
    Panel(Bindings& p,Display& d) : params(p),display(d),fileName(d.filename())
    {
        setLookAndFeel(&hardware);
        setOpaque(true);
        setSize(panelWidth,panelHeight);
        addKnob(input,42,32,62);
        addKnob(output,1118,32,62);
        addChoice(oversampling,270,16,85);
        addSwitch(bypass,power,{788,10,118,44});
        action(prev,{375,12,40,40},[this]{ recallPatch(lastPatch-1); });
        action(next,{745,12,40,40},[this]{ recallPatch(lastPatch+1); });
        addAndMakeVisible(preset);
        preset.setName("Preset");
        preset.setBounds(418,12,324,40);
        preset.setTextWhenNothingSelected("Custom");
        for(int i=0;i<(int)std::size(patches);++i) preset.addItem(patches[i].title,i+1);
        preset.onChange=[this]{ if(preset.getSelectedId()) recallPatch(preset.getSelectedId()-1); };
        action(amp,{18,337,101,60},[this]{showCab(false);});
        action(drawer,{129,337,145,60},[this]{showCab(true);});
        amp.setComponentID("tab");
        drawer.setComponentID("tab");
        addChoice(sensitivity,426,351,101);
        addSwitch(bright,brilliance,{554,351,111,32});
        brilliance.setComponentID("switch");
        for(int i=0;i<3;++i)
        {
            modes[i].setButtonText(specs[modulation].options[i].toUpperCase());
            modes[i].setTooltip(specs[modulation].info);
            modes[i].setComponentID("switch");
            action(modes[i],{810+i*111,351,103,32},[this,i]{params.set(modulation,(float)i); sync();});
        }
        for(int i=0;i<7;++i) addKnob(large[i],centres[i],490,112);
        addChoice(cabinet,400,351,151);
        for(int i:{0,1})
        {
            int x=90+i*407;
            addChoice(i?micB:micA,x-55,474,110);
            addKnob(i?positionB:positionA,x+132,490,112);
            addKnob(i?distanceB:distanceA,x+261,490,112);
        }
        addKnob(blend,935,490,112);
        addSwitch(polarity,invert,{1023,474,96,32});
        invert.setComponentID("switch");
        action(load,{984,351,146,32},[this]{chooseFile();});
        sync();
        showCab(false);
        startTimerHz(25);
    }
    ~Panel() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(Graphics& g) override
    {
        g.drawImageAt(face,0,0);
        for(int i:{0,1})
        {
            int x=i?940:89;
            print(g,i?"OUT":"IN",x,10,45,24,14,ash,.09f,Justification::centredLeft);
            print(g,value(i?output:input),x+41,10,89,24,14,ice,.03f,Justification::centredRight);
            meter(g,i?outLevel:inLevel,x,clipTicks[i]>0);
        }
        print(g,"OS",231,12,34,40,14,ash);
        g.setColour(hair);
        g.drawVerticalLine(288,351,383);
        if(open) {paintCab(g); return;}
        print(g,"SENSITIVITY",300,347,120,40,14,ash);
        print(g,"MODULATION",678,347,122,40,14,ash);
        const char* titles[]={"VOLUME","TREBLE","MIDDLE","BASS","REVERB","SPEED","DEPTH"};
        for(int i=0;i<7;++i) dial(g,centres[i],large[i],titles[i]);
        g.setColour(hair);
        g.drawVerticalLine(802,419,560);
    }
};

std::unique_ptr<Component> makePanel(Bindings& p,Display& d) { return std::make_unique<Panel>(p,d); }
}
