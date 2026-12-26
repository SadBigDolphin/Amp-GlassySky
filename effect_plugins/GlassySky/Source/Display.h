#pragma once
#include "Registration.h"
namespace sky
{
struct Display
{
    std::atomic<float> inputPeak{0},outputPeak{0};
    std::function<bool(const juce::File&)> import;
    std::function<juce::String()> filename;
};

}
