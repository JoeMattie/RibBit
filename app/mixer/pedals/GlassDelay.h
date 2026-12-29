#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Lily Echo": a body of green glass, and in it a tube whose filaments are the echoes. While a song plays, each of them
// lights up when one hears it.
inline constexpr int glassDelayWidth = 448;
std::shared_ptr<const PedalDesign> glassDelay();

// A filament of the tube. Those of the left side stand up from the middle of the tube, those of the right hang down.
struct Filament {
    double steps; // So long after the sound comes this echo.
    float x, height;
    float strength; // Beside the first echo, which has 1. Weaker ones are more orange.
};
inline constexpr float tallestLeft = 20, tallestRight = 18;
inline constexpr int stepsInTube = 21;

// One for each echo of a side, as far as the tube goes. Its width stands for time, always at the same scale, so that a
// longer time shows as a wider gap.
std::vector<Filament> filaments(const Delay&, EchoSteps side, float tallest);

} // namespace iconsequence::mixer
