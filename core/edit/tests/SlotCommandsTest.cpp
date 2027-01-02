#include "core/edit/SlotCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/tests/PatternText.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <climits>
#include <string>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

using Rows = std::vector<std::string>;

constexpr int shown = 0;
constexpr int lastTrack = trackCount - 1;

/// A song with one place, where every row has a pattern.
Editor editorWith(const Rows& rows)
{
    Song song = songWithFourPatterns();
    const SlotGrid grid = drawn(rows);
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            slotIn(song, shown, {track, step}) = grid.at({track, step});
    return Editor{song};
}

SlotGrid gridIn(const Editor& editor, int place = shown)
{
    return slotsOf(editor.song(), editor.song().order.at(place));
}

/// The top left corner of the grid, as large as the rows it is compared with.
Rows corner(const Editor& editor, int tracks, int steps)
{
    return textOf(gridIn(editor), {.track = 0, .step = 0, .tracks = tracks, .steps = steps});
}

std::string lastSteps(const Editor& editor, int track, int steps)
{
    return textOf(gridIn(editor), {.track = track, .step = stepCount - steps, .tracks = 1, .steps = steps}).at(0);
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
    CHECK(gridIn(editor).at({0, 0}) == Slot{typed});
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

TEST_CASE("several slots are written in one change, and one Undo gives back all that was in them")
{
    Editor editor = editorWith({"ab.", "c|.", "-..", "..."});
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(setSlots(shown, {{{0, 1}, Stop{}}, {{1, 1}, slotFor('a')}, {{2, 0}, Empty{}}})).ok());
    CHECK(corner(editor, 4, 3) == Rows{"a-.", "ca.", "...", "..."});
    CHECK(editor.undo()->label == "Stop note");
    CHECK(editor.song() == *before);
    CHECK_FALSE(editor.canUndo());
    checkChangesNothing(editor, setSlots(shown, {}));
}

TEST_CASE("when one of several slots cannot be written, none of them is")
{
    Editor editor = editorWith({"ab"});
    checkRefused(editor, setSlots(shown, {{{0, 0}, Stop{}}, {{trackCount, 0}, Stop{}}}));
    const Note withMissingSound{.instrument = InstrumentNumber{9}};
    checkRefused(editor, setSlots(shown, {{{0, 0}, withMissingSound}, {{1, 0}, Stop{}}}));
    checkRefused(editor, setSlots(1, {{{0, 0}, Stop{}}, {{1, 0}, Stop{}}}));

    // One more pattern fits into the song, but the column has two empty slots.
    Song full = songOf(drawn(PatternId{1}, {"ab"}));
    full.order.at(0).at(1) = patternWithNumber(1);
    for (int number = 1; number < mostPatterns - 1; ++number)
        full.patterns.push_back(drawn(patternWithNumber(number), {"a"}));
    Editor fullEditor{full};
    constexpr int row3 = 2 * tracksInPattern, row4 = 3 * tracksInPattern;
    checkRefused(fullEditor, setSlots(shown, {{{0, 0}, Stop{}}, {{row3, 0}, Stop{}}, {{row4, 0}, Stop{}}}));
    CHECK(fullEditor.apply(setSlots(shown, {{{0, 0}, Stop{}}, {{row3, 0}, Stop{}}})).ok());
}

TEST_CASE("every corner of the grid can be written, and nothing beyond it")
{
    Editor editor;
    for (const SlotPosition position : {SlotPosition{0, 0}, {0, 31}, {lastTrack, 0}, {lastTrack, 31}})
        CHECK(editor.apply(setSlot(shown, position, Stop{})).ok());
    for (const SlotPosition position : {SlotPosition{-1, 0}, {0, -1}, {trackCount, 0}, {0, 32}})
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
    const SlotGrid grid = drawn({"abcd", "e.-|"});
    const SlotBlock block = copySlots(grid, {.track = 0, .step = 1, .tracks = 2, .steps = 3});
    CHECK(block.tracks == 2);
    CHECK(block.steps == 3);
    const std::vector<Slot> expected{
        slotFor('b'), slotFor('c'), slotFor('d'), slotFor('.'), slotFor('-'), slotFor('|')};
    CHECK(block.slots == expected);
}

