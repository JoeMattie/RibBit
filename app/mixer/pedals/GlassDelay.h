#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Lily Echo": a body of green glass, and in it a tube whose filaments are the echoes.
inline constexpr int glassDelayWidth = 448;
std::shared_ptr<const PedalDesign> glassDelay();

// A filament of the tube. Those of the left side stand up from the middle of the tube, those of the right hang down.
struct Filament {
    float x, height;
    float strength; // Beside the first echo, which has 1. Weaker ones are more orange.
};

// One for each echo of a side, as far as the tube goes. Its width stands for time, always at the same scale, so that a
// longer time shows as a wider gap.
std::vector<Filament> filaments(const Delay&, EchoSteps side, float tallest);

} // namespace iconsequence::mixer
