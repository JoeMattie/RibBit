#pragma once

#include "AveragedSoundClock.h"
#include "synth/engine/LiveEngine.h"

#include <deque>
#include <utility>

namespace iconsequence {

// How far across its step the playhead is, for a line that glides exactly with the sound.
//
// The engine says when each step starts and ends in its sound, and this works out from the clock which moment of
// the sound is heard now. That never goes back or more than twice as fast as the sound. The line itself goes to the
// left while the song plays backwards.
//
// With two songs, it knows the steps of both, as LiveEngine does. Both are played by the same clock, so the line goes
// on without a break when one of them takes over from the other.
class LineMotion {
public:
    using Clock = LiveEngine::Clock;

    // Each place in the app that has one of these needs a reader of its own.
    explicit LineMotion(StepReader readerToUse = StepReader::line) : reader(readerToUse) {}

    // Call this once per screen refresh, from one place only, because it takes the steps out of the engine.
    void update(LiveEngine&, Clock::time_point now, double delaySeconds);

    // How many steps lie between the playhead and the left edge of its pattern: 5.25 is a quarter of the way across
    // step 6. While playing, `heard` says which pattern that is. HeardPlayhead looks only at whole blocks, so it
    // enters a pattern a moment sooner or later than the sound does. Until they agree, this waits at the edge.
    // The direction counts only until the engine has told of a step.
    double stepsFromStart(const Playhead& heard, PlayDirection direction = PlayDirection::forwards) const
    {
        return stepsFromStart(inView, heard, direction);
    }
    // The same for the song that is not in view, with HeardPlayhead::heardInBackground().
    double stepsInBackground(const Playhead& heard, PlayDirection direction = PlayDirection::forwards) const
    {
        return stepsFromStart(inBackground, heard, direction);
    }

    // The step of the song in view that is heard now, for pictures that change with the steps.
    struct Step {
        int number = 0;     // In its pattern, from 0.
        double over = 0;    // How far over it the playhead is: 0 at its left edge, 1 at its right one.
        double seconds = 0; // How long all of it takes at the speed of now. 0 while that is not known.
    };
    Step stepNow(const Playhead& heard) const;

    // Call it together with LiveEngine::changeSongs().
    void changeSongs() { std::swap(inView, inBackground); }

private:
    struct Visit : StepCrossing {
        Clock::time_point onGrid; // When HeardPlayhead gets to it, which is not when it is heard.
    };
    using Crossings = std::deque<Visit>; // From a little before the one that is heard now to the newest.

    void add(Crossings&, StepCrossing, Clock::time_point onGrid) const;
    void followClock(const SoundClock&, Clock::time_point now, double delaySeconds);
    const Visit* newestVisit() const;
    double stepsFromStart(const Crossings&, const Playhead& heard, PlayDirection) const;
    Crossings::const_iterator crossingNow(const Crossings&, const Playhead& heard) const;
    const Visit* visitNow(const Crossings&, const Playhead& heard) const; // Null while it is not known.

    const StepReader reader;
    Crossings inView, inBackground;
    double heardUntil = 0; // In seconds of sound, like everything about crossings.
    AveragedSoundClock clock;
    Clock::time_point lastUpdate;
};

} // namespace iconsequence