TEST_CASE("paste")
{
    Editor editor = editorWith({"zzzz", "zzzz", "zzzz"});
    const SlotBlock block = copySlots(drawn(Rows{"a.", "-|"}), {.track = 0, .step = 0, .tracks = 2, .steps = 2});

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
        REQUIRE(editor.apply(pasteSlots(shown, {lastTrack, 0}, block)).ok());
        CHECK(textOf(gridIn(editor), {.track = lastTrack, .step = 0, .tracks = 1, .steps = 3}) == Rows{"a.."});
        CHECK(corner(editor, 3, 4) == Rows{"zzzz", "zzzz", "zzzz"});
    }
    SUBCASE("a whole grid pasted at the last slot leaves one slot")
    {
        const SlotGrid full = drawn(Rows(trackCount, std::string(stepCount, 'c')));
        REQUIRE(editor.apply(pasteSlots(shown, {lastTrack, 31}, copySlots(full, SlotRect::wholeGrid()))).ok());
        CHECK(lastSteps(editor, lastTrack, 2) == ".c");
        CHECK(lastSteps(editor, lastTrack - 1, 2) == "..");
    }
}

TEST_CASE("paste is refused outside the grid, or with nothing copied")
{
    Editor editor = editorWith({"ab"});
    const SlotBlock block = copySlots(gridIn(editor), {.track = 0, .step = 0, .tracks = 1, .steps = 2});
    for (const SlotPosition position : {SlotPosition{-1, 0}, {0, -1}, {trackCount, 0}, {0, 32}})
        checkRefused(editor, pasteSlots(shown, position, block));
    checkRefused(editor, pasteSlots(shown, {0, 0}, SlotBlock{}));
    checkRefused(editor, pasteSlots(shown, {0, 0}, SlotBlock{.tracks = 2, .steps = 2, .slots = block.slots}));
}

TEST_CASE("a block copied from one place can be pasted into another")
{
    Song song = songOf(drawn(PatternId{1}, {"ab"}));
    song.patterns.push_back(drawn(PatternId{2}, {"zz"}));
    song.order.push_back(Column::with(PatternId{2}));
    Editor editor{song};
    const SlotBlock block = copySlots(gridIn(editor), {.track = 0, .step = 0, .tracks = 1, .steps = 2});
    REQUIRE(editor.apply(pasteSlots(1, {0, 1}, block)).ok());
    CHECK(textOf(gridIn(editor, 1), {.track = 0, .step = 0, .tracks = 1, .steps = 3}) == Rows{"zab"});
    CHECK(corner(editor, 1, 3) == Rows{"ab."});
    CHECK(editor.undo()->place == 1);
}

TEST_CASE("a block can cover several patterns, and each gets its part")
{
    // Its two tracks are the last one of a row and the first one of the next.
    const auto onLastTracks = [](int tracks, const std::string& above, const Rows& block) {
        Rows rows(static_cast<std::size_t>(tracks - 1), above);
        rows.insert(rows.end(), block.begin(), block.end());
        return rows;
    };
    Editor editor = editorWith(onLastTracks(tracksInPattern, "", {"abc", "d-|"}));
    const SlotRect block{.track = tracksInPattern - 1, .step = 0, .tracks = 2, .steps = 3};
    REQUIRE(editor.apply(moveSlots(shown, block, {tracksInPattern, 1})).ok());
    CHECK(corner(editor, 2 * tracksInPattern + 1, 4) == onLastTracks(2 * tracksInPattern, "....", {".abc", ".d-|"}));
    const Song& song = editor.song();
    CHECK(*song.findPattern(PatternId{1}) == drawn(PatternId{1}, {}));
    CHECK(*song.findPattern(PatternId{2}) == drawn(PatternId{2}, onLastTracks(tracksInPattern, "", {".abc"})));
    CHECK(*song.findPattern(PatternId{3}) == drawn(PatternId{3}, {".d-|"}));
    CHECK(song.patterns.size() == 4);
}

