#pragma once

#include <array>
#include <cstddef>
#include <span>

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

    /// `twice` has two moments for each one of `sound`.
    void goUp(std::span<const Lanes> sound, std::span<Lanes> twice)
    {
        for (std::size_t moment = 0; moment < sound.size(); ++moment)
            twice[2 * moment] = twice[2 * moment + 1] = sound[moment];
        pass<0>(twice, first);
        pass<1>(twice.subspan(1), second);
    }

    /// The same the other way round. What was in `twice` is gone.
    void goDown(std::span<Lanes> twice, std::span<Lanes> sound)
    {
        pass<0>(twice.subspan(1), first);
        pass<1>(twice, second);
        for (std::size_t moment = 0; moment < sound.size(); ++moment) {
            const Lanes earlier = twice[2 * moment];
            const Lanes later = twice[2 * moment + 1];
            Lanes middle;
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                middle[lane] = 0.5f * (later[lane] + earlier[lane]);
            sound[moment] = middle;
        }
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

    /// Lets every other moment go through every other all-pass, from `start` on. It works with copies. Otherwise the
    /// compiler has to expect that a result changes the next value to read, and takes one lane after the other.
    template <std::size_t start, std::size_t size>
    void pass(std::span<Lanes> moments, std::array<Lanes, size>& row)
    {
        std::array<Lanes, size> last = row;
        const Turns all = turns;
        for (std::size_t moment = 0; moment < moments.size(); moment += 2) {
            Lanes sound = moments[moment];
            for (std::size_t place = 0; place + 1 < size; ++place) {
                const float turn = all[start + 2 * place];
                const Lanes in = sound;
                const Lanes inBefore = last[place];
                const Lanes outBefore = last[place + 1];
                for (std::size_t lane = 0; lane < laneCount; ++lane)
                    sound[lane] = turn * (in[lane] - outBefore[lane]) + inBefore[lane];
                last[place] = in;
            }
            last[size - 1] = sound;
            moments[moment] = sound;
        }
        row = last;
    }

    Turns turns;
    Row<(count + 1) / 2> first{};
    Row<count / 2> second{};
};

} // namespace iconsequence
