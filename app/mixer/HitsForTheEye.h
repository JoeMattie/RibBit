#pragma once

#include "pedals/SwingForTheEye.h"
#include "synth/engine/LiveEngine.h"

#include <array>
#include <optional>

namespace iconsequence::mixer {

// How the hits of a song that go into each effect look on its pedal, such as the flaps of Hot Rod: from 0 for shut to 1
// for wide open. A hit opens them at once, and 0.3 seconds later they are shut. A sound that goes on holds them open.
// So do hits that come faster than 3 times a second, because the flaps would flash.
//
// How loud a hit is counts beside the loudest of the last seconds, so that a quiet track shows its own as well.
class HitsForTheEye {
public:
    using Clock = LiveEngine::Clock;
    using Shares = std::array<float, allEffectPlaceCount>;

    HitsForTheEye() { forget(); }

    // Call this for each picture, with how loud the sound is that is heard now.
    void follow(const LoudnessIntoPlaces&, Clock::time_point now);
    void forget(); // For when no sound is made, or when another song has come into view.

    const Shares& shares() const { return shown; }
    bool isSounding(size_t place) const; // Also in a short pause, or the flaps would jump in each one.

private:
    struct Flap {
        void follow(float share, Clock::time_point now);
        float widthAt(Clock::time_point) const;

        UsualLoudness usual;
        std::optional<Clock::time_point> lastSound;
        float before = 0; // How loud it was at the last look beside that, from 0 to 1.
        float width = 0;  // While it is open.
        std::optional<Clock::time_point> lastHit;
        Clock::time_point openUntil{};
    };

    std::array<Flap, allEffectPlaceCount> flaps;
    std::optional<Clock::time_point> lastLook;
    Shares shown{};
};

} // namespace iconsequence::mixer
