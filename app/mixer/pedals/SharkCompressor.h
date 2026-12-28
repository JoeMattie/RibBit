#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "Sound Eater": the nose of a plane with the mouth of a shark. The light on its radar shows how much it turns the
// sound down at this moment.
inline constexpr int sharkCompressorWidth = 544;
std::shared_ptr<const PedalDesign> sharkCompressor();

// How far that light goes, from 0 in the middle to 1 at the outermost ring. The three rings stand for 3, 6 and 12 dB,
// at equal distances.
float radarReach(float squashedDecibels);

} // namespace iconsequence::mixer
