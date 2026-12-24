#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <limits>

using namespace iconsequence;

namespace {

constexpr PatternId firstPattern{1};

} // namespace

TEST_CASE("undo and redo bring a note back and forth")
{
    Editor editor;
    const SlotPosition position{.track = 3, .step = 7};
    REQUIRE(editor.apply(setSlot(firstPattern, position, Note{.pitch = Pitch{72}})).ok());
    CHECK(editor.song().findPattern(firstPattern)->at(position) == Slot{Note{.pitch = Pitch{72}}});

    const auto undone = editor.undo();
    REQUIRE(undone.has_value());
    CHECK(undone->pattern == firstPattern);
    CHECK(editor.song().findPattern(firstPattern)->at(position) == Slot{Empty{}});

    REQUIRE(editor.redo().has_value());
    CHECK(editor.song().findPattern(firstPattern)->at(position) == Slot{Note{.pitch = Pitch{72}}});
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

TEST_CASE("a refused change leaves the song and the history alone")
{
    Editor editor;
    const Status status = editor.apply(setSlot(firstPattern, {.track = 8, .step = 0}, Note{}));
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK(editor.song() == makeNewSong());
    CHECK_FALSE(editor.canUndo());
}

TEST_CASE("only the last 100 changes can be undone")
{
    Editor editor;
    for (int i = 0; i < 130; ++i)
        REQUIRE(editor.apply(setTempo(Tempo{40 + i})).ok());
    int undone = 0;
    while (editor.undo())
        ++undone;
    CHECK(undone == 100);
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
