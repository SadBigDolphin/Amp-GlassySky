#pragma once
#include <juce_core/juce_core.h>
#include <array>

namespace sky
{
enum Key
{
    input, sensitivity, bright, volume, treble, middle, bass, spring, modulation, speed, depth,
    cabinet, micA, micB, positionA, positionB, distanceA, distanceB, polarity, blend,
    oversampling, output, bypass, count
};
using Values = std::array<float, count>;

struct Spec
{
    juce::String id, name, info;
    float initial, lo=0, hi=10, step=.01f;
    juce::String unit;
    juce::StringArray options;
    bool toggle=false;
};

inline const auto specs = []
{
    std::array<Spec, count> p;
    auto choice = [&](Key key, const char* id, const char* name, const char* hint,
                      juce::StringArray options, int initial=0)
    {
        p[key]={id,name,hint,(float)initial,0,(float)(options.size()-1),1,"",options};
    };
    auto flag = [&](Key key, const char* id, const char* name, const char* hint)
    {
        p[key]={id,name,hint,0,0,1,1,"",{},true};
    };
    p[input]={"input","Input Trim","Adjust level before the amplifier.",0,-24,24,.1f,"dB"};
    choice(sensitivity,"sensitivity","Input Sensitivity","Low attenuates hot pedal outputs by 10 dB.",{"High","Low"});
    flag(bright,"bright","Bright","Lift pick harmonics, strongest at lower volume settings.");
    p[volume]={"volume","Volume","Drive the power section. Zero silences the input to the spring.",5};
    p[treble]={"treble","Treble","Control upper mids and string sparkle.",5};
    p[middle]={"middle","Middle","Adjust chord body and the depth of the mid scoop.",5};
    p[bass]={"bass","Bass","Adjust low string weight.",5};
    p[spring]={"spring","Spring Reverb","Blend in the dispersive spring return. Zero is dry.",0};
    choice(modulation,"modulation","Modulation","Chorus has fixed speed and depth. Vibrato uses both knobs.",{"Off","Chorus","Vibrato"});
    p[speed]={"speed","Vibrato Speed","Vibrato rate in cycles per second.",4,.5f,10,.01f,"Hz"};
    p[depth]={"depth","Vibrato Depth","Increase the pitch excursion in Vibrato mode.",4};
    choice(cabinet,"cabinet","Cabinet","User IR replaces the speaker and microphones. Direct skips both.",{"Open 2x12","User IR","Direct"});
    for (int i=0;i<2;++i)
    {
        choice(i?micB:micA,i?"micB":"micA",i?"Mic B":"Mic A","Choose the microphone frequency response.",
               {"D57","D421","R121","C414"},i?2:0);
        p[positionA+i]={i?"positionB":"positionA",i?"Position B":"Position A","Move from bright centre to soft rim.",i?54.f:32.f,0,100,.1f,"%"};
        p[distanceA+i]={i?"distanceB":"distanceA",i?"Distance B":"Distance A","Change proximity and relative acoustic delay.",i?6.f:5.f,0,40,.1f,"cm"};
    }
    flag(polarity,"invertB","Invert B","Reverse the polarity of the second microphone.");
    p[blend]={"blend","Mic Blend","Crossfade from microphone A to B.",35,0,100,.1f,"%"};
    choice(oversampling,"oversampling","Oversampling","Oversample both amplifier stages. Delay remains constant.",{"Off","2x","4x","8x"});
    p[output]={"output","Output Trim","Set final level without driving the amplifier.",0,-24,24,.1f,"dB"};
    flag(bypass,"bypass","Bypass","Pass the latency-aligned dry input.");
    return p;
}();

inline Values defaults()
{
    Values v{};
    for (int k=0;k<count;++k) v[k]=specs[k].initial;
    return v;
}
}
