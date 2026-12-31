#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

inline constexpr int astroMaticWidth = 554;
FlangerPicture flangerPicture(const Flanger&, double secondsOfStep, float sweep, float hit);
std::shared_ptr<const PedalDesign> astroMatic();

} // namespace iconsequence::mixer
