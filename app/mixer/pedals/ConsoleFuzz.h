#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "16-Bit Master": a black console with a slide switch, and a wide screen where a frog sits on a wave of pixels. The
// screen shines while the fuzz is on.
SurfWave waveOf(const WatchedSound&, double sampleRate);
inline constexpr int consoleFuzzWidth = 564;
std::shared_ptr<const PedalDesign> consoleFuzz();

} // namespace iconsequence::mixer
