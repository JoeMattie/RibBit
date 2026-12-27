#pragma once

#include "../grid/AveragedSoundClock.h"
#include "core/edit/Take.h"
#include "synth/engine/LiveEngine.h"

#include <cstdint>
#include <deque>
#include <vector>

namespace iconsequence {

/// For live recording: which step is heard at a moment, going by when the steps begin in the sound.
class HeardSteps {
public:
    using Time = LiveEngine::Clock::time_point;

    struct Step {
        StepVisit visit;
        double start, end; ///< In seconds of sound, as in StepCrossing.
        std::uint64_t run; ///< As in StepCrossing.
    };

    /// Takes the new steps out of the engine. Call it often, and from one place only. What belongs to an earlier Play
    /// than this one is left out.
    void update(LiveEngine&, const std::vector<Column>& order, std::uint64_t playCommand);

    /// Those of the last few seconds, from the oldest on. The newest ones have begun in the engine, but may not be
    /// heard yet.
    const std::deque<Step>& steps() const { return latest; }

    /// The visit to which something belongs that somebody does at this time: the one that is heard then or the next
    /// one, whichever starts nearer. Exactly halfway, it is the next one.
    std::uint32_t nearestTo(Time, double delaySeconds) const;

private:
    void add(const StepCrossing&, const std::vector<Column>& order);

    AveragedSoundClock clock;
    std::deque<Step> latest;
    std::uint32_t newestVisit = 0; ///< Also of an earlier Play.
};

} // namespace iconsequence
