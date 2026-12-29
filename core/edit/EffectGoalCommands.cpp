#include "core/edit/EffectGoalCommands.h"

#include "core/edit/Refused.h"

#include <optional>
#include <string>
#include <variant>

namespace iconsequence {

namespace {

bool hasEffect(const Song& song, int place)
{
    return place >= 0 && place < effectPlaceCount
        && !std::holds_alternative<NoEffect>(song.effects.at(static_cast<std::size_t>(place)));
}

Error noEffectThere()
{
    return refused("There is no effect in this place of FX 1 to FX 8.");
}

} // namespace

Status checkEffectGoal(const Song& song, int place, const EffectGoal& goal)
{
    if (!hasEffect(song, place))
        return noEffectThere();
    if (const auto* group = std::get_if<ToGroup>(&goal); group && (group->group < 0 || group->group >= rowCount))
        return refused("There are only four times four tracks.");
    const std::optional<int> other = placeOf(goal);
    if (!other)
        return Done{};
    if (*other == place)
        return refused("An effect cannot go into itself.");
    if (!isOnSend(song, *other))
        return refused("It can only go into an effect of FX 1 to FX 8 that is on Send.");
    if (goesInto(song.effectGoals, *other, place))
        return refused("FX " + std::to_string(*other + 1) + " goes into this effect already.");
    return Done{};
}

Command setEffectGoal(int place, EffectGoal goal)
{
    return {"Send effect", std::nullopt, [place, goal](Song& song) -> Status {
                if (const Status status = checkEffectGoal(song, place, goal); !status)
                    return status;
                const auto index = static_cast<std::size_t>(place);
                song.effectsTurnedAround.at(index) = !isUsuallyOnSend(song.effects.at(index));
                song.effectGoals.at(index) = goal;
                return Done{};
            }};
}

Status checkInsert(const Song& song, int place)
{
    if (!hasEffect(song, place))
        return noEffectThere();
    return Done{};
}

Command putOnInsert(int place)
{
    return {"Insert effect", std::nullopt, [place](Song& song) -> Status {
                if (const Status status = checkInsert(song, place); !status)
                    return status;
                forgetGoalsOf(song, place);
                const auto index = static_cast<std::size_t>(place);
                song.effectsTurnedAround.at(index) = isUsuallyOnSend(song.effects.at(index));
                return Done{};
            }};
}

void forgetGoalsOf(Song& song, int place)
{
    if (place >= 0 && place < effectPlaceCount)
        song.effectsTurnedAround.at(static_cast<std::size_t>(place)) = false;
    for (std::size_t from = 0; from < song.effectGoals.size(); ++from)
        if (static_cast<int>(from) == place || placeOf(song.effectGoals[from]) == place)
            song.effectGoals[from] = ToMaster{};
}

} // namespace iconsequence
