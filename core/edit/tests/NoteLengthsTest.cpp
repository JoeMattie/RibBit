// How long notes last after every kind of edit. The drawings are explained in PatternText.h: letters are
// notes and - is a hold mark.

#include "core/edit/NoteLengths.h"

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/tests/PatternText.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <climits>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr PatternId shown{1};
using Rows = std::vector<std::string>;

Editor showing(const Rows& rows)
{
    Song song = makeNewSong();
    song.instruments.resize(3);
    song.patterns.at(0) = drawn(shown, rows);
    return Editor{song};
}

/// The rows after an edit, as wide as they were drawn.
Rows after(const Rows& rows, const Command& command)
{
    Editor editor = showing(rows);
    REQUIRE(editor.apply(command).ok());
    const int steps = static_cast<int>(rows.front().size());
    return textOf(editor.song().patterns.at(0), {.tracks = static_cast<int>(rows.size()), .steps = steps});
}

std::string after(const std::string& row, const Command& command)
{
    return after(Rows{row}, command).front();
}

std::string refusal(const std::string& row, const Command& command)
{
    const Editor editor = showing({row});
    const Status status = editor.check(command);
    return status ? "" : status.error().message;
}

SlotRect steps(int first, int last, int track = 0)
{
    return {.track = track, .step = first, .tracks = 1, .steps = last - first + 1};
}

} // namespace

TEST_CASE("typing a note")
{
    const auto type = [](int step) { return setSlot(shown, {0, step}, noteFor('x')); };
    CHECK(after("a---.", type(2)) == "a-x..");  // On a tail: the old note ends there, and the rest goes.
    CHECK(after("a---.", type(0)) == "x---.");  // On a note: it is only changed, so its length stays.
    CHECK(after(".--.a", type(0)) == "x...a");  // Just before leftover marks: it does not take them.
    CHECK(after("--.--", type(1)) == "-x.--");  // On a run from step 1, and marks elsewhere do not matter.
    CHECK(after("--..", type(0)) == "x...");
}

TEST_CASE("clearing, a pattern break and an erasing gap end a tail")
{
    const Slot pause = Empty{};
    CHECK(after("a---b--", clearSlots(shown, steps(0, 0))) == "....b--");
    CHECK(after("a---b--", clearSlots(shown, steps(2, 2))) == "a-..b--");
    CHECK(after("a---b--", clearSlots(shown, steps(4, 4))) == "a---...");
    CHECK(after("a---b--", cutSlots(shown, steps(0, 1))) == "....b--");
    CHECK(after("a---b--", setSlot(shown, {0, 1}, PatternBreak{})) == "a|..b--");
    CHECK(after("a---b--", setSlot(shown, {0, 0}, PatternBreak{})) == "|...b--");
    CHECK(after("a---b--", pasteSlots(shown, {0, 2}, {1, 1, {pause}}, {.gaps = Gaps::erase})) == "a-..b--");
    CHECK(after("a---b--", pasteSlots(shown, {0, 2}, {1, 1, {pause}}, {.gaps = Gaps::keep})) == "a---b--");
    CHECK(after("--.--a", clearSlots(shown, steps(0, 0))) == "...--a"); // The end of a run from step 1 is lost too.
    CHECK(after(".---", clearSlots(shown, steps(1, 1))) == "..--");     // These followed nothing, and still do.
}

TEST_CASE("a break on another track leaves marks alone")
{
    CHECK(after(Rows{"a---", "...."}, setSlot(shown, {1, 2}, PatternBreak{})) == Rows{"a---", "..|."});
}

