#pragma once

#include "core/model/EffectGoals.h"

#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

// What a song file calls the goals of effects. The places have the names that automation notes use too, from 1.

inline constexpr std::string_view goesToField = "goes_to"; ///< Beside the kind and the settings of the effect.
inline constexpr std::string_view masterGoalName = "master";
inline constexpr std::string_view startOfEffectGoalName = "effect.";

inline std::string nameOf(const EffectGoal& goal)
{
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
    return std::nullopt;
}

} // namespace iconsequence
