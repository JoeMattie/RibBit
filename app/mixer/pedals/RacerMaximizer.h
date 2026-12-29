#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Chick": the front of a red racing car, with a yellow gauge for how much of the peaks is held back at this moment.
inline constexpr int racerMaximizerWidth = 448;
std::shared_ptr<const PedalDesign> racerMaximizer();

inline constexpr juce::Range<float> racerDial{0, 24}; // From the lowest line to the highest, in dB. Red begins at 18.

} // namespace iconsequence::mixer
