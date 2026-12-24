#include "core/edit/SlotCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/tests/PatternText.h"

#include <doctest/doctest.h>

#include <climits>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Rows = std::vector<std::string>;

constexpr PatternId shown{1};

Editor editorWith(const Rows& rows)
{
    Song song = makeNewSong();
    song.patterns.at(0) = drawn(shown, rows);
    return Editor{song};
}

const Pattern& patternIn(const Editor& editor)
{
    return *editor.song().findPattern(shown);
}

/// The top left corner of the grid, as large as the rows it is compared with.
Rows corner(const Editor& editor, int tracks, int steps)
{
    return textOf(patternIn(editor), {.track = 0, .step = 0, .tracks = tracks, .steps = steps});
}

std::string lastSteps(const Editor& editor, int track, int steps)
{
    return textOf(patternIn(editor), {.track = track, .step = stepCount - steps, .tracks = 1, .steps = steps}).at(0);
}

std::string endingWith(const std::string& steps)
{
    return std::string(stepCount - steps.size(), '.') + steps;
}

/// Checks that the change is refused and that neither the song nor the undo list moved.
void checkRefused(Editor& editor, const Command& command)
{
    const auto before = editor.snapshot();
    const bool couldUndo = editor.canUndo();
    const Status status = editor.apply(command);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().kind == ErrorKind::refused);
    CHECK_FALSE(status.error().message.empty());
    CHECK(editor.snapshot() == before);
    CHECK(editor.canUndo() == couldUndo);
}

/// Checks that the change is allowed but does nothing, so that there is nothing to undo.
void checkChangesNothing(Editor& editor, const Command& command)
{
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(command).ok());
    CHECK(editor.snapshot() == before);
    CHECK_FALSE(editor.canUndo());
}

} // namespace

TEST_CASE("typing replaces all that was in the slot")
{
    Editor editor = editorWith({"b"});
    const Note typed{.pitch = Pitch{72}};
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, typed)).ok());
    CHECK(patternIn(editor).at({0, 0}) == Slot{typed});
}

TEST_CASE("stops, breaks and empty slots can be written over a note")
{
    Editor editor = editorWith({"abc"});
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, Stop{})).ok());
    CHECK(editor.undo()->label == "Stop note");
    editor.redo();
    REQUIRE(editor.apply(setSlot(shown, {0, 1}, PatternBreak{})).ok());
    CHECK(editor.undo()->label == "Pattern break");
    editor.redo();
    REQUIRE(editor.apply(setSlot(shown, {0, 2}, Empty{})).ok());
    CHECK(editor.undo()->label == "Clear");
    editor.redo();
    CHECK(corner(editor, 1, 3) == Rows{"-|."});
}

TEST_CASE("every corner of the grid can be written, and nothing beyond it")
{
    Editor editor;
    for (const SlotPosition position : {SlotPosition{0, 0}, {0, 31}, {7, 0}, {7, 31}})
        CHECK(editor.apply(setSlot(shown, position, Stop{})).ok());
    for (const SlotPosition position : {SlotPosition{-1, 0}, {0, -1}, {8, 0}, {0, 32}})
        checkRefused(editor, setSlot(shown, position, Stop{}));
}

TEST_CASE("clear and cut empty the selection and nothing else")
{
    for (const auto& command : {clearSlots, cutSlots}) {
        Editor editor = editorWith({"abcd", "e-|f", "ghij"});
        REQUIRE(editor.apply(command(shown, {.track = 0, .step = 1, .tracks = 2, .steps = 2})).ok());
        CHECK(corner(editor, 3, 4) == Rows{"a..d", "e..f", "ghij"});
    }
}

TEST_CASE("copy keeps gaps, stops and breaks, and leaves the song alone")
{
    const Pattern pattern = drawn(shown, {"abcd", "e.-|"});
    const SlotBlock block = copySlots(pattern, {.track = 0, .step = 1, .tracks = 2, .steps = 3});
    CHECK(block.tracks == 2);
    CHECK(block.steps == 3);
    const std::vector<Slot> expected{
        slotFor('b'), slotFor('c'), slotFor('d'), slotFor('.'), slotFor('-'), slotFor('|')};
    CHECK(block.slots == expected);
}

