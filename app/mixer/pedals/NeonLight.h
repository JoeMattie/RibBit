#pragma once

#include "../../grid/LineMotion.h"
#include "core/model/Effects.h"
#include "core/model/Pattern.h"
#include "synth/mix/RoundsInSong.h"

namespace iconsequence::mixer {

// How strongly the neon of a tremolo shines, from 0 to 1, at one moment of its wave. A wave begins at each whole number
// of `share`. The light goes with the left side, but a little of it stays, and from dark to bright it takes at least
// 80 ms. Above 3 waves a second it follows every second wave, and above 6 it is a steady, full light.
float neonAt(const Tremolo&, double share, double wavesPerSecond);

// That light while a song plays. It counts the waves as the sound does.
class NeonLight {
public:
    using Clock = LiveEngine::Clock;
    struct Way { // How the song goes over its steps.
        Shuffle shuffle{0};
        PlayDirection direction = PlayDirection::forwards;
        int patternSteps = stepCount; // Of the pattern that plays.
    };

    // For each picture, with the step that is heard. That is empty while the song stands still, or when nothing should
    // move. Then the light is full.
    float next(const Tremolo&, const Way&, const std::optional<LineMotion::Step>&, Clock::time_point now);

private:
    float lightIn(const Tremolo&, const Way&, const LineMotion::Step&);

    RoundsInSong waves;
    std::uint32_t stretch = 0; // Of steps that follow on each other, for the waves.
    int lastStep = 0;
    float light = 1;
    std::optional<Clock::time_point> lastPicture;
};

} // namespace iconsequence::mixer
