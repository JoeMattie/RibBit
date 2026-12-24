#pragma once

#include <cstdint>

namespace iconsequence {

/// Random numbers that come out the same every time and on every computer, because they are made with
/// whole numbers. Any place in the stream can be read at any time.
///
/// Never change how they are made. Songs would sound different.
class RandomStream {
public:
    RandomStream() = default;
    explicit RandomStream(std::uint64_t seedToUse)
        : seed(seedToUse)
    {
    }

    /// From -1 up to but not including 1.
    double at(std::uint64_t place) const
    {
        // The public-domain mixer known as SplitMix64.
        std::uint64_t bits = seed + (place + 1) * 0x9E3779B97F4A7C15u;
        bits = (bits ^ bits >> 30) * 0xBF58476D1CE4E5B9u;
        bits = (bits ^ bits >> 27) * 0x94D049BB133111EBu;
        bits ^= bits >> 31;
        return static_cast<double>(bits >> 11) * 0x1.0p-52 - 1;
    }

private:
    std::uint64_t seed = 0;
};

} // namespace iconsequence
