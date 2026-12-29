#pragma once

#include "core/model/Effects.h"
#include "core/model/Pattern.h"

#include <array>
#include <optional>
#include <variant>

namespace iconsequence {

/// The usual one. It is also the one of every effect that is not on Send.
struct ToMaster {
    friend bool operator==(const ToMaster&, const ToMaster&) = default;
};

struct ToEffect {
    int place; ///< In Song::effects, from 0.

    friend bool operator==(const ToEffect&, const ToEffect&) = default;
};

/// To four tracks: through their effects and their volume, together with them.
struct ToGroup {
    int group; ///< In Song::trackGroups, from 0.

    friend bool operator==(const ToGroup&, const ToGroup&) = default;
};

/// Where the sound of an effect goes. All of what comes into the other effect goes through it, and the other one adds
/// what it makes of it.
using EffectGoal = std::variant<ToMaster, ToEffect, ToGroup>;
using EffectGoals = std::array<EffectGoal, effectPlaceCount>;

/// The tracks send a copy of their sound to it and stay heard themselves. All other effects among FX 1 to 8 change the
/// tracks that go through them.
inline bool isOnSend(const Effect& effect)
{
    return std::holds_alternative<Delay>(effect) || std::holds_alternative<Reverb>(effect);
}

/// The place that it goes into. Empty for all but another effect.
inline std::optional<int> placeOf(const EffectGoal& goal)
{
    const auto* effect = std::get_if<ToEffect>(&goal);
    return effect ? std::optional(effect->place) : std::nullopt;
}

/// Whether the sound of the effect at `from` comes to the one at `to`, also through others. An effect comes to itself.
bool goesInto(const EffectGoals& goals, int from, int to);

/// The four tracks that the sound of this place comes to in the end, also through others. Empty for Master.
std::optional<int> groupAtTheEnd(const EffectGoals& goals, int place);

/// Whether the effect at `place` may go there. It has to be on Send, and so does another effect that it goes into, and
/// nothing goes in a circle.
bool canGoTo(const EffectPlaces& effects, const EffectGoals& goals, int place, const EffectGoal& goal);

} // namespace iconsequence
