#include "core/model/Racks.h"

#include <cstddef>

namespace iconsequence {

namespace {

/// Of a const song or of any other.
template <typename AnySong>
auto& effectIn(AnySong& song, int place)
{
    const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
    const Rack rack = rackOf(place);
    if (const auto row = rowOfGroup(rack))
        return song.trackGroups.at(static_cast<std::size_t>(*row)).effects.at(index);
    return rack == Rack::master ? song.masterEffects.at(index) : song.effects.at(index);
}

} // namespace

const Effect& effectAt(const Song& song, int place)
{
    return effectIn(song, place);
}

Effect& effectAt(Song& song, int place)
{
    return effectIn(song, place);
}

AllEffects allEffectsOf(const Song& song)
{
    AllEffects all;
    for (int place = 0; place < allEffectPlaceCount; ++place)
        all[static_cast<std::size_t>(place)] = effectAt(song, place);
    return all;
}

} // namespace iconsequence
