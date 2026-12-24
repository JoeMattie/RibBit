// The editing rules in sections 2, 4 and 7 of docs/spec/feature-spec.md. Steps and tracks count from 0
// here and from 1 in the spec.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "tests/editing/PaperGrid.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId firstPattern{1};
constexpr PatternId secondPattern{2};

using DragCommand = Command (*)(PatternId, const SlotRect&, SlotDistance);
constexpr DragCommand copyByDragging = copySlots; // copySlots() without a distance only fills the clipboard.

/// An editor with two patterns and three instruments, of which number 3 is a drum kit.
struct Desk {
    Desk()
    {
        Song song = makeNewSong();
        song.instruments.push_back({.name = "Bass", .controls = {}});
        song.instruments.push_back({.name = "Drums", .isDrum = true, .controls = {}});
        Pattern second;
        second.id = secondPattern;
        song.patterns.push_back(second);
        song.order.push_back(secondPattern);
        song.nextPatternId = PatternId{3};
        REQUIRE(editor.open(song).ok());
    }

    void write(int track, const std::string& text)
    {
        Song song = editor.song();
        writeTrack(song.patterns[0], track, text);
        REQUIRE(editor.open(song).ok());
    }

    void apply(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    std::string read(int track, int steps = 6) const { return readTrack(editor.song().patterns[0], track, steps); }
    const Slot& slot(int track, int step) const { return editor.song().patterns[0].at({track, step}); }
    SlotBlock copy(const SlotRect& rect) const { return copySlots(editor.song().patterns[0], rect); }

    /// Applies a command that must be refused with a message, and checks that nothing changed.
    void refuses(const Command& command)
    {
        const Song before = editor.song();
        const Status status = editor.apply(command);
        REQUIRE_FALSE(status.ok());
        CHECK(status.error().kind == ErrorKind::refused);
        CHECK_FALSE(status.error().message.empty());
        CHECK(editor.song() == before);
        CHECK_FALSE(editor.canUndo());
    }

    Editor editor;
};

constexpr SlotRect steps(int track, int first, int count)
{
    return {.track = track, .step = first, .tracks = 1, .steps = count};
}

} // namespace

TEST_CASE("a note replaces whatever was in the slot, with its velocity and glide")
{
    Desk desk;
    const Note loud{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}, .velocity = Velocity{127}, .glide = true};
    const Note soft{.pitch = Pitch{61}, .instrument = InstrumentNumber{1}, .velocity = Velocity{9}, .glide = false};
    desk.apply(setSlot(firstPattern, {3, 7}, loud));
    CHECK(desk.slot(3, 7) == Slot{loud});
    desk.apply(setSlot(firstPattern, {3, 7}, soft));
    CHECK(desk.slot(3, 7) == Slot{soft});
    desk.apply(setSlot(firstPattern, {3, 7}, Hold{}));
    CHECK(desk.slot(3, 7) == Slot{Hold{}});
    desk.apply(setSlot(firstPattern, {3, 7}, PatternBreak{}));
    CHECK(desk.slot(3, 7) == Slot{PatternBreak{}});
    desk.apply(setSlot(firstPattern, {3, 7}, Empty{}));
    CHECK(desk.editor.song().patterns[0] == Pattern{.id = firstPattern});
}

TEST_CASE("the cursor wraps at both ends of its track, also after a paste")
{
    CHECK(stepCursor({4, 31}, 1) == SlotPosition{4, 0});
    CHECK(stepCursor({4, 0}, -1) == SlotPosition{4, 31});
    CHECK(stepCursor({4, 12}, 1) == SlotPosition{4, 13});
    CHECK(stepCursor({4, 30}, 3) == SlotPosition{4, 1}); // A 3-wide paste at step 31 leaves it on step 2.
    CHECK(stepCursor({4, 9}, 32) == SlotPosition{4, 9});
}

TEST_CASE("a selection can be dragged in any direction")
{
    const SlotRect wanted{.track = 2, .step = 5, .tracks = 3, .steps = 7};
    CHECK(SlotRect::spanning({2, 5}, {4, 11}) == wanted);
    CHECK(SlotRect::spanning({4, 11}, {2, 5}) == wanted);
    CHECK(SlotRect::spanning({2, 11}, {4, 5}) == wanted);
    CHECK(SlotRect::spanning({4, 5}, {2, 11}) == wanted);
    CHECK(SlotRect::spanning({6, 30}, {99, 99}) == SlotRect{.track = 6, .step = 30, .tracks = 2, .steps = 2});
    CHECK(SlotRect::wholeTrack(3) == SlotRect{.track = 3, .step = 0, .tracks = 1, .steps = 32});
    CHECK(SlotRect::wholePattern() == SlotRect{.track = 0, .step = 0, .tracks = 8, .steps = 32});
}

