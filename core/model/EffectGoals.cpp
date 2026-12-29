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

std::optional<int> groupAtTheEnd(const EffectGoals& goals, int place)
{
    for (int steps = 0; steps < effectPlaceCount; ++steps) {
        const EffectGoal& goal = goals.at(static_cast<std::size_t>(place));
        if (const auto* group = std::get_if<ToGroup>(&goal))
            return group->group;
        const auto next = placeOf(goal);
        if (!next)
            break;
        place = *next;
    }
    return std::nullopt;
}

bool canGoTo(const EffectPlaces& effects, const EffectGoals& goals, int place, const EffectGoal& goal)
{
    const auto isOnSendAt = [&](int which) {
        return which >= 0 && which < effectPlaceCount && isOnSend(effects.at(static_cast<std::size_t>(which)));
    };
    if (std::holds_alternative<ToMaster>(goal))
        return true;
    if (!isOnSendAt(place))
        return false;
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return group->group >= 0 && group->group < rowCount;
    const int other = std::get<ToEffect>(goal).place;
    return isOnSendAt(other) && !goesInto(goals, other, place);
}

} // namespace iconsequence
