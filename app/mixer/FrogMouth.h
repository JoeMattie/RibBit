#pragma once

#include "HeardTones.h"

namespace iconsequence::mixer {

// When the frog on the board of the EQ opens its mouth: on each loud beat of the sound that comes out. A beat is a
// sudden rise to nearly the loudest of the last seconds.
//
// The mouth never opens more than three times a second. With beats that come faster, it stays open between them.
class FrogMouth {
public:
    using Clock = LiveEngine::Clock;

    // Call this for each picture, with the loudest of all tones in decibels. Returns true while the mouth is open.
    bool update(float loudest, Clock::time_point now);

private:
    bool isBeat(float loudest, Clock::time_point now);

    float before = HeardTones::bottom;
    float loudestLately = HeardTones::bottom;
    std::optional<Clock::time_point> lastUpdate, lastBeat, lastOpening;
    Clock::time_point staysUntil{};
    bool isOpen = false;
};

} // namespace iconsequence::mixer
