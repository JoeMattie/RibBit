#include "core/model/EffectGoals.h"

namespace iconsequence {

bool goesInto(const EffectGoals& goals, int from, int to)
{
    std::optional<int> place = from;
    for (int steps = 0; place && steps < effectPlaceCount; ++steps) { // Ends in a circle too.
        if (*place == to)
            return true;
        place = placeOf(goals.at(static_cast<std::size_t>(*place)));
    }
    return false;
}

} // namespace iconsequence
