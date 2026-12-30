#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// Black all over, like an old games console. The two doors in its window stand as far open as the gate at this moment,
// and green light comes through between them.
inline constexpr int theBlackWidth = 510;
std::shared_ptr<const PedalDesign> theBlack();

// How far the doors stay open while the gate is shut, from 0 to 1: as much as Range still lets through, but never so
// little that nobody could see it. 0 for Full, for a gate that is off and for any other effect.
float leastOpening(const Effect&);

} // namespace iconsequence::mixer
