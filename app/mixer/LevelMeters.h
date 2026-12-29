#pragma once

#include "../sound/UntilHeard.h"
#include "synth/mix/Mixer.h"

namespace iconsequence::mixer {

// Enough for the eye, and it keeps a computer cool: with 16 loud tracks nearly every picture moves all meters.
inline constexpr int meterPicturesPerSecond = 20;

// How loud each track, each four of them together and the whole song are at the moment, as the height of a meter beside
// each fader. A meter rises at once and falls smoothly, so that the eye can follow a short drum.
class LevelMeters {
public:
    using Clock = LiveEngine::Clock;

    // Call this whenever the meters can be drawn again. `workedOut` comes from LiveEngine::takeLevels(), and the delay
    // from HeardPlayhead. Returns true when a meter has moved.
    bool update(const Levels& workedOut, Clock::time_point now, double delaySeconds);

    const MeterPlaces& places() const { return shown; }

private:
    UntilHeard<MeterPlaces> waiting;
    MeterPlaces shown;
    std::optional<Clock::time_point> lastUpdate;
};

} // namespace iconsequence::mixer
