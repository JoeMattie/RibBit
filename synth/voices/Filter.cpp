#include "synth/voices/Filter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double flatQ = 0.7071; ///< No boost at the cutoff.
constexpr double mostBoost = 28.28;

} // namespace

// The filter is the trapezoidal state variable filter that Andrew Simper describes in
// "Linear Trapezoidal Integrated SVF" (Cytomic, 2013), written here from its formulas.

Filter::Settings Filter::settingsFor(double cutoffHertz, double resonance) const
{
    const double q = flatQ * std::pow(mostBoost, resonance);
    return {std::tan(std::numbers::pi * cutoffHertz / sampleRate), 1 / q, std::sqrt(flatQ / q)};
}

void Filter::start(FilterType type, double cutoffHertz, double resonance)
{
    first = second = 0;
    const Settings settings = settingsFor(cutoffHertz, resonance);
    tuning.jumpTo(settings.tuning);
    damping.jumpTo(settings.damping);
    inputGain.jumpTo(settings.inputGain);
    for (std::size_t index = 0; index < shares.size(); ++index)
        shares[index].jumpTo(index == static_cast<std::size_t>(type) ? 1 : 0);
}

void Filter::beginTick(FilterType type, double cutoffHertz, double resonance, int frames)
{
    const Settings settings = settingsFor(cutoffHertz, resonance);
    tuning.moveTo(settings.tuning, frames);
    damping.moveTo(settings.damping, frames);
    inputGain.moveTo(settings.inputGain, frames);

    constexpr double changeSeconds = 0.01;
    const double step = frames / (changeSeconds * sampleRate);
    for (std::size_t index = 0; index < shares.size(); ++index) {
        const double wanted = index == static_cast<std::size_t>(type) ? 1 : 0;
        const double now = shares[index].now();
        shares[index].moveTo(std::clamp(wanted, now - step, now + step), frames);
    }

    // Numbers close to 0 take the processor much longer.
    constexpr double nothing = 1e-20;
    if (std::abs(first) + std::abs(second) < nothing)
        first = second = 0;
}

double Filter::next(double in)
{
    const double g = tuning.next();
    const double k = damping.next();
    const double driven = in * inputGain.next();

    const double open = 1 / (1 + g * (g + k));
    const double rest = driven - second;
    const double band = open * (first + g * rest);
    const double low = second + g * band;
    first = 2 * band - first;
    second = 2 * low - second;
    const double high = driven - k * band - low;

    auto& [lowShare, bandShare, highShare] = shares;
    return low * lowShare.next() + band * bandShare.next() + high * highShare.next();
}

} // namespace iconsequence
