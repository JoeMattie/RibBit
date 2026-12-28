#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A window into the ocean in a frame of brass, with a gauge for how loud the reverb is at this moment. It has no name
// yet, and the place for one is empty.
inline constexpr int oceanReverbWidth = 494;
std::shared_ptr<const PedalDesign> oceanReverb();

inline const juce::Rectangle<int> oceanGauge{64, 10, 63, 53}; // On the pedal, with all that its needle can reach.
inline constexpr juce::Range<float> oceanDial{-48, 12}; // From the lowest line to the highest, in dB. Red begins at 0.
float needleAngle(float decibels);                      // In degrees from straight up, to the right.

} // namespace iconsequence::mixer
