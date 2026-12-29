#include "synth/mix/Loudspeaker.h"

namespace iconsequence {

Loudspeaker::Filters Loudspeaker::filtersFor(double sampleRate)
{
    using Type = EqBand::Type;
    const auto filter = [sampleRate](Type type, double hertz, double decibels, double q) {
        return designFilter(type, hertz, decibels, q, sampleRate);
    };
    return {
        filter(Type::highPass, 78, 0, 1.1),
        filter(Type::bell, 115, 2.5, 1.2),
        filter(Type::bell, 420, -4, 0.9),
        filter(Type::bell, 2300, 4.5, 1),
        filter(Type::bell, 3700, 2.5, 2.5),
        filter(Type::lowPass, 4700, 0, 1),
        filter(Type::lowPass, 5200, 0, 0.7),
    };
}

/// The filter is the one of EqBandFilter, without anything that moves. It works with copies, so that the compiler takes
/// several lanes at once.
void Loudspeaker::letThrough(std::span<Lanes> sounds, const Filters& filters)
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

void Loudspeaker::forget(std::size_t lane)
{
    for (Memory& memory : memories)
        memory.first[lane] = memory.second[lane] = 0;
}

} // namespace iconsequence
