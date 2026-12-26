#include "Registration.h"

namespace sky
{
using namespace juce;
State::ParameterLayout makeLayout()
{
    State::ParameterLayout layout;
    for (auto& s:specs)
    {
        ParameterID id(s.id,1);
        if (s.toggle)
            layout.add(std::make_unique<AudioParameterBool>(id,s.name,s.initial!=0));
        else if (!s.options.isEmpty())
            layout.add(std::make_unique<AudioParameterChoice>(id,s.name,s.options,(int)s.initial));
        else
            layout.add(std::make_unique<AudioParameterFloat>(id,s.name,NormalisableRange<float>(s.lo,s.hi,s.step),
                        s.initial,AudioParameterFloatAttributes().withLabel(s.unit)));
    }
    return layout;
}

Bindings::Bindings(State& s) : state(s)
{
    for (int k=0;k<count;++k) values[k]=s.getRawParameterValue(specs[k].id);
}

Values Bindings::read() const noexcept
{
    Values result;
    for (int k=0;k<count;++k) result[k]=values[k]->load(std::memory_order_relaxed);
    return result;
}

void Bindings::set(Key k,float v) const
{
    auto* p=state.getParameter(specs[k].id);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(v));
    p->endChangeGesture();
}
}
