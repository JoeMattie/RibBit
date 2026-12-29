#include "tests/sound/Tape.h"

#include "synth/instruments/ControlTable.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace iconsequence {

Settings sine(Settings others)
{
    others["waveform"] = "sine";
    return others;
}

void put(Settings& settings, const std::string& control, const ControlValue& value)
{
    const auto* choice = std::get_if<std::string>(&value);
    const std::size_t space = control == "waveform" && choice ? choice->find(' ') : std::string::npos;
    if (space == std::string::npos) {
        settings[control] = value;
        return;
    }
    settings["waveform"] = choice->substr(0, space);
    settings["width"] = std::stod(choice->substr(space));
}

Settings withWave(const std::string& wave, Settings others)
{
    put(others, "waveform", wave);
    return others;
}

Settings anySettings(std::mt19937& dice)
{
    Settings settings;
    for (const ControlInfo& info : controlTable()) {
        const int choice = static_cast<int>(dice() % 10);
        const double position = choice == 0 ? 0 : choice == 1 ? 1 : static_cast<double>(dice() % 1001) / 1000;
        settings[std::string(info.id)] = toStore(info, valueAt(info, position));
    }
    // A longer one only takes longer to test.
    settings["release"] = std::min(std::get<double>(settings["release"]), 1500.0);
    return settings;
}

Song songWith(const std::vector<Settings>& instruments)
{
    Song song = songWithFourPatterns();
    song.instruments.clear();
    for (const Settings& settings : instruments)
        song.instruments.push_back({.name = "Test", .controls = settings});
    for (TrackSettings& track : song.tracks)
        track.volume = Volume{80};
    return song;
}

void write(Song& song, SlotPosition position, const Slot& slot)
{
    slotIn(song, 0, position) = slot;
}

Tape::Tape(Song firstSong, double framesPerSecond)
    : ownPlayer(std::make_unique<SongPlayer>(framesPerSecond))
    , sampleRate(framesPerSecond)
    , song(std::move(firstSong))
    , player(*ownPlayer)
{
    change(song);
}

void Tape::change(const Song& changed)
{
    player.makeRoomFor(changed);
    playable = std::make_unique<const PlayableSong>(std::make_shared<const Song>(changed));
    song = changed;
}

void Tape::record(int count, int blockFrames)
{
    std::vector<float> newLeft(static_cast<std::size_t>(count));
    std::vector<float> newRight(newLeft.size());
    const StereoBlock whole{newLeft, newRight};
    for (int done = 0; done < count; done += blockFrames) {
        const Levels levels = player.render(*playable, whole.part(done, std::min(blockFrames, count - done)));
        for (const float level : levels.tracks)
            loudestTrack = std::max(loudestTrack, static_cast<double>(level));
    }
    const int late = std::clamp(player.delayFrames(song.masterEffects) - frames, 0, count);
    left.insert(left.end(), newLeft.begin() + late, newLeft.end());
    right.insert(right.end(), newRight.begin() + late, newRight.end());
    frames += count;
}

void Tape::recordToTheEnd()
{
    const int mostFrames = length() + framesIn(20);
    while (!player.isSilent() && length() < mostFrames)
        record(4096, 4096);
}

int Tape::framesIn(double seconds) const
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}

std::span<const float> Tape::part(int start, int count) const
{
    const auto from = static_cast<std::size_t>(start);
    if (start < 0 || from > left.size())
        throw std::out_of_range("The tape has no sound at sample " + std::to_string(start) + ".");
    return std::span(left).subspan(from, std::min(static_cast<std::size_t>(count), left.size() - from));
}

} // namespace iconsequence
