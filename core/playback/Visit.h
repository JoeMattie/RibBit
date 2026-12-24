#pragma once

#include "core/playback/PlayOrder.h"

#include <cstdint>

namespace iconsequence {

/// One particular time that playback comes to a step. In a loop, a step has a new visit on every pass.
struct Visit {
    PlayPosition step;
    std::int64_t number = 0; ///< Goes up by one with every step that plays, also after a jump.

    friend bool operator==(const Visit&, const Visit&) = default;
};

} // namespace iconsequence
