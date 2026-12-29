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
        off,       ///< Changes nothing. The band keeps its settings.
        bell,      ///< Makes the tones around the frequency louder or softer.
        lowPass,   ///< Takes the tones above the frequency away.
        highPass,  ///< Takes the tones below it away.
        bandPass,  ///< Leaves only the tones around it. They are as wide as the frequency divided by Q.
        lowShelf,  ///< Makes all tones below the frequency louder or softer.
        highShelf  ///< The same for all tones above it.
    };

    Type type = Type::bell;
    EqFrequency frequency{1000};
    EqGain gain{0};
    EqQ q{10};

    friend bool operator==(const EqBand&, const EqBand&) = default;
};

/// Whether the gain of a band counts. A pass has none.
constexpr bool hasGain(EqBand::Type type)
{
    using Type = EqBand::Type;
    return type == Type::bell || type == Type::lowShelf || type == Type::highShelf;
}

/// Makes low, middle and high tones of whole tracks louder or softer. A new one changes nothing.
struct Eq {
    static constexpr int bandCount = 5;

    /// Every band can stand anywhere and have any type.
    std::array<EqBand, bandCount> bands{{
        {.type = EqBand::Type::lowShelf, .frequency = EqFrequency{80}, .q = EqQ{7}},
        {.frequency = EqFrequency{250}},
        {.frequency = EqFrequency{1000}},
        {.frequency = EqFrequency{4000}},
        {.type = EqBand::Type::highShelf, .frequency = EqFrequency{10000}, .q = EqQ{7}},
    }};
    bool isOn = true;

    friend bool operator==(const Eq&, const Eq&) = default;
};

} // namespace iconsequence
