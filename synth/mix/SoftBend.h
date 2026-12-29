#pragma once

#include "synth/mix/HalfBand.h"

#include <cmath>
#include <cstddef>

namespace iconsequence {

/// Bends each value to x / sqrt(1 + x * x), as a tube does. What comes out is the average over the way from the value
/// before to this one. That keeps most of the tones away that do not belong to the note.
class SoftBend {
public:
    static float of(float value) { return value / std::sqrt(1 + value * value); }

    /// The next way begins there.
    void startAt(std::size_t lane, float value)
    {
        last[lane] = value;
        root[lane] = std::sqrt(1 + value * value);
    }

    /// The average between two values is their sum, divided by the sum of the two roots.
    float next(std::size_t lane, float value)
    {
        const float rootOfValue = std::sqrt(1 + value * value);
        const float average = (last[lane] + value) / (root[lane] + rootOfValue);
        last[lane] = value;
        root[lane] = rootOfValue;
        return average;
    }

private:
    Lanes last{};
    Lanes root{}; ///< Of 1 + last * last.
};

} // namespace iconsequence
