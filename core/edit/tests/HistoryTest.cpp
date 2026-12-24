#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <random>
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

/// One of a few changes that lead back to earlier songs all the time. The last one is always refused.
Command smallChange(unsigned choice)
{
    const PatternId pattern{1};
    switch (choice % 6) {
    case 0: return setSlot(pattern, {0, 0}, Stop{});
    case 1: return setSlot(pattern, {0, 0}, Empty{});
    case 2: return setTempo(Tempo{120});
    case 3: return setTempo(Tempo{121});
    case 4: return clearSlots(pattern, SlotRect::wholePattern());
    default: return setSlot(pattern, {0, stepCount}, Stop{});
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
            // The screen asks from inside onChange, so the answers must be right there too.
            editor.onChange = [&] { checkAnswers(editor); };

            for (int turn = 0; turn < 1000; ++turn) {
                CAPTURE(turn);
                switch (dice() % 14) {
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
                default:
                    if (editor.apply(smallChange(static_cast<unsigned>(dice()))).ok())
                        expected.change(editor.song());
                }
                checkMatches(editor, expected);
            }
        }
    }
}

TEST_CASE("dragging a position past an equal one is an undo step, also in a group")
{
    Song song = makeNewSong();
    song.order = {PatternId{1}, PatternId{1}};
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
