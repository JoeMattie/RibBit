#include "synth/mix/BassSplit.h"

#include <cmath>
#include <initializer_list>
#include <numbers>

namespace iconsequence {

namespace {

constexpr float silence = 1e-5f; // -100 dB.
constexpr float mostKept = 1e6f; ///< No sound gets there.
constexpr float damping = std::numbers::sqrt2_v<float>; ///< Of a Butterworth filter. Two of them make this split.

} // namespace

BassSplit::Point BassSplit::Point::at(float octaves, double sampleRate)
{
    const float tuning = std::tan(std::numbers::pi_v<float> * std::exp2(octaves) / static_cast<float>(sampleRate));
    const float open = 1 / (1 + tuning * (tuning + damping));
    return {open, tuning * open, tuning * tuning * open};
}

/// The trapezoidal state variable filter, as in FilterEffect. The answer is what comes out of its two halves.
inline BassSplit::Filter BassSplit::Filter::next(const Lanes& samples, const Point& point)
{
    Filter now, kept;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        const float driven = samples[lane] - low[lane];
        now.band[lane] = point.open * band[lane] + point.opened * driven;
        now.low[lane] = low[lane] + point.opened * band[lane] + point.openedTwice * driven;
        kept.band[lane] = 2 * now.band[lane] - band[lane];
        kept.low[lane] = 2 * now.low[lane] - low[lane];
    }
    *this = kept;
    return now;
}

void BassSplit::letThrough(std::span<const Lanes> sounds, std::span<const Point> points, std::span<Parts> parts)
{
    // The processor does several lanes at once only with copies, because nothing else can overlap with them.
    Filter one = first, other = second;
    for (std::size_t frame = 0; frame < sounds.size(); ++frame) {
        const Lanes samples = sounds[frame];
        const Point point = points[frame];
        const Filter once = one.next(samples, point);
        const Filter twice = other.next(once.low, point);
        Lanes both;
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            both[lane] = samples[lane] - 2 * damping * once.band[lane];
        parts[frame] = {both, twice.low};
    }
    first = one;
    second = other;
}

float BassSplit::held(std::size_t lane) const
{
    return std::abs(first.band[lane]) + std::abs(first.low[lane]) + std::abs(second.band[lane])
        + std::abs(second.low[lane]);
}

void BassSplit::turnDown(std::size_t lane, float gain)
{
    for (Filter* filter : {&first, &second}) {
        filter->band[lane] *= gain;
        filter->low[lane] *= gain;
    }
}

void BassSplit::forgetSilence(std::size_t lane, float loudest)
{
    const float rest = held(lane);
    const bool goesOn = (loudest >= silence || rest >= silence) && rest <= mostKept; // Not for NaN.
    if (!goesOn)
        for (Filter* filter : {&first, &second})
            filter->band[lane] = filter->low[lane] = 0;
}

bool BassSplit::isSilent() const
{
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        if (held(lane) != 0)
            return false;
    return true;
}

} // namespace iconsequence
