#pragma once
#include "Registration.h"

namespace sky
{
// Patches recall only the amplifier and modulation. Trim, sensitivity,
// oversampling, power, the two microphones and the user's IR stay in place.
inline constexpr Key patchKeys[]{volume,treble,middle,bass,bright,spring,modulation,speed,depth};
struct Patch
{
    const char* title;
    float v[std::size(patchKeys)];
};
inline constexpr Patch patches[]={
    {"01  Clear Day",       {5,  5,  5,  5,  0,0,  0,4,  4}},
    {"02  Silver Strings",  {4.8f,5.6f,4.8f,4.8f,1,1.3f,0,4,4}},
    {"03  High Cirrus",     {5,5.3f,4.5f,5.2f,0,1.8f,1,4,4}},
    {"04  Summer Tape",     {5,4.4f,5.6f,5.1f,0,2.4f,2,1.8f,2.2f}},
    {"05  Fuzz Canvas",     {4.5f,3.9f,6.3f,4.7f,0,0,0,4,4}},
    {"06  Tremolo Lines",   {4.7f,5.1f,5.8f,3.7f,0,0,0,4,4}},
    {"07  Coastal Spring",  {4.9f,5,4.8f,4.3f,1,4.6f,0,4,4}},
    {"08  Soft Horizon",    {5,4.2f,5.1f,5.4f,0,3.4f,1,4,4}}
};

inline int matchPatch(const Values& values)
{
    for(int j=0;j<(int)std::size(patches);++j)
    {
        bool same=true;
        for(int i=0;i<(int)std::size(patchKeys);++i)
            if(std::abs(values[patchKeys[i]]-patches[j].v[i])>.0005f) {same=false;break;}
        if(same) return j;
    }
    return -1;
}

inline void applyPatch(Bindings& bindings,int j)
{
    if(!juce::isPositiveAndBelow(j,(int)std::size(patches))) return;
    const auto values=bindings.read();
    for(int i=0;i<(int)std::size(patchKeys);++i)
        if(std::abs(values[patchKeys[i]]-patches[j].v[i])>.0005f)
            bindings.set(patchKeys[i],patches[j].v[i]);
}
}
