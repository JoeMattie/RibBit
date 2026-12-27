#pragma once

#include <compare>
#include <cstdint>

namespace iconsequence {

/// Tells one place in the playing order, one pattern or one sound from every other that was made since
/// the app started, also when both have the same contents or the same number.
///
/// Each new one is different. A copy of one is the same as the original, so whoever copies one of them to
/// make a second one gives it an Identity() of its own. It is not saved.
class Identity {
public:
    Identity();

    /// A short form, for where the whole number does not fit. It is never 0, and comes again only after four billion
    /// others.
    std::uint32_t tag() const { return static_cast<std::uint32_t>(number % 0xffffffffu) + 1; }

    friend bool operator==(Identity, Identity) = default;
    friend auto operator<=>(Identity, Identity) = default;

private:
    std::uint64_t number;
};

/// A value that a comparison ignores, for a struct whose other members all count. Assignments and comparisons with T
/// pass on to it, so code can use it as T.
template <typename T>
struct Uncompared {
    T value{};

    friend bool operator==(const Uncompared&, const Uncompared&) { return true; }
    friend bool operator==(const Uncompared& one, const T& other) { return one.value == other; }
    friend bool operator>(const Uncompared& one, const T& other) { return one.value > other; }

    Uncompared& operator=(const T& newValue)
    {
        value = newValue;
        return *this;
    }

    operator const T&() const { return value; }
};

using UncomparedIdentity = Uncompared<Identity>;

} // namespace iconsequence