TEST_CASE("a note without its tail")
{
    CHECK(after("a---....", moveSlots(shown, steps(0, 0), {0, 5})) == ".---.a..");
    CHECK(after("a---....", copySlots(shown, steps(0, 0), {0, 5})) == "a---.a..");
    // Onto its own old tail: the marks it passed stay behind, and those after it go.
    CHECK(after("a---....", moveSlots(shown, steps(0, 0), {0, 2})) == ".-a.....");
    CHECK(after("a---....", copySlots(shown, steps(0, 0), {0, 2})) == "a-a.....");
    // Just before leftover marks: it does not take them.
    CHECK(after("a....--.", moveSlots(shown, steps(0, 0), {0, 4})) == "....a...");
    // Onto another note: that is a new note, so the old tail goes.
    CHECK(after("a..b--..", moveSlots(shown, steps(0, 0), {0, 3})) == "...a....");
}

TEST_CASE("a note with some of its marks is as long wherever it lands")
{
    CHECK(after("a---......", copySlots(shown, steps(0, 2), {0, 5})) == "a---.a--..");
    CHECK(after("a---......", moveSlots(shown, steps(0, 2), {0, 5})) == "...-.a--..");
    CHECK(after("a---..b---", copySlots(shown, steps(0, 1), {0, 6})) == "a---..a-..");
    CHECK(after("a---", moveSlots(shown, steps(0, 1), {0, 1})) == ".a-.");
}

TEST_CASE("moving a mark out of a tail cuts the tail there")
{
    CHECK(after("a----...", moveSlots(shown, steps(2, 2), {0, 4})) == "a-....-.");
    CHECK(after("a----...", copySlots(shown, steps(2, 2), {0, 4})) == "a----.-.");
    CHECK(after("a--..", moveSlots(shown, steps(2, 2), {0, 1})) == "a-.-."); // It lands behind a gap.
}

TEST_CASE("marks that a moved note leaves behind go when another note would get them")
{
    // Both tracks are selected on step 1 and move down by one.
    CHECK(after(Rows{"a--.", "c--.", "...."}, moveSlots(shown, {.tracks = 2, .steps = 1}, {1, 0}))
        == Rows{".--.", "a...", "c..."});
}

TEST_CASE("a drag that ends where it began changes nothing")
{
    CHECK(after("a---", moveSlots(shown, steps(0, 0), {0, 0})) == "a---");
    CHECK(after("a---", copySlots(shown, steps(0, 0), {0, 0})) == "a---");
    CHECK(after("a---", moveSlots(shown, steps(0, 0), {-3, -3})) == "a---"); // The edge holds it there.
}

TEST_CASE("changing notes keeps their length, and leaves marks alone")
{
    Editor editor = showing({"a--c-"});
    const SlotRect all = steps(0, 4);
    REQUIRE(editor.apply(transposeSlots(shown, all, 2)).ok());
    REQUIRE(editor.apply(setVelocity(shown, all, Velocity{9})).ok());
    REQUIRE(editor.apply(setInstrumentOfNotes(shown, all, InstrumentNumber{2})).ok());
    REQUIRE(editor.apply(setGlide(shown, all, true)).ok());
    const Pattern& pattern = editor.song().patterns.at(0);
    const Note expected{.instrument = InstrumentNumber{2}, .velocity = Velocity{9}, .glide = true};
    CHECK(std::get<Note>(pattern.at({0, 0})).velocity == expected.velocity);
    CHECK(std::get<Note>(pattern.at({0, 3})).instrument == expected.instrument);
    for (const int step : {1, 2, 4})
        CHECK(pattern.at({0, step}) == Slot{Hold{}});
}

TEST_CASE("rotating only shifts, so enough presses bring everything back")
{
    const std::string row = "a--.b--|--c-";
    const SlotRect all = steps(0, 11);
    CHECK(after("a--.b", rotateSlots(shown, steps(0, 4), 1)) == "ba--.");
    CHECK(after("a--.b", rotateSlots(shown, steps(0, 4), -1)) == "--.ba");
    Editor editor = showing({row});
    for (int press = 0; press < 12; ++press)
        REQUIRE(editor.apply(rotateSlots(shown, all, 1)).ok());
    CHECK(textOf(editor.song().patterns.at(0), all) == Rows{row});
}

