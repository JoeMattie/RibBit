#pragma once

#include "synth/mix/HalfBand.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Takes sounds to a higher rate for something that bends them, and back again. Bending makes tones far above the
/// notes. At the rate of the song they would come back as tones that do not belong to the note.
class HigherRate {
public:
    static constexpr std::size_t mostFrames = 32;
    static constexpr int framesLate = 3; ///< What comes out, to the nearest sample. At a high rate it is a little less.

    /// At a rate that is high by itself, two moments for each frame are enough.
    static constexpr std::size_t momentsInFrame(double sampleRate) { return sampleRate < 80000 ? 4 : 2; }

    /// `bend` gets the moments in which it works, to change them where they are. There is room for `mostFrames`.
    template <typename Bend>
    void letThrough(std::span<const Lanes> sounds, std::span<Lanes> through, std::size_t moments, Bend bend)
    {
        assert(sounds.size() <= mostFrames && through.size() >= sounds.size());
        std::array<Lanes, 2 * mostFrames> twice;
        std::array<Lanes, 4 * mostFrames> fourTimes;
        const std::span<Lanes> atTwo = std::span(twice).first(2 * sounds.size());
        const std::span<Lanes> atFour = std::span(fourTimes).first(4 * sounds.size());
        upToTwo.goUp(sounds, atTwo);
        if (moments == 4) {
            upToFour.goUp(atTwo, atFour);
            bend(atFour);
            downToTwo.goDown(atFour, atTwo);
        } else {
            bend(atTwo);
        }
        downToOne.goDown(atTwo, through);
    }

    void forget(std::size_t lane)
    {
        upToTwo.forget(lane);
        upToFour.forget(lane);
        downToTwo.forget(lane);
        downToOne.forget(lane);
    }

private:
    // Each filter is used in one direction only, because it remembers what went through.
    static constexpr HalfBand<6>::Turns steep{0.060422f, 0.216360f, 0.413179f, 0.604971f, 0.773179f, 0.924069f};
    static constexpr HalfBand<3>::Turns gentle{0.077867f, 0.306107f, 0.702075f};
    HalfBand<6> upToTwo{steep};
    HalfBand<3> upToFour{gentle};
    HalfBand<3> downToTwo{gentle};
    HalfBand<6> downToOne{steep};
};

} // namespace iconsequence
