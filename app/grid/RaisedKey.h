#pragma once

#include "app.h"

#include <functional>

namespace iconsequence::grid {

// How the grid lies on the pixels of the screen.
struct Pixels {
    float perUnit = 1.0f;
    juce::Point<float> origin; // Where the grid begins, in pixels from a corner of one.

    static Pixels under(const juce::Component&, const juce::Graphics&);
};

inline constexpr float keyCorner = 4.5f;

// A note and a stop look like a small raised key that stands on the lower edge of its tile: a body in the colour of
// the instrument, and on it the face. What shows of the body below the face is the lip. The thicker it is, the higher
// the face stands. The tile can have any width and height.
struct RaisedKey {
    static constexpr float highestLip = 6.25f; // With it, the key is as high as its tile.

    RaisedKey(juce::Rectangle<float> tile, float lip, const Pixels&);

    juce::Rectangle<float> body, face;
};

// What a key looks like. It is drawn once and kept as a picture, so two keys that differ in the drawing of their sign
// need different numbers for it.
struct KeyLook {
    juce::Colour body, face, sign;
    int signNumber;
    std::function<void(juce::Graphics&, juce::Rectangle<float> face)> drawSign;
};

void drawRaisedKey(juce::Graphics&, const RaisedKey&, const KeyLook&, const Pixels&);

} // namespace iconsequence::grid