TEST_CASE("paste")
{
    Editor editor = editorWith({"zzzz", "zzzz", "zzzz"});
    const SlotBlock block = copySlots(drawn(shown, {"a.", "-|"}), {.track = 0, .step = 0, .tracks = 2, .steps = 2});

    SUBCASE("gaps erase what is under them, unless told otherwise")
    {
        REQUIRE(editor.apply(pasteSlots(shown, {1, 1}, block)).ok());
        CHECK(corner(editor, 3, 4) == Rows{"zzzz", "za.z", "z-|z"});
    }
    SUBCASE("gaps can leave notes alone")
    {
        REQUIRE(editor.apply(pasteSlots(shown, {1, 1}, block, {.gaps = Gaps::keep})).ok());
        CHECK(corner(editor, 3, 4) == Rows{"zzzz", "zazz", "z-|z"});
    }
    SUBCASE("steps past the right edge are left out and do not wrap round")
    {
        REQUIRE(editor.apply(pasteSlots(shown, {0, 31}, block)).ok());
        CHECK(lastSteps(editor, 0, 2) == ".a");
        CHECK(lastSteps(editor, 1, 2) == ".-");
        CHECK(corner(editor, 3, 4) == Rows{"zzzz", "zzzz", "zzzz"});
    }
    SUBCASE("tracks past the bottom are left out")
    {
        REQUIRE(editor.apply(pasteSlots(shown, {7, 0}, block)).ok());
        CHECK(textOf(patternIn(editor), {.track = 7, .step = 0, .tracks = 1, .steps = 3}) == Rows{"a.."});
        CHECK(corner(editor, 3, 4) == Rows{"zzzz", "zzzz", "zzzz"});
    }
    SUBCASE("a whole pattern pasted at the last slot leaves one slot")
    {
        const Pattern full = drawn(shown, Rows(trackCount, std::string(stepCount, 'c')));
        REQUIRE(editor.apply(pasteSlots(shown, {7, 31}, copySlots(full, SlotRect::wholePattern()))).ok());
        CHECK(lastSteps(editor, 7, 2) == ".c");
        CHECK(lastSteps(editor, 6, 2) == "..");
    }
}

TEST_CASE("paste is refused outside the grid, or with nothing copied")
{
    Editor editor = editorWith({"ab"});
    const SlotBlock block = copySlots(patternIn(editor), {.track = 0, .step = 0, .tracks = 1, .steps = 2});
    for (const SlotPosition position : {SlotPosition{-1, 0}, {0, -1}, {8, 0}, {0, 32}})
        checkRefused(editor, pasteSlots(shown, position, block));
    checkRefused(editor, pasteSlots(shown, {0, 0}, SlotBlock{}));
    checkRefused(editor, pasteSlots(shown, {0, 0}, SlotBlock{.tracks = 2, .steps = 2, .slots = block.slots}));
}

TEST_CASE("a block copied from one pattern can be pasted into another")
{
    Song song = makeNewSong();
    song.patterns.at(0) = drawn(shown, {"ab"});
    song.patterns.push_back(drawn(PatternId{2}, {"zz"}));
    song.nextPatternId = PatternId{3};
    Editor editor{song};
    const SlotBlock block = copySlots(patternIn(editor), {.track = 0, .step = 0, .tracks = 1, .steps = 2});
    REQUIRE(editor.apply(pasteSlots(PatternId{2}, {0, 1}, block)).ok());
    CHECK(textOf(*editor.song().findPattern(PatternId{2}), {.track = 0, .step = 0, .tracks = 1, .steps = 3})
        == Rows{"zab"});
    CHECK(corner(editor, 1, 3) == Rows{"ab."});
    CHECK(editor.undo()->pattern == PatternId{2});
}

