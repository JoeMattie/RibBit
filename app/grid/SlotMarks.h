#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::grid {

// A note leaves this much of its slot free on each side.
inline constexpr float noteMargin = 1.0f;
inline constexpr float noteCorner = 4.0f;

// "C-2" for middle C, "C#2" for the key above it.
juce::String noteName(Pitch);

// Draws what a slot holds, and nothing for an empty one. Each kind has its own shape, so they can be
// told apart without colour:
//   note   a filled block with its name, instrument number, a loudness bar and a rising curve if it glides. The
//          fill has the colour of the pitch, and the border the colour of the instrument.
//   stop   a small square, as on a stop button
//   break  a thick bar on the left, where the pattern ends, and the word END
void drawSlotMark(juce::Graphics&, juce::Rectangle<float> slotBounds, const Slot&);

} // namespace iconsequence::grid
