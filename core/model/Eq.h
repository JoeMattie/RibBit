#pragma once

#include "core/support/Bounded.h"

#include <array>

namespace iconsequence {

/// In hertz.
using EqFrequency = Bounded<struct EqFrequencyTag, 20, 20000>;

/// In halves of a decibel.
using EqGain = Bounded<struct EqGainTag, -36, 36>;

/// In tenths. A higher one makes a band narrower.
using EqQ = Bounded<struct EqQTag, 3, 100>;

/// One part of what an EQ does.
struct EqBand {
    enum class Type {
        bell,  ///< Makes the tones around the frequency louder or softer.
        shelf, ///< The same for all tones beyond the frequency. Only the lowest and the highest band have it.
        pass   ///< Takes the tones beyond the frequency away. The same two have it, and the gain does not count.
    };

    Type type = Type::bell;
    EqFrequency frequency{1000};
    EqGain gain{0};
    EqQ q{10};

    friend bool operator==(const EqBand&, const EqBand&) = default;
};

/// Makes low, middle and high tones of whole tracks louder or softer. A new one changes nothing.
struct Eq {
    static constexpr int bandCount = 5;

    /// Shelf and pass of the first one count for the tones below its frequency, those of the last one for the tones
    /// above it. Every band can stand anywhere.
    std::array<EqBand, bandCount> bands{{
        {.type = EqBand::Type::shelf, .frequency = EqFrequency{80}, .q = EqQ{7}},
        {.frequency = EqFrequency{250}},
        {.frequency = EqFrequency{1000}},
        {.frequency = EqFrequency{4000}},
        {.type = EqBand::Type::shelf, .frequency = EqFrequency{10000}, .q = EqQ{7}},
    }};
    bool isOn = true;

    friend bool operator==(const Eq&, const Eq&) = default;
};

} // namespace iconsequence
