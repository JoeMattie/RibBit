#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>

namespace iconsequence {

/// A whole number that is always between Lowest and Highest.
///
/// Use the constructor for values the code itself chose: a wrong one throws, or fails to compile
/// in a constant. Use from() for values read from outside, and clamped() for knobs.
template <typename Tag, int Lowest, int Highest>
class Bounded {
    static_assert(Lowest <= Highest && Lowest >= -32768);

public:
    static constexpr int lowest = Lowest;
    static constexpr int highest = Highest;

    explicit constexpr Bounded(int value) : stored(static_cast<Storage>(checked(value))) {}

    static constexpr std::optional<Bounded> from(int value)
    {
        if (value < Lowest || value > Highest)
            return std::nullopt;
        return Bounded(value);
    }

    static constexpr Bounded clamped(int value) { return Bounded(std::clamp(value, Lowest, Highest)); }

    constexpr int value() const { return stored; }

    friend constexpr auto operator<=>(Bounded, Bounded) = default;

private:
    using Signed = std::conditional_t<(Highest <= 32767), std::int16_t, std::int32_t>;
    using Storage = std::conditional_t<(Lowest >= 0 && Highest <= 255), std::uint8_t, Signed>;

    static constexpr int checked(int value)
    {
        if (value < Lowest || value > Highest)
            throw std::out_of_range("value is outside its allowed range");
        return value;
    }

    Storage stored;
};

} // namespace iconsequence
