#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

/// What Editor promises about undo, redo and the changed mark, written as simply as possible.
class ExpectedHistory {
public:
    ExpectedHistory(const Song& song, std::size_t limit) : now(song), saved(song), steps{song}, mostUndoSteps(limit) {}

    bool canUndo() const { return mostUndoSteps > 0 && (dragged() || open > oldest); }
    bool canRedo() const { return !dragged() && open + 1 < steps.size(); }

    void change(const Song& song)
    {
        now = song;
        if (!inGroup)
            addStep();
    }
    void beginGroup()
    {
        addStep();
        inGroup = true;
    }
    void endGroup()
    {
        addStep();
        inGroup = false;
    }
    void undo()
    {
        if (!canUndo())
            return;
        addStep();
        now = steps.at(--open);
    }
    void redo()
    {
        if (canRedo())
            now = steps.at(++open);
    }

    Song now;
    Song saved;

private:
    bool dragged() const { return now != steps.at(open); }

    void addStep()
    {
        if (!dragged())
            return;
        steps.resize(open + 1);
        steps.push_back(now);
        ++open;
        oldest = std::max(oldest, open - std::min(open, mostUndoSteps));
    }

    std::vector<Song> steps; ///< Every song that undo and redo can reach, and older ones.
    std::size_t open = 0;
    std::size_t oldest = 0;
    std::size_t mostUndoSteps;
    bool inGroup = false;
};

/// Tries undo and redo on copies, and checks that the editor said beforehand what they would do.
void checkAnswers(const Editor& editor)
{
    Editor undone = editor;
    undone.onChange = nullptr;
    REQUIRE(undone.undo().has_value() == editor.canUndo());
    REQUIRE((undone.song() != editor.song()) == editor.canUndo());

    Editor redone = editor;
    redone.onChange = nullptr;
    REQUIRE(redone.redo().has_value() == editor.canRedo());
    REQUIRE((redone.song() != editor.song()) == editor.canRedo());
}

void checkMatches(const Editor& editor, const ExpectedHistory& expected)
{
    REQUIRE(editor.song() == expected.now);
    REQUIRE(editor.canUndo() == expected.canUndo());
    REQUIRE(editor.canRedo() == expected.canRedo());
    REQUIRE(editor.hasUnsavedChanges() == (expected.now != expected.saved));
    checkAnswers(editor);
}

Song songNamed(const char* name)
{
    Song song = makeNewSong();
    song.name = name;
    return song;
}

/// One of a few changes that lead back to earlier songs all the time. The last one is always refused.
Command smallChange(unsigned choice)
{
    switch (choice % 6) {
    case 0: return setSlot(0, {0, 0}, Stop{});
    case 1: return setSlot(0, {0, 0}, Empty{});
    case 2: return setTempo(Tempo{120});
    case 3: return setTempo(Tempo{121});
    case 4: return clearSlots(0, SlotRect::wholeGrid());
    default: return setSlot(0, {0, stepCount}, Stop{});
    }
}

} // namespace

TEST_CASE("undo, redo and the changed mark keep their promises at every moment")
{
    for (const std::size_t limit : {std::size_t{0}, std::size_t{1}, std::size_t{3}, EditorOptions{}.mostUndoSteps}) {
        for (unsigned seed = 1; seed <= 4; ++seed) {
            CAPTURE(limit);
            CAPTURE(seed);
            std::mt19937 dice{seed};
            Editor editor{makeNewSong(), {.mostUndoSteps = limit}};
            ExpectedHistory expected{editor.song(), limit};
            // No change below touches the name, so it shows a step that has got into the wrong song.
            EditedSong other{songNamed("Other")};
            ExpectedHistory expectedOfOther{*other.snapshot(), limit};
            // The screen asks from inside onChange, so the answers must be right there too.
            editor.onChange = [&] { checkAnswers(editor); };

            for (int turn = 0; turn < 1000; ++turn) {
                CAPTURE(turn);
                switch (dice() % 15) {
                case 0:
                case 1:
                    editor.undo();
                    expected.undo();
                    break;
                case 2:
                    editor.redo();
                    expected.redo();
                    break;
                case 3:
                    editor.beginGroup();
                    expected.beginGroup();
                    break;
                case 4:
                    editor.endGroup();
                    expected.endGroup();
                    break;
                case 5:
                    editor.markSaved();
                    expected.saved = expected.now;
                    break;
                case 6:
                    if (dice() % 8 == 0) {
                        REQUIRE(editor.open(makeNewSong()).ok());
                        expected = ExpectedHistory{makeNewSong(), limit};
                    }
                    break;
                case 7:
                    expected.endGroup();
                    std::swap(expected, expectedOfOther);
                    editor.swapSong(other);
                    REQUIRE(*other.snapshot() == expectedOfOther.now);
                    break;
                default:
                    if (editor.apply(smallChange(static_cast<unsigned>(dice()))).ok())
                        expected.change(editor.song());
                }
                checkMatches(editor, expected);
            }
        }
    }
}

