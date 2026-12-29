#pragma once

#include "core/model/Pattern.h"

#include <bitset>
#include <cstdint>

namespace iconsequence {

/// A step that comes after the one that plays, if nobody edits the song or asks for something else until then.
struct StepAhead {
    std::int64_t framesUntil = 0;
    std::bitset<trackCount> notes; ///< The tracks on which a note begins with it.
};

} // namespace iconsequence