TEST_CASE("what lands in an empty slot of the song puts a new pattern there, and Undo takes it out again")
{
    Song song = songOf(drawn(PatternId{1}, {"ab-|"}));
    song.instruments.resize(2);
    const SlotRect all{.track = 0, .step = 0, .tracks = 1, .steps = 4};
    const SlotBlock block = copySlots(slotsOf(song, song.order.at(0)), all);
    const Command edits[] = {
        setSlot(0, {4, 1}, slotFor('b')),
        pasteSlots(0, {4, 0}, block),
        moveSlots(0, all, {4, 0}),
        copySlots(0, all, {4, 0}),
    };
    for (const Command& edit : edits) {
        CAPTURE(edit.label);
        Editor editor{song};
        REQUIRE(editor.apply(edit).ok());
        CHECK(gridIn(editor).at({4, 1}) == slotFor('b'));
        CHECK(editor.song().order.at(0) == Column{.patterns = {PatternId{1}, PatternId{2}}});
        CHECK(editor.song().patterns.size() == 2);
        REQUIRE(editor.undo().has_value());
        CHECK(editor.song() == song);
        CHECK_FALSE(editor.canUndo());
    }
}

TEST_CASE("an edit that writes nothing into an empty slot of the song leaves it empty")
{
    Editor editor{songOf(drawn(PatternId{1}, {"ab"}))};
    const SlotRect everything = SlotRect::wholeGrid();
    checkChangesNothing(editor, setSlot(0, {5, 5}, Empty{}));
    checkChangesNothing(editor, clearSlots(0, SlotRect::wholeTrack(9)));
    checkChangesNothing(editor, moveSlots(0, SlotRect::single({7, 3}), {2, 2}));
    REQUIRE(editor.apply(pasteSlots(0, {0, 0}, copySlots(gridIn(editor), everything))).ok());
    REQUIRE(editor.apply(transposeSlots(0, everything, 1)).ok());
    REQUIRE(editor.apply(rotateSlots(0, everything, 1)).ok());
    CHECK(editor.song().order.at(0) == Column::with(PatternId{1}));
    CHECK(editor.song().patterns.size() == 1);
}

