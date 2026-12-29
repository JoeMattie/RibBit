#pragma once

#include "app.h"
#include "core/model/Song.h"

namespace iconsequence::mixer {

// The mixer counts all places for effects in one row, from 0: FX 1 to 8 of the rack, and then those of Master.
using AllEffects = std::array<Effect, allEffectPlaceCount>;

inline bool isOnMaster(int place)
{
    return place >= effectPlaceCount;
}

// From 1, as on screen and in ControlName.
inline int numberOf(int place)
{
    return isOnMaster(place) ? place - effectPlaceCount + 1 : place + 1;
}

inline juce::String nameOfPlace(int place)
{
    return (isOnMaster(place) ? "Master " : "FX ") + juce::String(numberOf(place));
}

inline const Effect& effectIn(const Song& song, int place)
{
    const auto index = static_cast<size_t>(numberOf(place) - 1);
    return isOnMaster(place) ? song.masterEffects[index] : song.effects[index];
}

inline AllEffects allEffectsOf(const Song& song)
{
    AllEffects all;
    std::ranges::copy(song.masterEffects, std::ranges::copy(song.effects, all.begin()).out);
    return all;
}

} // namespace iconsequence::mixer
