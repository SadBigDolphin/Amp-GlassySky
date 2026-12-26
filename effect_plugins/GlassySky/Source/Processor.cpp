#include "Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace sky
{
using namespace juce;
Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                      .withOutput("Output",AudioChannelSet::stereo(),true)),
      state(*this,nullptr,"GlassySky",makeLayout()),params(state)
{
    display.import=[this](const File& f){ return loadIR(f); };
    display.filename=[this]{
        const ScopedLock guard(writerLock);
        return state.state["irName"].toString();
    };
}

bool Processor::isBusesLayoutSupported(const BusesLayout& b) const
{
    auto in=b.getMainInputChannelSet();
    return (in==AudioChannelSet::mono() || in==AudioChannelSet::stereo()) && in==b.getMainOutputChannelSet();
}

void Processor::prepareToPlay(double sr,int n)
{
    const ScopedLock guard(writerLock);
    engine.prepare(sr,n,getTotalNumInputChannels(),current);
    setLatencySamples(engine.latencySamples());
}
void Processor::render(Buffer& audio,bool forceDry)
{
    ScopedNoDenormals guard;
    auto v=params.read();
    if(forceDry) v[sky::bypass]=1;
    engine.process(audio,v);
    display.inputPeak.store(std::max(engine.inputPeak(),display.inputPeak.load()));
    display.outputPeak.store(std::max(engine.outputPeak(),display.outputPeak.load()));
}
void Processor::processBlock(Buffer& audio,MidiBuffer&) { render(audio,false); }
void Processor::processBlockBypassed(Buffer& audio,MidiBuffer&) { render(audio,true); }

static constexpr size_t limit=2*1024*1024;
static bool decode(const MemoryBlock& wav,Impulse& ir)
{
    if (!wav.getSize() || wav.getSize()>limit) return false;
    std::unique_ptr<AudioFormatReader> r(WavAudioFormat().createReaderFor(new MemoryInputStream(wav,false),true));
    if (!r || r->numChannels<1 || r->numChannels>2 || !(r->sampleRate>=8000 && r->sampleRate<=192000)
          || r->lengthInSamples<2 || r->lengthInSamples>r->sampleRate*.5) return false;
    ir.samples.setSize((int)r->numChannels,(int)r->lengthInSamples);
    if (!r->read(&ir.samples,0,ir.samples.getNumSamples(),0,true,true)) return false;
    for (int c=0;c<ir.samples.getNumChannels();++c)
        for (int i=0;i<ir.samples.getNumSamples();++i)
        {
            auto x=ir.samples.getSample(c,i);
            if (!std::isfinite(x) || std::abs(x)>100) return false;
        }
    if (ir.samples.getMagnitude(0,ir.samples.getNumSamples())<1.e-6f) return false;
    ir.rate=r->sampleRate;
    return true;
}

bool Processor::loadIR(const File& file)
{
    MemoryBlock wav;
    Impulse ir;
    if(file.getSize()>limit || !file.loadFileAsData(wav) || !decode(wav,ir)) return false;
    {
        const ScopedLock guard(writerLock);
        state.state.setProperty("ir",wav.toBase64Encoding(),nullptr);
        state.state.setProperty("irName",file.getFileName(),nullptr);
        current=std::move(ir);
        engine.publishIR(current);
    }
    params.set(cabinet,1);
    return true;
}

void Processor::getStateInformation(MemoryBlock& data)
{
    const ScopedLock guard(writerLock);
    if(auto xml=state.copyState().createXml()) copyXmlToBinary(*xml,data);
}

void Processor::setStateInformation(const void* data,int size)
{
    if(size<1 || size>4*1024*1024) return;
    auto xml=getXmlFromBinary(data,size);
    if(!xml || !xml->hasTagName("GlassySky")) return;
    auto tree=ValueTree::fromXml(*xml);
    MemoryBlock wav;
    Impulse ir;
    auto encoded=tree["ir"].toString();
    if(encoded.isNotEmpty())
    {
        auto bytes=encoded.upToFirstOccurrenceOf(".",false,false).getLargeIntValue();
        if(bytes<=0 || bytes>(int64)limit || !wav.fromBase64Encoding(encoded) || !decode(wav,ir)) return;
    }
    else tree.removeProperty("irName",nullptr);
    for(auto& s:specs)
    {
        auto child=tree.getChildWithProperty("id",s.id);
        if(!child.isValid()) tree.appendChild(ValueTree("PARAM",{{"id",s.id},{"value",s.initial}}),nullptr);
        else
        {
            auto v=(float)child["value"];
            if(!std::isfinite(v)) return;
            child.setProperty("value",jlimit(s.lo,s.hi,v),nullptr);
        }
    }
    const ScopedLock guard(writerLock);
    state.replaceState(tree);
    current=std::move(ir);
    engine.publishIR(current);
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new sky::Processor; }
