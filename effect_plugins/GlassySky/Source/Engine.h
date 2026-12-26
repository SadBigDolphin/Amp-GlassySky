#pragma once
#include "Effects.h"

namespace sky
{
struct Impulse
{
    Buffer samples;
    double rate=0;
};

// One serialised producer prepares complete convolvers off the audio thread.
// Retired instances return through the slots for destruction by the producer.
class ImpulseExchange
{
    using Convolver=juce::dsp::Convolution;
    using Ptr=std::unique_ptr<Convolver>;
    static constexpr int ready=4;
    std::atomic<int> middleSlot{1};
    int writer=0, reader=2;
    Ptr slots[3],active;
    juce::dsp::ProcessSpec format{};
    Ramp fade;
    bool first=true;
public:
    void prepare(juce::dsp::ProcessSpec spec,const Impulse& ir)
    {
        format=spec;
        fade.reset(spec.sampleRate,.012);
        publish(ir);
        reset();
    }
    void publish(const Impulse& ir)
    {
        if(!format.numChannels) return;
        Ptr next;
        if(ir.samples.getNumSamples())
        {
            next=std::make_unique<Convolver>(Convolver::NonUniform{256});
            Buffer copy(ir.samples);
            next->loadImpulseResponse(std::move(copy),ir.rate,Convolver::Stereo::yes,
                                      Convolver::Trim::no,Convolver::Normalise::yes);
            next->prepare(format);
        }
        slots[writer]=std::move(next);
        writer=middleSlot.exchange(writer|ready) & ~ready;
    }
    void reset()
    {
        first=true;
        if(active) active->reset();
        fade.setCurrentAndTargetValue(active && !(middleSlot.load() & ready) ? 1.f : 0.f);
    }
    bool process(Block source,Block block)
    {
        if(middleSlot.load() & ready)
        {
            fade.setTargetValue(0);
            if(fade.getCurrentValue()==0)
            {
                reader=middleSlot.exchange(reader) & ~ready;
                active.swap(slots[reader]);
                if(first) fade.setCurrentAndTargetValue(active?1.f:0.f);
                else fade.setTargetValue(active?1.f:0.f);
            }
        }
        first=false;
        if(!active) return false;
        block.copyFrom(source);
        active->process(juce::dsp::ProcessContextReplacing<float>(block));
        return true;
    }
    float amount() { return fade.getNextValue(); }
};

class Engine
{
    std::array<Ramp,count> ramps;
    Tone tones[2];
    Effects effects;
    Cabinet cabinets[2];
    MicPair mics;
    Stage preamp,power;
    ImpulseExchange impulse;
    Buffer dry,external,clean;
    Ramp direct,userIR;
    int cursor=0,capacity=0,channels=0;
    std::vector<Values> curves;
    bool initial=true,cabActive=true;
    float inPeak=0,outPeak=0;
    void chunk(Block b,int mode,const Values& stable)
    {
        const bool moving=std::any_of(ramps.begin(),ramps.end(),[](const Ramp& r){return r.isSmoothing();});
        auto frame=[&](size_t i)->const Values& {return moving?curves[i]:stable;};
        auto n=b.getNumSamples();
        auto ir=Block(external).getSubBlock(0,n);
        auto aligned=Block(clean).getSubBlock(0,n);
        for(size_t i=0;i<n;++i)
        {
            if(moving) for(int k=0;k<count;++k) curves[i][k]=ramps[k].getNextValue();
            const auto& v=frame(i);
            for(int c=0;c<channels;++c)
            {
                auto& x=b.getChannelPointer(c)[i];
                if(!std::isfinite(x)) x=0;
                auto d=x;
                std::swap(d,dry.getWritePointer(c)[cursor]);
                aligned.getChannelPointer(c)[i]=d;
                x=juce::jlimit(-32.f,32.f,x*v[input]*mix(1,.31622777f,v[sensitivity]));
                inPeak=std::max(inPeak,std::abs(x));
                x=tones[c].inputCut.tick(x);
            }
            if(++cursor==latencySamples()) cursor=0;
        }
        preamp.process(b,mode);
        for(size_t i=0;i<n;++i)
        {
            float pair[2]{};
            const auto& v=frame(i);
            for(int c=0;c<channels;++c) pair[c]=tones[c].run(b.getChannelPointer(c)[i],v);
            effects.run(pair,channels,v);
            for(int c=0;c<channels;++c) b.getChannelPointer(c)[i]=pair[c];
        }
        power.process(b,mode);
        const bool loaded=impulse.process(b,ir);
        const bool directOnly=direct.getCurrentValue()==1 && !direct.isSmoothing();
        if(!directOnly && !cabActive)
            for(int c=0;c<channels;++c) cabinets[c].reset();
        cabActive=!directOnly;
        for(size_t i=0;i<n;++i)
        {
            const auto& v=frame(i);
            mics.advance();
            float raw=direct.getNextValue(),load=userIR.getNextValue()*impulse.amount();
            for(int c=0;c<channels;++c)
            {
                auto& x=b.getChannelPointer(c)[i];
                float cabinetOut=directOnly?0.f:cabinets[c].run(x,v,mics);
                float y=cabinetOut*(1-raw-load)+x*raw;
                // JUCE normalises impulse energy to 0.125. Keep headroom on resonant IRs.
                if(loaded) y+=ir.getChannelPointer(c)[i]*4*load;
                y*=v[output];
                auto d=aligned.getChannelPointer(c)[i];
                x=v[bypass]>=1?d:mix(y,d,v[bypass]);
                outPeak=std::max(outPeak,std::abs(x));
            }
        }
    }
public:
    void prepare(double rate,int maxBlock,int nc,const Impulse& ir={})
    {
        channels=nc;
        capacity=juce::jlimit(32,4096,maxBlock);
        curves.resize(capacity);
        for(auto& r:ramps) r.reset(rate,.015);
        direct.reset(rate,.015);
        userIR.reset(rate,.015);
        int latency=preamp.prepare(rate,capacity,nc,false)+power.prepare(rate,capacity,nc,true);
        dry.setSize(nc,latency);
        external.setSize(nc,capacity);
        clean.setSize(nc,capacity);
        effects.prepare((float)rate,nc);
        mics.prepare(rate);
        for(int c=0;c<nc;++c) { tones[c].prepare((float)rate); cabinets[c].prepare((float)rate); }
        impulse.prepare({rate,(juce::uint32)capacity,(juce::uint32)nc},ir);
        reset();
    }
    // Called only by the non-realtime producer, serialised with prepare().
    void publishIR(const Impulse& ir) { impulse.publish(ir); }
    void reset()
    {
        initial=true;
        cursor=0;
        dry.clear();
        impulse.reset();
        for(int c=0;c<channels;++c) { tones[c].reset(); cabinets[c].reset(); }
    }
    int latencySamples() const { return dry.getNumSamples(); }
    static constexpr double tailSeconds() { return 3.6; }
    float inputPeak() const { return inPeak; }
    float outputPeak() const { return outPeak; }

