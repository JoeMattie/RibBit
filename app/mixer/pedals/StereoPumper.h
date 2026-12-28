#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A car stereo with dolphins on its screen. Seven keys choose a setting, and one dial changes it.
inline constexpr int stereoPumperWidth = 452;
std::shared_ptr<const PedalDesign> stereoPumper();

} // namespace iconsequence::mixer
