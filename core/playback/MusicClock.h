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
