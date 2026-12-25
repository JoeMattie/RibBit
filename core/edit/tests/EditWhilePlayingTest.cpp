// What an edit of the song does to the notes of the pattern that is playing.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
constexpr Pitch lowNote{48};
constexpr Pitch highNote{72};
using Pitches = std::vector<int>;

/// 00 is empty, and 01 has a low note on step 1 and a high one on step 8. Both are in the song.
Editor emptyThenNotes()
{
    Editor editor{songOf({.id = patternWithNumber(0)})};
    REQUIRE(editor.apply(addPatternAfter({0, 0})).ok());
    REQUIRE(editor.apply(setSlot(1, {0, 0}, Note{.pitch = lowNote})).ok());
    REQUIRE(editor.apply(setSlot(1, {0, 7}, Note{.pitch = highNote})).ok());
    REQUIRE(firstRow(editor.song()) == std::vector{patternWithNumber(0), patternWithNumber(1)});
    return editor;
}

/// The pitches that start during this many steps.
Pitches hear(Sequencer& sequencer, const Editor& editor, int steps)
{
    std::vector<NoteEvent> events;
    sequencer.render(editor.song(), steps * stepFrames, events);
    Pitches heard;
    for (const NoteEvent& event : events)
        if (const auto* start = std::get_if<NoteStart>(&event.action))
            heard.push_back(start->note.pitch.value());
    return heard;
}

/// A column plays that has a pattern only in its first row, and that pattern has no notes. Steps 1 to 4 are over.
struct EmptyRowPlays {
    EmptyRowPlays()
    {
        sequencer.play({0, 0});
        hearSteps(4);
    }

    void write(int step, const Slot& slot)
    {
        REQUIRE(editor.apply(setSlot(0, {emptyRow.row * tracksInPattern, step}, slot)).ok());
    }

    void change(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    Pitches hearSteps(int steps) { return hear(sequencer, editor, steps); }

    /// Plays until the column starts again, and says how many steps it had.
    int stepsInPass()
    {
        int last = 0;
        do {
            last = sequencer.position().step;
            hearSteps(1);
        } while (sequencer.position().step > last);
        return last + 1;
    }

    static constexpr OrderSlot emptyRow{0, 2};
    Editor editor{songOf({.id = patternWithNumber(0)})};
    Sequencer sequencer{48000};
};

} // namespace

TEST_CASE("a clone that plays ends its pass after Undo, and playback goes on in the order as it is then")
{
    for (const int undoAt : {1000, 6999, 7001, 31999}) {
        CAPTURE(undoAt);
        // 00 is empty, and 01 has one note, on step 8.
        Song song = songOf({.id = patternWithNumber(0)});
        song.patterns.push_back({.id = patternWithNumber(1)});
        song.patterns.at(1).at({0, 7}) = Note{};
        song.order = inFirstRow({patternWithNumber(0), patternWithNumber(1)});
        Editor editor{song};
        REQUIRE(editor.apply(removeFromOrder(0)).ok());
        REQUIRE(editor.apply(copyPattern({0, 0})).ok());
        REQUIRE(firstRow(editor.song()) == std::vector{patternWithNumber(1), patternWithNumber(0)});

        Sequencer sequencer(8000); // A step is 1000 samples long.
        sequencer.play({1, 0});
        std::vector<int> starts;
        const auto play = [&](int from, int to) {
            std::vector<NoteEvent> events;
            sequencer.render(editor.song(), to - from, events);
            for (const NoteEvent& event : events)
                if (std::holds_alternative<NoteStart>(event.action))
                    starts.push_back(from + event.frame);
        };
        play(0, undoAt);
        REQUIRE(editor.undo());
        REQUIRE(firstRow(editor.song()) == std::vector{patternWithNumber(1)});
        play(undoAt, 72000);
        CHECK(starts == std::vector{7000, 39000, 71000});
        CHECK(sequencer.position() == PlayPosition{0, 7});
    }
}

