#pragma once

#include "core/model/Values.h"

namespace iconsequence {

/// In hertz.
using Cutoff = Bounded<struct CutoffTag, 20, 18000>;

/// In percent.
using Resonance = Bounded<struct ResonanceTag, 0, 100>;

/// In halves of a decibel.
using FilterGain = Bounded<struct FilterGainTag, 0, 48>;

/// Makes whole tracks darker or thinner. The filter of an instrument works on each note instead.
struct TrackFilter {
    enum class Type {
        low, ///< Lets the tones below the cutoff through.
        band,
        high
    };

    /// How much quieter a tone gets with each octave, in decibels.
    enum class Slope { of12, of24 };

    Type type = Type::low;
    Cutoff cutoff{1000};
    Resonance resonance{20}; ///< Boosts the tones at the cutoff, up to a whistle.
    FilterGain gain{0};      ///< Makes up for what the filter takes away.
    Slope slope = Slope::of12;
    bool isOn = true;

    friend bool operator==(const TrackFilter&, const TrackFilter&) = default;
};

constexpr int decibelsPerOctave(TrackFilter::Slope slope)
{
    return slope == TrackFilter::Slope::of24 ? 24 : 12;
}

} // namespace iconsequence
