#pragma once

#include "synth/mix/HeardEffects.h"

#include <array>

namespace iconsequence {

/// What a band does to the sound. For a shelf and a pass, its place among the bands says which side they count for.
enum class EqShape { bell, lowShelf, highShelf, highPass, lowPass };

EqShape shapeOf(EqBand::Type type, int band);

/// The numbers of one filter in the form that stays stable while it moves. See EqBandFilter.
struct EqCoefficients {
    float tuning = 0;
    float damping = 1;
    float inputShare = 1;
    float bandShare = 0;
    float lowShare = 0;

    /// From this one at 0 to the other one at 1. Everything between two stable filters is stable, too.
    EqCoefficients towards(const EqCoefficients& other, float share) const;
};

EqCoefficients designEqBand(EqShape shape, double hertz, double decibels, double q, double sampleRate);

/// The filters of all bands.
std::array<EqCoefficients, Eq::bandCount> designEq(const HeardEq& eq, double sampleRate);

/// By how many decibels a band makes this tone louder. This is worked out from the very filter that sounds, for a
/// picture of the curve. Only for tones above 0 Hz and below half of the sample rate.
double gainAt(const EqCoefficients& band, double hertz, double sampleRate);

/// The same for the whole EQ.
double eqGainAt(const HeardEq& eq, double hertz, double sampleRate);

} // namespace iconsequence
