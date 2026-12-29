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

inline float BassSplit::Filter::held(std::size_t lane) const
{
    return std::abs(band[lane]) + std::abs(low[lane]);
}

inline void BassSplit::Filter::forgetUnless(bool goesOn, std::size_t lane)
{
    band[lane] = goesOn ? band[lane] : 0.0f;
    low[lane] = goesOn ? low[lane] : 0.0f;
}

void BassSplit::letThrough(std::span<const Lanes> sounds, std::span<const Lanes> shares, std::span<const Point> points,
    std::span<Parts> parts)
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

        // The rest of a sound that has ended would never end by itself. This is decided at each frame, so that it does
        // not depend on where a block ends.
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            const float loudness = std::abs(samples[lane]) + one.held(lane) + other.held(lane);
            const bool goesOn = shares[frame][lane] != 0 && loudness >= silence && loudness <= mostKept; // Not for NaN.
            one.forgetUnless(goesOn, lane);
            other.forgetUnless(goesOn, lane);
        }
    }
    first = one;
    second = other;
}

void BassSplit::turnDown(std::size_t lane, float gain)
{
    for (Filter* filter : {&first, &second}) {
        filter->band[lane] *= gain;
        filter->low[lane] *= gain;
    }
}

bool BassSplit::isSilent() const
{
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        if (first.held(lane) + second.held(lane) != 0)
            return false;
    return true;
}

} // namespace iconsequence
