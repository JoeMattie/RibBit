#include "export/render/Dither.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace iconsequence {

std::int16_t DitherTo16Bits::round(float sample)
{
    if (sample == 0.0f)
        return 0;
    constexpr double fullScale = 32768;
    using Limits = std::numeric_limits<std::int16_t>;
    const double rounded = std::floor(double{sample} * fullScale + nextNoise() + 0.5);
    return static_cast<std::int16_t>(std::clamp<double>(rounded, Limits::min(), Limits::max()));
}

/// Between -1 and 1 steps, small values more often. The difference of two even spreads does that.
double DitherTo16Bits::nextNoise()
{
    const double a = random();
    const double b = random();
    return (a - b) / (double{std::mt19937::max()} + 1);
}

} // namespace iconsequence
