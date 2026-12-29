#pragma once

#include "../look/SilentTrackText.h"
#include "app.h"
#include "core/model/Racks.h"

namespace iconsequence::mixer {

// The mixer counts all places for effects in one row, as Racks.h does. It has a card and a number of everything that
// moves with the sound for each of them, also for those that nobody sees.
using iconsequence::AllEffects;
using iconsequence::allEffectsOf;

// From 1, as on screen and in ControlName.
inline int numberOf(int place)
{
    return numberInRack(place);
}

// Such as "FX 1-8", "5-8" and "Master". That is short enough for a button and a pedal.
inline juce::String nameOf(Rack rack)
{
    if (const auto row = rowOfGroup(rack))
        return look::tracksInRow(*row);
    return rack == Rack::master ? "Master" : "FX 1-" + juce::String(placesIn(rack));
}

// Such as "FX 2", "Tracks 5-8 FX 2" and "Master 2", as the list of an automation note has it.
inline juce::String nameOfPlace(int place)
{
    const auto rack = rackOf(place);
    const auto number = juce::String(numberOf(place));
    if (rack == Rack::master)
        return "Master " + number;
    return (rowOfGroup(rack) ? "Tracks " + nameOf(rack) + " " : juce::String{}) + "FX " + number;
}

// The same for a pedal.
inline juce::String shortNameOfPlace(int place)
{
    return nameOfPlace(place).replace("Tracks ", "");
}

// How an effect in this place gets its sound, as a sentence about "it" or "this effect".
inline juce::String howToHear(int place, const juce::String& effect)
{
    const auto rack = rackOf(place);
    if (rack == Rack::tracks)
        return "Turn up " + nameOfPlace(place) + " on a track to hear " + effect + ".";
    if (rack == Rack::master)
        return "The whole song goes through " + effect + ".";
    return "Tracks " + nameOf(rack) + " go through " + effect + " together.";
}

inline const Effect& effectIn(const Song& song, int place)
{
    return effectAt(song, place);
}

} // namespace iconsequence::mixer
