#pragma once

#include "HeardSquash.h"

namespace iconsequence::mixer {

// Where the needle of each reverb and each amp stands, in decibels. A needle never jumps: it rises fast and falls
// slowly, also when its effect is switched off or taken out in the middle of a sound.
class ReverbNeedles {
public:
    using Clock = LiveEngine::Clock;
    using Places = LoudnessOfPlaces;

    ReverbNeedles() { clear(); }

    // Call this for each picture. `workedOut` comes from LiveEngine::takeReverbLoudness(), and the delay from
    // HeardPlayhead. Returns true when a needle has moved.
    bool update(const LoudnessOfPlaces& workedOut, Clock::time_point now, double delaySeconds);

    const Places& decibels() const { return shown; } // 0 is the full level of a track, or of Master in its places.

    void clear(); // For when another song has come into view.

private:
    HeardSquash heard; // It holds back any number until it is heard.
    std::optional<Clock::time_point> lastUpdate;
    Places shown{};
};

} // namespace iconsequence::mixer
