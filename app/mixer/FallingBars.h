#pragma once

#include "HeardTones.h"

namespace iconsequence::mixer {

// The bars of a classic spectrum, from low tones at the left to high ones at the right, for a screen of a few rows.
//
// A bar jumps up at once and falls evenly. A dot lies on it. When the bar falls away, the dot floats for a moment, and
// then it falls as well, until it meets the bar.
class FallingBars {
public:
    using Clock = LiveEngine::Clock;

    static constexpr int count = 18;
    static constexpr int highest = 19;            // In rows. The dot on such a bar has one row more.
    static constexpr double lowestHertz = 40;     // Where the first bar begins.
    static constexpr double highestHertz = 16000; // Where the last one ends.
    struct Picture {
        std::array<int, count> bars{}, dots{}; // In rows. So many are below the dot, and with 0 there is none.

        friend bool operator==(const Picture&, const Picture&) = default;
    };

    // Call this for each picture, with HeardTones::justHeard(). With less movement, there are no dots, and what
    // picture() gives changes no more than three times a second.
    void update(const HeardTones::Levels&, Clock::time_point now, bool isLessMovement);

    const Picture& picture() const { return shown; }

private:
    struct Bar {
        float height = 0, dot = 0; // In rows.
        float floats = 0;          // For so many seconds more. Below 0, the dot falls.
    };

    void move(const HeardTones::Levels&, float seconds);

    std::array<Bar, count> bars;
    float loudestLately = HeardTones::silence; // The top of the screen, so that a quiet track can be seen as well.
    std::optional<Clock::time_point> lastUpdate, lastPicture;
    Picture shown;
};

} // namespace iconsequence::mixer
