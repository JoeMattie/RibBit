#pragma once

#include "../sound/UntilHeard.h"
#include "core/model/Eq.h"
#include "synth/mix/WatchedSound.h"

namespace iconsequence::mixer {

// How loud each tone is that comes out of the EQ or the filter on screen, for the picture behind its curve. A tone
// rises at once and falls smoothly, so that the eye can follow a short drum.
class HeardTones {
public:
    using Clock = LiveEngine::Clock;

    static constexpr double lowestHertz = EqFrequency::lowest;
    static constexpr double highestHertz = EqFrequency::highest;
    static constexpr int columnCount = 400;        // Of the tones between. Each one goes on where the one before ends.
    static constexpr float bottom = -72;           // In decibels. Whatever is softer counts as silence.
    using Levels = std::array<float, columnCount>; // A tone at full scale on both sides has 0 dB.

    HeardTones() { shown.fill(bottom); }

    // Call this whenever it can be drawn again. The delay comes from HeardPlayhead. Returns true when a tone has moved.
    bool update(const WatchedSound&, double sampleRate, Clock::time_point now, double delaySeconds);

    const Levels& levels() const { return shown; }

private:
    UntilHeard<Levels> waiting;
    Levels shown;
    std::uint64_t framesSeen = 0;
    std::optional<Clock::time_point> lastUpdate;
};

} // namespace iconsequence::mixer
