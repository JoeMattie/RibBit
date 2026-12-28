#pragma once

#include "core/model/Values.h"

namespace iconsequence {

/// In hertz.
using Cutoff = Bounded<struct CutoffTag, 20, 18000>;

/// In percent.
using Resonance = Bounded<struct ResonanceTag, 0, 100>;

/// Makes whole tracks darker or thinner. The filter of an instrument works on each note instead.
struct TrackFilter {
    enum class Type {
        low, ///< Lets the tones below the cutoff through.
        band,
        high
    };

    Type type = Type::low;
    Cutoff cutoff{1000};
    Resonance resonance{20}; ///< Boosts the tones at the cutoff, up to a whistle.
    bool isOn = true;

    friend bool operator==(const TrackFilter&, const TrackFilter&) = default;
};

} // namespace iconsequence
