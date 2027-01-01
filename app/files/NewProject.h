#pragma once

#include "core/model/Song.h"
#include "synth/instruments/Factory.h"

namespace iconsequence {

inline Song makeNewProject()
{
    Song song = makeNewSong();
    song.instruments.clear();
    for (const auto family : {Family::kick, Family::snare, Family::hat, Family::bass, Family::lead}) {
        auto& instrument = song.instruments.emplace_back(factoryDefault(family));
        instrument.sound = Identity{};
        instrument.origin = Identity{};
    }
    return song;
}

} // namespace iconsequence
