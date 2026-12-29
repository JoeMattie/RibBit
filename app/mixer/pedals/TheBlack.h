#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// Black all over, like an old games console. The two doors in its window stand as far open as the gate at this moment,
// and green light comes through between them.
inline constexpr int theBlackWidth = 440;
std::shared_ptr<const PedalDesign> theBlack();

} // namespace iconsequence::mixer
