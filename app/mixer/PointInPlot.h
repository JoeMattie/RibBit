#pragma once

#include "TonePlot.h"

namespace iconsequence::mixer {

// What the points on the curves of an EQ and of a filter have in common. A hand can take one and drag it.
namespace point {

inline constexpr float radius = 10.0f;
inline constexpr float reach = look::size::touchTarget / 2.0f; // Around its middle.
inline constexpr float slip = 5.0f; // How far the mouse or a finger may slip in any direction.

// How far a hand has gone in one direction. The first bit does not count, so that a tap moves nothing.
inline float withoutSlip(float moved)
{
    return moved - juce::jlimit(-slip, slip, moved);
}

// A hand can go so far beyond the edge that the number would be too large for an int.
template <typename Amount>
Amount nearest(double value)
{
    return Amount{juce::roundToInt(juce::jlimit<double>(Amount::lowest, Amount::highest, value))};
}

// Where one that lies outside is shown, so that a hand can still take it.
juce::Point<float> keptInside(const TonePlot&, juce::Point<float>);

void drawCircle(juce::Graphics&, juce::Point<float> middle, juce::Colour);
void drawRing(juce::Graphics&, juce::Point<float> middle);   // Around the chosen one.
void drawInNote(juce::Graphics&, juce::Point<float> middle); // The edge of what an automation note changes.

} // namespace point
} // namespace iconsequence::mixer
