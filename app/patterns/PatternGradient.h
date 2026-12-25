#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::patterns {

// The two colours that a note has in the grid.
struct NoteInColour {
    juce::Colour fill, instrument;

    friend bool operator==(const NoteInColour&, const NoteInColour&) = default;
};

// Where a pattern has colour. A note has it in its own slot, and one that a stop ends in every slot up to that stop,
// like the line between them in the grid.
using ColouredPattern = std::array<std::array<std::optional<NoteInColour>, stepCount>, tracksInPattern>;
ColouredPattern colouredPattern(const Pattern&);

// The pattern as a small picture, 32 steps wide and 4 tracks high, with the space between its notes blended. None for a
// pattern without a note.
juce::Image gradientOf(const ColouredPattern&);

// The gradient over a whole chip, whatever its size.
juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip);

} // namespace iconsequence::patterns
