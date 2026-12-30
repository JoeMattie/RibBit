#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <array>
#include <optional>

namespace iconsequence {

/// In hertz.
using EqFrequency = Bounded<struct EqFrequencyTag, 20, 20000>;

/// In halves of a decibel.
using EqGain = Bounded<struct EqGainTag, -36, 36>;

/// In tenths. A higher one makes a band narrower.
using EqQ = Bounded<struct EqQTag, 3, 100>;

/// In percent. It makes the hill at the edge of a shelf larger and the valley smaller, or below 0 the other way round.
using EqShift = Bounded<struct EqShiftTag, -100, 100>;

/// In decibels. At 0, a sound on a track reaches fullLevel.
using EqThreshold = Bounded<struct EqThresholdTag, -60, 0>;

/// One notch below the lowest Threshold, used by automation and controls to mean Off.
inline constexpr int eqThresholdOff = EqThreshold::lowest - 1;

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

    /// By how many decibels per octave a pass turns down the tones beyond its frequency. A Band pass does it on both
    /// sides.
    enum class Slope { of12, of24, of36, of48 };

    /// Which part of the stereo sound this band changes.
    enum class Part {
        stereo, ///< Both sides together, as before.
        middle, ///< What both sides share.
        sides   ///< What makes the sound wide.
    };

    Type type = Type::bell;
    EqFrequency frequency{1000};
    EqGain gain{0};
    EqQ q{10};
    Slope slope = Slope::of12;
    EqShift shift{0};
    Part part = Part::stereo;
    std::optional<EqThreshold> threshold{}; ///< Empty when off: the band always stands at its Gain.

    friend bool operator==(const EqBand&, const EqBand&) = default;
};

/// Whether the gain of a band counts. A pass has none.
constexpr bool hasGain(EqBand::Type type)
{
    using Type = EqBand::Type;
    return type == Type::bell || type == Type::lowShelf || type == Type::highShelf;
}

/// Whether the threshold of a band counts. Only the types with a Gain have one.
constexpr bool hasThreshold(EqBand::Type type)
{
    return hasGain(type);
}

/// Whether the slope of a band counts. Only a pass has one.
constexpr bool hasSlope(EqBand::Type type)
{
    using Type = EqBand::Type;
    return type == Type::lowPass || type == Type::highPass || type == Type::bandPass;
}

/// The same for the shift. Only a shelf has one.
constexpr bool hasShift(EqBand::Type type)
{
    return type == EqBand::Type::lowShelf || type == EqBand::Type::highShelf;
}

constexpr int decibelsPerOctave(EqBand::Slope slope)
{
    return 12 * (static_cast<int>(slope) + 1);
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
    EffectMix mix{100};

    friend bool operator==(const Eq&, const Eq&) = default;
};

} // namespace iconsequence
