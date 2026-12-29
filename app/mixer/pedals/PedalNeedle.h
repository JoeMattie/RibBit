#pragma once

#include "../../app.h"

namespace iconsequence::mixer {

// How far a needle can go, in dB. 0 is the full level of a track, or of Master in its places. Each dial shows its own
// part of this.
inline constexpr juce::Range<float> needleReach{-54, 12};

// In degrees from straight up, to the right. `dial` goes from its lowest line to the highest.
float needleAngle(juce::Range<float> dial, float decibels);

// The needle on the dial of a pedal, in page units.
struct PedalNeedle {
    juce::Point<float> middle;
    float heightOfDial; // Beside its width, because the pedal leans back.
    float tip;          // From the middle.
    juce::Colour colour;
};
void drawNeedle(juce::Graphics&, const PedalNeedle&, float degreesFromTop);

} // namespace iconsequence::mixer
