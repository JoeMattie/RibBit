#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <limits>
#include <utility>

using namespace iconsequence;

namespace {

const Slot& slotAt(const Editor& editor, SlotPosition position)
{
    return slotAt(editor.song(), editor.song().order.at(0), position);
}

} // namespace

TEST_CASE("undo and redo bring a note back and forth")
{
    Editor editor;
    const SlotPosition position{.track = 3, .step = 7};
    REQUIRE(editor.apply(setSlot(0, position, Note{.pitch = Pitch{72}})).ok());
    CHECK(slotAt(editor, position) == Slot{Note{.pitch = Pitch{72}}});

    const auto undone = editor.undo();
    REQUIRE(undone.has_value());
    CHECK(undone->place == 0);
    CHECK(slotAt(editor, position) == Slot{Empty{}});

    REQUIRE(editor.redo().has_value());
    CHECK(slotAt(editor, position) == Slot{Note{.pitch = Pitch{72}}});
}

TEST_CASE("one turn of a knob is one undo step")
{
    Editor editor;
    editor.beginGroup();
    for (int bpm = 121; bpm <= 140; ++bpm)
        REQUIRE(editor.apply(setTempo(Tempo{bpm})).ok());
    editor.endGroup();
    CHECK(editor.song().tempo == Tempo{140});
    editor.undo();
    CHECK(editor.song().tempo == Tempo{120});
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("a group that is taken back leaves the song, Undo and Redo as they were, and goes on")
{
    Editor editor;
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{100})).ok());
    editor.undo();
    const auto undoStep = editor.undoStepNumber();
    int changes = 0;
    editor.onChange = [&changes] { ++changes; };

    editor.beginGroup();
    editor.takeBackGroup();
    CHECK(changes == 0);
    for (const int bpm : {91, 92})
        REQUIRE(editor.apply(setTempo(Tempo{bpm})).ok());
    editor.takeBackGroup();
    CHECK(changes == 3);
    CHECK(editor.song().tempo == Tempo{90});
    CHECK(editor.undoStepNumber() == undoStep);
    CHECK(editor.canRedo());

    for (const int bpm : {93, 94})
        REQUIRE(editor.apply(setTempo(Tempo{bpm})).ok());
    editor.endGroup();
    editor.undo();
    CHECK(editor.song().tempo == Tempo{90});
    CHECK(editor.undoStepNumber() == undoStep);
}

TEST_CASE("a refused change leaves the song and the history alone")
{
    Editor editor;
    const Status status = editor.apply(setSlot(0, {.track = trackCount, .step = 0}, Note{}));
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK(editor.song() == makeNewSong());
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("a change that fails halfway leaves the song and the history alone")
{
    Editor editor;
    const Command halfway{"Halfway", 0, [](Song& song) -> Status {
                              song.name = "Half changed";
                              song.patterns.at(0).at({0, 0}) = Stop{};
                              return Error{ErrorKind::refused, "No."};
                          }};
    CHECK_FALSE(editor.apply(halfway).ok());
    const Command unsound{"Unsound", std::nullopt, [](Song& song) -> Status {
                              song.order.clear();
                              return Done{};
                          }};
    CHECK_FALSE(editor.apply(unsound).ok());
    const Command throwing{"Throwing", std::nullopt, [](Song& song) -> Status {
                               song.name = "Half changed";
                               song.patterns.at(99).id = PatternId{1};
                               return Done{};
                           }};
    CHECK_THROWS(static_cast<void>(editor.apply(throwing)));
    CHECK(editor.song() == makeNewSong());
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.hasUnsavedChanges());
}

TEST_CASE("a refused change keeps what can be redone, and a real one clears it")
{
    Editor editor;
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    editor.undo();
    CHECK_FALSE(editor.apply(setSlot(0, {.track = trackCount, .step = 0}, Note{})).ok());
    CHECK(editor.canRedo());
    REQUIRE(editor.apply(setTempo(Tempo{120})).ok());
    CHECK(editor.canRedo());
    REQUIRE(editor.apply(setTempo(Tempo{91})).ok());
    CHECK_FALSE(editor.canRedo());
}

TEST_CASE("a drag that comes back to where it began leaves nothing to undo")
{
    Editor editor;
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{120})).ok());
    editor.endGroup();
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.hasUnsavedChanges());

    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    CHECK(editor.undo()->label == "Tempo");
    CHECK(editor.song().tempo == Tempo{120});
}

TEST_CASE("a drag that comes back to where it began keeps the oldest undo step")
{
    Editor editor{makeNewSong(), {.mostUndoSteps = 1}};
    REQUIRE(editor.apply(setTempo(Tempo{130})).ok());
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{130})).ok());
    editor.endGroup();
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().tempo == Tempo{120});
}

