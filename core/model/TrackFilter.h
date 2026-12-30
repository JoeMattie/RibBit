#pragma once

#include "core/model/Sidechain.h"
#include "core/model/StepLength.h"
#include "core/model/Values.h"

namespace iconsequence {

/// In hertz.
using Cutoff = Bounded<struct CutoffTag, 20, 18000>;

/// In percent.
using Resonance = Bounded<struct ResonanceTag, 0, 100>;

/// In halves of a decibel.
using FilterGain = Bounded<struct FilterGainTag, 0, 48>;

/// How far the cutoff swings to each side, in percent of 4 octaves. Below 0 the wave is upside down.
using Wobble = Bounded<struct WobbleTag, -100, 100>;

/// A wave of Wobble takes this long. Beside the usual times there are 32, 64 and 128 steps for slow sweeps.
using WobbleSteps = StepLengthOf<stepLengthsWithSweeps>;

/// Waves in a hundred seconds, so 500 is 5 Hz.
using WobbleSpeed = Bounded<struct WobbleSpeedTag, 5, 2000>;

/// How far the loudness opens the filter, in percent of 5 octaves. Below 0 it closes it.
using Follow = Bounded<struct FollowTag, -100, 100>;

/// Makes whole tracks darker or thinner. The filter of an instrument works on each note instead.
struct TrackFilter {
    enum class Type {
        low, ///< Lets the tones below the cutoff through.
        band,
        high
    };

    /// How much quieter a tone gets with each octave, in decibels.
    enum class Slope { of12, of24 };

    /// How Wobble swings, as LfoShape in synth/instruments does.
    enum class Shape {
        sine,
        ramp,   ///< Falls, then jumps back up.
        square, ///< High first.
        random  ///< A new value for each wave.
    };

    Type type = Type::low;
    Cutoff cutoff{1000};
    Resonance resonance{20}; ///< Boosts the tones at the cutoff, up to a whistle.
    FilterGain gain{0};      ///< Makes up for what the filter takes away.
    Slope slope = Slope::of12;
    Wobble wobble{0}; ///< The cutoff goes up and down by itself, in time with the song or while it stands still.
    Shape shape = Shape::sine;
    bool sync = true; ///< Which of the next two counts. The other one is kept for later.
    WobbleSteps steps{4};
    WobbleSpeed speed{500};
    Follow follow{0};       ///< The louder the sound, the further the cutoff goes. It adds up with Wobble.
    Sidechain sidechain{0}; ///< What Follow listens to. When it is off, that is all that goes in, together.
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const TrackFilter&, const TrackFilter&) = default;
};

constexpr int decibelsPerOctave(TrackFilter::Slope slope)
{
    return slope == TrackFilter::Slope::of24 ? 24 : 12;
}

} // namespace iconsequence
