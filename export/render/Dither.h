#pragma once

#include <cstdint>
#include <random>

namespace iconsequence {

/// Rounds samples to 16 bits. A tiny noise turns the rounding errors, which would sound harsh in quiet
/// passages, into a steady faint hiss. The noise is always the same, so the same song always gives the
/// same file. Exact silence stays silent.
class DitherTo16Bits {
public:
    std::int16_t round(float sample);

private:
    double nextNoise();

    std::mt19937 random; ///< Its numbers are the same with every compiler.
};

} // namespace iconsequence
