#pragma once

#include "app.h"
#include "core/model/Racks.h"

namespace iconsequence::mixer {

// The mixer counts all places for effects in one row, as Racks.h does: FX 1 to 8 of the rack, and then those of Master.
using iconsequence::AllEffects;
using iconsequence::allEffectsOf;

inline bool isOnMaster(int place)
{
    return rackOf(place) == Rack::master;
}

// From 1, as on screen and in ControlName.
inline int numberOf(int place)
{
    return numberInRack(place);
}

inline juce::String nameOfPlace(int place)
{
    return (isOnMaster(place) ? "Master " : "FX ") + juce::String(numberOf(place));
}

inline const Effect& effectIn(const Song& song, int place)
{
    return effectAt(song, place);
}

} // namespace iconsequence::mixer
