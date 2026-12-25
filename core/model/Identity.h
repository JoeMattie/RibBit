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

/// An Identity that a comparison ignores, for a struct whose other members all count.
struct UncomparedIdentity {
    Identity value{};

    friend bool operator==(const UncomparedIdentity&, const UncomparedIdentity&) { return true; }
};

} // namespace iconsequence
