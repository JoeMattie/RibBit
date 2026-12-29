#pragma once

#include "app.h"
#include "core/model/Racks.h"

namespace iconsequence::mixer {

// The mixer counts all places for effects in one row, as Racks.h does. It has a card and a number of everything that
// moves with the sound for each of them, also for those that nobody sees.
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

inline juce::String nameOf(Rack rack)
{
    return rack == Rack::master ? "Master" : "FX 1-" + juce::String(placesIn(rack));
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
