#pragma once

#include "synth/engine/LiveEngine.h"

#include <optional>

namespace iconsequence {

/// What a key can say about how it went down or up. A key of a MIDI keyboard knows both, a letter and a finger neither.
struct KeyTouch {
    std::optional<Velocity> velocity;                  ///< Otherwise, the one that is set.
    std::optional<LiveEngine::Clock::time_point> when; ///< Otherwise, now.
};

} // namespace iconsequence
