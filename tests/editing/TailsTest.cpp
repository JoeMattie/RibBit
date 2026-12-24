// What an edit does to the hold marks around it: "What an edit does to tails" in docs/spec/feature-spec.md.
// Steps and tracks count from 0 here and from 1 in the spec.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "tests/editing/PaperGrid.h"

#include <doctest/doctest.h>

#include <string>

using namespace iconsequence;

namespace {

constexpr PatternId firstPattern{1};
constexpr PatternId secondPattern{2};
constexpr int steps = 8;

using DragCommand = Command (*)(PatternId, const SlotRect&, SlotDistance);
constexpr DragCommand copyByDragging = copySlots; // copySlots() without a distance only fills the clipboard.

/// The same edits in the real editor and in the paper grid. Both must give what the spec says, which also
/// checks the paper grid that the random edits rely on.
class Tracks {
public:
    explicit Tracks(const std::string& top, const std::string& lower = "", const std::string& nextPattern = "")
    {
        Song song = makeNewSong();
        writeTrack(song.patterns[0], 0, top);
        writeTrack(song.patterns[0], 1, lower);
        Pattern second;
        second.id = secondPattern;
        writeTrack(second, 0, nextPattern);
        song.patterns.push_back(second);
        REQUIRE(editor.open(song).ok());
        paper = PaperGrid::from(pattern());
    }

    void type(int step, const std::string& what)
    {
        Pattern typed;
        writeTrack(typed, 0, what);
        paper.write({0, step}, typed.at({0, 0}));
        apply(setSlot(firstPattern, {0, step}, typed.at({0, 0})));
    }

    void clear(const SlotRect& rect)
    {
        paper.clear(rect);
        apply(clearSlots(firstPattern, rect));
    }

    void move(const SlotRect& rect, SlotDistance distance)
    {
        paper.drag(rect, distance.tracks, distance.steps, false);
        apply(moveSlots(firstPattern, rect, distance));
    }

    void copy(const SlotRect& rect, SlotDistance distance)
    {
        paper.drag(rect, distance.tracks, distance.steps, true);
        apply(copyByDragging(firstPattern, rect, distance));
    }

    void paste(const SlotRect& from, SlotPosition to, Gaps gaps)
    {
        const SlotBlock block = copySlots(pattern(), from);
        paper.paste(to, block, gaps == Gaps::erase);
        apply(pasteSlots(firstPattern, to, block, {.gaps = gaps}));
    }

    void rotate(const SlotRect& rect, int presses)
    {
        for (int press = 0; press < presses; ++press)
            paper.rotateRight(rect);
        apply(rotateSlots(firstPattern, rect, presses));
    }

    void undo() { REQUIRE(editor.undo().has_value()); }

    void shows(const std::string& expected, int track = 0) const
    {
        CHECK(readTrack(pattern(), track, steps) == spelledOut(expected));
    }

    void nextPatternShows(const std::string& expected) const
    {
        CHECK(readTrack(editor.song().patterns[1], 0, steps) == spelledOut(expected));
    }

private:
    const Pattern& pattern() const { return editor.song().patterns[0]; }

    static std::string spelledOut(const std::string& track)
    {
        Pattern pattern;
        writeTrack(pattern, 0, track);
        return readTrack(pattern, 0, steps);
    }

    void apply(const Command& command)
    {
        REQUIRE(editor.apply(command).ok());
        CHECK(PaperGrid::from(pattern()) == paper);
    }

    Editor editor;
    PaperGrid paper;
};

constexpr SlotRect oneSlot(int step) { return {.track = 0, .step = step, .tracks = 1, .steps = 1}; }
constexpr SlotRect slotsFrom(int step, int count) { return {.track = 0, .step = step, .tracks = 1, .steps = count}; }

} // namespace

TEST_CASE("a new note on a tail ends the old note, and the marks after it go")
{
    Tracks tracks("C2 = = = .");
    tracks.type(2, "D2");
    tracks.shows("C2 = D2 . .");
    tracks.undo();
    tracks.shows("C2 = = = .");
}

TEST_CASE("a note typed over a note is still the same one and keeps its tail")
{
    Tracks tracks("C2 = = .");
    tracks.type(0, "D2");
    tracks.shows("D2 = = .");
}

TEST_CASE("a note that lands in place of another is a new one, so the old tail goes")
{
    Tracks tracks("C2 = = . . G2 . .");
    SUBCASE("moved")
    {
        tracks.move(oneSlot(5), {0, -5});
        tracks.shows("G2 . . . . . . .");
    }
    SUBCASE("copied")
    {
        tracks.copy(oneSlot(5), {0, -5});
        tracks.shows("G2 . . . . G2 . .");
    }
    SUBCASE("pasted")
    {
        tracks.paste(oneSlot(5), {0, 0}, Gaps::keep);
        tracks.shows("G2 . . . . G2 . .");
    }
}

