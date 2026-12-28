#include "Metal.h"

#include <cmath>
#include <numbers>

namespace iconsequence::look {

Slope downMetal(juce::Rectangle<float> area, float degrees)
{
    return {{area.getCentreX(), area.getY()},
            juce::Point{std::tan(juce::degreesToRadians(degrees)), 1.0f} / area.getHeight()};
}

Slope acrossMetal(juce::Rectangle<float> area)
{
    const auto lean = std::tan(juce::degreesToRadians(22.0f));
    const auto zero = area.getBottomLeft().translated(-lean / 4 * area.getWidth(), 0);
    return {zero, juce::Point{1.0f, lean} / area.getWidth()};
}

float lightAt(float across)
{
    constexpr float lightsInWidth = 1.5f, firstLight = 0.5f;
    return std::cos(2 * std::numbers::pi_v<float> * lightsInWidth * across + firstLight);
}

} // namespace iconsequence::look
