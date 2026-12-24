// The table "Undo" in section 7 of docs/spec/feature-spec.md.

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId firstPattern{1};

Command noteAt(int step, int pitch = 60)
{
    return setSlot(firstPattern, {0, step}, Note{.pitch = Pitch{pitch}});
}

void apply(Editor& editor, const Command& command)
{
    REQUIRE(editor.apply(command).ok());
}

} // namespace

TEST_CASE("the last 100 changes can be undone, and no more")
{
    Editor editor;
    std::vector<Song> songs{editor.song()};
    for (int change = 0; change < 105; ++change) {
        apply(editor, setTempo(Tempo{121 + change}));
        songs.push_back(editor.song());
    }
    for (int back = 104; back >= 5; --back) {
        REQUIRE(editor.canUndo());
        REQUIRE(editor.undo().has_value());
        CHECK(editor.song() == songs[back]);
    }
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.undo().has_value());
    CHECK(editor.song() == songs[5]);
    for (int forward = 6; forward <= 105; ++forward) {
        REQUIRE(editor.redo().has_value());
        CHECK(editor.song() == songs[forward]);
    }
    CHECK_FALSE(editor.canRedo());
}

TEST_CASE("undo covers the song's tempo, shuffle, volumes, name and instruments")
{
    Editor editor;
    const Song before = editor.song();
    const std::vector<Command> changes{setTempo(Tempo{90}), setShuffle(Shuffle{40}), setTrackVolume(3, Volume{10}),
        renameSong("Other"), addInstrument({.name = "Second", .controls = {}}),
        setInstrumentControl(InstrumentNumber{1}, "volume", 12)};
    for (const Command& change : changes) {
        apply(editor, change);
        const Song after = editor.song();
        CHECK(after != before);
        REQUIRE(editor.undo().has_value());
        CHECK(editor.song() == before);
        REQUIRE(editor.redo().has_value());
        CHECK(editor.song() == after);
        editor.undo();
    }
}

TEST_CASE("undo and redo name the pattern that changed, so the grid can show it")
{
    Song song = makeNewSong();
    Pattern second;
    second.id = PatternId{2};
    song.patterns.push_back(second);
    song.nextPatternId = PatternId{3};
    Editor editor(song);
    apply(editor, setSlot(PatternId{2}, {0, 0}, Note{}));
    apply(editor, setTempo(Tempo{90}));
    CHECK_FALSE(editor.undo()->pattern.has_value());
    const auto step = editor.undo();
    CHECK(step->pattern == PatternId{2});
    CHECK_FALSE(step->label.empty());
    CHECK(editor.redo()->pattern == PatternId{2});
}

TEST_CASE("a whole drag or knob turn is one change")
{
    Editor editor;
    apply(editor, noteAt(0));
    const Song before = editor.song();
    editor.beginGroup();
    for (int velocity = 126; velocity > 60; --velocity)
        apply(editor, setVelocity(firstPattern, SlotRect::single({0, 0}), Velocity{velocity}));
    editor.endGroup();
    const Song after = editor.song();
    apply(editor, noteAt(9));
    editor.undo();
    CHECK(editor.song() == after);
    editor.undo();
    CHECK(editor.song() == before);
    editor.redo();
    CHECK(editor.song() == after);
}

TEST_CASE("undo in the middle of a drag takes back the whole drag so far")
{
    Editor editor;
    const Song before = editor.song();
    editor.beginGroup();
    apply(editor, setTempo(Tempo{130}));
    apply(editor, setTempo(Tempo{140}));
    CHECK(editor.canUndo());
    editor.undo();
    CHECK(editor.song() == before);
    CHECK_FALSE(editor.canUndo());
    editor.redo();
    CHECK(editor.song().tempo == Tempo{140});
}

TEST_CASE("a new change clears the redo list, but a refused or empty one does not")
{
    Editor editor;
    apply(editor, noteAt(0));
    apply(editor, noteAt(1));
    editor.undo();
    CHECK_FALSE(editor.apply(transposeSlots(firstPattern, SlotRect::wholePattern(), 99)).ok());
    apply(editor, noteAt(0)); // Already there.
    apply(editor, clearSlots(firstPattern, SlotRect::single({5, 5})));
    CHECK(editor.canRedo());
    apply(editor, noteAt(2));
    CHECK_FALSE(editor.canRedo());
    CHECK_FALSE(editor.redo().has_value());
}

TEST_CASE("a change that alters nothing leaves nothing to undo")
{
    Editor editor;
    int changes = 0;
    editor.onChange = [&] { ++changes; };
    apply(editor, clearSlots(firstPattern, SlotRect::wholePattern()));
    apply(editor, setTempo(Tempo{120}));
    apply(editor, transposeSlots(firstPattern, SlotRect::wholePattern(), 5));
    CHECK_FALSE(editor.canUndo());
    CHECK(changes == 0);
}

TEST_CASE("saving keeps the undo list, and going back to what was saved counts as saved")
{
    Editor editor;
    apply(editor, noteAt(0));
    CHECK(editor.hasUnsavedChanges());
    editor.markSaved();
    CHECK_FALSE(editor.hasUnsavedChanges());
    CHECK(editor.canUndo());
    editor.undo();
    CHECK(editor.hasUnsavedChanges());
    editor.redo();
    CHECK_FALSE(editor.hasUnsavedChanges());
}

TEST_CASE("opening another song clears both the undo and the redo list")
{
    Editor editor;
    apply(editor, noteAt(0));
    apply(editor, noteAt(1));
    editor.undo();
    REQUIRE(editor.canUndo());
    REQUIRE(editor.canRedo());

    REQUIRE(editor.open(makeNewSong()).ok());
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.canRedo());
    CHECK_FALSE(editor.undo().has_value());
    CHECK_FALSE(editor.redo().has_value());
    CHECK(editor.song() == makeNewSong());
    CHECK_FALSE(editor.hasUnsavedChanges());
}

TEST_CASE("each change, undo and redo tells the sound engine once, and old snapshots never change")
{
    Editor editor;
    int changes = 0;
    std::shared_ptr<const Song> sent;
    editor.onChange = [&] {
        ++changes;
        sent = editor.snapshot();
    };
    const auto before = editor.snapshot();
    const Song copy = *before;
    apply(editor, noteAt(3));
    CHECK(changes == 1);
    CHECK(*sent == editor.song());
    editor.undo();
    CHECK(changes == 2);
    CHECK(*sent == copy);
    editor.redo();
    CHECK(changes == 3);
    CHECK(*sent == editor.song());
    CHECK(*before == copy);
}

TEST_CASE("dragging a position past an equal one is a step of its own, although the song looks the same")
{
    Song song = makeNewSong();
    song.order = {firstPattern, firstPattern};
    Editor editor(song);
    const Identity dragged = editor.song().order[0].identity;
    editor.beginGroup();
    apply(editor, {"Move", std::nullopt, [](Song& changed) -> Status {
                       std::swap(changed.order[0], changed.order[1]);
                       return Done{};
                   }});
    CHECK(editor.canUndo());
    editor.endGroup();
    REQUIRE(editor.song().order[1].identity == dragged);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().order[0].identity == dragged);
    REQUIRE(editor.redo().has_value());
    CHECK(editor.song().order[1].identity == dragged);
}