TEST_CASE("move")
{
    SUBCASE("notes replace what they land on, and gaps erase nothing")
    {
        Editor editor = editorWith({"a.b.", "zzzz"});
        REQUIRE(editor.apply(moveSlots(shown, {.track = 0, .step = 0, .tracks = 1, .steps = 3}, {1, 1})).ok());
        CHECK(corner(editor, 2, 4) == Rows{"....", "zazb"});
    }
    SUBCASE("a block can overlap the place it came from")
    {
        Editor editor = editorWith({"ab-|z"});
        const SlotRect block{.track = 0, .step = 0, .tracks = 1, .steps = 4};
        REQUIRE(editor.apply(moveSlots(shown, block, {0, 1})).ok());
        CHECK(corner(editor, 1, 5) == Rows{".ab-|"});
        REQUIRE(editor.apply(moveSlots(shown, {.track = 0, .step = 1, .tracks = 1, .steps = 4}, {0, -1})).ok());
        CHECK(corner(editor, 1, 5) == Rows{"ab-|."});
    }
    SUBCASE("a stop, a break and a note each replace whatever they land on")
    {
        Editor editor = editorWith({"-|a", "|a-"});
        REQUIRE(editor.apply(moveSlots(shown, {.track = 0, .step = 0, .tracks = 1, .steps = 3}, {1, 0})).ok());
        CHECK(corner(editor, 2, 3) == Rows{"...", "-|a"});
    }
    SUBCASE("notes passed on the way are unharmed")
    {
        Editor editor = editorWith({"azzz."});
        REQUIRE(editor.apply(moveSlots(shown, SlotRect::single({0, 0}), {0, 4})).ok());
        CHECK(corner(editor, 1, 5) == Rows{".zzza"});
    }
}

TEST_CASE("a moved or copied block stops at each edge and loses nothing")
{
    const SlotRect block{.track = 3, .step = 10, .tracks = 2, .steps = 3};
    const std::string gap(10, '.');
    const Rows start{"", "", "", gap + "a.b", gap + "-|c"};
    struct Edge {
        SlotDistance wanted;
        SlotPosition topLeft;
    };
    const Edge edges[] = {
        {{0, 99}, {3, 29}},
        {{0, -99}, {3, 0}},
        {{99, 0}, {6, 10}},
        {{-99, 0}, {0, 10}},
        {{99, 99}, {6, 29}},
        {{-99, -99}, {0, 0}},
        {{INT_MAX, INT_MIN}, {6, 0}},
        // It slides along an edge that it is touching.
        {{-1, 99}, {2, 29}},
    };
    for (const Edge& edge : edges) {
        for (const Command& command : {moveSlots(shown, block, edge.wanted), copySlots(shown, block, edge.wanted)}) {
            Editor editor = editorWith(start);
            REQUIRE(editor.apply(command).ok());
            const SlotRect landed{edge.topLeft.track, edge.topLeft.step, block.tracks, block.steps};
            CHECK(textOf(patternIn(editor), landed) == Rows{"a.b", "-|c"});
            REQUIRE(editor.undo().has_value());
            CHECK(patternIn(editor) == drawn(shown, start));
        }
    }
}

TEST_CASE("copy by dragging")
{
    SUBCASE("the originals stay, the copy replaces what it lands on, and gaps erase nothing")
    {
        Editor editor = editorWith({"a.-|", "zzzz"});
        REQUIRE(editor.apply(copySlots(shown, {.track = 0, .step = 0, .tracks = 1, .steps = 4}, {1, 0})).ok());
        CHECK(corner(editor, 2, 4) == Rows{"a.-|", "az-|"});
        CHECK(editor.undo()->label == "Copy");
        CHECK(corner(editor, 2, 4) == Rows{"a.-|", "zzzz"});
        CHECK_FALSE(editor.canUndo());
    }
    SUBCASE("a copy that lands partly on its originals wins, and is made from them as they were")
    {
        Editor editor = editorWith({"abc..", "d.e.."});
        const SlotRect block{.track = 0, .step = 0, .tracks = 2, .steps = 3};
        REQUIRE(editor.apply(copySlots(shown, block, {0, 1})).ok());
        CHECK(corner(editor, 2, 5) == Rows{"aabc.", "ddee."});
    }
    SUBCASE("a copied stop replaces the break it lands on, and the copied break moves the end of the pattern")
    {
        Editor editor = editorWith({"..-|"});
        CHECK(playedStepCount(patternIn(editor)) == 3);
        REQUIRE(editor.apply(copySlots(shown, {.track = 0, .step = 2, .tracks = 1, .steps = 2}, {0, 1})).ok());
        CHECK(corner(editor, 1, 6) == Rows{"..--|."});
        CHECK(playedStepCount(patternIn(editor)) == 4);
    }
    SUBCASE("a copy to the left can overlap too")
    {
        Editor editor = editorWith({"..abc"});
        REQUIRE(editor.apply(copySlots(shown, {.track = 0, .step = 2, .tracks = 1, .steps = 3}, {0, -1})).ok());
        CHECK(corner(editor, 1, 5) == Rows{".abcc"});
    }
    SUBCASE("a copy that goes nowhere leaves nothing to undo")
    {
        Editor editor = editorWith({"ab"});
        checkChangesNothing(editor, copySlots(shown, {.track = 0, .step = 0, .tracks = 1, .steps = 2}, {0, 0}));
        checkChangesNothing(editor, copySlots(shown, SlotRect::wholePattern(), {3, 5}));
    }
}

