#pragma once

#include "synth/engine/LiveEngine.h"

#include <deque>

namespace iconsequence {

// The step that is heard now, for anything that shows playback.
//
// The engine works out sound some time before the sound device plays it. That is around 10 ms for a good
// sound card and 200 ms or more for wireless headphones. This holds each change back for as long, so the
// screen and the ears agree. Starting, jumping and stopping are held back too.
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
    struct Change {
        Clock::time_point heardAt;
        Playhead playhead;
    };

    std::deque<Change> waiting;
    Playhead current;
    double delay = 0;
};

} // namespace iconsequence
