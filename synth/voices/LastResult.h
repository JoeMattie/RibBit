#pragma once

#include <limits>

namespace iconsequence {

/// Keeps the last result of a function that takes the processor long. In most ticks nothing has moved, and then the same
/// value is asked for again. Always use it with the same function, whose result depends on nothing but the value.
class LastResult {
public:
    template <typename Function>
    double of(double value, Function function)
    {
        if (value != asked) {
            asked = value;
            result = function(value);
        }
        return result;
    }

private:
    double asked = std::numeric_limits<double>::quiet_NaN(); ///< Different from every value.
    double result = 0;
};

} // namespace iconsequence
