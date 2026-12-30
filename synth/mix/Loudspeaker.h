#pragma once

#include "synth/mix/EqDesign.h"
#include "synth/mix/HalfBand.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// What a loudspeaker in its box makes of a sound. Most boxes ring a little at their lowest notes, the stiff paper
/// cries between 2 and 4 kHz, and it is too heavy for anything much higher. It is a row of plain filters.
class Loudspeaker {
public:
    struct Part {
        EqBand::Type type;
        double hertz;
        double decibels;
        double q;
    };
    using Design = std::array<Part, 7>;
    using Filters = std::array<EqCoefficients, std::tuple_size_v<Design>>;
    using MicDesign = std::array<Part, 3>;
    using MicFilters = std::array<EqCoefficients, std::tuple_size_v<MicDesign>>;

    static Filters filtersFor(const Design& design, double sampleRate);
    static MicFilters filtersFor(const MicDesign& design, double sampleRate);

    /// Changes the sounds where they are. There is one of them for each frame.
    void letThrough(std::span<Lanes> sounds, const Filters& filters);
    void letThrough(std::span<Lanes> sounds, std::span<const EqCoefficients> filters);

    void forget(std::size_t lane);

private:
    /// What the two halves of a filter remember of the sound so far.
    struct Memory {
        Lanes first{};
        Lanes second{};
    };
    std::array<Memory, std::tuple_size_v<Filters>> memories;
};

/// Pure zero-delay tonal microphone shaping after the loudspeaker.
class MicFilter {
public:
    void letThrough(std::span<Lanes> sounds, const Loudspeaker::MicFilters& filters);
    void forget(std::size_t lane);

private:
    struct Memory {
        Lanes first{};
        Lanes second{};
    };
    std::array<Memory, std::tuple_size_v<Loudspeaker::MicFilters>> memories;
};

} // namespace iconsequence
