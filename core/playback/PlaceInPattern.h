#pragma once

#include "core/playback/MusicClock.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// Where a place of the playing order begins, when the song plays from its start.
struct PatternStart {
    std::int64_t steps = 0; ///< Before it.
    std::int64_t ticks = 0; ///< The same with the shuffle.

    friend bool operator==(const PatternStart&, const PatternStart&) = default;
};

/// Where the song is from one frame on, until the step that plays then ends. It is for what goes by the steps and not
/// by the notes. A frame has the same place in blocks of any size.
struct PlaceInPattern {
    int step; ///< In its pattern, from 0.
    /// The one that plays after it, in the next pattern too or where a jump goes. Empty when the song ends.
    std::optional<int> nextStep;
    bool goesOn;           ///< Whether that step simply follows. Not so before a jump, whatever its number is.
    std::uint32_t stretch; ///< Of steps that follow on each other. A pattern, a jump and Play each begin a new one.
    Shuffle shuffle;
    MusicClock::Count ticks; ///< From the start of the pattern.
    PlayDirection direction = PlayDirection::forwards;
    PatternStart start{};     ///< Of the pattern.
    PatternStart nextStart{}; ///< Of the one that nextStep is in.

    /// Never before the step begins, which is moved to a whole sample.
    double tickAt(int frame) const
    {
        const double tick = ticks.at(frame);
        const auto entry = static_cast<double>(tickOfEntry(step, shuffle, direction));
        return direction == PlayDirection::forwards ? std::max(tick, entry) : std::min(tick, entry);
    }

    /// From a later frame on, in the same step.
    PlaceInPattern later(int frames) const
    {
        PlaceInPattern there = *this;
        there.ticks.units += frames * ticks.unitsPerFrame;
        return there;
    }
};

} // namespace iconsequence
