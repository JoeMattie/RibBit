#pragma once

#include "../grid/RaisedKey.h"

namespace iconsequence::mixer {

// The small blocks of a level meter, one above the other. Each is on or off, like the lights of a real mixer.
//
// They are on whole pixels of the screen, so that all of them and all gaps are equally high. How many there are depends
// on the pixels in the area: 48 when these can be shared out like that, and fewer in a small window.
class LevelBlocks {
public:
    LevelBlocks(juce::Rectangle<float> area, const grid::Pixels&);

    int count() const { return number; }

    // How many are on. The level is 0 for silence and 1 for the full level, on the scale of a fader.
    int litAt(float level) const;

    // Each colour belongs to a height, so a level that rises goes from green through yellow to red.
    juce::Colour colourOf(int index, bool isLit) const;

    juce::Rectangle<float> block(int index) const; // Counted from the bottom, from 0.

    // From here on, a position goes from 0 at the bottom of the lowest block to 1 at the top of the highest.
    juce::Rectangle<float> gapNearestTo(double position) const;
    juce::Rectangle<float> lineAt(double position, float thickness) const;

    // For small shapes, which would blur anywhere else.
    float atWholePixel(float x) const;
    float atLeastPixels(float units) const { return units * juce::jmax(1.0f, 1 / pixels.perUnit); }

private:
    juce::Rectangle<float> inUnits(int top, int height) const;

    grid::Pixels pixels;
    int left = 0, right = 0, bottom = 0; // All in pixels
    int step = 0, gap = 0;
    int number = 0;
};

} // namespace iconsequence::mixer