TEST_CASE("a note put just before leftover marks is one step long")
{
    Tracks tracks(". . = = . G2 . .");
    SUBCASE("typed") { tracks.type(1, "G2"); }
    SUBCASE("copied") { tracks.copy(oneSlot(5), {0, -4}); }
    SUBCASE("pasted") { tracks.paste(oneSlot(5), {0, 1}, Gaps::erase); }
    tracks.shows(". G2 . . . G2 . .");
}

TEST_CASE("a note copied with two of its three marks is three steps long wherever it lands")
{
    SUBCASE("in empty slots")
    {
        Tracks tracks("C2 = = = . . . .");
        tracks.copy(slotsFrom(0, 3), {0, 4});
        tracks.shows("C2 = = = C2 = = .");
    }
    SUBCASE("before a leftover mark")
    {
        Tracks tracks("C2 = = = . . . =");
        tracks.copy(slotsFrom(0, 3), {0, 4});
        tracks.shows("C2 = = = C2 = = .");
    }
    SUBCASE("on its own tail")
    {
        Tracks tracks("C2 = = = = = = .");
        tracks.copy(slotsFrom(0, 3), {0, 2});
        tracks.shows("C2 = C2 = = . . .");
    }
}

TEST_CASE("a mark that goes takes the marks after it along")
{
    Tracks tracks("C2 = = = . . . .");
    SUBCASE("cleared")
    {
        tracks.clear(oneSlot(2));
        tracks.shows("C2 = . .");
    }
    SUBCASE("replaced by a break")
    {
        tracks.type(2, "break");
        tracks.shows("C2 = break .");
    }
    SUBCASE("erased by a pasted gap")
    {
        tracks.paste(oneSlot(5), {0, 2}, Gaps::erase);
        tracks.shows("C2 = . .");
    }
    SUBCASE("moved out of the tail")
    {
        tracks.move(oneSlot(2), {0, 4});
        tracks.shows("C2 = . . . . =");
    }
}

TEST_CASE("a note that is deleted or replaced by a break takes its whole tail along")
{
    Tracks tracks("C2 = = = .");
    SUBCASE("deleted")
    {
        tracks.clear(oneSlot(0));
        tracks.shows(". . . . .");
    }
    SUBCASE("replaced by a break")
    {
        tracks.type(0, "break");
        tracks.shows("break . . . .");
    }
}

TEST_CASE("Hold in the gap before leftover marks makes the note one step longer")
{
    Tracks tracks("C2 . = = .");
    tracks.type(1, "=");
    tracks.shows("C2 = . . .");
}

TEST_CASE("moving a note leaves its marks behind while they follow nothing")
{
    SUBCASE("in empty slots")
    {
        Tracks tracks("C2 = = = . . . .");
        tracks.move(oneSlot(0), {0, 5});
        tracks.shows(". = = = . C2 . .");
    }
    SUBCASE("on its own tail, where those after it go")
    {
        Tracks tracks("C2 = = = . . . .");
        tracks.move(oneSlot(0), {0, 2});
        tracks.shows(". = C2 . . . . .");
    }
    SUBCASE("two tracks moved down by one, where a note lands in front of the marks of the lower one")
    {
        Tracks tracks("C2 . . .", "D2 = = .");
        tracks.move({.track = 0, .step = 0, .tracks = 2, .steps = 1}, {1, 0});
        tracks.shows(". . . .", 0);
        tracks.shows("C2 . . .", 1);
        tracks.shows("D2 . . .", 2);
    }
}

TEST_CASE("rotating never adds or removes a mark, and comes round after a full turn")
{
    Tracks tracks("C2 = D2 = = . . .");
    tracks.rotate(slotsFrom(1, 2), 1);
    tracks.shows("C2 D2 = = = . . .");
    tracks.rotate(slotsFrom(1, 2), 1);
    tracks.shows("C2 = D2 = = . . .");
}

TEST_CASE("marks from step 1 follow the pattern before, until something else is put in front of them")
{
    Tracks tracks("= = = .");
    SUBCASE("a note")
    {
        tracks.type(0, "C2");
        tracks.shows("C2 . . .");
    }
    SUBCASE("a gap")
    {
        tracks.clear(oneSlot(0));
        tracks.shows(". . . .");
    }
    SUBCASE("a note further on")
    {
        tracks.type(2, "C2");
        tracks.shows("= = C2 .");
    }
}

TEST_CASE("an edit leaves the marks of other patterns and other tracks alone")
{
    Tracks tracks(". . . .", "D2 = = =", "= = . .");
    tracks.type(31, "C2");
    tracks.nextPatternShows("= = . .");
    tracks.clear(oneSlot(31));
    tracks.nextPatternShows("= = . .");
    tracks.type(1, "break");
    tracks.shows("D2 = = =", 1);
}
