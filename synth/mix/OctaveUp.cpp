#include "synth/mix/OctaveUp.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

/// A longer way keeps the octave more exactly in tune, and a shorter one follows the sound more closely. The two sides
/// differ, so that their fades never fall together.
constexpr std::array waySeconds{0.151, 0.169};

/// Which way round each echo of a side counts. The sound that is heard is the plain sum of them, so that one stays.
constexpr std::array<std::array<float, 8>, 2> signs{{{1, -1, 1, -1, 1, -1, 1, -1}, {1, 1, -1, -1, 1, 1, -1, -1}}};
constexpr float shareOfEight = 0.35355339f;

constexpr double highestTone = 8000;
constexpr std::array widths{0.5412, 1.3066}; // Two filters in a row are as steep as they can be without a peak.
constexpr float nearlyNothing = 1e-15f;      // Even smaller numbers would take some computers much longer.

int wayFor(double seconds, double sampleRate)
{
    return 2 * (2 * static_cast<int>(std::lround(seconds * sampleRate / 4)) + 1);
}

float unlessTiny(float value)
{
    return std::abs(value) < nearlyNothing ? 0.0f : value;
}

} // namespace

OctaveUp::OctaveUp(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , length(std::bit_ceil(static_cast<std::size_t>(wayFor(std::ranges::max(waySeconds), sampleRateToUse))))
    , samples(std::make_unique<float[]>(waySeconds.size() * length))
{
    for (std::size_t n = 0; n < sides.size(); ++n) {
        sides[n].frames = wayFor(waySeconds[n], sampleRateToUse);
        sides[n].turnSine = std::sin(2 * std::numbers::pi / sides[n].frames);
        sides[n].turnCosine = std::cos(2 * std::numbers::pi / sides[n].frames);
    }
    const double hertz = std::min(highestTone, sampleRateToUse / 6);
    for (std::size_t n = 0; n < filters.size(); ++n)
        filters[n] = designFilter(EqBand::Type::lowPass, hertz, 0, widths[n], sampleRateToUse);
    fresh.jumpTo(1);
    forget();
}

void OctaveUp::follow(HeardValue share, int frames)
{
    sine.follow({std::sqrt(std::clamp(share.now, 0.0f, 1.0f)), share.slides}, frames);
}

void OctaveUp::ringFor(double framesOfLength, double highCut, bool slides, int frames)
{
    const double usualWay = (sides[0].frames + sides[1].frames) / 4.0; // A sound waits for half of it.
    const double gain = std::pow(10.0, -3 * usualWay / framesOfLength);
    const double turn = std::cos(2 * std::numbers::pi * std::min(0.5, highCut / sampleRate));
    const double lost = 1 - gain * gain;
    const double half = 1 - gain * gain * turn;
    const double smear = (half - std::sqrt(std::max(0.0, half * half - lost * lost))) / lost;
    fresh.follow({static_cast<float>(gain * (1 - smear)), slides}, frames);
    held.follow({static_cast<float>(smear), slides}, frames);
}

void OctaveUp::arrive()
{
    sine.arrive();
    fresh.arrive();
    held.arrive();
}

void OctaveUp::forget()
{
    kept = 0;
    for (Side& side : sides) {
        side.step = 0;
        side.lowPass = {};
        side.dampened = 0;
    }
}

float OctaveUp::LowPass::next(float sound, const std::array<EqCoefficients, 2>& both)
{
    for (std::size_t n = 0; n < both.size(); ++n) {
        const EqCoefficients& filter = both[n];
        const float open = 1 / (1 + filter.tuning * (filter.tuning + filter.damping));
        const float driven = sound - second[n];
        const float band = open * (first[n] + filter.tuning * driven);
        const float low = second[n] + filter.tuning * band;
        first[n] = unlessTiny(2 * band - first[n]);
        second[n] = unlessTiny(2 * low - second[n]);
        sound = low;
    }
    return sound;
}

float OctaveUp::read(Side& side, const float* line) const
{
    if (side.step == 0) { // From exactly there, so that what is rounded on the way never adds up.
        side.fadeSine = std::sin(std::numbers::pi / side.frames);
        side.fadeCosine = std::cos(std::numbers::pi / side.frames);
    }
    const auto readerAt = [&](int step) {
        const auto age = static_cast<std::size_t>(side.frames - step);
        return age > kept ? 0.0f : line[(newest - age) & (length - 1)];
    };
    const int half = side.frames / 2;
    const float one = readerAt(side.step);
    const float other = readerAt(side.step < half ? side.step + half : side.step - half);
    const auto fade = static_cast<float>(0.5 - 0.5 * side.fadeCosine);
    const double before = side.fadeSine;
    side.fadeSine = before * side.turnCosine + side.fadeCosine * side.turnSine;
    side.fadeCosine = side.fadeCosine * side.turnCosine - before * side.turnSine;
    side.step = side.step + 1 == side.frames ? 0 : side.step + 1;
    return other + fade * (one - other);
}

void OctaveUp::addTo(std::array<float, 16>& next, const std::array<float, 16>& now)
{
    const float turned = std::clamp(sine.next(), 0.0f, 1.0f);
    const float left = std::sqrt(std::max(0.0f, 1.0f - turned * turned));
    const float shareOfNew = fresh.next();
    const float shareOfOld = held.next();
    for (std::size_t n = 0; n < sides.size(); ++n) {
        float* line = samples.get() + n * length;
        float below = 0;
        for (std::size_t echo = 0; echo < signs[n].size(); ++echo)
            below += signs[n][echo] * now[2 * echo + n];
        below *= shareOfEight;
        const float risen = sides[n].dampened =
            unlessTiny(shareOfNew * read(sides[n], line) + shareOfOld * sides[n].dampened);
        const float change = shareOfEight * ((left - 1) * below + turned * risen);
        for (std::size_t echo = 0; echo < signs[n].size(); ++echo)
            next[2 * echo + n] += signs[n][echo] * change;
        line[newest] = sides[n].lowPass.next(left * risen - turned * below, filters);
    }
    newest = (newest + 1) & (length - 1);
    kept = std::min(kept + 1, length);
    if (isOff())
        forget();
}

} // namespace iconsequence
