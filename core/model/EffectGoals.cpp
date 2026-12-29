#include "core/model/EffectGoals.h"

#include "core/model/Song.h"

#include <cstddef>

namespace iconsequence {

bool isOnSend(const Song& song, int place)
{
    if (place < 0 || place >= effectPlaceCount)
        return false;
    const auto index = static_cast<std::size_t>(place);
    const Effect& effect = song.effects[index];
    return !std::holds_alternative<NoEffect>(effect) && isUsuallyOnSend(effect) != song.effectsTurnedAround[index];
}

std::optional<EffectGoal> goalOf(const Song& song, int place)
{
    return isOnSend(song, place) ? std::optional(song.effectGoals[static_cast<std::size_t>(place)]) : std::nullopt;
}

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

bool canGoTo(const Song& song, int place, const EffectGoal& goal)
{
    if (std::holds_alternative<ToMaster>(goal))
        return true;
    if (!isOnSend(song, place))
        return false;
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return group->group >= 0 && group->group < rowCount;
    const int other = std::get<ToEffect>(goal).place;
    return isOnSend(song, other) && !goesInto(song.effectGoals, other, place);
}

} // namespace iconsequence
