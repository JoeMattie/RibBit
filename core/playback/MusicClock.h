#pragma once

#include "core/playback/Timing.h"

#include <cmath>
#include <cstdint>

namespace iconsequence {

/// How far the music has got. It counts in whole numbers, so it stays exact however long a song plays
/// and however often the tempo changes: a tick is sampleRate x 60 units long, and each frame moves the
/// music on by tempo x 4 x 200 of them.
class MusicClock {
public:
    explicit MusicClock(double sampleRate) : unitsPerTick(std::llround(sampleRate) * 60) {}

    void start() { unitsPlayed = 0; }
    void moveOn(int frames, Tempo tempo) { unitsPlayed += frames * unitsPerFrame(tempo); }

    /// The frame nearest to this tick, counted from now, and the later one when two are as near.
    /// 0 when the tick has passed.
    std::int64_t framesUntil(std::int64_t tick, Tempo tempo) const
    {
        const std::int64_t unitsLeft = tick * unitsPerTick - unitsPlayed;
        if (unitsLeft <= 0)
            return 0;
        return (2 * unitsLeft + unitsPerFrame(tempo)) / (2 * unitsPerFrame(tempo));
    }

    /// The place in the music so many frames ago, in ticks.
    double ticksAgo(int frames, Tempo tempo) const
    {
        return static_cast<double>(unitsPlayed - frames * unitsPerFrame(tempo)) / static_cast<double>(unitsPerTick);
    }

    /// What is due at a tick starts on a whole sample. This says by how much that has moved it, in ticks: less than 0
    /// when it starts early. The frame counts from now, at this tempo. 0 for what is late for another reason.
    double ticksMovedByRounding(std::int64_t tick, int frame, Tempo tempo) const
    {
        const std::int64_t unitsLate = unitsPlayed + frame * unitsPerFrame(tempo) - tick * unitsPerTick;
        // Half a sample, and the tempo may have been any other when it was rounded.
        const std::int64_t mostByRounding = unitsPerFrame(Tempo{Tempo::highest}) / 2;
        return unitsLate > mostByRounding ? 0 : static_cast<double>(unitsLate) / static_cast<double>(unitsPerTick);
    }

private:
    static std::int64_t unitsPerFrame(Tempo tempo)
    {
        constexpr std::int64_t ticksPerBeat = 4 * ticksPerStep;
        return tempo.value() * ticksPerBeat;
    }

    std::int64_t unitsPerTick;
    std::int64_t unitsPlayed = 0;
};

} // namespace iconsequence