TEST_CASE("a pattern that stands in two rows gets each change once and shows it in both")
{
    Song song = songOf(drawn(PatternId{1}, {"abc", "d"}));
    song.order.at(0).at(2) = PatternId{1};
    Editor editor{song};
    constexpr int row3 = 2 * tracksInPattern; // Its first track.
    const auto bothRows = [&](Rows tracks) {
        tracks.resize(tracksInPattern, "....");
        Rows expected = tracks;
        expected.resize(row3, "....");
        expected.insert(expected.end(), tracks.begin(), tracks.end());
        CHECK(corner(editor, row3 + tracksInPattern, 4) == expected);
    };
    REQUIRE(editor.apply(setSlot(0, {row3 + 2, 0}, Stop{})).ok());
    bothRows({"abc.", "d...", "-..."});
    const SlotRect allRows{.track = 0, .step = 0, .tracks = row3 + tracksInPattern, .steps = 4};
    REQUIRE(editor.apply(rotateSlots(0, allRows, 1)).ok());
    bothRows({".abc", ".d..", ".-.."});
    REQUIRE(editor.apply(transposeSlots(0, SlotRect::wholeGrid(), 1)).ok());
    CHECK(std::get<Note>(gridIn(editor).at({0, 1})).pitch == Pitch{51});
    CHECK(std::get<Note>(gridIn(editor).at({row3, 1})).pitch == Pitch{51});
    editor.undo();
    REQUIRE(editor.apply(clearSlots(0, SlotRect::single({row3, 2}))).ok());
    bothRows({".a.c", ".d..", ".-.."});
    // Two rows down lies the slot that the note comes from.
    REQUIRE(editor.apply(moveSlots(0, SlotRect::single({0, 1}), {row3, 0})).ok());
    bothRows({".a.c", ".d..", ".-.."});
    CHECK(editor.song().patterns.size() == 1);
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
        {{99, 0}, {lastTrack - 1, 10}},
        {{-99, 0}, {0, 10}},
        {{99, 99}, {lastTrack - 1, 29}},
        {{-99, -99}, {0, 0}},
        {{INT_MAX, INT_MIN}, {lastTrack - 1, 0}},
        // It slides along an edge that it is touching.
        {{-1, 99}, {2, 29}},
    };
    for (const Edge& edge : edges) {
        for (const Command& command : {moveSlots(shown, block, edge.wanted), copySlots(shown, block, edge.wanted)}) {
            Editor editor = editorWith(start);
            REQUIRE(editor.apply(command).ok());
            const SlotRect landed{edge.topLeft.track, edge.topLeft.step, block.tracks, block.steps};
            CHECK(textOf(gridIn(editor), landed) == Rows{"a.b", "-|c"});
            REQUIRE(editor.undo().has_value());
            CHECK(gridIn(editor) == drawn(start));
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
        CHECK(playedStepCount(gridIn(editor)) == 3);
        REQUIRE(editor.apply(copySlots(shown, {.track = 0, .step = 2, .tracks = 1, .steps = 2}, {0, 1})).ok());
        CHECK(corner(editor, 1, 6) == Rows{"..--|."});
        CHECK(playedStepCount(gridIn(editor)) == 4);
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
        checkChangesNothing(editor, copySlots(shown, SlotRect::wholeGrid(), {3, 5}));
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
    checkChangesNothing(editor, moveSlots(shown, SlotRect::wholeGrid(), {3, 5}));
    checkChangesNothing(editor, moveSlots(shown, SlotRect::single({5, 5}), {1, 1}));
}

TEST_CASE("transpose changes the pitch of selected notes and nothing else")
{
    for (const int semitones : {-5, -3, -2, -1, 1, 2, 3, 5}) {
        Editor editor = editorWith({"abc-|.d"});
        REQUIRE(editor.apply(transposeSlots(shown, {.track = 0, .step = 1, .tracks = 1, .steps = 5}, semitones)).ok());
        SlotGrid expected = drawn({"abc-|.d"});
        for (const int step : {1, 2}) {
            Note& note = std::get<Note>(expected.at({0, step}));
            note.pitch = Pitch{note.pitch.value() + semitones};
        }
        CHECK(gridIn(editor) == expected);
    }
}

TEST_CASE("transpose reaches the highest and lowest notes, and changes nothing when one note would go past")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, Note{.pitch = Pitch{Pitch::highest - 1}})).ok());
    REQUIRE(editor.apply(setSlot(shown, {1, 0}, Note{.pitch = Pitch{Pitch::lowest + 1}})).ok());
    const SlotRect all = SlotRect::wholeGrid();
    for (const int semitones : {2, -2, 5, -5, INT_MAX, INT_MIN})
        checkRefused(editor, transposeSlots(shown, all, semitones));

    REQUIRE(editor.apply(transposeSlots(shown, all, 1)).ok());
    CHECK(std::get<Note>(gridIn(editor).at({0, 0})).pitch == Pitch{Pitch::highest});
    checkRefused(editor, transposeSlots(shown, all, 1));
    REQUIRE(editor.apply(transposeSlots(shown, all, -2)).ok());
    CHECK(std::get<Note>(gridIn(editor).at({1, 0})).pitch == Pitch{Pitch::lowest});
    checkRefused(editor, transposeSlots(shown, all, -1));
}

TEST_CASE("notes outside the selection do not stop a transpose")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, Note{.pitch = Pitch{Pitch::highest}})).ok());
    REQUIRE(editor.apply(setSlot(shown, {1, 0}, Note{})).ok());
    CHECK(editor.apply(transposeSlots(shown, SlotRect::wholeTrack(1), 1)).ok());
}

TEST_CASE("each note gets the pitch that it is given, and nothing else changes")
{
    Editor editor = editorWith({"abc-|.d"});
    const Command command = setPitches(shown, {{{0, 1}, Pitch{Pitch::highest}},
                                               {{0, 3}, Pitch{50}},
                                               {{0, 2}, Pitch{41}},
                                               {{0, 5}, Pitch{50}},
                                               {{lastTrack, 31}, Pitch{50}}});
    SlotGrid expected = drawn({"abc-|.d"});
    std::get<Note>(expected.at({0, 1})).pitch = Pitch{Pitch::highest};
    std::get<Note>(expected.at({0, 2})).pitch = Pitch{41};
    REQUIRE(editor.apply(command).ok());
    CHECK(gridIn(editor) == expected);
    editor.undo();
    CHECK(gridIn(editor) == drawn({"abc-|.d"}));

    checkChangesNothing(editor, setPitches(shown, {}));
    checkChangesNothing(editor, setPitches(shown, {{{0, 3}, Pitch{50}}}));
}

