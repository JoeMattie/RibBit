#pragma once

#include "synth/engine/LiveEngine.h"

#include <array>
#include <deque>
#include <optional>

namespace iconsequence::mixer {

// How far the flaps of each Hot Rod stand open while a song plays, as a share of its Drive. They fly open with each hit
// that goes into the tube and shut before the next one. When the hits come too fast for the eye, they stay open.
//
// A hit is what is about as loud as the loudest of the last seconds, so that a quiet track moves them as well.
class FlapsWithHits {
public:
    using Clock = LiveEngine::Clock;
    using Shares = std::array<float, allEffectPlaceCount>;

    FlapsWithHits() { forget(); }

    // Call this for each picture, with how loud the sound is that is heard now.
    void follow(const LoudnessIntoPlaces&, Clock::time_point now);
    void forget(); // For when the song stands still, or when another one has come into view.

    const Shares& shares() const { return shown; } // From 0 for shut to 1.

private:
    struct Look {
        Clock::time_point at;
        Shares hits;
    };

    std::deque<Look> looks; // Those that can still hold a flap open, the oldest first.
    std::optional<Clock::time_point> lastLook;
    Shares usual{}; // How loud the hits are at the moment, in decibels.
    Shares shown{};
};

} // namespace iconsequence::mixer
