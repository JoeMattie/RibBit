#pragma once

#include "app.h"

namespace iconsequence::grid {

// How the grid lies on the pixels of the screen.
struct Pixels {
    float perUnit = 1.0f;
    juce::Point<float> origin; // Where the grid begins, in pixels from a corner of one.

    static Pixels under(const juce::Component&, const juce::Graphics&);
};

inline constexpr float keyCorner = 5.25f;

// A note and a stop look like a small raised key: a body in the colour of the instrument, and on it the face, which
// leaves a lip free below. The key can have any width and height.
juce::Rectangle<float> faceOf(juce::Rectangle<float> body);
void drawRaisedKey(juce::Graphics&, juce::Rectangle<float> body, juce::Colour bodyColour, juce::Colour faceColour,
                   const Pixels&);

} // namespace iconsequence::grid