TEST_CASE("a pitch in one row reaches the same pattern in another row, and both rows can be given it")
{
    for (const bool isGivenTwice : {false, true}) {
        Song song = songWithFourPatterns();
        song.order.at(0).at(1) = song.order.at(0).at(0);
        song.findPattern(*song.order.at(0).at(0))->at({2, 5}) = Note{.pitch = Pitch{60}};
        Editor editor{song};
        std::vector<NotePitch> pitches{{{2, 5}, Pitch{70}}};
        if (isGivenTwice)
            pitches.push_back({{2 + tracksInPattern, 5}, Pitch{70}});
        REQUIRE(editor.apply(setPitches(shown, pitches)).ok());
        for (const int track : {2, 2 + tracksInPattern})
            CHECK(std::get<Note>(gridIn(editor).at({track, 5})).pitch == Pitch{70});
    }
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
    const auto pitchAt = [&](int step) { return std::get<Note>(gridIn(editor).at({0, step})).pitch; };

    // The drum is at the top of the range, but it does not move, so it does not stop the others.
    REQUIRE(editor.apply(transposeSlots(shown, SlotRect::wholeGrid(), 1)).ok());
    CHECK(pitchAt(0) == Pitch{61});
    CHECK(pitchAt(1) == Pitch{Pitch::highest});
    CHECK(pitchAt(2) == Pitch{61});

    checkRefused(editor, transposeSlots(shown, SlotRect::wholeGrid(), 1, {.includeDrums = true}));
    REQUIRE(editor.apply(transposeSlots(shown, SlotRect::wholeGrid(), -1, {.includeDrums = true})).ok());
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

TEST_CASE("rotate works on all tracks")
{
    Rows tracks(trackCount);
    tracks.front() = "a";
    tracks.back() = endingWith("-b");
    Editor editor = editorWith(tracks);
    REQUIRE(editor.apply(rotateSlots(shown, SlotRect::wholeGrid(), 1)).ok());
    Rows expected(trackCount, "..");
    expected.front() = ".a";
    expected.back() = "b.";
    CHECK(corner(editor, trackCount, 2) == expected);
    CHECK(lastSteps(editor, trackCount - 1, 2) == ".-");
}

TEST_CASE("note offsets are proper fractions in halves, thirds, quarters or eighths")
{
    CHECK(Note{}.offset.parts() == 0);
    for (int parts = -1; parts <= 25; ++parts) {
        const bool allowed = parts > 0 && parts < 24 && (parts % 3 == 0 || parts % 8 == 0);
        CHECK(NoteOffset{parts}.fraction() == (allowed ? parts / 24.0 : 0.0));
    }
}

TEST_CASE("velocity, offset, glide and instrument change selected notes and nothing else")
{
    const Rows start{"ab-|.c", "dddddd"};
    const SlotRect block{.track = 0, .step = 1, .tracks = 1, .steps = 5};
    Song song = editorWith(start).song();
    song.instruments.resize(4);
    Editor editor{song};
    SlotGrid expected = gridIn(editor);
    Note& first = std::get<Note>(expected.at({0, 1}));
    Note& second = std::get<Note>(expected.at({0, 5}));

    SUBCASE("velocity")
    {
        REQUIRE(editor.apply(setVelocity(shown, block, Velocity{64})).ok());
        first.velocity = second.velocity = Velocity{64};
    }
    SUBCASE("offset")
    {
        REQUIRE(editor.apply(setOffset(shown, block, NoteOffset{8})).ok());
        first.offset = second.offset = NoteOffset{8};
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
    CHECK(gridIn(editor) == expected);
}

TEST_CASE("an arp note takes its chord along through every edit, and a note that is typed over it keeps nothing of it")
{
    Editor editor = editorWith({"ab"});
    Note arpNote{.pitch = Pitch{60}, .arp = ArpPitches()};
    arpNote.arp->set(1, 9);
    REQUIRE(editor.apply(setSlot(shown, {0, 1}, arpNote)).ok());
    const SlotRect both{.track = 0, .step = 0, .tracks = 1, .steps = 2};
    for (const Command& command : {transposeSlots(shown, both, 5), setVelocity(shown, both, Velocity{9}),
             setGlide(shown, both, true), copySlots(shown, both, {.tracks = 0, .steps = 4})})
        REQUIRE(editor.apply(command).ok());
    for (const int step : {1, 5}) {
        const Note note = std::get<Note>(gridIn(editor).at({0, step}));
        CHECK(note == Note{.pitch = Pitch{65}, .velocity = Velocity{9}, .glide = true, .arp = arpNote.arp});
        CHECK_FALSE(std::get<Note>(gridIn(editor).at({0, step - 1})).arp);
    }
    REQUIRE(editor.apply(setSlot(shown, {0, 1}, Note{})).ok());
    CHECK(gridIn(editor).at({0, 1}) == Slot{Note{}});
}

TEST_CASE("one pitch of a chord changes in every selected arp note, and plain notes stay plain")
{
    Editor editor = editorWith({"a.bc"});
    Note arpNote{.pitch = Pitch{60}, .arp = ArpPitches()};
    arpNote.arp->set(1, 4);
    for (const int step : {1, 2, 4})
        REQUIRE(editor.apply(setSlot(shown, {0, step}, arpNote)).ok());
    SlotGrid expected = gridIn(editor);
    const SlotRect firstFour{.track = 0, .step = 0, .tracks = 1, .steps = 4};
    REQUIRE(editor.apply(setArpPitch(shown, firstFour, 1, -7)).ok());
    REQUIRE(editor.apply(setArpPitch(shown, firstFour, 4, ArpPitches::furthest)).ok());
    for (const int step : {1, 2}) {
        Note& note = std::get<Note>(expected.at({0, step}));
        note.arp->set(1, -7);
        note.arp->set(4, ArpPitches::furthest);
    }
    CHECK(gridIn(editor) == expected);

    const SlotRect one = SlotRect::single({0, 1});
    for (std::size_t which = 1; which < ArpPitches::count; ++which)
        REQUIRE(editor.apply(setArpPitch(shown, one, which, std::nullopt)).ok());
    CHECK(std::get<Note>(gridIn(editor).at({0, 1})).arp == ArpPitches());
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(setArpPitch(shown, SlotRect::single({0, 0}), 1, 3)).ok()); // A plain note.
    CHECK(editor.snapshot() == before);
    checkRefused(editor, setArpPitch(shown, one, 0, 3)); // The note itself.
    checkRefused(editor, setArpPitch(shown, one, ArpPitches::count, 3));
}

TEST_CASE("velocity can change a single note")
{
    for (const int velocity : {1, 64, 126}) {
        Editor editor = editorWith({"aaa"});
        REQUIRE(editor.apply(setVelocity(shown, SlotRect::single({0, 1}), Velocity{velocity})).ok());
        SlotGrid expected = drawn({"aaa"});
        std::get<Note>(expected.at({0, 1})).velocity = Velocity{velocity};
        CHECK(gridIn(editor) == expected);
    }
}

TEST_CASE("notes cannot be given an instrument that the song does not have")
{
    Editor editor = editorWith({"aaa"});
    const InstrumentNumber missing{2};
    checkRefused(editor, setInstrumentOfNotes(shown, SlotRect::wholeGrid(), missing));
    checkRefused(editor, setSlot(shown, {0, 0}, Note{.instrument = missing}));
    CHECK(editor.check(setSlot(shown, {0, 0}, Note{.instrument = missing})).error().message == "Choose a sound first.");
}

TEST_CASE("notes that already name a missing instrument can still be edited, and keep its number")
{
    // The letter b stands for a note of instrument 2, which this song does not have.
    Editor editor = editorWith({"b"});
    REQUIRE(editor.apply(moveSlots(shown, SlotRect::single({0, 0}), {0, 1})).ok());
    REQUIRE(editor.apply(copySlots(shown, SlotRect::single({0, 1}), {0, 1})).ok());
    const SlotBlock block = copySlots(gridIn(editor), SlotRect::single({0, 1}));
    REQUIRE(editor.apply(pasteSlots(shown, {0, 3}, block)).ok());
    CHECK(corner(editor, 1, 4) == Rows{".bbb"});
}

TEST_CASE("edits of notes do nothing where there are no notes")
{
    Editor editor = editorWith({"-|."});
    const SlotRect all = SlotRect::wholeGrid();
    checkChangesNothing(editor, transposeSlots(shown, all, 5));
    checkChangesNothing(editor, setVelocity(shown, all, Velocity{1}));
    checkChangesNothing(editor, setGlide(shown, all, true));
    checkChangesNothing(editor, setInstrumentOfNotes(shown, all, InstrumentNumber{1}));
}

TEST_CASE("every slot edit refuses a selection outside the grid and a place that is gone")
{
    const auto everyEdit = [](int place, const SlotRect& rect) {
        return std::vector<Command>{
            clearSlots(place, rect),
            cutSlots(place, rect),
            moveSlots(place, rect, {0, 1}),
            copySlots(place, rect, {0, 1}),
            transposeSlots(place, rect, 1),
            rotateSlots(place, rect, 1),
            setVelocity(place, rect, Velocity{1}),
            setGlide(place, rect, true),
            setArpPitch(place, rect, 0, 1),
            setInstrumentOfNotes(place, rect, InstrumentNumber{1}),
        };
    };
    Editor editor = editorWith(Rows(trackCount, std::string(stepCount, 'c')));
    const SlotRect outside[] = {
        {.track = -1, .step = 0, .tracks = 2, .steps = 2},
        {.track = 0, .step = -1, .tracks = 2, .steps = 2},
        {.track = lastTrack, .step = 0, .tracks = 2, .steps = 2},
        {.track = 0, .step = 31, .tracks = 2, .steps = 2},
        {.track = 0, .step = 0, .tracks = 0, .steps = 1},
        {.track = 0, .step = 0, .tracks = 1, .steps = 0},
        {.track = 0, .step = 0, .tracks = INT_MAX, .steps = INT_MAX},
    };
    for (const SlotRect& rect : outside)
        for (const Command& command : everyEdit(shown, rect))
            checkRefused(editor, command);
    checkRefused(editor, setPitches(shown, {{{0, 0}, Pitch{50}}, {{0, stepCount}, Pitch{50}}}));

    for (const int gone : {-1, 1, INT_MAX, INT_MIN}) {
        for (const Command& command : everyEdit(gone, SlotRect::wholeGrid()))
            checkRefused(editor, command);
        checkRefused(editor, setSlot(gone, {0, 0}, Stop{}));
        checkRefused(editor, setPitches(gone, {{{0, 0}, Pitch{50}}}));
        checkRefused(editor, pasteSlots(gone, {0, 0}, copySlots(gridIn(editor), SlotRect::wholeGrid())));
    }
}

TEST_CASE("Offset needs room on the same track and never wraps")
{
    auto editor = editorWith({endingWith("aa"), "a"});
    REQUIRE(editor.apply(setOffset(shown, SlotRect::wholeGrid(), NoteOffset{12})).ok());
    const auto grid = gridIn(editor);
    CHECK(std::get<Note>(grid.at({0, stepCount - 2})).offset == NoteOffset{});
    CHECK(std::get<Note>(grid.at({0, stepCount - 1})).offset == NoteOffset{12});
    CHECK(std::get<Note>(grid.at({1, 0})).offset == NoteOffset{12});
}

TEST_CASE("Offset follows the final neighbours of a placed note in one undo step")
{
    const Note late{.offset = NoteOffset{12}};
    Song song = songWithFourPatterns();
    slotIn(song, shown, {0, 1}) = late;
    slotIn(song, shown, {0, 5}) = late;
    slotIn(song, shown, {0, 7}) = Note{};
    // A previously saved pair elsewhere must survive this edit.
    slotIn(song, shown, {1, 5}) = late;
    slotIn(song, shown, {1, 6}) = Note{};
    Editor editor{song};
    const auto before = editor.snapshot();
    const auto source = SlotRect::single({0, 1});
    const auto block = copySlots(gridIn(editor), source);
    SUBCASE("create") { REQUIRE(editor.apply(setSlot(shown, {0, 6}, late)).ok()); }
    SUBCASE("move") { REQUIRE(editor.apply(moveSlots(shown, source, {0, 5})).ok()); }
    SUBCASE("copy") { REQUIRE(editor.apply(copySlots(shown, source, {0, 5})).ok()); }
    SUBCASE("paste") { REQUIRE(editor.apply(pasteSlots(shown, {0, 6}, block)).ok()); }
    const auto after = gridIn(editor);
    CHECK(std::get<Note>(after.at({0, 5})).offset == NoteOffset{});
    CHECK(std::get<Note>(after.at({0, 6})).offset == NoteOffset{});
    CHECK(after.at({1, 5}) == Slot{late});
    REQUIRE(editor.undo().has_value());
    CHECK(editor.snapshot() == before);
}

TEST_CASE("Offset survives when the edit itself frees the next step")
{
    const Note late{.offset = NoteOffset{12}};
    auto editor = editorWith({"..a"});
    REQUIRE(editor.apply(setSlot(shown, {0, 0}, late)).ok());
    SUBCASE("move into the step before the source")
    {
        REQUIRE(editor.apply(setSlot(shown, {0, 2}, late)).ok());
        REQUIRE(editor.apply(moveSlots(shown, SlotRect::single({0, 2}), {0, -1})).ok());
    }
    SUBCASE("paste erases the next step")
    {
        REQUIRE(editor.apply(pasteSlots(shown, {0, 1}, {1, 2, {late, Empty{}}})).ok());
    }
    SUBCASE("swap")
    {
        REQUIRE(editor.apply(setSlots(shown, {{{0, 1}, late}, {{0, 2}, Empty{}}})).ok());
    }
    CHECK(std::get<Note>(gridIn(editor).at({0, 0})).offset == NoteOffset{});
    CHECK(gridIn(editor).at({0, 1}) == Slot{late});
}

TEST_CASE("Paste clears a shared pattern offset without restoring the old pitch")
{
    Song song = songWithFourPatterns();
    song.order.at(shown).at(1) = song.order.at(shown).at(0);
    slotIn(song, shown, {0, 5}) = Note{.pitch = Pitch{60}, .offset = NoteOffset{12}};
    Editor editor{song};
    const auto before = editor.snapshot();
    SlotBlock block{5, 2, std::vector<Slot>(10, Empty{})};
    block.slots.front() = Note{.pitch = Pitch{72}};
    block.slots.back() = Note{.pitch = Pitch{64}};
    REQUIRE(editor.apply(pasteSlots(shown, {0, 5}, block, {.gaps = Gaps::keep})).ok());
    const auto after = gridIn(editor);
    const auto& left = std::get<Note>(after.at({0, 5}));
    CHECK(left.pitch.value() == 72);
    CHECK(left.offset == NoteOffset{});
    CHECK(std::get<Note>(after.at({4, 6})).pitch.value() == 64);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.snapshot() == before);
}

