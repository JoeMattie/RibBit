#pragma once

#include "synth/engine/LiveEngine.h"

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

namespace iconsequence::mixer {

// Where the needles of one kind of gauge stand, one for each place of an effect, in decibels. A needle never jumps: it
// rises fast and falls slowly. On every gauge it takes as long from one end of the dial to the other.
class GaugeNeedles {
public:
    using Clock = LiveEngine::Clock;
    using Places = std::array<float, allEffectPlaceCount>;

    explicit GaugeNeedles(juce::Range<float> dialToUse); // From its lowest line to its highest.

    // Call this for each picture, with what is heard at this moment. Returns true when a needle has moved.
    bool follow(const Places& heard, Clock::time_point now);

    const Places& decibels() const { return shown; }

    void rest(); // For when another song has come into view.

private:
    const juce::Range<float> dial;
    std::optional<Clock::time_point> lastPicture;
    Places shown{};
};

} // namespace iconsequence::mixer
