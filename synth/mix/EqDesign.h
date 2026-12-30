#pragma once

#include "synth/mix/HeardEffects.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The numbers of one filter in the form that stays stable while it moves. See EqBandFilter.
struct EqCoefficients {
    float tuning = 0;
    float damping = 1;
    float inputShare = 1;
    float bandShare = 0;
    float lowShare = 0;

    /// From this one at 0 to the other one at 1. Everything between two stable filters is stable, too.
    EqCoefficients towards(const EqCoefficients& other, float share) const;

    /// The same filter while nobody hears it. The sound stays exactly as it is.
    EqCoefficients unheard() const { return {.tuning = tuning, .damping = damping}; }

    /// About how much louder it can make a tone, and never less than 1.
    float mostLift() const;
};

/// What a band does to the sound: it goes through these filters, one after another.
struct EqFilters {
    static constexpr std::size_t most = 8;

    std::array<EqCoefficients, most> all{};
    std::size_t count = 0;
};

/// What a band is set to at one moment. As in HeardEqBand, what its type does not have counts for nothing.
struct EqShape {
    EqBand::Type type;
    double hertz;
    double decibels;
    double q;
    EqBand::Slope slope = EqBand::Slope::of12;
    double shift = 0;
};

/// How many filters such a band has.
std::size_t filterCountOf(EqBand::Type type, EqBand::Slope slope);

EqFilters designEqBand(const EqShape& shape, double sampleRate);

/// How many filters Solo uses for such a band.
std::size_t soloFilterCountOf(EqBand::Type type, EqBand::Slope slope);

/// The filters that leave only the part of the sound this band touches, before its Gain.
EqFilters designEqSolo(const EqShape& shape, double sampleRate);

/// The same for an effect that needs a single filter. Not for a Band pass, which is two of them.
EqCoefficients designFilter(EqBand::Type type, double hertz, double decibels, double q, double sampleRate);

/// By how many decibels a filter makes a tone louder. Only for tones above 0 Hz and below half of the sample rate.
double gainAt(const EqCoefficients& filter, double hertz, double sampleRate);

/// The same for an EQ. This is worked out from the very filters that sound, for a picture of the curve.
class EqResponse {
public:
    EqResponse(const HeardEq& eq, double sampleRateToUse);

    /// Of one band, which counts from 0.
    double gainAt(std::size_t band, double hertz) const;
    /// Of all together.
    double gainAt(double hertz) const;

private:
    double sampleRate;
    std::array<EqFilters, Eq::bandCount> bands;
};

} // namespace iconsequence
