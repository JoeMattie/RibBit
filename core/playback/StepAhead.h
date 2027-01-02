#pragma once

#include "core/model/Pattern.h"

#include <array>
#include <bitset>
#include <cstdint>

namespace iconsequence {

/// Starts still to come on one step, if nobody edits the song or asks for something else until then.
struct StepAhead {
    std::int64_t framesUntil = 0;
    std::bitset<trackCount> notes;
    std::array<int, trackCount> offsets{}; ///< Frames after framesUntil for each track.
    bool current = false; ///< Only delayed notes remain on this step.
};

} // namespace iconsequence