TEST_CASE("clear and cut empty the selection and nothing else")
{
    for (const auto& command : {clearSlots, cutSlots}) {
        Desk desk;
        desk.write(0, "C2 D2 stop break E2 F2");
        desk.write(1, "C2 D2 E2 F2 G2 A2");
        desk.apply(command(firstPattern, steps(0, 1, 3)));
        CHECK(desk.read(0) == "C2 . . . E2 F2");
        CHECK(desk.read(1) == "C2 D2 E2 F2 G2 A2");
    }
}

TEST_CASE("paste puts the whole block at the cursor, and its gaps erase by default")
{
    Desk desk;
    desk.write(0, "C2 . stop break D2~ .");
    desk.write(4, "A3 A3 A3 A3 A3 A3");
    desk.apply(pasteSlots(firstPattern, {4, 1}, desk.copy(steps(0, 0, 4))));
    CHECK(desk.read(4) == "A3 C2 . stop break A3");
}

TEST_CASE("with the gaps toggle off, only notes, stops and breaks are pasted")
{
    Desk desk;
    desk.write(0, "C2 . stop . break D2~");
    desk.write(4, "A3 A3 A3 A3 A3 A3");
    desk.apply(pasteSlots(firstPattern, {4, 0}, desk.copy(steps(0, 0, 6)), {.gaps = Gaps::keep}));
    CHECK(desk.read(4) == "C2 A3 stop A3 break D2~");
}

TEST_CASE("what is pasted past the right or bottom edge is dropped and does not wrap")
{
    Desk desk;
    desk.write(0, "C2 D2 E2");
    desk.write(1, "F2 G2 A2");
    desk.apply(pasteSlots(firstPattern, {7, 30}, desk.copy({.track = 0, .step = 0, .tracks = 2, .steps = 3})));
    CHECK(desk.slot(7, 30) == Slot{Note{.pitch = Pitch{60}}});
    CHECK(desk.slot(7, 31) == Slot{Note{.pitch = Pitch{62}}});
    CHECK(desk.read(7) == ". . . . . .");
    CHECK(desk.read(0) == "C2 D2 E2 . . .");
}

TEST_CASE("a block can be pasted into another pattern, and stays the same after the source changes")
{
    Desk desk;
    desk.write(2, "C2 stop D2");
    const SlotBlock block = desk.copy(steps(2, 0, 3));
    desk.apply(clearSlots(firstPattern, SlotRect::wholePattern()));
    desk.apply(pasteSlots(secondPattern, {5, 10}, block));
    CHECK(desk.editor.song().patterns[0] == Pattern{.id = firstPattern});
    CHECK(desk.editor.song().patterns[1].at({5, 10}) == Slot{Note{.pitch = Pitch{60}}});
    CHECK(desk.editor.song().patterns[1].at({5, 11}) == Slot{Hold{}});
}

TEST_CASE("dragging notes and a gap gives example 1 in the spec, moved and copied")
{
    Desk moved;
    moved.write(0, "C2 . D2 E2 F2");
    moved.apply(moveSlots(firstPattern, steps(0, 0, 3), {.steps = 2}));
    CHECK(moved.read(0, 5) == ". . C2 E2 D2");

    Desk copied;
    copied.write(0, "C2 . D2 E2 F2");
    copied.apply(copySlots(firstPattern, steps(0, 0, 3), {.steps = 2}));
    CHECK(copied.read(0, 5) == "C2 . C2 E2 D2");
}

TEST_CASE("dragging a stop and a break gives example 2 in the spec, and 4 steps play")
{
    Desk moved;
    moved.write(0, "C2 . stop break .");
    moved.apply(moveSlots(firstPattern, steps(0, 2, 2), {.steps = 1}));
    CHECK(moved.read(0, 5) == "C2 . . stop break");
    CHECK(playedStepCount(moved.editor.song().patterns[0]) == 4);

    Desk copied;
    copied.write(0, "C2 . stop break .");
    copied.apply(copySlots(firstPattern, steps(0, 2, 2), {.steps = 1}));
    CHECK(copied.read(0, 5) == "C2 . stop stop break");
    CHECK(playedStepCount(copied.editor.song().patterns[0]) == 4);
}

