#include "synth/mix/EqDesign.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace iconsequence {

namespace {

using Type = EqBand::Type;

constexpr double highestTuning = 0.46; ///< In cycles per sample. Room for 20 kHz at 44.1 kHz.

/// An analogue filter: what everybody expects of an EQ with these settings. Only for a type that is one filter.
struct Analogue {
    Type type;
    double hertz;
    double decibels;
    double q;
    double shift = 0;

    /// By how much the poles of a shelf are sharper than its Q says, and its zeros less sharp. The poles make the hill
    /// beside its edge and the zeros the valley. More gain makes both larger, and so the shift.
    double sharperPoles() const { return std::pow(10, std::abs(decibels) / 40 * shift); }

    /// How much louder this tone gets, as the square of its amplitude.
    double powerAt(double tone) const
    {
        const std::complex<double> s(0, tone / hertz);
        const double a = std::pow(10, decibels / 40);
        const double width = std::sqrt(a) / q;
        const double sharper = sharperPoles();
        switch (type) {
        case Type::bell:
            return std::norm((s * s + s * (a / q) + 1.0) / (s * s + s / (a * q) + 1.0));
        case Type::lowShelf:
            return std::norm(a * (s * s + s * width * sharper + a) / (a * s * s + s * width / sharper + 1.0));
        case Type::highShelf:
            return std::norm(a * (a * s * s + s * width * sharper + 1.0) / (s * s + s * width / sharper + a));
        case Type::highPass:
            return std::norm(s * s / (s * s + s / q + 1.0));
        case Type::lowPass:
            return std::norm(1.0 / (s * s + s / q + 1.0));
        case Type::off:
        case Type::bandPass:
            break;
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
// Q of 10. All of the shift makes it 1.4 dB for a shelf of 12 dB at 8 kHz with a Q of 1.
Biquad matched(const Analogue& wanted, double sampleRate)
{
    // The formulas fit a bell and a low shelf that lift, and a high shelf that lowers. The opposite is the same filter
    // undone.
    const bool isBellOrLow = wanted.type == Type::bell || wanted.type == Type::lowShelf;
    const bool isUndone = (isBellOrLow && wanted.decibels < 0)
        || (wanted.type == Type::highShelf && wanted.decibels > 0);
    Analogue filter = wanted;
    if (isUndone) { // Then the poles become the zeros.
        filter.decibels = -wanted.decibels;
        filter.shift = -wanted.shift;
    }

    const double a = std::pow(10, filter.decibels / 40);
    double poleHertz = filter.hertz;
    double poleQ = filter.q;
    if (filter.type == Type::bell)
        poleQ *= a;
    else if (filter.type == Type::lowShelf)
        poleHertz /= std::sqrt(a);
    else if (filter.type == Type::highShelf)
        poleHertz *= std::sqrt(a);
    if (hasShift(filter.type))
        poleQ *= filter.sharperPoles();
    Biquad result = withPoles(poleHertz, poleQ, sampleRate);

    const double high = std::pow(std::sin(std::numbers::pi * filter.hertz / sampleRate), 2);
    const double low = 1 - high;
    const double middle = 4 * low * high;
    const double poles0 = std::pow(1 + result.a1 + result.a2, 2);
    const double poles1 = std::pow(1 - result.a1 + result.a2, 2);
    const double polesAtBand = poles0 * low + poles1 * high - 4 * result.a2 * middle;

    if (filter.type == Type::highPass) {
        result.b0 = filter.q * std::sqrt(polesAtBand) / (4 * high);
        result.b1 = -2 * result.b0;
        result.b2 = result.b0;
        return result;
    }
    const double zeros0 = poles0 * filter.powerAt(0);
    if (filter.type == Type::lowPass) {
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

/// What becomes of a tone, with its phase.
std::complex<double> responseAt(const EqCoefficients& filter, double hertz, double sampleRate)
{
    const std::complex<double> s(0, std::tan(std::numbers::pi * hertz / sampleRate) / filter.tuning);
    const std::complex<double> filtered = (static_cast<double>(filter.bandShare) * s + double{filter.lowShare})
        / (s * s + static_cast<double>(filter.damping) * s + 1.0);
    return double{filter.inputShare} + filtered;
}

EqCoefficients louderBy(const EqCoefficients& filter, float times)
{
    return {filter.tuning, filter.damping, times * filter.inputShare, times * filter.bandShare,
        times * filter.lowShare};
}

/// The more filters, the steeper. Each takes an equal part of the resonance. So the tone at the frequency gets as loud
/// as Q says at every slope, and with a Q of 0.7 the tones that stay are as even as can be (Butterworth).
EqFilters designPass(const EqShape& shape, double sampleRate)
{
    EqFilters filters{.count = filterCountOf(shape.type, shape.slope)};
    const auto count = static_cast<double>(filters.count);
    const double resonance = std::pow(std::numbers::sqrt2 * shape.q, 1 / count);
    for (std::size_t number = 0; number < filters.count; ++number) {
        const double angle = std::numbers::pi * (2 * static_cast<double>(number) + 1) / (4 * count);
        // Rounding must not change how the songs from before there were slopes sound.
        const double q = filters.count == 1 ? shape.q : resonance / (2 * std::sin(angle));
        filters.all[number]
            = stable(matched({.type = shape.type, .hertz = shape.hertz, .decibels = 0, .q = q}, sampleRate));
    }
    return filters;
}

/// A high pass and a low pass with the same Q, one below the frequency and one just as far above it. `angle` is where
/// the low pass that this pair comes from has its pole.
std::array<EqCoefficients, 2> bothSides(double angle, double hertz, double q, double sampleRate)
{
    const std::complex<double> half = std::polar(1.0, angle) / (2 * q);
    const std::complex<double> pole = half + std::sqrt(half * half - 1.0);
    const double away = std::abs(pole);
    const double ownQ = away / (-2 * pole.real());
    const double times = std::max(away, 1 / away);
    const auto single = [&](Type type, double place) {
        const double possible = std::min(place, highestTuning * sampleRate);
        return stable(matched({.type = type, .hertz = possible, .decibels = 0, .q = ownQ}, sampleRate));
    };
    const EqCoefficients below = single(Type::highPass, hertz / times);
    const EqCoefficients above = single(Type::lowPass, hertz * times);
    // Together they leave the tone at `hertz` as loud as it is. Each takes half of what that needs, or the sound between
    // the two could be very loud.
    const double lift = std::abs(responseAt(below, hertz, sampleRate) * responseAt(above, hertz, sampleRate));
    const auto share = static_cast<float>(1 / std::sqrt(lift));
    return {louderBy(below, share), louderBy(above, share)};
}

/// The tones in the middle are as even as can be (Butterworth) and 3 dB softer at two edges. From one edge to the other
/// it is the frequency divided by Q, at every slope.
EqFilters designBandPass(const EqShape& shape, double sampleRate)
{
    EqFilters filters{.count = filterCountOf(shape.type, shape.slope)};
    const auto count = static_cast<double>(filters.count);
    for (std::size_t number = 0; number < filters.count; number += 2) {
        const double angle = std::numbers::pi * (static_cast<double>(number) + count + 1) / (2 * count);
        const auto [below, above] = bothSides(angle, shape.hertz, shape.q, sampleRate);
        filters.all[number] = below;
        filters.all[number + 1] = above;
    }
    return filters;
}

} // namespace

EqCoefficients EqCoefficients::towards(const EqCoefficients& other, float share) const
{
    const auto between = [share](float from, float to) { return from + share * (to - from); };
    return {between(tuning, other.tuning), between(damping, other.damping), between(inputShare, other.inputShare),
        between(bandShare, other.bandShare), between(lowShare, other.lowShare)};
}

/// The lowest and the highest tones only stay or go, and what lifts a tone does it at the frequency of the filter.
float EqCoefficients::mostLift() const
{
    const float atItsFrequency = std::hypot(inputShare + bandShare / damping, lowShare / damping);
    return std::max({1.0f, std::abs(inputShare), std::abs(inputShare + lowShare), atItsFrequency});
}

std::size_t filterCountOf(EqBand::Type type, EqBand::Slope slope)
{
    if (!hasSlope(type))
        return type == Type::off ? 0 : 1;
    const auto onOneSide = static_cast<std::size_t>(decibelsPerOctave(slope) / 12); // 12 dB for each filter.
    return type == Type::bandPass ? 2 * onOneSide : onOneSide;
}

EqFilters designEqBand(const EqShape& wanted, double sampleRate)
{
    EqShape shape = wanted;
    shape.hertz = std::min(wanted.hertz, highestTuning * sampleRate);
    switch (shape.type) {
    case Type::off:
        return {};
    case Type::lowPass:
    case Type::highPass:
        return designPass(shape, sampleRate);
    case Type::bandPass:
        return designBandPass(shape, sampleRate);
    case Type::bell:
    case Type::lowShelf:
    case Type::highShelf:
        break;
    }
    const Analogue single{shape.type, shape.hertz, shape.decibels, shape.q, shape.shift};
    return {.all = {stable(matched(single, sampleRate))}, .count = 1};
}

std::size_t soloFilterCountOf(EqBand::Type type, EqBand::Slope slope)
{
    switch (type) {
    case Type::off:
        return 0;
    case Type::bell:
        return filterCountOf(Type::bandPass, EqBand::Slope::of12);
    case Type::lowShelf:
    case Type::highShelf:
    case Type::bandPass:
        return 1;
    case Type::lowPass:
    case Type::highPass:
        return filterCountOf(type, slope);
    }
    return 0;
}

EqFilters designEqSolo(const EqShape& wanted, double sampleRate)
{
    constexpr double flatQ = std::numbers::sqrt2 / 2;
    const double hertz = std::min(wanted.hertz, highestTuning * sampleRate);
    switch (wanted.type) {
    case Type::off:
        return {};
    case Type::bell:
        return designBandPass({.type = Type::bandPass, .hertz = hertz, .decibels = 0, .q = wanted.q}, sampleRate);
    case Type::lowShelf:
        return designPass({.type = Type::lowPass, .hertz = hertz, .decibels = 0, .q = flatQ}, sampleRate);
    case Type::highShelf:
        return designPass({.type = Type::highPass, .hertz = hertz, .decibels = 0, .q = flatQ}, sampleRate);
    case Type::lowPass:
        return designPass(
            {.type = Type::highPass, .hertz = hertz, .decibels = 0, .q = flatQ, .slope = wanted.slope}, sampleRate);
    case Type::highPass:
        return designPass(
            {.type = Type::lowPass, .hertz = hertz, .decibels = 0, .q = flatQ, .slope = wanted.slope}, sampleRate);
    case Type::bandPass: {
        // What a Band pass cuts off lies on both sides: a notch removes the band and leaves below and above.
        const double g = std::tan(std::numbers::pi * hertz / sampleRate);
        const double k = 1.0 / wanted.q;
        return {.all = {{EqCoefficients{
                    static_cast<float>(g), static_cast<float>(k), 1.0f, static_cast<float>(-k), 0.0f}}},
            .count = 1};
    }
    }
    return {};
}

EqCoefficients designFilter(EqBand::Type type, double hertz, double decibels, double q, double sampleRate)
{
    return designEqBand({.type = type, .hertz = hertz, .decibels = decibels, .q = q}, sampleRate).all.front();
}

double gainAt(const EqCoefficients& filter, double hertz, double sampleRate)
{
    return 10 * std::log10(std::norm(responseAt(filter, hertz, sampleRate)));
}

EqResponse::EqResponse(const HeardEq& eq, double sampleRateToUse)
    : sampleRate(sampleRateToUse)
{
    std::ranges::transform(eq.bands, bands.begin(), [&](const HeardEqBand& band) {
        return designEqBand({.type = band.type,
                                .hertz = band.frequency.now,
                                .decibels = band.gain.now,
                                .q = band.q.now,
                                .slope = band.slope,
                                .shift = band.shift.now},
            sampleRate);
    });
}

double EqResponse::gainAt(std::size_t band, double hertz) const
{
    const EqFilters& filters = bands[band];
    double decibels = 0;
    for (std::size_t number = 0; number < filters.count; ++number)
        decibels += iconsequence::gainAt(filters.all[number], hertz, sampleRate);
    return decibels;
}

double EqResponse::gainAt(double hertz) const
{
    double decibels = 0;
    for (std::size_t band = 0; band < bands.size(); ++band)
        decibels += gainAt(band, hertz);
    return decibels;
}

} // namespace iconsequence