TEST_CASE("a drag that comes back to where it began keeps what can be redone")
{
    Editor editor;
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    editor.undo();
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    CHECK_FALSE(editor.canRedo());
    REQUIRE(editor.apply(setTempo(Tempo{120})).ok());
    CHECK(editor.canRedo());
    editor.endGroup();
    REQUIRE(editor.redo().has_value());
    CHECK(editor.song().tempo == Tempo{90});
}

TEST_CASE("the undo and redo buttons are right in the middle of a drag")
{
    Editor editor;
    bool couldUndo = false;
    editor.onChange = [&] { couldUndo = editor.canUndo(); };
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    CHECK(couldUndo);
    REQUIRE(editor.apply(setTempo(Tempo{120})).ok());
    CHECK_FALSE(couldUndo);
    REQUIRE(editor.apply(setTempo(Tempo{150})).ok());
    CHECK(couldUndo);

    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().tempo == Tempo{120});
    CHECK_FALSE(editor.canUndo());
    CHECK(editor.canRedo());
}

TEST_CASE("a drag that goes on after undo is one step of its own")
{
    Editor editor;
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    editor.undo();
    for (const int bpm : {141, 142, 143})
        REQUIRE(editor.apply(setTempo(Tempo{bpm})).ok());
    editor.endGroup();
    editor.undo();
    CHECK(editor.song().tempo == Tempo{120});
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("a drag that comes back to where it began leaves a saved song saved")
{
    Editor editor;
    const SlotPosition position{.track = 0, .step = 0};
    editor.beginGroup();
    REQUIRE(editor.apply(setSlot(0, position, Stop{})).ok());
    CHECK(editor.hasUnsavedChanges());
    REQUIRE(editor.apply(setSlot(0, position, Empty{})).ok());
    SUBCASE("saved before the drag") {}
    SUBCASE("saved in the middle of the drag") { editor.markSaved(); }
    CHECK_FALSE(editor.hasUnsavedChanges());
    editor.endGroup();
    CHECK_FALSE(editor.hasUnsavedChanges());
}

TEST_CASE("with no undo steps allowed, undo is never offered")
{
    Editor editor{makeNewSong(), {.mostUndoSteps = 0}};
    REQUIRE(editor.apply(setTempo(Tempo{140})).ok());
    CHECK_FALSE(editor.canUndo());
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{150})).ok());
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.undo().has_value());
    CHECK(editor.song().tempo == Tempo{150});
}

TEST_CASE("only the last 200 changes can be undone")
{
    Editor editor;
    for (int i = 0; i < 230; ++i)
        REQUIRE(editor.apply(setTempo(Tempo{40 + i})).ok());
    int undone = 0;
    while (editor.undo())
        ++undone;
    CHECK(undone == 200);
}

TEST_CASE("undoing back to the saved song counts as saved")
{
    Editor editor;
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    editor.markSaved();
    REQUIRE(editor.apply(setTempo(Tempo{91})).ok());
    CHECK(editor.hasUnsavedChanges());
    editor.undo();
    CHECK_FALSE(editor.hasUnsavedChanges());
}

TEST_CASE("an instrument setting that is not a number is refused")
{
    Editor editor;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinite = std::numeric_limits<double>::infinity();
    CHECK_FALSE(editor.apply(setInstrumentControl(InstrumentNumber{1}, "volume", nan)).ok());
    CHECK_FALSE(editor.apply(setInstrumentControl(InstrumentNumber{1}, "volume", infinite)).ok());
    CHECK_FALSE(editor.apply(addInstrument({.name = "Bad", .isDrum = false, .controls = {{"pan", nan}}})).ok());
    CHECK_FALSE(editor.canUndo());
    CHECK(editor.apply(setInstrumentControl(InstrumentNumber{1}, "volume", 50.0)).ok());
}

TEST_CASE("moving a place past an equal one is a change with an undo step of its own")
{
    Song song = songWithFourPatterns();
    song.order = inFirstRow({PatternId{1}, PatternId{1}});
    Editor editor(song);
    const Identity first = editor.song().order[0].identity;
    const Command move{"Move", std::nullopt, [](Song& changed) -> Status {
                           std::swap(changed.order[0], changed.order[1]);
                           return Done{};
                       }};
    REQUIRE(editor.apply(move).ok());
    CHECK(editor.song().order[1].identity == first); // So the engine knows where the place that plays is now.
    CHECK_FALSE(editor.hasUnsavedChanges());         // The file would be the same.
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().order[0].identity == first);
}