TEST_CASE("the empty slots of a selection stop at the edge too")
{
    Editor editor = editorWith({endingWith("a..")});
    checkChangesNothing(editor, moveSlots(shown, {.track = 0, .step = 29, .tracks = 1, .steps = 3}, {0, 1}));
}

TEST_CASE("a move that goes nowhere leaves nothing to undo")
{
    Editor editor = editorWith({"ab"});
    checkChangesNothing(editor, moveSlots(shown, {.track = 0, .step = 0, .tracks = 1, .steps = 2}, {0, 0}));
    checkChangesNothing(editor, moveSlots(shown, SlotRect::wholePattern(), {3, 5}));
    checkChangesNothing(editor, moveSlots(shown, SlotRect::single({5, 5}), {1, 1}));
}

TEST_CASE("transpose changes the pitch of selected notes and nothing else")
{
    for (const int semitones : {-5, -3, -2, -1, 1, 2, 3, 5}) {
        Editor editor = editorWith({"abc-|.d"});
        REQUIRE(editor.apply(transposeSlots(shown, {.track = 0, .step = 1, .tracks = 1, .steps = 5}, semitones)).ok());
        Pattern expected = drawn(shown, {"abc-|.d"});
        for (const int step : {1, 2}) {
            Note& note = std::get<Note>(expected.at({0, step}));
            note.pitch = Pitch{note.pitch.value() + semitones};
        }
        CHECK(patternIn(editor) == expected);
    }
}

TEST_CASE("transpose reaches the highest and lowest notes, and changes nothing when one note would go past")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, Note{.pitch = Pitch{Pitch::highest - 1}})).ok());
    REQUIRE(editor.apply(setSlot(shown, {1, 0}, Note{.pitch = Pitch{Pitch::lowest + 1}})).ok());
    const SlotRect all = SlotRect::wholePattern();
    for (const int semitones : {2, -2, 5, -5, INT_MAX, INT_MIN})
        checkRefused(editor, transposeSlots(shown, all, semitones));

    REQUIRE(editor.apply(transposeSlots(shown, all, 1)).ok());
    CHECK(std::get<Note>(patternIn(editor).at({0, 0})).pitch == Pitch{Pitch::highest});
    checkRefused(editor, transposeSlots(shown, all, 1));
    REQUIRE(editor.apply(transposeSlots(shown, all, -2)).ok());
    CHECK(std::get<Note>(patternIn(editor).at({1, 0})).pitch == Pitch{Pitch::lowest});
    checkRefused(editor, transposeSlots(shown, all, -1));
}

TEST_CASE("notes outside the selection do not stop a transpose")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, Note{.pitch = Pitch{Pitch::highest}})).ok());
    REQUIRE(editor.apply(setSlot(shown, {1, 0}, Note{})).ok());
    CHECK(editor.apply(transposeSlots(shown, SlotRect::wholeTrack(1), 1)).ok());
}

