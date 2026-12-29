#pragma once

#include "synth/instruments/Choices.h"
#include "synth/instruments/Random.h"

namespace iconsequence {

/// The wave of an LFO, from -1 to 1. `place` counts its cycles. The shapes jump, so what they move has to follow them
/// smoothly.
double lfoWave(LfoShape shape, double place, const RandomStream& random);

} // namespace iconsequence
