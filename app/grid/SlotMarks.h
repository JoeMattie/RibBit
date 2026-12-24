#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::grid {

// "C-2" for middle C, "C#2" for the key above it.
juce::String noteName(Pitch);

// The one place that decides which colour a note is filled with. Its hold marks follow it.
juce::Colour fillColour(const Note&);

// How a hold mark looks. That depends on what it follows, so it can change when only another slot does.
struct HoldLook {
    juce::Colour colour;
    bool isDimmed = false;

    friend bool operator==(const HoldLook&, const HoldLook&) = default;
};
HoldLook holdLook(const Pattern&, SlotPosition mark);

// Draws what a slot holds, and nothing for an empty one. Each kind has its own shape, so they can be
// told apart without colour:
//   note   a filled block with its name, instrument number, a loudness bar and a rising curve if it glides
//   hold   two bars in a lighter colour of the note, which reach out from it. Dimmed and broken up if there is no note
//   break  a thick bar on the left, where the pattern ends, and the word END
void drawSlotMark(juce::Graphics&, juce::Rectangle<float> slotBounds, const Pattern&, SlotPosition);

} // namespace iconsequence::grid
