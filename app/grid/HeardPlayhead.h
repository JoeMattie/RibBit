#pragma once

#include "../sound/UntilHeard.h"

namespace iconsequence {

// The step that is heard now, for anything that shows playback. Starting, jumping and stopping are held back too, see
// UntilHeard.
class HeardPlayhead {
public:
    using Clock = LiveEngine::Clock;

    // Call this once per screen refresh. `workedOut` comes from LiveEngine::playhead().
    // Returns true when the heard playhead has changed.
    bool update(const Playhead& workedOut, Clock::time_point now, double deviceDelaySeconds);

    const Playhead& heard() const { return current; }

    // How long the sound takes to the ears, as the last update() was told.
    double delaySeconds() const { return delay; }

private:
    UntilHeard<Playhead> waiting;
    Playhead current;
    double delay = 0;
};

} // namespace iconsequence
