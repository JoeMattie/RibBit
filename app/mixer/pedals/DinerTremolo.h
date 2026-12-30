#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Milkshake": a diner with a neon tube around its counter. Its screen shows how loud both sides are in two waves, or
// the active step bars when Steps is on.
inline constexpr int dinerTremoloWidth = 480;
std::shared_ptr<const PedalDesign> dinerTremolo();

// The line of the left side in the screen, from one end to the other, and that of the right side.
struct WavesOfTremolo {
    std::vector<juce::Point<float>> left, right;
};
WavesOfTremolo wavesOf(const Tremolo&);

// One neon step bar inside the oval screen when Steps is on.
struct StepBarOfTremolo {
    juce::Rectangle<float> bar;
    int level = 0; // 0..100
};
std::vector<StepBarOfTremolo> stepBarsOf(const Tremolo&);

} // namespace iconsequence::mixer
