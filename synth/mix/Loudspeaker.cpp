#include "synth/mix/Loudspeaker.h"

#include <algorithm>

namespace iconsequence {

namespace {

template <typename Memory>
void runFilters(std::span<Lanes> sounds, std::span<const EqCoefficients> filters, std::span<Memory> memories)
{
    for (std::size_t number = 0; number < filters.size(); ++number) {
        const EqCoefficients filter = filters[number];
        const float open = 1 / (1 + filter.tuning * (filter.tuning + filter.damping));
        const float opened = filter.tuning * open;
        const float openedTwice = filter.tuning * opened;
        Memory now = memories[number];
        for (Lanes& frame : sounds) {
            const Lanes sound = frame;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float driven = sound[lane] - now.second[lane];
                const float band = open * now.first[lane] + opened * driven;
                const float low = now.second[lane] + opened * now.first[lane] + openedTwice * driven;
                result[lane] = filter.inputShare * sound[lane] + filter.bandShare * band + filter.lowShare * low;
                now.first[lane] = 2 * band - now.first[lane];
                now.second[lane] = 2 * low - now.second[lane];
            }
            frame = result;
        }
        memories[number] = now;
    }
}

} // namespace

Loudspeaker::Filters Loudspeaker::filtersFor(const Design& design, double sampleRate)
{
    Filters filters;
    std::ranges::transform(design, filters.begin(), [sampleRate](const Part& part) {
        return designFilter(part.type, part.hertz, part.decibels, part.q, sampleRate);
    });
    return filters;
}

Loudspeaker::MicFilters Loudspeaker::filtersFor(const MicDesign& design, double sampleRate)
{
    MicFilters filters;
    std::ranges::transform(design, filters.begin(), [sampleRate](const Part& part) {
        return designFilter(part.type, part.hertz, part.decibels, part.q, sampleRate);
    });
    return filters;
}

/// The filter is the one of EqBandFilter, without anything that moves. It works with copies, so that the compiler takes
/// several lanes at once.
void Loudspeaker::letThrough(std::span<Lanes> sounds, const Filters& filters)
{
    runFilters(sounds, std::span<const EqCoefficients>(filters), std::span<Memory>(memories));
}

void Loudspeaker::letThrough(std::span<Lanes> sounds, std::span<const EqCoefficients> filters)
{
    runFilters(sounds, filters, std::span<Memory>(memories));
}

void Loudspeaker::forget(std::size_t lane)
{
    for (Memory& memory : memories)
        memory.first[lane] = memory.second[lane] = 0;
}

void MicFilter::letThrough(std::span<Lanes> sounds, const Loudspeaker::MicFilters& filters)
{
    runFilters(sounds, std::span<const EqCoefficients>(filters), std::span<Memory>(memories));
}

void MicFilter::forget(std::size_t lane)
{
    for (Memory& memory : memories)
        memory.first[lane] = memory.second[lane] = 0;
}

} // namespace iconsequence
