#pragma once
#include "Parameters.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace sky
{
using State=juce::AudioProcessorValueTreeState;
State::ParameterLayout makeLayout();

struct Bindings
{
    explicit Bindings(State&);
    Values read() const noexcept;
    void set(Key,float) const;
    State& state;
private:
    std::array<std::atomic<float>*,count> values{};
};
}
