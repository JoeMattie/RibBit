#pragma once

#include "core/model/Song.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace iconsequence {

/// A row of places for effects that a person sees together: FX 1 to 8, which all tracks share, those of four tracks
/// together, or those of Master.
enum class Rack { tracks, group1, group2, group3, group4, master };

/// In the order in which a person chooses between them. That is not the order in which their places count.
inline constexpr std::array allRacks{
    Rack::tracks, Rack::group1, Rack::group2, Rack::group3, Rack::group4, Rack::master};

/// Of the four tracks in this row, which counts from 0.
constexpr Rack rackOfGroup(int row)
{
    return static_cast<Rack>(static_cast<int>(Rack::group1) + row);
}

/// The way back. Empty for the other racks.
constexpr std::optional<int> rowOfGroup(Rack rack)
{
    const bool isOfGroup = rack != Rack::tracks && rack != Rack::master;
    return isOfGroup ? std::optional(static_cast<int>(rack) - static_cast<int>(Rack::group1)) : std::nullopt;
}

// The places of all racks count in one row from 0: first FX 1 to 8, then those of Master, and then those of each four
// tracks. Nothing that is saved holds these numbers.

constexpr int placesIn(Rack rack)
{
    if (rack == Rack::tracks)
        return effectPlaceCount;
    return rack == Rack::master ? masterPlaceCount : groupPlaceCount;
}

constexpr int firstPlaceOf(Rack rack)
{
    if (const auto row = rowOfGroup(rack))
        return effectPlaceCount + masterPlaceCount + *row * groupPlaceCount;
    return rack == Rack::tracks ? 0 : effectPlaceCount;
}

constexpr Rack rackOf(int place)
{
    if (place < effectPlaceCount)
        return Rack::tracks;
    const int behindMaster = place - firstPlaceOf(Rack::group1);
    return behindMaster < 0 ? Rack::master : rackOfGroup(behindMaster / groupPlaceCount);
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

/// Song::effectIdentities, for whoever keeps something about each effect outside of the song.
using EffectIdentities = std::array<Identity, allEffectPlaceCount>;

/// Lets it go along with effects that have moved, also by Undo. exchange(one, other) has to exchange what is kept for
/// these two places. `known` is how the effects stood before, and becomes `now`.
template <typename Exchange>
void followEffects(EffectIdentities& known, const EffectIdentities& now, const Exchange& exchange)
{
    for (std::size_t place = 0; place < now.size(); ++place) {
        const auto before = static_cast<std::size_t>(std::ranges::find(known, now[place]) - known.begin());
        if (before == known.size() || before == place)
            continue;
        exchange(static_cast<int>(place), static_cast<int>(before));
        std::swap(known[place], known[before]);
    }
    known = now;
}

/// A Maximizer looks ahead, so what goes through it comes out later. Among FX 1 to 8, it would be late beside the rest.
inline bool canStandIn(const Effect& effect, Rack rack)
{
    return rack != Rack::tracks || !std::holds_alternative<Maximizer>(effect);
}

} // namespace iconsequence
