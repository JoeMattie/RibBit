#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Chick": the front of a red racing car, with a yellow gauge for how much of the peaks is held back at this moment,
// a 3-second LUFS readout, and a live-only Compare button.
inline constexpr int racerMaximizerWidth = 500;
std::shared_ptr<const PedalDesign> racerMaximizer();

// Formats a 3-second LUFS value for the dash display ("-14.2"), or "--" when silent.
juce::String lufsText(float lufs);

inline constexpr juce::Range<float> racerDial{0, 24}; // From the lowest line to the highest, in dB. Red begins at 18.

} // namespace iconsequence::mixer
