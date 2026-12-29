#pragma once

#include "core/playback/Timing.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace iconsequence {

/// How far the music has got. It counts in whole numbers, so it stays exact however long a song plays
/// and however often the tempo changes: a tick is sampleRate x 60 units long, and each frame moves the
/// music on by tempo x 4 x 200 of them, or by half as many at half speed. Backwards, it moves back by as many.
class MusicClock {
public:
    explicit MusicClock(double sampleRate) : unitsPerTick(std::llround(sampleRate) * 60) {}

    void start() { unitsPlayed = 0; }

    /// From now on. The music goes on from where it has got to.
    void setHalfSpeed(bool isOn) { halfSpeed = isOn; }
    bool isAtHalfSpeed() const { return halfSpeed; }

    /// From now on. The music turns around where it has got to.
    void setDirection(PlayDirection wanted) { sign = wanted == PlayDirection::forwards ? 1 : -1; }

    void moveOn(int frames, Tempo tempo) { unitsPlayed += frames * unitsPerFrame(tempo); }

    /// The frame nearest to this tick, counted from now, and the later one when two are as near.
    /// 0 when the tick has passed.
    std::int64_t framesUntil(std::int64_t tick, Tempo tempo) const
    {
        const std::int64_t unitsLeft = sign * (tick * unitsPerTick - unitsPlayed);
        if (unitsLeft <= 0)
            return 0;
        const std::int64_t perFrame = sign * unitsPerFrame(tempo);
        return (2 * unitsLeft + perFrame) / (2 * perFrame);
    }

    /// The place in the music so many frames ago, in ticks.
    double ticksAgo(int frames, Tempo tempo) const
    {
        return static_cast<double>(unitsPlayed - frames * unitsPerFrame(tempo)) / static_cast<double>(unitsPerTick);
    }

    /// What is due at a tick starts on a whole sample. This says by how much that has moved it, in ticks: less than 0
    /// when it starts early. The frame counts from now, at this tempo. 0 for what is late or early for another reason.
    double ticksMovedByRounding(std::int64_t tick, int frame, Tempo tempo) const
    {
        const std::int64_t unitsLate = sign * (unitsPlayed + frame * unitsPerFrame(tempo) - tick * unitsPerTick);
        // Half a sample, and the tempo and the speed may have been any other when it was rounded.
        const std::int64_t mostByRounding = unitsPerFrameAtFullSpeed(Tempo{Tempo::highest}) / 2;
        const bool isByRounding = unitsLate >= -mostByRounding && unitsLate <= mostByRounding;
        return isByRounding ? static_cast<double>(unitsLate) / static_cast<double>(unitsPerTick) : 0;
    }

    /// Counts ticks from a frame on, for as long as the tempo, the speed and the direction stay. It is made of whole
    /// numbers, so a frame has exactly the same place wherever the counting begins.
    struct Count {
        std::int64_t units;
        std::int64_t unitsPerFrame; ///< Less than 0 when the music goes backwards.
        std::int64_t unitsPerTick;

        double at(int frame) const
        {
            return static_cast<double>(units + frame * unitsPerFrame) / static_cast<double>(unitsPerTick);
        }
        /// How many ticks a frame lasts, whichever way they go.
        double perFrame() const
        {
            return static_cast<double>(std::abs(unitsPerFrame)) / static_cast<double>(unitsPerTick);
        }
    };

    /// From this tick, beginning so many frames ago.
    Count countFrom(std::int64_t tick, int framesAgo, Tempo tempo) const
    {
        const std::int64_t perFrame = unitsPerFrame(tempo);
        return {unitsPlayed - framesAgo * perFrame - tick * unitsPerTick, perFrame, unitsPerTick};
    }

private:
    static constexpr std::int64_t ticksPerBeat = 4 * ticksPerStep;
    static_assert(ticksPerBeat % 2 == 0, "half of it must be exact too");

    static std::int64_t unitsPerFrameAtFullSpeed(Tempo tempo) { return tempo.value() * ticksPerBeat; }
    std::int64_t unitsPerFrame(Tempo tempo) const
    {
        return sign * (unitsPerFrameAtFullSpeed(tempo) / (halfSpeed ? 2 : 1));
    }

    std::int64_t unitsPerTick;
    std::int64_t unitsPlayed = 0;
    std::int64_t sign = 1; ///< -1 backwards.
    bool halfSpeed = false;
};

} // namespace iconsequence