TEST_CASE("undoing a clone does not take the notes out of the clone that plays")
{
    Editor editor = emptyThenNotes();
    REQUIRE(editor.apply(removeFromOrder(0)).ok());
    REQUIRE(editor.apply(copyPattern({0, 0})).ok());
    REQUIRE(firstRow(editor.song()).at(1) == patternWithNumber(0)); // The clone took the number of the empty one.

    Sequencer sequencer(48000);
    sequencer.play({1, 0});
    CHECK(hear(sequencer, editor, 4) == Pitches{lowNote.value()});
    REQUIRE(editor.undo());
    CHECK(hear(sequencer, editor, stepCount - 4) == Pitches{highNote.value()});
    CHECK(hear(sequencer, editor, 1) == Pitches{lowNote.value()}); // Then 01, the only position that is left.
}

TEST_CASE("a clone that takes the number of the pattern that plays is not heard early")
{
    Editor editor = emptyThenNotes();
    Sequencer sequencer(48000);
    sequencer.play({0, 0});
    CHECK(hear(sequencer, editor, 4).empty());

    REQUIRE(editor.apply(setInOrder({0, 0}, patternWithNumber(1))).ok());
    REQUIRE(editor.apply(copyPattern({0, 0})).ok());
    REQUIRE(firstRow(editor.song()).at(1) == patternWithNumber(0));
    CHECK(hear(sequencer, editor, stepCount - 4).empty());
    CHECK(hear(sequencer, editor, 8) == Pitches{lowNote.value(), highNote.value()});
}

TEST_CASE("the first note in an empty row is not heard after Undo, and is heard after Redo")
{
    EmptyRowPlays session;
    session.write(10, Note{.pitch = lowNote});
    CHECK(session.hearSteps(2).empty());
    REQUIRE(session.editor.undo());
    SUBCASE("Undo")
    {
        CHECK(session.hearSteps(stepCount - 6).empty());
        CHECK(session.hearSteps(stepCount).empty());
    }
    SUBCASE("Redo a moment later")
    {
        CHECK(session.hearSteps(2).empty());
        REQUIRE(session.editor.redo());
        CHECK(session.hearSteps(stepCount - 8) == Pitches{lowNote.value()});
    }
    SUBCASE("Redo at once")
    {
        REQUIRE(session.editor.redo());
        CHECK(session.hearSteps(stepCount - 6) == Pitches{lowNote.value()});
    }
}

TEST_CASE("a new note after Undo of the first one is heard in the same pass")
{
    EmptyRowPlays session;
    session.write(10, Note{.pitch = lowNote});
    session.hearSteps(2);
    REQUIRE(session.editor.undo());
    SUBCASE("written a moment later") { CHECK(session.hearSteps(1).empty()); }
    SUBCASE("written at once") {}
    session.write(12, Note{.pitch = highNote});
    CHECK(session.hearSteps(10) == Pitches{highNote.value()});
}

TEST_CASE("the column goes on to its full length after Undo of the first break in an empty row")
{
    EmptyRowPlays session;
    session.write(10, PatternBreak{});
    session.hearSteps(2);
    REQUIRE(session.editor.undo());
    SUBCASE("Undo") { CHECK(session.stepsInPass() == stepCount); }
    SUBCASE("Redo")
    {
        session.hearSteps(2);
        REQUIRE(session.editor.redo());
        CHECK(session.stepsInPass() == 10);
    }
}