TEST_CASE("a note that is moved or copied keeps its instrument, velocity and glide")
{
    const Note note{Pitch{71}, InstrumentNumber{2}, Velocity{33}, true};
    Desk desk;
    desk.apply(setSlot(firstPattern, {1, 4}, note));
    desk.apply(copySlots(firstPattern, SlotRect::single({1, 4}), {.tracks = 3, .steps = -2}));
    CHECK(desk.slot(1, 4) == Slot{note});
    CHECK(desk.slot(4, 2) == Slot{note});
    desk.apply(moveSlots(firstPattern, SlotRect::single({1, 4}), {.tracks = -1, .steps = 9}));
    CHECK(desk.slot(1, 4) == Slot{Empty{}});
    CHECK(desk.slot(0, 13) == Slot{note});
}

TEST_CASE("three notes dragged past an edge all end up beside it, moved and copied")
{
    struct Drag {
        SlotDistance distance;
        SlotPosition firstNote;
    };
    const std::vector<Drag> drags{
        {{.steps = 25}, {1, 29}},
        {{.steps = -25}, {1, 0}},
        {{.tracks = 9}, {7, 10}},
        {{.tracks = -9}, {0, 10}},
    };
    const std::vector<Slot> notes{Note{.pitch = Pitch{60}}, Note{.pitch = Pitch{62}}, Note{.pitch = Pitch{64}}};
    for (const bool copies : {false, true})
        for (const auto& [distance, firstNote] : drags) {
            CAPTURE(copies);
            CAPTURE(firstNote.track);
            CAPTURE(firstNote.step);
            Desk desk;
            for (int i = 0; i < 3; ++i)
                desk.apply(setSlot(firstPattern, {1, 10 + i}, notes[i]));
            desk.apply((copies ? copyByDragging : moveSlots)(firstPattern, steps(1, 10, 3), distance));
            for (int i = 0; i < 3; ++i) {
                CHECK(desk.slot(firstNote.track, firstNote.step + i) == notes[i]);
                CHECK(desk.slot(1, 10 + i) == (copies ? notes[i] : Slot{Empty{}}));
            }
        }
}

TEST_CASE("a dragged block stops at all four edges, with its empty slots, and slides along them")
{
    // Two tracks by three steps. Only two opposite corners hold notes, so gaps lie on every edge.
    constexpr SlotRect block{.track = 3, .step = 10, .tracks = 2, .steps = 3};
    struct Drag {
        SlotDistance distance;
        SlotPosition topLeft;
    };
    const std::vector<Drag> drags{
        {{.steps = 99}, {3, 29}},
        {{.steps = -99}, {3, 0}},
        {{.tracks = 99}, {6, 10}},
        {{.tracks = -99}, {0, 10}},
        {{.tracks = 2, .steps = 20}, {5, 29}}, // One step past the right edge.
        {{.tracks = 4, .steps = -4}, {6, 6}},  // One track past the bottom edge.
        {{.tracks = -99, .steps = 99}, {0, 29}},
        {{.tracks = 99, .steps = -99}, {6, 0}},
    };
    const Slot upper = Note{.pitch = Pitch{50}};
    const Slot lower = Note{.pitch = Pitch{70}};
    for (const bool copies : {false, true})
        for (const auto& [distance, topLeft] : drags) {
            CAPTURE(copies);
            CAPTURE(topLeft.track);
            CAPTURE(topLeft.step);
            Desk desk;
            desk.apply(setSlot(firstPattern, {3, 12}, upper));
            desk.apply(setSlot(firstPattern, {4, 10}, lower));

            Pattern expected{.id = firstPattern};
            if (copies)
                expected = desk.editor.song().patterns[0];
            expected.at({topLeft.track, topLeft.step + 2}) = upper;
            expected.at({topLeft.track + 1, topLeft.step}) = lower;

            const SlotDistance allowed = limitToGrid(block, distance);
            CHECK(allowed == SlotDistance{topLeft.track - 3, topLeft.step - 10});
            desk.apply((copies ? copyByDragging : moveSlots)(firstPattern, block, distance));
            CHECK(desk.editor.song().patterns[0] == expected);
        }
}

