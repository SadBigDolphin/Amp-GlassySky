#pragma once
#include "Parameters.h"
#include <juce_dsp/juce_dsp.h>

namespace sky
{
using Block = juce::dsp::AudioBlock<float>;
using Buffer = juce::AudioBuffer<float>;
using Ramp = juce::SmoothedValue<float>;
inline float mix(float a,float b,float t) noexcept { return a+(b-a)*t; }
inline float db(float v) noexcept { return juce::Decibels::decibelsToGain(v); }

// Trapezoidal state variable sections. All coefficient design runs at prepare time.
struct Filter
{
    float g=0,k=0,a=0,z1=0,z2=0,lo=0,band=0;
    void tune(float rate,float hz,float q=.7071f)
    {
        g=std::tan(juce::MathConstants<float>::pi*std::min(.44f,hz/rate));
        k=1/q;
        a=1/(1+g*(g+k));
        clear();
    }
    void clear() { z1=z2=lo=band=0; }
    float tick(float x)
    {
        float v=(z1+g*(x-z2))*a;
        lo=z2+g*v;
        band=k*v;
        z1=2*v-z1;
        z2=2*lo-z2;
        return x-band-lo;
    }
};

struct Tone
{
    Filter inputCut,body,scoop,hinge,top;
    void prepare(float sr)
    {
        inputCut.tune(sr,32); body.tune(sr,176,.56f);
        scoop.tune(sr,690,.58f); hinge.tune(sr,1900,.54f); top.tune(sr,3400,.58f);
    }
    void reset() { for(auto* f:{&inputCut,&body,&scoop,&hinge,&top}) f->clear(); }
    float run(float x,const Values& v)
    {
        const float b=.2f*v[bass]-1, m=.2f*v[middle]-1, t=.2f*v[treble]-1, vol=.1f*v[volume];
        // Parallel shelving branches share the midrange return. Bass and treble
        // change the middle insertion loss and the middle control loads both shelves.
        body.tick(x);
        scoop.tick(x);
        auto high=hinge.tick(x);
        float y=x+(.08f+b*(.83f-.14f*m))*(body.lo+.58f*body.band)
                 +(.10f+t*(.84f-.12f*m))*(high+.60f*hinge.band)
                 +(-.21f+.68f*m-.10f*(b+t))*scoop.band;
        auto air=top.tick(y);
        y+=v[bright]*(.75f-.61f*vol)*(air+.56f*top.band);
        return y*vol*(1+2*vol);
    }
};

// Each rate has a private delay compensator. Only audible paths run, with a
// short crossfade during automation. The native path does no resampling.
class Stage
{
    using OS=juce::dsp::Oversampling<float>;
    struct Path
    {
        std::unique_ptr<OS> os;
        Buffer delay;
        int pos=0;
        void clear() { delay.clear(); pos=0; if(os) os->reset(); }
    };
    std::array<Path,4> paths;
    Buffer temp;
    int latency=0,active=0,incoming=0,prime=0;
    Ramp fade;
    float knee=1, bend=1;
    float transfer(float x) const noexcept
    {
        // Unity slope up to the supply knee, then a bounded symmetric transition.
        float over=std::abs(x)-knee;
        if(over<=0) return x;
        return std::copysign(knee+over/std::sqrt(1+over*over*bend),x);
    }
    void shape(Block b) const
    {
        for(size_t c=0;c<b.getNumChannels();++c)
        {
            auto* x=b.getChannelPointer(c);
            for(size_t i=0;i<b.getNumSamples();++i) x[i]=transfer(x[i]);
        }
    }
public:
    int prepare(double sr,int capacity,int channels,bool power)
    {
        knee=power?.76f:.68f;
        bend=power?16.f:10.f;
        temp.setSize(channels,capacity);
        fade.reset(sr,.018);
        latency=0;
        for(int i=1;i<=3;++i)
        {
            auto& os=paths[i].os;
            os=std::make_unique<OS>(channels,i,OS::filterHalfBandFIREquiripple,true,true);
            os->initProcessing(capacity);
            latency=std::max(latency,juce::roundToInt(os->getLatencyInSamples()));
        }
        for(auto& p:paths)
        {
            p.delay.setSize(channels,latency-(p.os?juce::roundToInt(p.os->getLatencyInSamples()):0));
        }
        return latency;
    }
    void reset(int mode)
    {
        active=incoming=mode;
        prime=0;
        paths[active].clear();
        fade.setCurrentAndTargetValue(0);
    }
    void process(Block b,int mode)
    {
        // Never expose a cold FIR or an empty delay compensator to the mix.
        // Multiple requests during a fade coalesce into the latest target.
        if(active==incoming && mode!=active)
        {
            incoming=mode;
            paths[incoming].clear();
            prime=latency*2+16;
            fade.setCurrentAndTargetValue(0);
            fade.setTargetValue(1);
        }
        if(active==incoming) { render(paths[active],b); return; }
        auto next=Block(temp).getSubBlock(0,b.getNumSamples());
        next.copyFrom(b);
        render(paths[active],b);
        render(paths[incoming],next);
        for(size_t i=0;i<b.getNumSamples();++i)
        {
            if(prime>0) { --prime; continue; }
            auto t=fade.getNextValue();
            for(size_t c=0;c<b.getNumChannels();++c)
            {
                auto& x=b.getChannelPointer(c)[i];
                x=mix(x,next.getChannelPointer(c)[i],t);
            }
        }
        if(!fade.isSmoothing()) active=incoming;
    }
private:
    void render(Path& p,Block b)
    {
        if(p.os)
        {
            shape(p.os->processSamplesUp(b));
            p.os->processSamplesDown(b);
        }
        else shape(b);
        const int length=p.delay.getNumSamples();
        if(length==0) return;
        for(size_t c=0;c<b.getNumChannels();++c)
        {
            int pos=p.pos;
            auto* x=b.getChannelPointer(c);
            auto* z=p.delay.getWritePointer((int)c);
            for(size_t i=0;i<b.getNumSamples();++i)
            {
                std::swap(x[i],z[pos]);
                if(++pos==length) pos=0;
            }
        }
        p.pos=(p.pos+(int)b.getNumSamples())%length;
    }
};
}
