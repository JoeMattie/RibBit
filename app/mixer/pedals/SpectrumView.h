#pragma once

#include "PointScreen.h"
#include "../FallingBars.h"

namespace iconsequence::mixer {

// The sound that comes out of a pumper, on the screen of its pedal: a bar for each part of the tones, and a brighter
// dot above it.
PointScreen::Points spectrumView(const FallingBars::Picture&);

} // namespace iconsequence::mixer