TEST_CASE("a block already at an edge stays put when it is dragged further, and leaves nothing to undo")
{
    const SlotRect all = SlotRect::wholePattern();
    for (const SlotRect& block : {all, SlotRect{.track = 0, .step = 30, .tracks = 1, .steps = 2}})
        for (const bool copies : {false, true}) {
            Desk desk;
            desk.write(0, "C2 D2 E2");
            const SlotDistance distance{.tracks = -1, .steps = 1};
            desk.apply((copies ? copyByDragging : moveSlots)(firstPattern, block, distance));
            CHECK(desk.read(0, 3) == "C2 D2 E2");
            CHECK_FALSE(desk.editor.canUndo());
        }
}

TEST_CASE("a pattern break that is moved changes the length of the pattern")
{
    Desk desk;
    desk.write(6, ". . . break . .");
    CHECK(playedStepCount(desk.editor.song().patterns[0]) == 3);
    desk.apply(moveSlots(firstPattern, steps(6, 3, 1), {.tracks = -6, .steps = 9}));
    CHECK(playedStepCount(desk.editor.song().patterns[0]) == 12);
}

TEST_CASE("transpose moves every note and nothing else")
{
    Desk desk;
    desk.write(0, "C2 stop D2~ . break B2");
    desk.apply(transposeSlots(firstPattern, steps(0, 0, 6), 3));
    CHECK(desk.read(0) == "D#2 stop F2~ . break D3");
    desk.apply(transposeSlots(firstPattern, steps(0, 0, 6), -5));
    CHECK(desk.read(0) == "A#1 stop C2~ . break A2");
}

TEST_CASE("transpose reaches C-0 and C-7, and one semitone further it changes nothing at all")
{
    Desk desk;
    desk.write(0, "C#0 C2 B6");
    desk.apply(transposeSlots(firstPattern, steps(0, 0, 3), 1));
    CHECK(desk.read(0, 3) == "D0 C#2 C7");
    desk.write(0, "C#0 C2 B6");
    desk.refuses(transposeSlots(firstPattern, steps(0, 0, 3), 2));
    desk.refuses(transposeSlots(firstPattern, steps(0, 0, 3), -2));
    desk.refuses(transposeSlots(firstPattern, SlotRect::wholePattern(), 2000000000));
    CHECK(desk.read(0, 3) == "C#0 C2 B6");
}

TEST_CASE("transpose leaves drums alone unless it is asked to include them")
{
    Desk desk;
    desk.apply(setSlot(firstPattern, {0, 0}, Note{.pitch = Pitch{36}, .instrument = InstrumentNumber{3}}));
    desk.apply(setSlot(firstPattern, {0, 1}, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}}));
    desk.apply(transposeSlots(firstPattern, steps(0, 0, 2), -1)); // The drum note at C-0 must not block it.
    CHECK(desk.read(0, 2) == "C0 B1");
    CHECK_FALSE(desk.editor.apply(transposeSlots(firstPattern, steps(0, 0, 2), -1, {.includeDrums = true})).ok());
    CHECK(desk.read(0, 2) == "C0 B1");
    desk.apply(transposeSlots(firstPattern, steps(0, 0, 2), 1, {.includeDrums = true}));
    CHECK(desk.read(0, 2) == "C#0 C2");
}

TEST_CASE("rotate right gives the example in the spec, and rotate left takes it back")
{
    Desk desk;
    desk.write(0, "C2 . D2 E2 G2");
    desk.apply(rotateSlots(firstPattern, steps(0, 0, 4), 1));
    CHECK(desk.read(0, 5) == "E2 C2 . D2 G2");
    desk.apply(rotateSlots(firstPattern, steps(0, 0, 4), -1));
    CHECK(desk.read(0, 5) == "C2 . D2 E2 G2");
}

TEST_CASE("each track rotates by itself, with its stops and breaks, and comes round after a full turn")
{
    Desk desk;
    desk.write(2, "C2 stop break D2~ .");
    desk.write(3, ". . E2 . A3");
    const SlotRect rect{.track = 2, .step = 0, .tracks = 2, .steps = 5};
    const Song before = desk.editor.song();
    desk.apply(rotateSlots(firstPattern, rect, 1));
    CHECK(desk.read(2, 5) == ". C2 stop break D2~");
    CHECK(desk.read(3, 5) == "A3 . . E2 .");
    for (int press = 1; press < 5; ++press)
        desk.apply(rotateSlots(firstPattern, rect, 1));
    CHECK(desk.editor.song() == before);
}

