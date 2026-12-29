#pragma once

#include "core/model/Song.h"

#include <array>

namespace iconsequence {

/// A row of places for effects that a person sees together: FX 1 to 8, which all tracks share, or those of Master.
enum class Rack { tracks, master };

/// In the order in which a person chooses between them. That is not the order in which their places count.
inline constexpr std::array allRacks{Rack::tracks, Rack::master};

// The places of all racks count in one row from 0. FX 1 to 8 are 0 to 7, and those of Master are 8 to 11. That never
// changes, so another rack comes after them.

constexpr int placesIn(Rack rack)
{
    return rack == Rack::tracks ? effectPlaceCount : chainPlaceCount;
}

constexpr int firstPlaceOf(Rack rack)
{
    return rack == Rack::tracks ? 0 : effectPlaceCount;
}

constexpr Rack rackOf(int place)
{
    return place < effectPlaceCount ? Rack::tracks : Rack::master;
}

/// From 1, as on screen and in ControlName.
constexpr int numberInRack(int place)
{
    return place - firstPlaceOf(rackOf(place)) + 1;
}

constexpr bool isPlaceOfEffect(int place)
{
    return place >= 0 && place < allEffectPlaceCount;
}

const Effect& effectAt(const Song& song, int place);
Effect& effectAt(Song& song, int place);

using AllEffects = std::array<Effect, allEffectPlaceCount>;
AllEffects allEffectsOf(const Song& song);

/// A Maximizer looks ahead, so what goes through it comes out later. Among FX 1 to 8, it would be late beside the rest.
inline bool canStandIn(const Effect& effect, Rack rack)
{
    return rack != Rack::tracks || !std::holds_alternative<Maximizer>(effect);
}

} // namespace iconsequence
