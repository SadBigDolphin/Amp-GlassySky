#include "Processor.h"
#include "Panel.h"

namespace sky
{
class Editor final : public juce::AudioProcessorEditor
{
    std::unique_ptr<juce::Component> panel;
public:
    explicit Editor(Processor& p) : AudioProcessorEditor(p),panel(makePanel(p.params,p.display))
    {
        addAndMakeVisible(*panel);
        setResizable(true,true);
        getConstrainer()->setFixedAspectRatio((double)panelWidth/panelHeight);
        setResizeLimits(panelWidth*3/4,panelHeight*3/4,panelWidth*2,panelHeight*2);
        setSize(panelWidth,panelHeight);
    }
    void resized() override
    {
        panel->setTransform(juce::AffineTransform::scale((float)getWidth()/panelWidth,(float)getHeight()/panelHeight));
    }
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
