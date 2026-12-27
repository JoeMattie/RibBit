#pragma once

#include "synth/engine/LiveEngine.h"

namespace iconsequence {

// Which second of the engine's sound comes out at which moment.
//
// The device asks for its blocks a little early or late. So this goes by their average over about a second.
class AveragedSoundClock {
public:
    using Clock = LiveEngine::Clock;

    void follow(const SoundClock&);

    // False before the first sound.
    bool isKnown() const { return made > 0; }
    double secondsMade() const { return made; }
    // Counts as SoundClock does. The delay to the ears is not in it.
    double secondsAt(Clock::time_point) const;

private:
    double made = 0;
    Clock::time_point began; // As in SoundClock, on average.
};

} // namespace iconsequence