TEST_CASE("an edit never changes marks in another pattern")
{
    Editor editor = showing({std::string(31, '.') + "a"});
    REQUIRE(editor.apply(addPattern(1)).ok());
    const PatternId next = editor.song().order.at(1);
    REQUIRE(editor.apply(setSlot(next, {0, 0}, Hold{})).ok());
    REQUIRE(editor.apply(setSlot(next, {0, 1}, Hold{})).ok());
    REQUIRE(editor.apply(clearSlots(shown, SlotRect::wholePattern())).ok());
    CHECK(textOf(*editor.song().findPattern(next), steps(0, 2)) == Rows{"--."});
}

TEST_CASE("setting the length of a note")
{
    const auto lasting = [](int count) { return setNoteLength(shown, {0, 1}, count); };
    CHECK(after(".a.......", lasting(4)) == ".a---....");
    CHECK(after(".a---....", lasting(2)) == ".a-......");
    CHECK(after(".a---....", lasting(1)) == ".a.......");
    CHECK(after(".a---....", lasting(-5)) == ".a.......");
    CHECK(after(".a---....", lasting(4)) == ".a---....");
    CHECK(after(".a...b--.", lasting(20)) == ".a---b--."); // A note stops it.
    CHECK(after(".a...|...", lasting(20)) == ".a---|...");
    CHECK(after(Rows{".a.....", "....|.."}, lasting(20)) == Rows{".a--...", "....|.."}); // So does the end of the pattern.
    CHECK(after(".a..--...", lasting(4)) == ".a---...."); // Leftover marks become part of it, or go.
    CHECK(after(".a.---...", lasting(2)) == ".a-......");
    CHECK(after(".a.---...", lasting(1)) == ".a.---..."); // They are not next to the note.

    Editor editor = showing({".a"});
    REQUIRE(editor.apply(lasting(INT_MAX)).ok());
    CHECK(textOf(editor.song().patterns.at(0), SlotRect::wholeTrack(0)) == Rows{".a" + std::string(30, '-')});

    const std::string noNote = "There is no note here to make longer or shorter.";
    CHECK(refusal("...", lasting(2)) == noNote);
    CHECK(refusal("a--", lasting(2)) == noNote);
    CHECK(refusal("a--", setNoteLength(shown, {0, 32}, 2)) == "That is outside the grid.");
}

TEST_CASE("how long a note can last")
{
    const Pattern pattern = drawn(shown, {"a--.b..", ".c.....", ".....|.", "......d"});
    CHECK(longestNoteLength(pattern, {0, 0}) == 4);
    CHECK(longestNoteLength(pattern, {0, 4}) == 1);
    CHECK(longestNoteLength(pattern, {1, 1}) == 4);
    CHECK(longestNoteLength(pattern, {3, 6}) == 26); // Behind the break there is only the edge.
}

TEST_CASE("which note a mark belongs to")
{
    const Pattern pattern = drawn(shown, {"-a--.-|-b-"});
    const auto noteAt = [&](int step) {
        const auto note = noteOfMark(pattern, {0, step});
        return note ? note->step : -1;
    };
    std::vector<int> notes;
    for (int step = 0; step < 10; ++step)
        notes.push_back(noteAt(step));
    CHECK(notes == std::vector{-1, -1, 1, 1, -1, -1, -1, -1, -1, 8});
    CHECK_FALSE(noteOfMark(pattern, {0, -1}));
    CHECK_FALSE(noteOfMark(pattern, {0, 32}));
}