TEST_CASE("two songs take turns in the editor, and each comes back with its Undo, Redo and unsaved changes")
{
    Editor editor{songNamed("A")};
    REQUIRE(editor.apply(setTempo(Tempo{90})).ok());
    editor.markSaved();
    REQUIRE(editor.apply(setTempo(Tempo{100})).ok());
    editor.undo();
    REQUIRE(editor.apply(setTempo(Tempo{110})).ok());
    editor.undo();

    EditedSong other{songNamed("B")};
    int changes = 0;
    editor.onChange = [&] {
        ++changes;
        CHECK(editor.song().name == "B");
        CHECK(other.snapshot()->name == "A");
    };
    editor.swapSong(other);
    CHECK(changes == 1);
    editor.onChange = nullptr;
    CHECK_FALSE(editor.canUndo());
    CHECK_FALSE(editor.canRedo());
    CHECK_FALSE(editor.hasUnsavedChanges());
    REQUIRE(editor.apply(setTempo(Tempo{200})).ok());

    editor.swapSong(other);
    CHECK(editor.song().name == "A");
    CHECK(editor.song().tempo == Tempo{90});
    CHECK_FALSE(editor.hasUnsavedChanges());
    REQUIRE(editor.redo().has_value());
    CHECK(editor.song().tempo == Tempo{110});
    CHECK(editor.hasUnsavedChanges());
    editor.undo();
    editor.undo();
    CHECK(editor.song().tempo == Tempo{120});
    CHECK_FALSE(editor.canUndo());

    editor.swapSong(other);
    CHECK(editor.song().tempo == Tempo{200});
    CHECK(editor.hasUnsavedChanges());
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song() == songNamed("B"));
}

TEST_CASE("a drag that is still open when another song comes is one step of its own song")
{
    Editor editor{songNamed("A")};
    EditedSong other{songNamed("B")};
    editor.beginGroup();
    REQUIRE(editor.apply(setTempo(Tempo{121})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{122})).ok());
    editor.swapSong(other);
    CHECK_FALSE(editor.canUndo());
    REQUIRE(editor.apply(setTempo(Tempo{130})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{131})).ok());
    editor.undo();
    CHECK(editor.song().tempo == Tempo{130}); // The drag does not go on in here.

    editor.swapSong(other);
    CHECK(editor.song().tempo == Tempo{122});
    editor.undo();
    CHECK(editor.song() == songNamed("A"));
}

TEST_CASE("no step has the number of a step in the other song")
{
    Editor editor{songNamed("A")};
    EditedSong other{songNamed("B")};
    REQUIRE(editor.apply(setTempo(Tempo{121})).ok());
    const auto first = editor.undoStepNumber();
    REQUIRE(first.has_value());
    editor.swapSong(other);
    REQUIRE(editor.apply(setTempo(Tempo{121})).ok());
    CHECK(editor.undoStepNumber().has_value());
    CHECK(editor.undoStepNumber() != first);
    CHECK_FALSE(editor.holdsStep(*first));
    editor.swapSong(other);
    CHECK(editor.undoStepNumber() == first);
}

TEST_CASE("dragging a position past an equal one is an undo step, also in a group")
{
    Song song = songWithFourPatterns();
    song.order = inFirstRow({PatternId{1}, PatternId{1}});
    Editor editor{song};
    const Identity first = editor.song().order.at(0).identity;
    editor.beginGroup();
    REQUIRE(editor.apply(moveInOrder(0, 1)).ok());
    CHECK(editor.canUndo());
    editor.endGroup();
    CHECK(editor.song().order.at(1).identity == first);
    CHECK_FALSE(editor.hasUnsavedChanges());
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song().order.at(0).identity == first);
    CHECK_FALSE(editor.canUndo());

    editor.beginGroup();
    REQUIRE(editor.apply(moveInOrder(0, 1)).ok());
    REQUIRE(editor.apply(moveInOrder(1, 0)).ok());
    editor.endGroup();
    CHECK_FALSE(editor.canUndo()); // It ended where it began.
}

TEST_CASE("a step keeps its number through Undo and Redo, and a new step after Undo gets another number")
{
    Editor editor{makeNewSong()};
    REQUIRE(editor.apply(setSlot(0, {0, 0}, Stop{})).ok());
    const auto first = editor.undoStepNumber();
    REQUIRE(first.has_value());
    CHECK(editor.holdsStep(*first));
    const auto undone = editor.undo();
    REQUIRE(undone.has_value());
    CHECK(undone->number == *first);
    CHECK(editor.holdsStep(*first));

    const auto redone = editor.redo();
    REQUIRE(redone.has_value());
    CHECK(redone->number == *first);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.canRedo());

    REQUIRE(editor.apply(setSlot(0, {0, 0}, Stop{})).ok());
    CHECK_FALSE(editor.canRedo());
    const auto next = editor.undoStepNumber();
    REQUIRE(next.has_value());
    CHECK(*next != *first);
    CHECK_FALSE(editor.holdsStep(*first));
    CHECK(editor.holdsStep(*next));
    const auto secondUndone = editor.undo();
    REQUIRE(secondUndone.has_value());
    CHECK(secondUndone->number == *next);

    editor.beginGroup();
    REQUIRE(editor.apply(setSlot(0, {0, 1}, Stop{})).ok());
    const auto grouped = editor.undoStepNumber();
    REQUIRE(grouped.has_value());
    editor.endGroup();
    const auto groupUndone = editor.undo();
    REQUIRE(groupUndone.has_value());
    CHECK(groupUndone->number == *grouped);
}
