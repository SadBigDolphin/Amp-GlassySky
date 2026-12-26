#pragma once
#include "Amplifier.h"

namespace sky
{
struct Ring
{
    std::vector<float> data;
    int pos=0;
    void prepare(int length) { data.assign(length,0); pos=0; }
    void clear() { std::fill(data.begin(),data.end(),0.f); pos=0; }
    void push(float x)
    {
        data[pos]=x;
        if(++pos==(int)data.size()) pos=0;
    }
    float read(float samples) const
    {
        int i=(int)samples, n=(int)data.size();
        auto tap=[&](int offset){int j=pos-1-offset; return data[j<0?j+n:j];};
        if(i==0) return mix(tap(0),tap(1),samples);
        // Cubic Lagrange interpolation for continuously moving delay taps.
        float t=samples-i;
        return tap(i-1)*(-t*(t-1)*(t-2)/6)+tap(i)*((t+1)*(t-1)*(t-2)/2)
             - tap(i+1)*((t+1)*t*(t-2)/2)+tap(i+2)*((t+1)*t*(t-1)/6);
    }
};

// Four dispersive spring paths. The reflections are coupled by an orthogonal
// scattering matrix, with different travel times and high frequency losses.
class Tank
{
    struct Path
    {
        Ring delay;
        std::array<float,24> states{},dispersion{};
        float damp=0,feedback=0,loss=0;
        float arrive()
        {
            auto y=delay.data[delay.pos];
            for(int k=0;k<(int)states.size();++k)
            {
                float a=dispersion[k];
                auto out=states[k]-a*y;
                states[k]=y+a*out;
                y=out;
            }
            damp+=loss*(y-damp);
            return damp;
        }
    };
    Path lines[4];
    Filter cut,highCut;
public:
    void prepare(float sr,int channel)
    {
        constexpr float lengths[]={.02771f,.03373f,.04111f,.04837f};
        for(int i=0;i<4;++i)
        {
            float time=lengths[i]+.00047f*channel*(i+1);
            auto& p=lines[i];
            for(int k=0;k<(int)p.dispersion.size();++k)
                p.dispersion[k]=.48f+.017f*(k%10)+i*.054f;
            p.delay.prepare(juce::roundToInt(time*sr));
            p.feedback=std::pow(.001f,time/1.93f);
            p.loss=1-std::exp(-juce::MathConstants<float>::twoPi*(4800-470*i)/sr);
        }
        cut.tune(sr,165); highCut.tune(sr,5200);
    }
    void reset()
    {
        cut.clear(); highCut.clear();
        for(auto& p:lines){ p.delay.clear(); p.damp=0; p.states.fill(0); }
    }
    float run(float x)
    {
        float v[4],half=0;
        highCut.tick(cut.tick(x));
        for(int i=0;i<4;++i) { v[i]=lines[i].arrive(); half+=.5f*v[i]; }
        for(int i=0;i<4;++i)
            lines[i].delay.push((i==1?-.5f:.5f)*highCut.lo+lines[i].feedback*(v[i]-half));
        return .64f*(v[0]-v[1]+v[2]-v[3]);
    }
};

class Effects
{
    Tank springs[2];
    Ring delay[2];
    Ramp chorus,vibrato;
    float sr=48000, slow=0,fast=0;
    int tail=0;
public:
    void prepare(float rate,int nc)
    {
        sr=rate;
        for(int c=0;c<nc;++c) { springs[c].prepare(sr,c); delay[c].prepare((int)(sr*.02)+8); }
        chorus.reset(sr,.025);
        vibrato.reset(sr,.025);
    }
    void reset(int mode)
    {
        for(auto& s:springs) s.reset();
        for(auto& d:delay) d.clear();
        slow=fast=0; tail=0;
        chorus.setCurrentAndTargetValue(mode==1?1.f:0.f);
        vibrato.setCurrentAndTargetValue(mode==2?1.f:0.f);
    }
    void select(int mode)
    {
        chorus.setTargetValue(mode==1?1.f:0.f);
        vibrato.setTargetValue(mode==2?1.f:0.f);
    }
    void run(float* pair,int nc,const Values& v)
    {
        auto ch=chorus.getNextValue(), vib=vibrato.getNextValue(), wet=.1f*v[spring];
        if(wet>0) tail=(int)(3*sr);
        constexpr auto tau=juce::MathConstants<float>::twoPi;
        slow+=.68f/sr; if(slow>=1) slow-=1;
        fast+=v[speed]/sr; if(fast>=1) fast-=1;
        float cDelay=ch>0?sr*(.0105f+.0017f*std::sin(tau*slow)):0;
        float vDelay=vib>0?sr*(.005f+.00023f*v[depth]*std::sin(tau*fast)):0;
        for(int c=0;c<nc;++c)
        {
            float x=pair[c];
            if(tail>0)
            {
                auto r=springs[c].run(wet>0?x:0);
                x=x*(1-.31f*wet)+wet*r;
            }
            delay[c].push(x);
            // Stereo keeps the existing left image. Only the right path moves.
            if(ch>0 && (c==1 || nc==1))
                pair[c]=mix(x,delay[c].read(cDelay),nc==1?.5f*ch:ch);
            else pair[c]=x;
            if(vib>0) pair[c]+=vib*(delay[c].read(vDelay)-x);
        }
        if(tail>0 && --tail==0) for(auto& s:springs) s.reset();
    }
};

// Fade only between the two response curves actually selected. Scanning a
// fractional choice index would play every intervening microphone in sequence.
struct MicPair
{
    struct Response { float body,attack,air; };
    static constexpr Response models[]={{-.12f,.36f,.09f},{.14f,.17f,0},
                                        {.20f,-.18f,-.48f},{0,.04f,.16f}};
    Response current[2]{},from[2]{};
    int index[2]{-1,-1};
    Ramp progress[2];
    void prepare(double rate) { for(auto& r:progress) r.reset(rate,.015); }
    void select(const Values& settings,bool initial)
    {
        for(int i:{0,1})
        {
            auto k=juce::roundToInt(settings[micA+i]);
            if(!initial && index[i]==k) continue;
            index[i]=k;
            if(initial) current[i]=models[k];
            from[i]=current[i];
            progress[i].setCurrentAndTargetValue(initial?1.f:0.f);
            progress[i].setTargetValue(1);
        }
    }
    void advance()
    {
        for(int i:{0,1}) if(progress[i].isSmoothing())
        {
            auto t=progress[i].getNextValue();
            const auto& a=from[i]; const auto& b=models[index[i]];
            current[i]={mix(a.body,b.body,t),mix(a.attack,b.attack,t),mix(a.air,b.air,t)};
        }
    }
};

class Cabinet
{
    Filter roll,box,paper,cone,notch,low1,low2,body,bite,air;
    Ring travel[2];
    float samplesPerCm=0;
public:
    void prepare(float sr)
    {
        roll.tune(sr,68,.8f); box.tune(sr,112,1.17f); paper.tune(sr,430,1.1f);
        cone.tune(sr,2150,1.35f); notch.tune(sr,3750,4);
        low1.tune(sr,5650,.86f); low2.tune(sr,6900,.59f);
        body.tune(sr,225,.67f); bite.tune(sr,3120,1.12f); air.tune(sr,4400,.61f);
        samplesPerCm=sr/34300;
        for(auto& r:travel) r.prepare((int)(samplesPerCm*40)+8);
    }
    void reset()
    {
        for(auto* f:{&roll,&box,&paper,&cone,&notch,&low1,&low2,&body,&bite,&air}) f->clear();
        for(auto& r:travel) r.clear();
    }
    float run(float x,const Values& v,const MicPair& pair)
    {
        // Open-back bass rolloff, baffle and cone modes, then microphone responses.
        x=roll.tick(x);
        box.tick(x); paper.tick(x); cone.tick(x); notch.tick(x);
        x+=.28f*box.band-.18f*paper.band+.19f*cone.band-.27f*notch.band;
        low1.tick(x); low2.tick(low1.lo);
        x=low2.lo;
        body.tick(x); bite.tick(x);
        float high=air.tick(x)+.62f*air.band;
        float low=body.lo+.53f*body.band;
        auto mic=[&](int i)
        {
            const auto& m=pair.current[i];
            float rim=.01f*v[positionA+i],dist=v[distanceA+i]/40;
            travel[i].push(x+(m.body+.115f-.25f*dist)*low
                +(m.attack-rim*.33f)*bite.band+(m.air-rim*.41f-.14f*dist)*high);
            return travel[i].read(samplesPerCm*(v[distanceA+i]-std::min(v[distanceA],v[distanceB])));
        };
        float a=mic(0),b=mic(1)*(1-2*v[polarity]);
        return mix(a,b,.01f*v[blend]);
    }
};
}
