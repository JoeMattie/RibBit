#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Hot Toad": mint and cream enamel with a chrome bumper. Its screen shows which tones go through.
inline constexpr int toadFilterWidth = 654;
std::shared_ptr<const PedalDesign> toadFilter();

// What the filter does to a tone, in dB. Below 0, it makes the tone quieter. The large view of the filter has it too.
double loudnessAt(const TrackFilter&, double hertz, double sampleRate);

// That at Cutoff, which is the same for every type, and with 24 dB as well.
double loudnessAtCutoff(Resonance);

// That for all tones, from the left end of the screen to the right one. A tone stands above the place where the cap of
// Cutoff would be for it.
std::vector<juce::Point<float>> filterCurve(const TrackFilter&, double sampleRate);

} // namespace iconsequence::mixer