    void process(Buffer& audio,Values settings)
    {
        if(!capacity || audio.getNumChannels()!=channels || audio.getNumSamples()==0) return;
        inPeak=outPeak=0;
        for(int k=0;k<count;++k)
        {
            auto x=settings[k];
            settings[k]=std::isfinite(x)?juce::jlimit(specs[k].lo,specs[k].hi,x):specs[k].initial;
        }
        int mode=juce::roundToInt(settings[oversampling]),mod=juce::roundToInt(settings[modulation]);
        settings[input]=db(settings[input]);
        settings[output]=db(settings[output]);
        if(initial)
        {
            preamp.reset(mode);
            power.reset(mode);
            effects.reset(mod);
            direct.setCurrentAndTargetValue(settings[cabinet]==2?1.f:0.f);
            userIR.setCurrentAndTargetValue(settings[cabinet]==1?1.f:0.f);
        }
        direct.setTargetValue(settings[cabinet]==2?1.f:0.f);
        userIR.setTargetValue(settings[cabinet]==1?1.f:0.f);
        effects.select(mod);
        mics.select(settings,initial);
        for(int k=0;k<count;++k)
        {
            if(initial) ramps[k].setCurrentAndTargetValue(settings[k]);
            else ramps[k].setTargetValue(settings[k]);
        }
        initial=false;
        for(int i=0;i<audio.getNumSamples();i+=capacity)
            chunk(Block(audio).getSubBlock(i,std::min(capacity,audio.getNumSamples()-i)),mode,settings);
    }
};
}