TEST_CASE("NEW on an empty slot counts at once in both directions, with what was written there")
{
    EmptyRowPlays session;
    session.change(addPatternIn(session.emptyRow));
    session.write(10, Note{.pitch = lowNote});
    session.hearSteps(1);
    REQUIRE(session.editor.undo());
    SUBCASE("a moment between the steps back") { session.hearSteps(1); }
    SUBCASE("both steps back at once") {}
    REQUIRE(session.editor.undo());
    REQUIRE_FALSE(session.editor.song().order.at(0).at(session.emptyRow.row).has_value());
    SUBCASE("then a note")
    {
        SUBCASE("a moment later") { CHECK(session.hearSteps(1).empty()); }
        SUBCASE("at once") {}
        session.write(12, Note{.pitch = highNote});
        CHECK(session.hearSteps(10) == Pitches{highNote.value()});
    }
    SUBCASE("then a break")
    {
        session.write(12, PatternBreak{});
        CHECK(session.stepsInPass() == 12);
    }
    SUBCASE("then Redo of both")
    {
        CHECK(session.hearSteps(1).empty());
        REQUIRE(session.editor.redo());
        REQUIRE(session.editor.redo());
        CHECK(session.hearSteps(10) == Pitches{lowNote.value()});
    }
}

TEST_CASE("another number in a slot waits for the end of the column, also when the old number is used again")
{
    EmptyRowPlays session;
    session.change(addPatternIn(session.emptyRow));
    const auto old = session.editor.song().order.at(0).at(session.emptyRow.row);
    session.hearSteps(1);
    session.change(setInOrder(session.emptyRow, patternWithNumber(6)));
    session.write(12, Note{.pitch = highNote});
    session.change(addPatternAfter({0, 0}));
    REQUIRE(session.editor.song().order.at(1).at(0) == old);
    CHECK(session.hearSteps(stepCount - 5).empty());
    CHECK(session.hearSteps(stepCount).empty()); // The new column.
    CHECK(session.hearSteps(stepCount) == Pitches{highNote.value()});
}

TEST_CASE("Undo of the first note in an empty row leaves the note that sounds alone")
{
    EmptyRowPlays session;
    session.write(5, Note{.pitch = lowNote});
    REQUIRE(session.hearSteps(2) == Pitches{lowNote.value()});
    REQUIRE(session.editor.undo());
    std::vector<NoteEvent> events;
    session.sequencer.render(session.editor.song(), 10 * stepFrames, events);
    CHECK(events.empty());
}

TEST_CASE("a pattern that came with a note in an empty row plays on when it is taken out or moved")
{
    EmptyRowPlays session;
    session.write(10, Note{.pitch = lowNote});
    session.hearSteps(1);
    SUBCASE("DELETE") { session.change(removeFromColumn(session.emptyRow)); }
    SUBCASE("replaced by another number") { session.change(setInOrder(session.emptyRow, patternWithNumber(9))); }
    SUBCASE("the whole column deleted")
    {
        session.change(insertInOrder(1, Column::with(patternWithNumber(0))));
        session.change(removeFromOrder(0));
    }
    SUBCASE("moved to another column")
    {
        session.change(insertInOrder(1, Column::with(patternWithNumber(0))));
        session.change(movePattern(session.emptyRow, {1, 3}));
    }
    CHECK(session.hearSteps(stepCount - 5) == Pitches{lowNote.value()});
}

TEST_CASE("a pattern that stays in the song after Undo plays on, and so does a clone that Undo takes away")
{
    EmptyRowPlays session;
    session.write(10, Note{.pitch = lowNote});
    SUBCASE("Undo of a second note")
    {
        session.write(12, Note{.pitch = highNote});
        session.hearSteps(1);
        REQUIRE(session.editor.undo());
    }
    SUBCASE("Undo of a clone in a slot of the column that plays")
    {
        // The clone lands in the second column, whose slot in this row is empty.
        session.change(insertInOrder(1, Column::with(patternWithNumber(0))));
        session.change(copyPattern(session.emptyRow));
        session.sequencer.play({1, 4});
        session.hearSteps(1);
        REQUIRE(session.editor.undo());
        REQUIRE_FALSE(session.editor.song().order.at(1).at(session.emptyRow.row).has_value());
    }
    CHECK(session.hearSteps(stepCount - 5) == Pitches{lowNote.value()});
}
