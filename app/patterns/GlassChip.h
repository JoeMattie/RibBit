#pragma once

#include "PatternGlass.h"

namespace iconsequence::patterns {

// What the chip of a pattern with automation notes is made of. The images are as large as the finished one. Each begins
// at the upper left corner of the chip, and is of the software kind.
struct GlassChip {
    PatternGlass glass;
    juce::Point<float> size; // In pixels. The last ones to the right and below can be parts.
    juce::Image plain;       // The chip without glass. Not needed for a pattern without notes.
    juce::Image below;       // What one sees through the glass, all over the image. Not needed there either.
    juce::Colour behind;     // This shows instead. See behindGlass().
    juce::Image number;      // Only how opaque it is counts. None on a chip without a number.

    // As large as the finished chip
    juce::Rectangle<int> pixels() const;
};

// What shows through the glass of a pattern without notes: the colour of the empty place, or a dark one where the white
// number could not be read on it. That comes from the colour that a pattern without notes has in this skin.
juce::Colour behindGlass(juce::Colour emptyPlace, juce::Colour patternWithoutNotes);

// The finished chip without its number. Any thread may call this, if it may make this type of image.
juce::Image pictureOf(const GlassChip&, const juce::ImageType&);

} // namespace iconsequence::patterns
