#pragma once
#include "Display.h"
#include "Engine.h"

namespace sky
{
class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    State state;
    Bindings params;
    Display display;
    bool loadIR(const juce::File&);
    void prepareToPlay(double,int) override;
    void reset() override { engine.reset(); }
    void releaseResources() override {}
    void processBlock(Buffer&,juce::MidiBuffer&) override;
    void processBlockBypassed(Buffer&,juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
private:
    Engine engine;
    juce::CriticalSection writerLock;
    Impulse current;
    void render(Buffer&,bool);
};
}
