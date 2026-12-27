#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::patterns {

// Where a pattern has colour: that of the fill of its notes in the grid. A note has it in its own slot, and one that a
// stop ends in every slot up to that stop, like the line between them in the grid.
using ColouredPattern = std::array<std::array<std::optional<juce::Colour>, stepCount>, tracksInPattern>;
ColouredPattern colouredPattern(const Pattern&);

// How many of its 128 slots have colour.
int filledSlots(const ColouredPattern&);

// From this many on, a chip has the full colours of its notes.
inline constexpr int slotsForFullColour = 32;

// How much of these colours a chip has away from its notes, from 0.2 for one filled slot to 1. The rest is dark.
float brightnessWith(int filled);

// The pattern as a small picture, with the space between its notes blended: dark with few notes, and brighter the more
// slots are filled. None for a pattern without a note.
juce::Image gradientOf(const ColouredPattern&);

// The gradient over a whole chip, whatever its size.
juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip);

} // namespace iconsequence::patterns
