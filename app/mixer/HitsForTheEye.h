#pragma once

#include "synth/engine/LiveEngine.h"

#include <array>
#include <deque>
#include <optional>

namespace iconsequence::mixer {

// How the hits of a song that go into each effect look on its pedal, such as the flaps of Hot Rod: from 0 for shut to 1
// for wide open. Each hit opens them at once, and they shut before the next one. When the hits come too fast for the eye,
// they stay open.
//
// A hit is what is about as loud as the loudest of the last seconds, so that a quiet track shows its own as well.
class HitsForTheEye {
public:
    using Clock = LiveEngine::Clock;
    using Shares = std::array<float, allEffectPlaceCount>;

    HitsForTheEye() { forget(); }

    // Call this for each picture, with how loud the sound is that is heard now.
    void follow(const LoudnessIntoPlaces&, Clock::time_point now);
    void forget(); // For when the song stands still, or when another one has come into view.

    const Shares& shares() const { return shown; }

private:
    struct Look {
        Clock::time_point at;
        Shares hits;
    };

    std::deque<Look> looks; // Those with hits that can still be seen, the oldest first.
    std::optional<Clock::time_point> lastLook;
    Shares usual{}; // How loud the hits are at the moment, in decibels.
    Shares shown{};
};

} // namespace iconsequence::mixer