TEST_CASE("rotating a single step does nothing and leaves nothing to undo")
{
    Desk desk;
    desk.write(0, "C2 D2");
    desk.apply(rotateSlots(firstPattern, steps(0, 0, 1), 1));
    desk.apply(rotateSlots(firstPattern, steps(0, 0, 1), -1));
    CHECK(desk.read(0, 2) == "C2 D2");
    CHECK_FALSE(desk.editor.canUndo());
}

TEST_CASE("velocity, glide and instrument change only that value, and only in notes")
{
    Desk desk;
    const Note note{.pitch = Pitch{71}, .instrument = InstrumentNumber{1}, .velocity = Velocity{80}, .glide = true};
    desk.apply(setSlot(firstPattern, {0, 0}, note));
    desk.apply(setSlot(firstPattern, {0, 1}, Hold{}));
    desk.apply(setSlot(firstPattern, {0, 2}, PatternBreak{}));
    desk.apply(setSlot(firstPattern, {0, 4}, note)); // Outside the selection.
    const SlotRect rect = steps(0, 0, 4);
    desk.apply(setVelocity(firstPattern, rect, Velocity{5}));
    CHECK(desk.slot(0, 0) == Slot{Note{Pitch{71}, InstrumentNumber{1}, Velocity{5}, true}});
    desk.apply(setGlide(firstPattern, rect, false));
    CHECK(desk.slot(0, 0) == Slot{Note{Pitch{71}, InstrumentNumber{1}, Velocity{5}, false}});
    desk.apply(setInstrumentOfNotes(firstPattern, rect, InstrumentNumber{2}));
    CHECK(desk.slot(0, 0) == Slot{Note{Pitch{71}, InstrumentNumber{2}, Velocity{5}, false}});
    CHECK(desk.slot(0, 1) == Slot{Hold{}});
    CHECK(desk.slot(0, 2) == Slot{PatternBreak{}});
    CHECK(desk.slot(0, 3) == Slot{Empty{}});
    CHECK(desk.slot(0, 4) == Slot{note});
}

TEST_CASE("an edit of a pattern that is gone, or outside the grid, is refused and changes nothing")
{
    Desk desk;
    desk.write(0, "C2 D2 E2");
    const SlotBlock block = desk.copy(steps(0, 0, 2));
    const auto everyEdit = [&](PatternId id, SlotPosition position, const SlotRect& rect) -> std::vector<Command> {
        return {setSlot(id, position, Note{}), clearSlots(id, rect), cutSlots(id, rect), pasteSlots(id, position, block),
            moveSlots(id, rect, {.steps = 1}), copySlots(id, rect, {.steps = 1}), transposeSlots(id, rect, 1), rotateSlots(id, rect, 1),
            setVelocity(id, rect, Velocity{3}), setGlide(id, rect, true), setInstrumentOfNotes(id, rect, InstrumentNumber{2})};
    };
    for (const Command& command : everyEdit(PatternId{77}, {0, 0}, steps(0, 0, 2)))
        desk.refuses(command);
    for (const SlotPosition position : {SlotPosition{-1, 0}, SlotPosition{8, 0}, SlotPosition{0, -1}, SlotPosition{0, 32}})
        for (const Command& command : everyEdit(firstPattern, position, {.track = position.track, .step = position.step}))
            desk.refuses(command);
    for (const SlotRect& rect : {steps(0, 31, 2), steps(0, 0, 0), steps(0, 0, -3), steps(0, 0, 2147483647),
             SlotRect{.track = 7, .step = 0, .tracks = 2, .steps = 1}})
        for (const Command& command : everyEdit(PatternId{firstPattern}, {-1, -1}, rect))
            desk.refuses(command);
    desk.refuses(pasteSlots(firstPattern, {0, 0}, SlotBlock{}));
    desk.refuses(pasteSlots(firstPattern, {0, 0}, SlotBlock{.tracks = 2, .steps = 2, .slots = {Slot{}}}));
    desk.refuses(setInstrumentOfNotes(firstPattern, steps(0, 0, 2), InstrumentNumber{9}));
}
