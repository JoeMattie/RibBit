#include "synth/mix/EqDesign.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double highestTuning = 0.46; ///< In cycles per sample. Room for 20 kHz at 44.1 kHz.

/// An analogue filter: what everybody expects of an EQ with these settings.
struct Analogue {
    EqShape shape;
    double hertz;
    double decibels;
    double q;

    /// How much louder this tone gets, as the square of its amplitude.
    double powerAt(double tone) const
    {
        const std::complex<double> s(0, tone / hertz);
        const double a = std::pow(10, decibels / 40);
        const double width = std::sqrt(a) / q;
        switch (shape) {
        case EqShape::bell:
            return std::norm((s * s + s * (a / q) + 1.0) / (s * s + s / (a * q) + 1.0));
        case EqShape::lowShelf:
            return std::norm(a * (s * s + s * width + a) / (a * s * s + s * width + 1.0));
        case EqShape::highShelf:
            return std::norm(a * (a * s * s + s * width + 1.0) / (s * s + s * width + a));
        case EqShape::highPass:
            return std::norm(s * s / (s * s + s / q + 1.0));
        case EqShape::lowPass:
            return std::norm(1.0 / (s * s + s / q + 1.0));
        }
        return 1;
    }
};

/// The usual form of a digital filter: (b0 + b1/z + b2/z^2) / (1 + a1/z + a2/z^2).
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    /// Undoes what this one does.
    Biquad inverted() const { return {1 / b0, a1 / b0, a2 / b0, b1 / b0, b2 / b0}; }
};

/// The poles of an analogue filter with this frequency and Q, taken over sample by sample.
Biquad withPoles(double hertz, double q, double sampleRate)
{
    const double turn = 2 * std::numbers::pi * hertz / sampleRate;
    const double damping = 1 / (2 * q);
    const double decay = std::exp(-damping * turn);
    const double swing = damping <= 1 ? std::cos(std::sqrt(1 - damping * damping) * turn)
                                      : std::cosh(std::sqrt(damping * damping - 1) * turn);
    return {.a1 = -2 * decay * swing, .a2 = decay * decay};
}

// The usual formulas for an EQ squeeze a high band against half of the sample rate. These here follow "Matched Second
// Order Digital Filters" (Martin Vicanek, 2016), written from its formulas: the poles are those of the analogue filter,
// and the rest is chosen so that the gain is right at 0 Hz, at the frequency of the band and at half the sample rate.
// Between these, a high band still sounds a little different at 44.1 and at 96 kHz: by 0.4 dB for a high shelf as in a
// new EQ, by 3.1 dB for a bell of 18 dB at 20 kHz with a Q of 0.7, and by 4.4 dB for a shelf of 18 dB at 8 kHz with a
// Q of 10.
Biquad matched(const Analogue& wanted, double sampleRate)
{
    // The formulas fit a bell and a low shelf that lift, and a high shelf that lowers. The opposite is the same filter
    // undone.
    const bool isBellOrLow = wanted.shape == EqShape::bell || wanted.shape == EqShape::lowShelf;
    const bool isUndone = (isBellOrLow && wanted.decibels < 0)
        || (wanted.shape == EqShape::highShelf && wanted.decibels > 0);
    Analogue filter = wanted;
    if (isUndone)
        filter.decibels = -wanted.decibels;

    const double a = std::pow(10, filter.decibels / 40);
    double poleHertz = filter.hertz;
    double poleQ = filter.q;
    if (filter.shape == EqShape::bell)
        poleQ *= a;
    else if (filter.shape == EqShape::lowShelf)
        poleHertz /= std::sqrt(a);
    else if (filter.shape == EqShape::highShelf)
        poleHertz *= std::sqrt(a);
    Biquad result = withPoles(poleHertz, poleQ, sampleRate);

    const double high = std::pow(std::sin(std::numbers::pi * filter.hertz / sampleRate), 2);
    const double low = 1 - high;
    const double middle = 4 * low * high;
    const double poles0 = std::pow(1 + result.a1 + result.a2, 2);
    const double poles1 = std::pow(1 - result.a1 + result.a2, 2);
    const double polesAtBand = poles0 * low + poles1 * high - 4 * result.a2 * middle;

    if (filter.shape == EqShape::highPass) {
        result.b0 = filter.q * std::sqrt(polesAtBand) / (4 * high);
        result.b1 = -2 * result.b0;
        result.b2 = result.b0;
        return result;
    }
    const double zeros0 = poles0 * filter.powerAt(0);
    if (filter.shape == EqShape::lowPass) {
        const double zeros1 = std::max(0.0, (polesAtBand * filter.q * filter.q - zeros0 * low) / high);
        result.b0 = 0.5 * (std::sqrt(zeros0) + std::sqrt(zeros1));
        result.b1 = std::sqrt(zeros0) - result.b0;
        return result;
    }
    const double zeros1 = poles1 * filter.powerAt(sampleRate / 2);
    const double zeros2 = (polesAtBand * filter.powerAt(filter.hertz) - zeros0 * low - zeros1 * high) / middle;
    const double sum = 0.5 * (std::sqrt(zeros0) + std::sqrt(zeros1));
    result.b0 = 0.5 * (sum + std::sqrt(std::max(0.0, sum * sum + zeros2)));
    result.b1 = 0.5 * (std::sqrt(zeros0) - std::sqrt(zeros1));
    result.b2 = -zeros2 / (4 * result.b0);
    return isUndone ? result.inverted() : result;
}

