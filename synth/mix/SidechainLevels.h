#pragma once

#include "core/model/Pattern.h"

#include <array>
#include <span>

namespace iconsequence {

/// How loud each track is that a compressor listens to, frame by frame and on its louder side. That is before its
/// fader, MUTE, SOLO and effects. 1 is the top of its meter with the fader at 100%. Empty for a track that no compressor
/// listens to.
using SidechainLevels = std::array<std::span<const float>, trackCount>;

} // namespace iconsequence
