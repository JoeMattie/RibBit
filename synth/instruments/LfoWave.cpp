#include "synth/instruments/LfoWave.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace iconsequence {

double lfoWave(LfoShape shape, double place, const RandomStream& random)
{
    const double whole = std::floor(place);
    const double part = place - whole;
    switch (shape) {
    case LfoShape::sine:
        return std::sin(2 * std::numbers::pi * part);
    case LfoShape::ramp:
        return 1 - 2 * part;
    case LfoShape::square:
        return part < 0.5 ? 1 : -1;
    case LfoShape::random:
        return random.at(static_cast<std::uint64_t>(std::max(0.0, whole)));
    case LfoShape::count:
        break;
    }
    return 0;
}

} // namespace iconsequence