/// The same filter in the form of EqCoefficients.
EqCoefficients stable(const Biquad& filter)
{
    const double low = 1 + filter.a1 + filter.a2;
    const double high = 1 - filter.a1 + filter.a2;
    const double tuning = std::sqrt(low / high);
    const double damping = (4 / high - 1 - tuning * tuning) / tuning;
    const double input = (filter.b0 - filter.b1 + filter.b2) / high;
    const double band = (filter.b0 - filter.b2 - input * (1 - filter.a2)) * 2 / (high * tuning);
    const double bottom = (filter.b1 - input * filter.a1) * 2 / (high * tuning * tuning);
    return {static_cast<float>(tuning), static_cast<float>(damping), static_cast<float>(input),
        static_cast<float>(band), static_cast<float>(bottom)};
}

} // namespace

EqShape shapeOf(EqBand::Type type, int band)
{
    const bool isLowest = band == 0;
    const bool isHighest = band == Eq::bandCount - 1;
    if (type == EqBand::Type::shelf && (isLowest || isHighest))
        return isLowest ? EqShape::lowShelf : EqShape::highShelf;
    if (type == EqBand::Type::pass && (isLowest || isHighest))
        return isLowest ? EqShape::highPass : EqShape::lowPass;
    return EqShape::bell;
}

EqCoefficients EqCoefficients::towards(const EqCoefficients& other, float share) const
{
    const auto between = [share](float from, float to) { return from + share * (to - from); };
    return {between(tuning, other.tuning), between(damping, other.damping), between(inputShare, other.inputShare),
        between(bandShare, other.bandShare), between(lowShare, other.lowShare)};
}

EqCoefficients designEqBand(EqShape shape, double hertz, double decibels, double q, double sampleRate)
{
    const double possible = std::min(hertz, highestTuning * sampleRate);
    return stable(matched({.shape = shape, .hertz = possible, .decibels = decibels, .q = q}, sampleRate));
}

std::array<EqCoefficients, Eq::bandCount> designEq(const HeardEq& eq, double sampleRate)
{
    std::array<EqCoefficients, Eq::bandCount> filters;
    for (std::size_t number = 0; number < filters.size(); ++number) {
        const HeardEqBand& band = eq.bands[number];
        filters[number] = designEqBand(
            shapeOf(band.type, static_cast<int>(number)), band.frequency.now, band.gain.now, band.q.now, sampleRate);
    }
    return filters;
}

double gainAt(const EqCoefficients& band, double hertz, double sampleRate)
{
    const std::complex<double> s(0, std::tan(std::numbers::pi * hertz / sampleRate) / band.tuning);
    const std::complex<double> filtered = (static_cast<double>(band.bandShare) * s + double{band.lowShare})
        / (s * s + static_cast<double>(band.damping) * s + 1.0);
    return 10 * std::log10(std::norm(double{band.inputShare} + filtered));
}

double eqGainAt(const HeardEq& eq, double hertz, double sampleRate)
{
    double decibels = 0;
    for (const EqCoefficients& band : designEq(eq, sampleRate))
        decibels += gainAt(band, hertz, sampleRate);
    return decibels;
}

} // namespace iconsequence
