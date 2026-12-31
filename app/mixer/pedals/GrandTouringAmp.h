#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Grand Touring": the inside of an old car for long journeys, with leather, wood and steel. A lever switches the amp
// on and off, a dial shows how loud it is at this moment, and a screen says which amplifier it sounds like.
inline constexpr int grandTouringAmpWidth = 485;
std::shared_ptr<const PedalDesign> grandTouringAmp();

inline constexpr juce::Range<float> ampDial{-54, 6}; // From the lowest line to the highest, in dB. Red begins at 0.

} // namespace iconsequence::mixer
