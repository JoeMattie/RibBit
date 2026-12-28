#pragma once

#include <array>
#include <cstddef>

namespace iconsequence {

/// So many sounds go through a filter side by side, because the processor can do the same for several values at once.
inline constexpr std::size_t laneCount = 8;
using Lanes = std::array<float, laneCount>;

/// Goes to twice the sample rate, or back from there, and leaves out what only one of the two rates can hold. It is an
/// elliptic filter that keeps exactly half of the frequencies. Such a filter splits into two rows of all-passes that
/// work at the lower rate. Valenzuela and Constantinides describe that in "Digital signal processing schemes for
/// efficient interpolation and decimation" (1983), and this is written from the theory. The numbers are the squares of
/// the radii of its poles.
template <std::size_t count>
class HalfBand {
public:
    using Turns = std::array<float, count>;

    explicit constexpr HalfBand(const Turns& all) : turns(all) {}

    void goUp(const Lanes& sound, Lanes& earlier, Lanes& later)
    {
        earlier = pass<0>(sound, first);
        later = pass<1>(sound, second);
    }

    Lanes goDown(const Lanes& earlier, const Lanes& later)
    {
        Lanes sound = pass<0>(later, first);
        const Lanes other = pass<1>(earlier, second);
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            sound[lane] = 0.5f * (sound[lane] + other[lane]);
        return sound;
    }

    void forget(std::size_t lane)
    {
        for (Lanes& last : first)
            last[lane] = 0;
        for (Lanes& last : second)
            last[lane] = 0;
    }

private:
    /// What went last into each all-pass of a row, and what came out of the last one.
    template <std::size_t length>
    using Row = std::array<Lanes, length + 1>;

    /// Through every other all-pass, from `start` on. It works with copies. Otherwise the compiler has to expect that a
    /// result changes the next value to read, and takes one lane after the other.
    template <std::size_t start, std::size_t size>
    Lanes pass(Lanes sound, std::array<Lanes, size>& last)
    {
        for (std::size_t place = 0; place + 1 < size; ++place) {
            const float turn = turns[start + 2 * place];
            const Lanes in = sound;
            const Lanes inBefore = last[place];
            const Lanes outBefore = last[place + 1];
            Lanes out;
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                out[lane] = turn * (in[lane] - outBefore[lane]) + inBefore[lane];
            last[place] = in;
            sound = out;
        }
        last[size - 1] = sound;
        return sound;
    }

    Turns turns;
    Row<(count + 1) / 2> first{};
    Row<count / 2> second{};
};

} // namespace iconsequence
