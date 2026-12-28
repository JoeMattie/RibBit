// The message after Paste, when the song has no sound for the number of a pasted note.

#include "Rig.h"

#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Song songWithSounds(int count)
{
    Song song = makeNewSong();
    song.instruments.resize(static_cast<std::size_t>(count));
    return song;
}

Note noteOf(int instrument)
{
    return {.pitch = Pitch{60}, .instrument = InstrumentNumber{instrument}};
}

/// Copies in one song and pastes in another one.
struct TwoSongs : Rig {
    void copyFrom(Song song, const std::vector<std::pair<SlotPosition, Slot>>& slots, const SlotRect& copied)
    {
        for (const auto& [position, slot] : slots)
            song.patterns.front().at(position) = slot;
        REQUIRE(workspace.openSong(song).ok());
        workspace.select(copied);
        workspace.copy();
    }

    juce::String pasteInto(const Song& song, SlotPosition position)
    {
        REQUIRE(workspace.openSong(song).ok());
        workspace.tapSlot(position);
        const Ear ear{workspace};
        workspace.paste();
        return ear.message;
    }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("after a paste, a message names the instruments that have no sound in this song")
{
    struct Case {
        std::vector<int> instruments; // Of the notes, one step after the other.
        int sounds;                   // How many the other song has.
        juce::String message;
    };
    for (const auto& [instruments, sounds, message] :
         {Case{{1, 2}, 1, "Instrument 2 has no sound in this song, so its notes are silent."},
          Case{{7, 4, 1, 4}, 3, "Instruments 4 and 7 have no sound in this song, so their notes are silent."},
          Case{{4, 5, 6, 7}, 3, "Instruments 4, 5, 6 and 7 have no sound in this song, so their notes are silent."},
          Case{{99, 4, 5, 6, 7},
               3,
               "Instruments 4, 5, 6 and 2 more have no sound in this song, so their notes are silent."},
          Case{{1, 2, 3}, 3, ""}}) {
        CAPTURE(message);
        TwoSongs rig;
        const int steps = static_cast<int>(instruments.size());
        std::vector<std::pair<SlotPosition, Slot>> notes;
        for (int step = 0; step < steps; ++step)
            notes.push_back({{0, step}, noteOf(instruments[static_cast<std::size_t>(step)])});
        rig.copyFrom(songWithSounds(99), notes, SlotRect::spanning({0, 0}, {0, steps - 1}));

        const Song before = songWithSounds(sounds);
        CHECK(rig.pasteInto(before, {2, 8}) == message);

        for (int step = 0; step < steps; ++step)
            CHECK(rig.at(2, 8 + step) == Slot{notes[static_cast<std::size_t>(step)].second});
        CHECK(rig.workspace.cursor() == SlotPosition{2, 8 + steps});
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the message counts only notes that the paste has put into the song")
{
    TwoSongs rig;
    Song song = songWithSounds(1);
    SlotPosition position{2, 8};
    juce::String message;
    SUBCASE("a stop and a break have no sound of their own")
    {
        rig.copyFrom(songWithSounds(9), {{{0, 0}, Stop{}}, {{0, 1}, PatternBreak{}}, {{0, 2}, noteOf(1)}},
                     SlotRect::spanning({0, 0}, {0, 2}));
    }
    SUBCASE("a note beyond the edge is left out")
    {
        rig.copyFrom(songWithSounds(9), {{{0, 0}, noteOf(5)}, {{0, 1}, noteOf(6)}, {{1, 0}, noteOf(7)}},
                     SlotRect::spanning({0, 0}, {1, 1}));
        position = {trackCount - 1, stepCount - 1};
        message = "Instrument 5 has no sound in this song, so its notes are silent.";
    }
    SUBCASE("a note that a gap leaves alone was there before")
    {
        rig.app.toggles.set(Toggle::pastedGapsErase, false);
        rig.copyFrom(songWithSounds(9), {{{0, 0}, noteOf(5)}}, SlotRect::spanning({0, 0}, {0, 1}));
        song.patterns.front().at({2, 9}) = noteOf(8);
        message = "Instrument 5 has no sound in this song, so its notes are silent.";
    }
    SUBCASE("of a pattern in two rows, the lower one has the last word")
    {
        rig.copyFrom(songWithSounds(9), {{{0, 0}, noteOf(5)}}, SlotRect::single({0, 0}));
        song.order.front().at(1) = song.order.front().at(0);
        rig.workspace.select(SlotRect::spanning({0, 0}, {tracksInPattern, 0}));
        rig.put(tracksInPattern, 0, noteOf(6));
        rig.workspace.copy();
        position = {0, 8};
        message = "Instrument 6 has no sound in this song, so its notes are silent.";
    }
    CHECK(rig.pasteInto(song, position) == message);
}

TEST_CASE("with Track Lock, the message goes by the instrument of the track")
{
    TwoSongs rig;
    Song locked = makeNewSong();
    REQUIRE(switchTrackLockOn(locked.instruments.front()).change(locked).ok());
    SUBCASE("a pasted note plays that of its new track, whatever number it had")
    {
        rig.copyFrom(songWithSounds(40), {{{0, 0}, noteOf(40)}}, SlotRect::single({0, 0}));
        CHECK(rig.pasteInto(locked, {6, 8}).isEmpty());
        CHECK(rig.noteAt(6, 8));
    }
    SUBCASE("a note from a song with Track Lock takes that of its old track along")
    {
        rig.copyFrom(locked, {{{2, 0}, noteOf(1)}}, SlotRect::single({2, 0}));
        CHECK(rig.pasteInto(makeNewSong(), {0, 8}) ==
              "Instrument 3 has no sound in this song, so its notes are silent.");
    }
}
