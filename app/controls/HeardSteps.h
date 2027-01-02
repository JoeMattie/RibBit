#pragma once

#include "../grid/AveragedSoundClock.h"
#include "core/edit/Take.h"
#include "synth/engine/LiveEngine.h"

#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace iconsequence {

enum class RecSnap { four, three, two, one, half, third, quarter, eighth };

struct SnapInterval {
    const char* label;
    int steps;
    int divisions;
};

inline constexpr std::array snapIntervals{
    SnapInterval{"4", 4, 1}, SnapInterval{"3", 3, 1}, SnapInterval{"2", 2, 1}, SnapInterval{"1", 1, 1},
    SnapInterval{"1/2", 1, 2}, SnapInterval{"1/3", 1, 3}, SnapInterval{"1/4", 1, 4}, SnapInterval{"1/8", 1, 8}};

struct RecordedStart {
    std::uint32_t visit;
    NoteOffset offset{};
};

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

    RecordedStart nearestTo(Time, double delaySeconds, RecSnap, const Song&, PlayDirection) const;

private:
    void add(const StepCrossing&, const std::vector<Column>& order);

    AveragedSoundClock clock;
    std::deque<Step> latest;
    std::uint32_t newestVisit = 0; ///< Also of an earlier Play.
};

} // namespace iconsequence
