#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// The dial of a gauge on a pedal. Its lines go from 120 degrees at the left to 120 degrees at the right of straight up.
struct PedalGauge {
    juce::Point<float> middle;
    float height;            // Beside its width, because the pedal leans back.
    float toTip;             // From the middle of the needle, as it points to the side.
    juce::Range<float> dial; // From the lowest line to the highest, in dB.

    float angleAt(float decibels) const; // In degrees from straight up, to the right.
    void drawNeedle(juce::Graphics&, float decibels) const;
};

} // namespace iconsequence::mixer
