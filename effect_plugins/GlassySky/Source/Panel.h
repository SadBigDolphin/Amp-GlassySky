#pragma once
#include "Display.h"

namespace sky
{
std::unique_ptr<juce::Component> makePanel(Bindings&,Display&);
inline constexpr int panelWidth=1160,panelHeight=584;
}
