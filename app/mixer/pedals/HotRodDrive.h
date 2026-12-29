#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// Red lacquer with flames and chrome, like an old car with a large engine. The more Drive, the wider the three flaps of
// the engine stand open. While a song plays, they open that wide with each hit and shut in between.
inline constexpr int hotRodDriveWidth = 354;
std::shared_ptr<const PedalDesign> hotRodDrive();

// Which picture shows the flaps, from 0 for shut to 20 for wide open. There is one for each 5% of Drive. The hit is as in
// SoundNow.
inline constexpr int lastFlap = 20;
int flapFor(const TubeDrive&, std::optional<float> hit = {});

} // namespace iconsequence::mixer
