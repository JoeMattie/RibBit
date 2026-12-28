#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A window into the ocean in a frame of brass, with a gauge. It has no name yet, and the place for one is empty.
inline constexpr int oceanReverbWidth = 494;
std::shared_ptr<const PedalDesign> oceanReverb();

} // namespace iconsequence::mixer