TEST_CASE("Rotate clears only delays blocked by the new neighbours")
{
    const Note late{.offset = NoteOffset{12}};
    Song song = songWithFourPatterns();
    slotIn(song, shown, {0, 0}) = Note{};
    slotIn(song, shown, {0, 2}) = late;
    slotIn(song, shown, {1, 0}) = Note{};
    slotIn(song, shown, {1, 1}) = late;
    slotIn(song, shown, {2, 0}) = late;
    slotIn(song, shown, {2, 1}) = Note{};
    Editor editor{song};
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(rotateSlots(shown, {0, 0, 3, 3}, 1)).ok());
    const auto after = gridIn(editor);
    CHECK(std::get<Note>(after.at({0, 0})).offset == NoteOffset{});
    CHECK(after.at({1, 2}) == Slot{late});
    CHECK(after.at({2, 1}) == Slot{late});
    REQUIRE(editor.undo().has_value());
    CHECK(editor.snapshot() == before);
}

TEST_CASE("Rotate checks both edges of the selection without wrapping the track")
{
    const Note late{.offset = NoteOffset{12}};
    Song song = songWithFourPatterns();
    slotIn(song, shown, {0, 0}) = late;
    slotIn(song, shown, {0, 2}) = late;
    slotIn(song, shown, {0, 4}) = Note{};
    slotIn(song, shown, {1, 0}) = late;
    slotIn(song, shown, {1, 3}) = Note{};
    Editor editor{song};
    REQUIRE(editor.apply(rotateSlots(shown, {0, 1, 2, 3}, -2)).ok());
    const auto after = gridIn(editor);
    CHECK(after.at({0, 0}) == Slot{late});
    CHECK(std::get<Note>(after.at({0, 3})).offset == NoteOffset{});
    CHECK(std::get<Note>(after.at({1, 0})).offset == NoteOffset{});
}
