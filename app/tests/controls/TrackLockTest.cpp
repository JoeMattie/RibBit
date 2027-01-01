// Instrument Track Lock Mode: the current instrument is that of the cursor's track.

#include "Rig.h"

#include "core/edit/TrackLockCommands.h"
#include "synth/instruments/Presets.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

Song lockedSong(Song song = songWithFourPatterns())
{
    REQUIRE(switchTrackLockOn(makeNewSong().instruments.front()).change(song).ok());
    return song;
}

struct LockedRig : Rig {
    LockedRig() { switchTo(switchTrackLockOn(makeNewSong().instruments.front())); }

    void switchTo(const Command& command)
    {
        REQUIRE(workspace.change(command));
        deliverChanges();
    }
    int instrument() const { return workspace.instrument().value(); }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("with Track Lock, the instrument is that of the track where the cursor goes")
{
    LockedRig rig;
    rig.put(6, 3, noteWith(60));
    const Ear ear{rig.workspace};
    REQUIRE(rig.instrument() == 1);

    int expected = 7;
    SUBCASE("with a tap on a note")
    {
        rig.workspace.tapSlot({6, 3});
    }
    SUBCASE("with a tap on an empty slot, whatever the option for taps says")
    {
        rig.app.toggles.set(Toggle::tapSwitchesInstrument, false);
        rig.workspace.tapSlot({6, 4});
    }
    SUBCASE("with a box")
    {
        rig.workspace.select(SlotRect::spanning({12, 9}, {6, 2}));
    }
    SUBCASE("with notes that are moved")
    {
        rig.workspace.tapSlot({6, 3});
        rig.workspace.dropSelection({.tracks = 2, .steps = 1}, DragAction::move);
        expected = 9;
    }
    SUBCASE("with a slot of the song")
    {
        rig.workspace.selectInOrder(0, 2);
        expected = 1;
    }
    CHECK(rig.instrument() == expected);
    CHECK(rig.workspace.cursor().track == expected - 1);
    CHECK(ear.modeChanges > 0);
    CHECK(rig.workspace.nextNote(Pitch{60}).instrument == InstrumentNumber{expected});
}

TEST_CASE("with Track Lock, another instrument takes the cursor to its track, on the same step")
{
    LockedRig rig;
    rig.workspace.select(SlotRect::spanning({0, 5}, {3, 8}));
    rig.workspace.setInstrument(InstrumentNumber{1});
    CHECK(rig.workspace.selection() == SlotRect::spanning({0, 5}, {3, 8})); // It is that one already.

    rig.workspace.setInstrument(InstrumentNumber{16});
    CHECK(rig.instrument() == 16);
    CHECK(rig.workspace.cursor() == SlotPosition{15, 5});
    CHECK(rig.workspace.selection() == SlotRect::single({15, 5}));

    rig.workspace.setInstrument(InstrumentNumber{17}); // No track plays it.
    CHECK(rig.instrument() == 16);
    rig.workspace.setDragging(true);
    rig.workspace.setInstrument(InstrumentNumber{2});
    rig.workspace.setDragging(false);
    CHECK(rig.instrument() == 16);
    CHECK(rig.workspace.cursor() == SlotPosition{15, 5});
}

TEST_CASE("switching Track Lock shows the instrument of the track, and switching it off leaves that one")
{
    Rig rig;
    auto& workspace = rig.app.workspace;
    workspace.tapSlot({4, 0});
    CHECK(workspace.instrument() == InstrumentNumber{1});
    const Ear ear{workspace};
    REQUIRE(workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    CHECK(workspace.instrument() == InstrumentNumber{5});
    CHECK(ear.modeChanges > 0);
    SUBCASE("then the next tap moves the cursor alone")
    {
        REQUIRE(workspace.change(switchTrackLockOff()));
        CHECK(workspace.instrument() == InstrumentNumber{5});
        workspace.tapSlot({9, 0});
        CHECK(workspace.instrument() == InstrumentNumber{5});
    }
    SUBCASE("Undo and Redo switch it too")
    {
        workspace.undo();
        workspace.tapSlot({9, 0});
        CHECK(workspace.instrument() == InstrumentNumber{5});
        workspace.redo();
        CHECK(workspace.instrument() == InstrumentNumber{10});
    }
    SUBCASE("another song begins with instrument 1")
    {
        REQUIRE(workspace.openSong(lockedSong()).ok());
        CHECK(workspace.instrument() == InstrumentNumber{1});
        workspace.tapSlot({9, 0});
        REQUIRE(workspace.openSong(songWithFourPatterns()).ok());
        CHECK(workspace.instrument() == InstrumentNumber{1});
    }
}

TEST_CASE("with Track Lock, a pattern in two rows has the instrument of the row where the cursor is")
{
    Song song = songWithFourPatterns();
    song.order.front().at(1) = song.order.front().at(0);
    song.patterns.front().at({0, 0}) = noteWith(60);
    Rig rig;
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.openSong(lockedSong(song)).ok());
    for (const int track : {0, tracksInPattern}) {
        workspace.tapSlot({track, 0});
        REQUIRE(workspace.noteAtCursor());
        CHECK(workspace.noteAtCursor()->instrument == instrumentOfTrack(track));
        CHECK(workspace.instrument() == instrumentOfTrack(track));
    }
}

TEST_CASE("with Track Lock, a stop that becomes a note gets the instrument of its track, wherever the cursor is")
{
    LockedRig rig;
    rig.put(6, 3, Stop{});
    REQUIRE(rig.instrument() == 1);
    const auto note = rig.workspace.noteInsteadOfStop({6, 3});
    REQUIRE(note);
    CHECK(note->instrument == InstrumentNumber{7});
}

TEST_CASE("with Track Lock, a key that is written sounds as the song will play it")
{
    LockedRig rig;
    rig.switchTo(setInstrumentControl(InstrumentNumber{2}, "volume", 0.0));
    bool isWriting = true;
    SUBCASE("on a track of its own instrument") {}
    SUBCASE("but a key that writes nothing has the instrument that is shown")
    {
        isWriting = false;
    }
    rig.workspace.setWriting(isWriting);
    rig.workspace.pressKey(Pitch{60});
    rig.workspace.pressKey(Pitch{64});
    rig.runSteps(1);
    const auto levels = rig.app.engine.takeLevels();
    CHECK(levels.tracks.at(0) > 0.001f);
    CHECK((levels.tracks.at(1) > 0.001f) != isWriting);
}

TEST_CASE("pad assignments survive Track Lock without changing the notes")
{
    LockedRig rig;
    rig.switchTo(switchTrackLockOff());
    for (int n = 1; n <= trackCount; ++n)
        rig.switchTo(assignPad(PadNumber{n}, InstrumentNumber{17 - n}));
    rig.switchTo(switchTrackLockOn({}));
    CHECK_FALSE(rig.app.editor.apply(assignPad(PadNumber{1}, InstrumentNumber{2})).ok());
    for (int n = 1; n <= trackCount; ++n)
        CHECK(rig.app.editor.song().padInstrument(PadNumber{n}) == InstrumentNumber{n});
    rig.put(2, 4, noteWith(60));
    rig.switchTo(switchTrackLockOff());
    for (int n = 1; n <= trackCount; ++n)
        CHECK(rig.app.editor.song().padInstrument(PadNumber{n}) == InstrumentNumber{17 - n});
    REQUIRE(rig.noteAt(2, 4));
    CHECK(rig.noteAt(2, 4)->instrument == InstrumentNumber{3});
}

TEST_CASE("locked pads write on all sixteen tracks without selecting them")
{
    LockedRig rig;
    auto& workspace = rig.workspace;
    workspace.tapSlot({6, 3});
    workspace.setWriting(true);
    for (int n = 1; n <= trackCount; ++n) {
        const auto hit = workspace.pressPad(PadNumber{n}, Pitch{60});
        workspace.letGo(hit);
        REQUIRE(rig.noteAt(n - 1, 3));
        CHECK(rig.noteAt(n - 1, 3)->instrument == InstrumentNumber{n});
    }
    CHECK(workspace.cursor() == SlotPosition{6, 3});
    CHECK(workspace.isWriting());
    CHECK(rig.instrument() == 7);
}

TEST_CASE("a locked snare pad note moved onto the kick track plays the kick")
{
    LockedRig rig;
    auto& workspace = rig.workspace;
    for (const auto& preset : builtInPresets()) {
        if (preset.sound.name == "Kick")
            rig.switchTo(replaceInstrument(InstrumentNumber{1}, preset.sound));
        if (preset.sound.name == "Snare")
            rig.switchTo(replaceInstrument(InstrumentNumber{2}, preset.sound));
    }
    workspace.setWriting(true);
    workspace.letGo(workspace.pressPad(PadNumber{2}, Pitch{60}));
    REQUIRE(rig.noteAt(1, 0));
    const auto& song = rig.app.editor.song();
    CHECK(song.findInstrument(rig.noteAt(1, 0)->instrument)->name == "Snare");
    workspace.tapSlot({1, 0});
    workspace.dropSelection({.tracks = -1, .steps = 0}, DragAction::move);
    REQUIRE(rig.noteAt(0, 0));
    CHECK(rig.noteAt(0, 0)->instrument == InstrumentNumber{1});
    CHECK(rig.app.editor.song().findInstrument(rig.noteAt(0, 0)->instrument)->name == "Kick");
    CHECK_FALSE(rig.noteAt(1, 0));
}

TEST_CASE("locked pads with Write off sound together without changing the song or target")
{
    LockedRig rig;
    auto& workspace = rig.workspace;
    workspace.tapSlot({7, 2});
    workspace.setWriting(false);
    const auto before = rig.app.editor.snapshot();
    const auto first = workspace.pressPad(PadNumber{2}, Pitch{60});
    const auto last = workspace.pressPad(PadNumber{16}, Pitch{60});
    rig.runSteps(1);
    const auto levels = rig.app.engine.takeLevels();
    CHECK(levels.tracks.at(1) > 0.001f);
    CHECK(levels.tracks.at(15) > 0.001f);
    CHECK(levels.tracks.at(7) == 0.0f);
    workspace.letGo(last);
    CHECK(workspace.hasHeldNoteOwners());
    workspace.letGo(first);
    CHECK_FALSE(workspace.hasHeldNoteOwners());
    CHECK_FALSE(workspace.isWriting());
    CHECK(workspace.cursor() == SlotPosition{7, 2});
    CHECK(rig.app.editor.snapshot() == before);
}

TEST_CASE("an unlocked pad can use instrument 99 and stays silent if the song lacks it")
{
    Song song = songWithFourPatterns();
    song.instruments.resize(InstrumentNumber::highest);
    REQUIRE(assignPad(PadNumber{1}, InstrumentNumber{99}).change(song).ok());
    CHECK(song.padInstrument(PadNumber{1}) == InstrumentNumber{99});
    REQUIRE(removeInstrument(InstrumentNumber{99}).change(song).ok());
    CHECK_FALSE(song.padInstrument(PadNumber{1}));
    Rig rig;
    auto& workspace = rig.app.workspace;
    const auto before = rig.app.editor.snapshot();
    CHECK_FALSE(rig.app.editor.apply(assignPad(PadNumber{1}, InstrumentNumber{99})).ok());
    CHECK(workspace.pressPad(PadNumber{16}, Pitch{60}) == Press::none);
    CHECK(rig.app.editor.snapshot() == before);
}
