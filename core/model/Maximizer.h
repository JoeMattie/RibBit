#pragma once

#include "core/support/Bounded.h"

namespace iconsequence {

/// In halves of a decibel.
using MaximizerLoudness = Bounded<struct MaximizerLoudnessTag, 0, 48>;

/// In halves of a decibel, as they count in an exported file. At the highest one, the limiter at the end begins.
using MaximizerCeiling = Bounded<struct MaximizerCeilingTag, -24, -2>;

/// In milliseconds. After this time, it has let go of about two thirds.
using MaximizerRelease = Bounded<struct MaximizerReleaseTag, 10, 1000>;

/// Makes the whole sound louder, and holds back only the peaks that would get too high. All that goes through is held
/// back together.
struct Maximizer {
    MaximizerLoudness loudness{12};
    MaximizerCeiling ceiling{-2};  ///< No sample gets above it.
    MaximizerRelease release{150}; ///< Short is louder and rougher, long is calmer.
    bool isOn = true;

    friend bool operator==(const Maximizer&, const Maximizer&) = default;
};

} // namespace iconsequence
