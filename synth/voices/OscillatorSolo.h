#pragma once

#include <cstddef>
#include <cstdint>

namespace iconsequence {

/// A person listens to one oscillator of a sound alone. Its others go on unheard, so that they can come back at any
/// moment. It belongs to no song.
struct OscillatorSolo {
    std::uint32_t sound = 0; ///< Identity::tag() of it.
    std::size_t oscillator = 0; ///< Counts from 0. When it is off, nothing of the sound is heard.

    friend bool operator==(const OscillatorSolo&, const OscillatorSolo&) = default;
};

} // namespace iconsequence
