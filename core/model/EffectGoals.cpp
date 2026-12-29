#include "core/model/EffectGoals.h"

#include <cstddef>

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

bool canGoInto(const EffectPlaces& effects, const EffectGoals& goals, int place, int other)
{
    const auto isOnSendAt = [&](int which) {
        return which >= 0 && which < effectPlaceCount && isOnSend(effects.at(static_cast<std::size_t>(which)));
    };
    return isOnSendAt(place) && isOnSendAt(other) && !goesInto(goals, other, place);
}

} // namespace iconsequence
