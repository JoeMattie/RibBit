#pragma once

#include "NeonLight.h"

namespace iconsequence::mixer {

// How strongly the blue rings of a car stereo shine while a song plays. They have all of their light on each beat,
// where the metronome has it, and lose it softly until the next. A part of it stays, because dark rings mean that the
// effect is off. They keep all of it when more than 3 beats come in a second. The start of a short pattern counts as
// well.
inline constexpr float glowBetweenBeats = 0.4f;
float glowOfBeat(const LineMotion::Step&, const NeonLight::Way&, double secondsOfStep);

} // namespace iconsequence::mixer
