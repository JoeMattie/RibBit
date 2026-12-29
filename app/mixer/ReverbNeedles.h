#pragma once

#include "GaugeNeedles.h"
#include "HeardSquash.h"

namespace iconsequence::mixer {

// Where the needle of each reverb stands, in decibels. It also falls slowly when its reverb is switched off or taken
// out in the middle of a sound.
class ReverbNeedles {
public:
    using Clock = LiveEngine::Clock;
    using Places = LoudnessOfPlaces;

    ReverbNeedles();

    // Call this for each picture. `workedOut` comes from LiveEngine::takeReverbLoudness(), and the delay from
    // HeardPlayhead. Returns true when a needle has moved.
    bool update(const LoudnessOfPlaces& workedOut, Clock::time_point now, double delaySeconds);

    // 0 is the full level of a track, or of Master in its places.
    const Places& decibels() const { return needles.decibels(); }

    void clear(); // For when another song has come into view.

private:
    HeardSquash heard; // It holds back any number until it is heard.
    GaugeNeedles needles;
};

} // namespace iconsequence::mixer
