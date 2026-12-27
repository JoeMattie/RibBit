#pragma once

namespace iconsequence::songs {

// The size of a chip in the Pattern Grid. Chips of other sizes have the same shape.
inline constexpr float chipWidth = look::size::slotWidth - 2, chipHeight = look::size::slotHeight - 2;
inline constexpr float chipCorner = 3.5f;

// The thin line of light along the lower edge of a chip: how white it is.
namespace chipline {
inline constexpr float usual = 0.5f, onEmptyPlace = 0.18f, none = 0;
}

// Draws the chip of a pattern, in the Pattern Grid and in the picture of a song.
void paintChip(juce::Graphics&, juce::Rectangle<float> area, const juce::FillType&, float line = chipline::usual);

} // namespace iconsequence::songs
