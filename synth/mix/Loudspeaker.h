#pragma once

#include "synth/mix/EqDesign.h"
#include "synth/mix/HalfBand.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// What a large loudspeaker in a wooden box makes of a sound. The box rings a little at its lowest notes, the stiff
/// paper cries between 2 and 4 kHz, and it is too heavy for anything much higher. It is a row of plain filters.
class Loudspeaker {
public:
    using Filters = std::array<EqCoefficients, 7>;

    static Filters filtersFor(double sampleRate);

    /// Changes the sounds where they are. There is one of them for each frame.
    void letThrough(std::span<Lanes> sounds, const Filters& filters);

    void forget(std::size_t lane);

private:
    /// What the two halves of a filter remember of the sound so far.
    struct Memory {
        Lanes first{};
        Lanes second{};
    };
    std::array<Memory, std::tuple_size_v<Filters>> memories;
};

} // namespace iconsequence
