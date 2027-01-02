#pragma once

#include "core/model/Song.h"
#include "synth/instruments/Factory.h"

#include <algorithm>
#include <string_view>

namespace iconsequence {

inline Song makeNewProject()
{
    struct Starter {
        Family family;
        std::string_view patch;
        OwnColour colour;
    };
    constexpr Starter starters[]{
        {Family::kick, "Steel Toe", {0xc4, 0x78, 0x00}},
        {Family::snare, "Woody Backbeat", {0xff, 0x55, 0x00}},
        {Family::hat, "Crisp Closed", {0xff, 0xe6, 0x00}},
        {Family::bass, "Picked Saw", {0x80, 0x00, 0xff}},
        {Family::lead, "Game Square", {0x00, 0xd6, 0x40}},
        {Family::lead, "Square Song", {0xff, 0x00, 0xff}},
        {Family::arp, "Pixel Arp", {0x00, 0xbf, 0xff}},
    };

    Song song = makeNewSong();
    song.instruments.clear();
    for (const auto& starter : starters) {
        const auto& presets = factoryPresets(starter.family);
        const auto patch = std::ranges::find_if(presets, [&](const Preset& p) { return p.sound.name == starter.patch; });
        auto& instrument = song.instruments.emplace_back(
            patch == presets.end() ? factoryDefault(starter.family) : patch->sound);
        instrument.colour = starter.colour;
        instrument.sound = Identity{};
        instrument.origin = Identity{};
    }
    return song;
}

} // namespace iconsequence
