#pragma once

#include "app.h"

namespace iconsequence::grid {

// How the grid lies on the pixels of the screen.
struct Pixels {
    float perUnit = 1.0f;
    juce::Point<float> origin; // Where the grid begins, in pixels from a corner of one.

    static Pixels under(const juce::Component&, const juce::Graphics&);
};

// Where a key lies on the pixels: the one that holds its corner, and the place in it. A picture is only quick to draw
// when its pixels fall exactly on those of the screen. So a key does not lie anywhere inside a pixel, but only at a few
// places. The larger the keys are, the less a part of a pixel matters.
struct OnPixels {
    OnPixels(juce::Point<float> corner, const Pixels&);

    juce::Point<float> inPixel() const { return place.toFloat() / static_cast<float>(places); }
    int number() const { return place.y * places + place.x; }

    int places; // In each direction.
    juce::Point<float> pixel;
    juce::Point<int> place;
};

inline constexpr float keyCorner = 4.5f, faceCorner = 3.25f;

// A note and a stop look like a small raised key that stands on the lower edge of its tile: a body in the colour of
// the instrument, and on it the face. What shows of the body below the face is the lip. The thicker it is, the higher
// the face stands. The tile can have any width and height.
struct RaisedKey {
    static constexpr float highestLip = 6.25f; // With it, the key is as high as its tile.

    RaisedKey(juce::Rectangle<float> tile, float lip, const Pixels&);

    juce::Rectangle<float> body, face;
};

void drawRaisedKey(juce::Graphics&, const RaisedKey&, juce::Colour body, juce::Colour face, const Pixels&);

// The same with a body of polished metal. Its lights show these pitches, in semitones.
void drawMetalKey(juce::Graphics&, const RaisedKey&, juce::Colour body, juce::Colour face, const Pixels&,
                  const std::vector<int>& pitches);

} // namespace iconsequence::grid
