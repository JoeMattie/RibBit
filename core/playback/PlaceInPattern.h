#pragma once

#include "core/playback/MusicClock.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// Where the song is from one frame on, until the step that plays then ends. It is for what goes by the steps and not
/// by the notes. A frame has the same place in blocks of any size.
struct PlaceInPattern {
    int step; ///< In its pattern, from 0.
    /// The one after it, which is step 0 of the next pattern or where a jump goes. Empty when the song ends.
    std::optional<int> nextStep;
    bool goesOn;           ///< Whether that step simply follows. Not so before a jump, whatever its number is.
    std::uint32_t stretch; ///< Of steps that follow on each other. A pattern, a jump and Play each begin a new one.
    Shuffle shuffle;
    MusicClock::Count ticks; ///< From the start of the pattern.

    /// Never less than the start of the step, which is moved to a whole sample.
    double tickAt(int frame) const
    {
        return std::max(ticks.at(frame), static_cast<double>(stepStartTick(step, shuffle)));
    }
};

} // namespace iconsequence