TEST_CASE("transpose leaves drums alone unless told otherwise")
{
    Song song = makeNewSong();
    song.instruments.push_back({.name = "Kick", .isDrum = true, .controls = {}});
    song.patterns.at(0).at({0, 0}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
    song.patterns.at(0).at({0, 1}) = Note{.pitch = Pitch{Pitch::highest}, .instrument = InstrumentNumber{2}};
    // Nobody has made instrument 9 yet, so it is not a drum.
    song.patterns.at(0).at({0, 2}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{9}};
    Editor editor{song};
    const auto pitchAt = [&](int step) { return std::get<Note>(patternIn(editor).at({0, step})).pitch; };

    // The drum is at the top of the range, but it does not move, so it does not stop the others.
    REQUIRE(editor.apply(transposeSlots(shown, SlotRect::wholePattern(), 1)).ok());
    CHECK(pitchAt(0) == Pitch{61});
    CHECK(pitchAt(1) == Pitch{Pitch::highest});
    CHECK(pitchAt(2) == Pitch{61});

    checkRefused(editor, transposeSlots(shown, SlotRect::wholePattern(), 1, {.includeDrums = true}));
    REQUIRE(editor.apply(transposeSlots(shown, SlotRect::wholePattern(), -1, {.includeDrums = true})).ok());
    CHECK(pitchAt(0) == Pitch{60});
    CHECK(pitchAt(1) == Pitch{Pitch::highest - 1});
}

TEST_CASE("rotate")
{
    const Rows start{"zab-|z", "zc..dz", "zzzzzz"};
    const SlotRect block{.track = 0, .step = 1, .tracks = 2, .steps = 4};
    Editor editor = editorWith(start);

    SUBCASE("right brings the last slot of each track to the front")
    {
        REQUIRE(editor.apply(rotateSlots(shown, block, 1)).ok());
        CHECK(corner(editor, 3, 6) == Rows{"z|ab-z", "zdc..z", "zzzzzz"});
    }
    SUBCASE("left brings the first slot of each track to the end")
    {
        REQUIRE(editor.apply(rotateSlots(shown, block, -1)).ok());
        CHECK(corner(editor, 3, 6) == Rows{"zb-|az", "z..dcz", "zzzzzz"});
    }
    SUBCASE("as many presses as there are steps bring everything back")
    {
        for (const int direction : {1, -1}) {
            for (int press = 0; press < block.steps; ++press)
                REQUIRE(editor.apply(rotateSlots(shown, block, direction)).ok());
            CHECK(corner(editor, 3, 6) == start);
        }
    }
    SUBCASE("several steps at once are the same as several presses")
    {
        REQUIRE(editor.apply(rotateSlots(shown, block, -7)).ok());
        CHECK(corner(editor, 3, 6) == Rows{"z|ab-z", "zdc..z", "zzzzzz"});
        CHECK(editor.apply(rotateSlots(shown, block, INT_MAX)).ok());
        CHECK(editor.apply(rotateSlots(shown, block, INT_MIN)).ok());
    }
    SUBCASE("one step on its own has nowhere to go")
    {
        checkChangesNothing(editor, rotateSlots(shown, {.track = 0, .step = 1, .tracks = 3, .steps = 1}, 1));
    }
}

TEST_CASE("rotate works on a whole pattern")
{
    Editor editor = editorWith({"a", "", "", "", "", "", "", endingWith("-b")});
    REQUIRE(editor.apply(rotateSlots(shown, SlotRect::wholePattern(), 1)).ok());
    CHECK(corner(editor, 8, 2) == Rows{".a", "..", "..", "..", "..", "..", "..", "b."});
    CHECK(lastSteps(editor, 7, 2) == ".-");
}

TEST_CASE("velocity, glide and instrument change selected notes and nothing else")
{
    const Rows start{"ab-|.c", "dddddd"};
    const SlotRect block{.track = 0, .step = 1, .tracks = 1, .steps = 5};
    Song song = makeNewSong();
    song.patterns.at(0) = drawn(shown, start);
    song.instruments.resize(4);
    Editor editor{song};
    Pattern expected = patternIn(editor);
    Note& first = std::get<Note>(expected.at({0, 1}));
    Note& second = std::get<Note>(expected.at({0, 5}));

    SUBCASE("velocity")
    {
        REQUIRE(editor.apply(setVelocity(shown, block, Velocity{64})).ok());
        first.velocity = second.velocity = Velocity{64};
    }
    SUBCASE("glide on")
    {
        REQUIRE(editor.apply(setGlide(shown, block, true)).ok());
        first.glide = second.glide = true;
    }
    SUBCASE("glide off")
    {
        REQUIRE(editor.apply(setGlide(shown, block, false)).ok());
        first.glide = second.glide = false;
    }
    SUBCASE("instrument")
    {
        REQUIRE(editor.apply(setInstrumentOfNotes(shown, block, InstrumentNumber{4})).ok());
        first.instrument = second.instrument = InstrumentNumber{4};
    }
    CHECK(patternIn(editor) == expected);
}

TEST_CASE("velocity can change a single note")
{
    for (const int velocity : {1, 64, 126}) {
        Editor editor = editorWith({"aaa"});
        REQUIRE(editor.apply(setVelocity(shown, SlotRect::single({0, 1}), Velocity{velocity})).ok());
        Pattern expected = drawn(shown, {"aaa"});
        std::get<Note>(expected.at({0, 1})).velocity = Velocity{velocity};
        CHECK(patternIn(editor) == expected);
    }
}

TEST_CASE("notes cannot be given an instrument that the song does not have")
{
    Editor editor = editorWith({"aaa"});
    const InstrumentNumber missing{2};
    checkRefused(editor, setInstrumentOfNotes(shown, SlotRect::wholePattern(), missing));
    checkRefused(editor, setSlot(shown, {0, 0}, Note{.instrument = missing}));
    CHECK(editor.check(setSlot(shown, {0, 0}, Note{.instrument = missing})).error().message == "Choose a sound first.");
}

TEST_CASE("notes that already name a missing instrument can still be edited, and keep its number")
{
    // The letter b stands for a note of instrument 2, which this song does not have.
    Editor editor = editorWith({"b"});
    REQUIRE(editor.apply(moveSlots(shown, SlotRect::single({0, 0}), {0, 1})).ok());
    REQUIRE(editor.apply(copySlots(shown, SlotRect::single({0, 1}), {0, 1})).ok());
    const SlotBlock block = copySlots(patternIn(editor), SlotRect::single({0, 1}));
    REQUIRE(editor.apply(pasteSlots(shown, {0, 3}, block)).ok());
    CHECK(corner(editor, 1, 4) == Rows{".bbb"});
}

TEST_CASE("edits of notes do nothing where there are no notes")
{
    Editor editor = editorWith({"-|."});
    const SlotRect all = SlotRect::wholePattern();
    checkChangesNothing(editor, transposeSlots(shown, all, 5));
    checkChangesNothing(editor, setVelocity(shown, all, Velocity{1}));
    checkChangesNothing(editor, setGlide(shown, all, true));
    checkChangesNothing(editor, setInstrumentOfNotes(shown, all, InstrumentNumber{1}));
}

TEST_CASE("every slot edit refuses a selection outside the grid and a pattern that is gone")
{
    const auto everyEdit = [](PatternId pattern, const SlotRect& rect) {
        return std::vector<Command>{
            clearSlots(pattern, rect),
            cutSlots(pattern, rect),
            moveSlots(pattern, rect, {0, 1}),
            copySlots(pattern, rect, {0, 1}),
            transposeSlots(pattern, rect, 1),
            rotateSlots(pattern, rect, 1),
            setVelocity(pattern, rect, Velocity{1}),
            setGlide(pattern, rect, true),
            setInstrumentOfNotes(pattern, rect, InstrumentNumber{1}),
        };
    };
    Editor editor = editorWith(Rows(trackCount, std::string(stepCount, 'c')));
    const SlotRect outside[] = {
        {.track = -1, .step = 0, .tracks = 2, .steps = 2},
        {.track = 0, .step = -1, .tracks = 2, .steps = 2},
        {.track = 7, .step = 0, .tracks = 2, .steps = 2},
        {.track = 0, .step = 31, .tracks = 2, .steps = 2},
        {.track = 0, .step = 0, .tracks = 0, .steps = 1},
        {.track = 0, .step = 0, .tracks = 1, .steps = 0},
        {.track = 0, .step = 0, .tracks = INT_MAX, .steps = INT_MAX},
    };
    for (const SlotRect& rect : outside)
        for (const Command& command : everyEdit(shown, rect))
            checkRefused(editor, command);

    const PatternId gone{77};
    for (const Command& command : everyEdit(gone, SlotRect::wholePattern()))
        checkRefused(editor, command);
    checkRefused(editor, setSlot(gone, {0, 0}, Stop{}));
    checkRefused(editor, pasteSlots(gone, {0, 0}, copySlots(patternIn(editor), SlotRect::wholePattern())));
}
