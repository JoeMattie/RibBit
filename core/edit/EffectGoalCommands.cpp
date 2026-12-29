#include "core/edit/EffectGoalCommands.h"

#include "core/edit/Refused.h"

#include <optional>
#include <string>
#include <variant>

namespace iconsequence {

namespace {

bool isOnSendAt(const Song& song, int place)
{
    return place >= 0 && place < effectPlaceCount && isOnSend(song.effects.at(static_cast<std::size_t>(place)));
}

} // namespace

Status checkEffectGoal(const Song& song, int place, const EffectGoal& goal)
{
    if (!isOnSendAt(song, place))
        return refused("Only a Delay and a Reverb in FX 1 to FX 8 can go somewhere else.");
    if (std::holds_alternative<ToGroup>(goal) && !canGoTo(song.effects, song.effectGoals, place, goal))
        return refused("There are only four times four tracks.");
    const std::optional<int> other = placeOf(goal);
    if (!other)
        return Done{};
    if (!isOnSendAt(song, *other))
        return refused("It can only go into a Delay or a Reverb in FX 1 to FX 8.");
    if (*other == place)
        return refused("An effect cannot go into itself.");
    if (goesInto(song.effectGoals, *other, place))
        return refused("FX " + std::to_string(*other + 1) + " goes into this effect already.");
    return Done{};
}

Command setEffectGoal(int place, EffectGoal goal)
{
    return {"Send effect", std::nullopt, [place, goal](Song& song) -> Status {
                if (const Status status = checkEffectGoal(song, place, goal); !status)
                    return status;
                song.effectGoals.at(static_cast<std::size_t>(place)) = goal;
                return Done{};
            }};
}

void forgetGoalsOf(Song& song, int place)
{
    for (std::size_t from = 0; from < song.effectGoals.size(); ++from)
        if (static_cast<int>(from) == place || placeOf(song.effectGoals[from]) == place)
            song.effectGoals[from] = ToMaster{};
}

} // namespace iconsequence
