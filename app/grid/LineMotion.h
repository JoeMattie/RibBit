#pragma once

#include "synth/engine/LiveEngine.h"

#include <deque>

namespace iconsequence {

// How far across its step the playhead is, for a line that glides exactly with the sound.
//
// The engine says when each step starts and ends in its sound, and this works out from the clock which moment of
// the sound is heard now. The device asks for its blocks a little early or late. So this follows them on average,
// and never goes back or more than twice as fast as the sound.
class LineMotion {
public:
    using Clock = LiveEngine::Clock;

    // Call this once per screen refresh, from one place only, because it takes the steps out of the engine.
    void update(LiveEngine&, Clock::time_point now, double delaySeconds);

    // How many steps the playhead has come from the start of its pattern: 5.25 is a quarter of the way across
    // step 6. While playing, `heard` says which pattern that is. HeardPlayhead looks only at whole blocks, so it
    // enters a pattern a moment sooner or later than the sound does. Until they agree, this waits at the edge.
    double stepsFromStart(const Playhead& heard) const;

private:
    struct Visit : StepCrossing {
        Clock::time_point onGrid; // When HeardPlayhead gets to it, which is not when it is heard.
    };
    using Crossings = std::deque<Visit>;

    void add(StepCrossing, Clock::time_point onGrid);
    void followClock(const SoundClock&, Clock::time_point now, double delaySeconds);
    Crossings::const_iterator crossingNow(const Playhead& heard) const;

    Crossings crossings;   // From a little before the one that is heard now to the newest.
    double heardUntil = 0; // In seconds of sound, like everything about crossings.
    double secondsMade = 0;
    Clock::time_point soundBegan; // As in SoundClock, on average.
    Clock::time_point lastUpdate;
};

} // namespace iconsequence
