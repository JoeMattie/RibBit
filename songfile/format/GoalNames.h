#pragma once

#include "core/model/EffectGoals.h"

#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace iconsequence {

// What a song file calls the goals of effects. Places and groups have the names that automation notes use too, from 1.
// Only an effect that does not stand there as usual has any. See isUsuallyOnSend().

inline constexpr std::string_view goesToField = "goes_to"; ///< Beside the kind and the settings of the effect.
inline constexpr std::string_view insertName = "insert"; ///< It goes nowhere, and stands in the way of the tracks.
inline constexpr std::string_view masterGoalName = "master";
inline constexpr std::string_view startOfEffectGoalName = "effect.";
inline constexpr std::string_view startOfGroupGoalName = "group."; ///< For four tracks.

inline std::string nameOf(const EffectGoal& goal)
{
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return std::string(startOfGroupGoalName) + std::to_string(group->group + 1);
    const auto place = placeOf(goal);
    return place ? std::string(startOfEffectGoalName) + std::to_string(*place + 1) : std::string(masterGoalName);
}

/// Empty for one of a later version.
inline std::optional<EffectGoal> goalNamed(std::string_view name)
{
    if (name == masterGoalName)
        return ToMaster{};
    for (int place = 0; place < effectPlaceCount; ++place)
        if (name == nameOf(ToEffect{place}))
            return ToEffect{place};
    for (int group = 0; group < rowCount; ++group)
        if (name == nameOf(ToGroup{group}))
            return ToGroup{group};
    return std::nullopt;
}

} // namespace iconsequence
