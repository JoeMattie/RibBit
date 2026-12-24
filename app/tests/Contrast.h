#pragma once

#include "app.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::test {

// A red, green or blue channel without the curve of the screen.
inline double linear(float channel)
{
    return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

inline double luminance(juce::Colour colour)
{
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

// The contrast ratio defined by the WCAG 2 accessibility guidelines, from 1 to 21.
inline double contrast(juce::Colour a, juce::Colour b)
{
    const auto [darker, lighter] = std::minmax({luminance(a), luminance(b)});
    return (lighter + 0.05) / (darker + 0.05);
}

} // namespace iconsequence::test
