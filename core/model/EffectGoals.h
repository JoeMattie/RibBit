#pragma once

#include "core/model/Effects.h"
#include "core/model/Pattern.h"

#include <array>
#include <optional>
#include <variant>

namespace iconsequence {

struct Song;

// Each effect among FX 1 to 8 stands on Insert or on Send. On Insert, the tracks themselves go through it. On Send,
// they give it a copy of their sound and stay as they are, and what it makes of the copy goes to its EffectGoal.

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

/// Where the sound of an effect on Send goes. All of what comes into the other effect goes through it.
using EffectGoal = std::variant<ToMaster, ToEffect, ToGroup>;
using EffectGoals = std::array<EffectGoal, effectPlaceCount>;

/// One for each of FX 1 to 8.
using EffectSwitches = std::array<bool, effectPlaceCount>;

/// How an effect stands there when nobody has chosen. All others stand on Insert.
inline bool isUsuallyOnSend(const Effect& effect)
{
    return std::holds_alternative<Delay>(effect) || std::holds_alternative<Reverb>(effect);
}

/// `place` counts in Song::effects, from 0. False for an empty one, and for one that does not exist.
bool isOnSend(const Song& song, int place);

/// Where the sound of this effect goes. Empty for one on Insert, and where there is none.
std::optional<EffectGoal> goalOf(const Song& song, int place);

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
/// nothing goes in a circle. One on Insert has ToMaster.
bool canGoTo(const Song& song, int place, const EffectGoal& goal);

} // namespace iconsequence
