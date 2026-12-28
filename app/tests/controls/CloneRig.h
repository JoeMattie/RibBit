#pragma once

#include "Rig.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace iconsequence::test {

/// The first tracks of the grid, each with its first steps. What is not drawn is empty.
/// a to d are notes, x is a stop, E is an END mark, and a dot is an empty slot.
using Picture = std::vector<std::string>;

/// The notes differ in all that a copy has to keep.
inline Slot slotOf(char letter)
{
    if (letter == '.')
        return Empty{};
    if (letter == 'x')
        return Stop{};
    if (letter == 'E')
        return PatternBreak{};
    const int number = letter - 'a';
    return Note{.pitch = Pitch(60 + number),
                .instrument = InstrumentNumber(1 + number),
                .velocity = Velocity(70 + number),
                .glide = number % 2 == 1};
}

inline char letterOf(const Slot& slot)
{
    for (const char letter : {'.', 'x', 'E', 'a', 'b', 'c', 'd', 'e'})
        if (slot == slotOf(letter))
            return letter;
    return '?';
}

/// These are the last steps of a track.
inline std::string atTheEnd(const std::string& steps)
{
    return std::string(static_cast<std::size_t>(stepCount) - steps.size(), '.') + steps;
}

/// Every slot of the grid, one line for each track.
inline std::string wholeGrid(Picture tracks)
{
    tracks.resize(trackCount);
    std::string text;
    for (auto& track : tracks) {
        track.resize(stepCount, '.');
        text += track + "\n";
    }
    return text;
}

struct Playing {
    bool isPlaying, isLooping;
};
inline constexpr std::array allWaysToPlay{Playing{false, false}, Playing{true, false}, Playing{true, true}};

/// A song with two columns. Opening it leaves nothing to undo.
struct CloneRig : Rig {
    explicit CloneRig(const Picture& firstColumn, const Picture& secondColumn = {})
    {
        Song song = songWithFourPatterns();
        for (const char* name : {"Instrument 2", "Instrument 3", "Instrument 4"})
            song.instruments.push_back({.name = name, .isDrum = false, .controls = {}});
        Column& second = song.order.emplace_back();
        for (int row = 0; row < rowCount; ++row) {
            second.at(row) = patternWithNumber(rowCount + row);
            song.patterns.push_back({.id = *second.at(row)});
        }
        fill(song, 0, firstColumn);
        fill(song, 1, secondColumn);
        REQUIRE(workspace.openSong(song).ok());
        deliverChanges();
    }

    void play(const Playing& how)
    {
        workspace.setLooping(how.isLooping);
        if (how.isPlaying)
            workspace.togglePlay();
        runSteps(1);
        REQUIRE(workspace.isPlaying() == how.isPlaying);
    }

    bool sounds() { return run(1000) > 0.0001f; }

    std::string shown() const
    {
        Picture tracks;
        for (const auto& steps : workspace.shownSlots().slots) {
            auto& track = tracks.emplace_back();
            for (const Slot& slot : steps)
                track += letterOf(slot);
        }
        return wholeGrid(tracks);
    }

    void check(const Picture& tracks, const SlotRect& selected) const
    {
        CHECK(shown() == wholeGrid(tracks));
        CHECK(workspace.selection() == selected);
        CHECK(workspace.cursor() == SlotPosition{selected.track, selected.step});
    }

    Workspace& workspace = app.workspace;

private:
    static void fill(Song& song, int place, const Picture& tracks)
    {
        for (int track = 0; track < static_cast<int>(tracks.size()); ++track) {
            const std::string& steps = tracks[static_cast<std::size_t>(track)];
            Pattern* pattern = song.findPattern(*song.order.at(static_cast<std::size_t>(place)).at(rowOf(track)));
            for (int step = 0; step < static_cast<int>(steps.size()); ++step)
                pattern->at(inPattern({track, step})) = slotOf(steps[static_cast<std::size_t>(step)]);
        }
    }
};

} // namespace iconsequence::test
