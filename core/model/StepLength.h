#pragma once

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace iconsequence {

/// In twelfths of a step, from the shortest to the longest: a quarter of a step to 16 steps.
inline constexpr std::array<int, 24> usualStepLengths{
    3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 60, 72, 84, 96, 108, 120, 132, 144, 156, 168, 180, 192};

/// The same, and then 32 steps for synced sweeps up to two bars.
inline constexpr auto stepLengthsUpTo32 = [] {
    std::array<int, usualStepLengths.size() + 1> all{};
    auto next = std::ranges::copy(usualStepLengths, all.begin()).out;
    *next = 32 * 12;
    return all;
}();

/// The same, and then 32 and 64 steps for slow sweeps.
inline constexpr auto stepLengthsUpTo64 = [] {
    std::array<int, usualStepLengths.size() + 2> all{};
    auto next = std::ranges::copy(usualStepLengths, all.begin()).out;
    for (const int steps : {32, 64})
        *next++ = steps * 12;
    return all;
}();

/// The same, and then 32, 64 and 128 steps for slow sweeps.
inline constexpr auto stepLengthsWithSweeps = [] {
    std::array<int, usualStepLengths.size() + 3> all{};
    auto next = std::ranges::copy(usualStepLengths, all.begin()).out;
    for (const int steps : {32, 64, 128})
        *next++ = steps * 12;
    return all;
}();

/// How long something takes in time with the song. Beside whole steps, there are the parts of a step that fit a beat:
/// 1/3 and its like for triplets, 3/4 and 1 1/2 for dotted times. It is always one of a short list.
///
/// It counts twelfths of a step, so each one is exact. Three times 1/3 are a step again, however often that comes.
template <const auto& all>
class StepLengthOf {
public:
    static constexpr int twelfthsInStep = 12;
    static constexpr int count = static_cast<int>(all.size());

    explicit constexpr StepLengthOf(int wholeSteps) : StepLengthOf(wholeSteps, 1) {}
    /// A fraction, such as 1 and 3 for a third or 4 and 3 for 1 1/3. One that is not in the list throws, or fails to
    /// compile in a constant.
    constexpr StepLengthOf(int above, int below) : inList(placeOf(above * twelfthsInStep, below)) {}

    /// By its place in the list, from 0 for the shortest one. The nearest end for a place outside.
    static constexpr StepLengthOf at(int index)
    {
        StepLengthOf found{1};
        found.inList = static_cast<std::uint8_t>(std::clamp(index, 0, count - 1));
        return found;
    }
    static constexpr StepLengthOf shortest() { return at(0); }
    static constexpr StepLengthOf longest() { return at(count - 1); }

    /// For what comes from a file or a hand. The longer one of two that are equally near.
    static constexpr StepLengthOf nearest(double steps)
    {
        int index = 0;
        while (index + 1 < count && steps - at(index).inSteps() >= at(index + 1).inSteps() - steps)
            ++index;
        return at(index);
    }

    constexpr int place() const { return inList; }
    constexpr int twelfths() const { return all[inList]; }
    constexpr bool isWhole() const { return twelfths() % twelfthsInStep == 0; }
    constexpr double inSteps() const { return of(1); }

    /// How long it takes when a step is this long, in whatever that is counted. A whole number of steps is not divided,
    /// so nothing is rounded there.
    constexpr double of(double step) const
    {
        return twelfths() / twelfthsInStep * step + twelfths() % twelfthsInStep * step / twelfthsInStep;
    }

    friend constexpr auto operator<=>(StepLengthOf, StepLengthOf) = default;

private:
    static constexpr std::uint8_t placeOf(int twelfthsTimesBelow, int below)
    {
        for (std::size_t index = 0; index < all.size(); ++index)
            if (all[index] * below == twelfthsTimesBelow)
                return static_cast<std::uint8_t>(index);
        throw std::out_of_range("there is no such length");
    }

    std::uint8_t inList;
};

using StepLength = StepLengthOf<usualStepLengths>;

} // namespace iconsequence