TEST_CASE("the Hold button")
{
    const auto hold = [](int step) { return addHold(shown, {0, step}); };
    CHECK(after("a....", hold(0)) == "a-...");
    CHECK(after("a--..", hold(0)) == "a---.");
    CHECK(after("a--..", hold(1)) == "a---.");
    CHECK(after("a--..", hold(3)) == "a---.");  // On the empty slot after the tail.
    CHECK(after("a--..", hold(4)) == "a--.-");
    CHECK(after(".....", hold(0)) == "-....");  // For a note that goes on from the pattern before.
    CHECK(after(".--..", hold(1)) == ".---.");  // On marks without a note.
    CHECK(after("a.--.", hold(0)) == "a-...");  // One step longer, and not three.
    CHECK(after("a.--.", hold(1)) == "a-...");

    CHECK(refusal("a--b", hold(1)) == "The next note is in the way.");
    CHECK(refusal("a|", hold(1)) == "A pattern break cannot be made longer.");
    const std::string noRoom = "The pattern ends here. To hold the note longer, put a hold on step 1 of the next pattern.";
    CHECK(refusal("a-|", hold(0)) == noRoom);
    CHECK(refusal(std::string(31, '.') + "a", hold(31)) == noRoom);
    CHECK(refusal("a", hold(-1)) == "That is outside the grid.");
    CHECK(refusal("a", hold(32)) == "That is outside the grid.");
    CHECK(placeForHold(drawn(shown, {"a--."}), {0, 0}).value() == SlotPosition{0, 3});
}

TEST_CASE("copying a note with its tail into an empty slot")
{
    const auto copyTo = [](SlotPosition slot) { return copyNoteWithTail(shown, {0, 2}, slot); };
    CHECK(after("..b--.....", copyTo({0, 6})) == "..b--.b--.");
    CHECK(after("..b--.....", copyTo({0, 5})) == "..b--b--..");
    CHECK(after("..b.......", copyTo({0, 6})) == "..b...b...");
    CHECK(after("..b--.....", copyTo({0, 0})) == "b-b--....."); // A note cuts the tail off, also the copied one itself.
    CHECK(after("..b--..c..", copyTo({0, 6})) == "..b--.bc..");
    CHECK(after("..b--...|.", copyTo({0, 6})) == "..b--.b-|.");
    CHECK(after(Rows{"..b--..", "......."}, copyTo({1, 4})) == Rows{"..b--..", "....b--"});
    CHECK(after(Rows{"..b--..", "......|"}, copyTo({1, 4})) == Rows{"..b--..", "....b-|"});
    CHECK(after("..b--..----", copyTo({0, 6})) == "..b--.b--.."); // Leftover marks do not make it longer.
    CHECK(after("..b--..-..-", copyTo({0, 6})) == "..b--.b--.-");

    Editor editor = showing({"..b--"});
    REQUIRE(editor.apply(copyTo({7, 30})).ok());
    CHECK(textOf(editor.song().patterns.at(0), {.track = 7, .step = 28, .steps = 4}) == Rows{"..b-"});
    CHECK(editor.undo()->label == "Copy");
    CHECK_FALSE(editor.canUndo()); // One step for the note and its tail.

    CHECK(refusal("..b--.c", copyTo({0, 6})) == "Only an empty slot can take the copy.");
    CHECK(refusal("..b--.|", copyTo({0, 6})) == "Only an empty slot can take the copy.");
    CHECK(refusal("..b--..", copyTo({0, 3})) == "Only an empty slot can take the copy.");
    CHECK(refusal("..-....", copyTo({0, 6})) == "There is no note here to copy.");
    CHECK(refusal("..b--..", copyTo({0, 32})) == "That is outside the grid.");
}

TEST_CASE("the pitch of one note can be changed by itself, and the note keeps its tail")
{
    Editor editor = showing({"a--c--"});
    REQUIRE(editor.apply(transposeSlots(shown, SlotRect::single({0, 0}), -7, {.includeDrums = true})).ok());
    const Pattern& pattern = editor.song().patterns.at(0);
    CHECK(std::get<Note>(pattern.at({0, 0})).pitch == Pitch{noteFor('a').pitch.value() - 7});
    CHECK(textOf(pattern, steps(1, 5)) == Rows{"--c--"});
}
