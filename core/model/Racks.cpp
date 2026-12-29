#include "core/model/Racks.h"

#include <algorithm>
#include <cstddef>

namespace iconsequence {

namespace {

/// Of a const song or of any other.
template <typename AnySong>
auto& effectIn(AnySong& song, int place)
{
    const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
    return rackOf(place) == Rack::master ? song.masterEffects.at(index) : song.effects.at(index);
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
    std::ranges::copy(song.masterEffects, std::ranges::copy(song.effects, all.begin()).out);
    return all;
}

} // namespace iconsequence
