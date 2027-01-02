#include "TestGrid.h"

#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <string>

using namespace iconsequence;
using juce::KeyPress;
using test::TestGrid;

namespace {
const Note low{.pitch = Pitch{48}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};
const Slot empty{Empty{}};

// A selected block of 2 tracks by 3 steps in the middle, with two notes, a stop and three gaps.
struct GridWithBlock : TestGrid {
    static constexpr SlotRect block{.track = 3, .step = 12, .tracks = 2, .steps = 3};

    GridWithBlock()
    {
        put({3, 12}, low);
        put({4, 13}, Stop{});
        put({4, 14}, high);
        selectBox({3, 12}, {4, 14});
    }
};

SlotRect blockAt(int track, int step)
{
    return {.track = track, .step = step, .tracks = 2, .steps = 3};
}

int filledSlots(const SlotGrid& slots)
{
    int count = 0;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            count += slots.at({track, step}) != empty ? 1 : 0;
    return count;
}

void checkBlockIsAt(const SlotGrid& slots, int track, int step)
{
    CHECK(slots.at({track, step}) == Slot{low});
    CHECK(slots.at({track + 1, step + 1}) == Slot{Stop{}});
    CHECK(slots.at({track + 1, step + 2}) == Slot{high});
}

void checkOnlyBlockIsAt(const SlotGrid& slots, int track, int step)
{
    checkBlockIsAt(slots, track, step);
    CHECK(filledSlots(slots) == 3);
}
} // namespace

TEST_CASE("one drag moves a note, a stop or a break that was not selected")
{
    for (const auto& dragged : {Slot{low}, Slot{Stop{}}, Slot{PatternBreak{}}}) {
        GridWithBlock t;
        t.put({6, 20}, dragged);
        t.finger.press(t.centreOf({6, 20}));
        t.finger.dragTo(t.centreOf({1, 25}));
        CHECK(t.slots().at({6, 20}) == dragged); // Nothing changes before the release.
        CHECK(t.context.workspace.selection() == GridWithBlock::block);
        CHECK(t.grid.shownPicture().slots.at({1, 25}) == dragged);
        CHECK(t.grid.shownPicture().liftedFrom == SlotRect::single({6, 20}));

        t.finger.release();
        CHECK(t.slots().at({1, 25}) == dragged);
        CHECK(t.slots().at({6, 20}) == empty);
        CHECK(t.context.workspace.cursor() == SlotPosition{1, 25});
        CHECK(t.context.workspace.selection() == SlotRect::single({1, 25}));
        CHECK_FALSE(t.grid.shownPicture().liftedFrom.has_value());
        checkBlockIsAt(t.slots(), 3, 12);

        t.context.workspace.undo();
        CHECK(t.slots().at({6, 20}) == dragged);
        CHECK(t.slots().at({1, 25}) == empty);
    }
}

TEST_CASE("a filled slot in the selection takes the whole selection along")
{
    GridWithBlock t;
    t.finger.press(t.centreOf({4, 13}));
    t.finger.dragTo(t.centreOf({2, 20}));
    CHECK(t.grid.shownPicture().selection == blockAt(1, 19));
    CHECK(t.grid.shownPicture().liftedFrom == GridWithBlock::block);
    checkOnlyBlockIsAt(t.grid.shownPicture().slots, 1, 19);
    checkOnlyBlockIsAt(t.slots(), 3, 12);

    t.finger.release();
    CHECK(t.context.workspace.selection() == blockAt(1, 19));
    CHECK(t.context.workspace.cursor() == SlotPosition{1, 19});
    checkOnlyBlockIsAt(t.slots(), 1, 19);

    t.context.workspace.undo();
    checkOnlyBlockIsAt(t.slots(), 3, 12);
}

TEST_CASE("the cursor ends on the top left slot of a dragged selection, wherever it was before")
{
    GridWithBlock t;
    t.tap({4, 14});
    t.context.workspace.selectAll();
    REQUIRE(t.context.workspace.cursor() == SlotPosition{4, 14});
    t.drag({4, 14}, {4, 20}); // All of the grid cannot go anywhere, so nothing changes.
    CHECK(t.context.workspace.cursor() == SlotPosition{4, 14});

    t.context.workspace.selectTrack();
    t.drag({4, 14}, {6, 14});
    CHECK(t.context.workspace.selection() == SlotRect::wholeTrack(6));
    CHECK(t.context.workspace.cursor() == SlotPosition{6, 0});
}

TEST_CASE("a dragged block stops at every edge, so nothing is lost")
{
    struct Case {
        std::string direction;
        juce::Point<float> to;
        int track, step;
    };
    const auto middle = TestGrid{}.centreOf({3, 12});
    for (const auto& [direction, to, track, step] :
         {Case{"left", {-900, middle.y}, 3, 0}, Case{"right", {9000, middle.y}, 3, 29},
          Case{"up", {middle.x, -900}, 0, 12}, Case{"down", {middle.x, 9000}, trackCount - 2, 12},
          Case{"top left", {-900, -900}, 0, 0}, Case{"bottom right", {9000, 9000}, trackCount - 2, 29}}) {
        CAPTURE(direction);
        GridWithBlock t;
        t.finger.press(t.centreOf({3, 12}));
        t.finger.dragTo(to);
        CHECK(t.grid.shownPicture().selection == blockAt(track, step));
        checkOnlyBlockIsAt(t.grid.shownPicture().slots, track, step);
        t.finger.release();
        CHECK(t.context.workspace.selection() == blockAt(track, step));
        checkOnlyBlockIsAt(t.slots(), track, step);
    }
}

TEST_CASE("a block slides along an edge it is touching")
{
    GridWithBlock t;
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo({9000, t.centreOf({3, 12}).y});
    t.finger.dragTo({9000, t.centreOf({6, 12}).y});
    CHECK(t.grid.shownPicture().selection == blockAt(6, 29));
}

TEST_CASE("a dropped block replaces notes, its gaps erase nothing, and notes on the way are safe")
{
    GridWithBlock t;
    const Note underNote{.pitch = Pitch{50}}, underGap{.pitch = Pitch{52}}, onTheWay{.pitch = Pitch{53}};
    t.put({3, 22}, underNote);
    t.put({3, 23}, underGap);
    t.put({3, 17}, onTheWay);
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 17}));
    t.finger.dragTo(t.centreOf({3, 22}));
    t.finger.release();
    CHECK(t.slots().at({3, 22}) == Slot{low});
    CHECK(t.slots().at({3, 23}) == Slot{underGap});
    CHECK(t.slots().at({3, 17}) == Slot{onTheWay});
}

TEST_CASE("a drag that comes back to where it began changes nothing, and is not a tap either")
{
    GridWithBlock t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    for (const SlotPosition from : {SlotPosition{4, 13}, SlotPosition{0, 0}}) {
        t.finger.press(t.centreOf(from));
        t.finger.dragTo(t.centreOf({6, 20}));
        t.finger.dragTo(t.centreOf(from));
        t.finger.release();
        CHECK(t.context.workspace.selection() == GridWithBlock::block);
        CHECK(t.context.workspace.playhead().step == 0);
        checkOnlyBlockIsAt(t.slots(), 3, 12);
    }
}

TEST_CASE("a tap never moves anything, and ends the selection only when it lets go")
{
    GridWithBlock t;
    t.finger.press(t.centreOf({4, 13}));
    t.finger.dragTo(t.centreOf({4, 13}) + juce::Point{12.0f, -10.0f}); // Still the same slot.
    CHECK(t.context.workspace.selection() == GridWithBlock::block);
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::single({4, 13}));
    checkOnlyBlockIsAt(t.slots(), 3, 12);
}

TEST_CASE("a block lands where it is let go, also when only the release says where")
{
    GridWithBlock t;
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 14}));
    t.finger.releaseAt(t.centreOf({5, 16}));
    CHECK(t.context.workspace.selection() == blockAt(5, 16));
    checkOnlyBlockIsAt(t.slots(), 5, 16);

    t.finger.press(t.centreOf({5, 16}));
    t.finger.releaseAt(t.centreOf({3, 12}));
    checkOnlyBlockIsAt(t.slots(), 3, 12);
}

TEST_CASE("escape puts a dragged block back, also with other keys still held")
{
    using Mods = juce::ModifierKeys;
    for (const auto held : {static_cast<int>(Mods::noModifiers), static_cast<int>(Mods::shiftModifier),
                            static_cast<int>(Mods::ctrlModifier), static_cast<int>(Mods::altModifier),
                            static_cast<int>(Mods::commandModifier), Mods::shiftModifier | Mods::ctrlModifier}) {
        CAPTURE(held);
        GridWithBlock t;
        t.finger.held = Mods{Mods::leftButtonModifier | held};
        t.finger.press(t.centreOf({3, 12}));
        t.finger.dragTo(t.centreOf({0, 0}));
        t.type(KeyPress{KeyPress::escapeKey, Mods{held}, 0});
        CHECK(t.grid.shownPicture().selection == GridWithBlock::block);
        CHECK_FALSE(t.grid.shownPicture().liftedFrom.has_value());

        t.finger.dragTo(t.centreOf({0, 1}));
        t.finger.release();
        CHECK(t.context.workspace.selection() == GridWithBlock::block);
        checkOnlyBlockIsAt(t.slots(), 3, 12);
    }
}

TEST_CASE("keys wait until a drag is over, because it shows what is not there yet")
{
    constexpr auto command = juce::ModifierKeys::commandModifier;
    for (const auto& key : {KeyPress{KeyPress::deleteKey}, KeyPress{KeyPress::backspaceKey}, KeyPress{'x', command, 0},
                            KeyPress{'c', command, 0}, KeyPress{'v', command, 0}, KeyPress{'z', command, 0},
                            KeyPress{'a', command, 0}, KeyPress{KeyPress::downKey}, KeyPress{KeyPress::rightKey}}) {
        CAPTURE(key.getTextDescription());
        GridWithBlock t;
        t.context.workspace.selectAll();
        t.finger.changeKeys(juce::ModifierKeys::shiftModifier);
        t.finger.press(t.centreOf({0, 0})); // A new selection box, around nothing.
        t.finger.dragTo(t.centreOf({1, 1}));
        t.type(key);
        checkOnlyBlockIsAt(t.slots(), 3, 12);
        CHECK_FALSE(t.context.workspace.canPaste());
        t.finger.release();
        CHECK(t.context.workspace.selection() == SlotRect::spanning({0, 0}, {1, 1}));

        t.finger.changeKeys(0);
        t.finger.press(t.centreOf({3, 12})); // A note that is not selected.
        t.finger.dragTo(t.centreOf({6, 20}));
        t.type(key);
        t.finger.release();
        CHECK(t.slots().at({6, 20}) == Slot{low});
        CHECK(t.slots().at({3, 12}) == empty);
        CHECK(filledSlots(t.slots()) == 3);
    }
}

TEST_CASE("during a drag no key gets past the grid but the one for Play")
{
    GridWithBlock t;
    const KeyPress noteKey{'a'}, play{KeyPress::spaceKey};
    CHECK_FALSE(t.grid.keyPressed(noteKey));
    t.finger.press(t.centreOf({3, 12}));
    CHECK_FALSE(t.grid.keyPressed(noteKey));
    t.finger.dragTo(t.centreOf({3, 14}));
    CHECK(t.grid.keyPressed(noteKey));
    CHECK_FALSE(t.grid.keyPressed(play));
    t.finger.release();
    CHECK_FALSE(t.grid.keyPressed(noteKey));
}

TEST_CASE("a button that changes the selection ends the drag, and nothing moves")
{
    using Button = void (*)(Workspace&);
    for (const Button button :
         {Button{[](Workspace& w) { w.stepForward(); }}, Button{[](Workspace& w) { w.selectAll(); }},
          Button{[](Workspace& w) { w.selectTrack(); }}}) {
        GridWithBlock t;
        t.finger.press(t.centreOf({3, 12}));
        t.finger.dragTo(t.centreOf({3, 14}));
        button(t.context.workspace);
        const auto selection = t.context.workspace.selection();
        CHECK(selection != GridWithBlock::block);
        CHECK_FALSE(t.grid.shownPicture().liftedFrom.has_value());

        t.finger.dragTo(t.centreOf({3, 16}));
        t.finger.release();
        CHECK(t.context.workspace.selection() == selection);
        CHECK(t.grid.shownPicture().selection == selection);
        checkOnlyBlockIsAt(t.slots(), 3, 12);
    }
}

TEST_CASE("a Note Grid drag during Pattern Select edits the visible column until release")
{
    TestGrid t;
    auto& workspace = t.context.workspace;
    const SlotPosition from{3, 12}, to{3, 13};
    const int first = workspace.shownPlace(), second = t.addColumn();
    workspace.showPlace(second);
    t.put(from, high);
    workspace.showPlace(first);
    t.put(from, low);
    workspace.setLooping(false);
    workspace.setDragAction(DragAction::move);
    workspace.beginPatternSelection();
    t.playUntilHeard(second);
    REQUIRE(workspace.openPatternSelection());
    REQUIRE(workspace.shownPlace() == first);

    t.finger.press(t.centreOf(from));
    CHECK_FALSE(workspace.isHalfDone());
    CHECK(workspace.shownPlace() == first);
    t.finger.dragTo(t.centreOf(to));
    t.finger.release();
    CHECK(t.slotsAt(first).at(from) == empty);
    CHECK(t.slotsAt(first).at(to) == Slot{low});
    CHECK(t.slotsAt(second).at(from) == Slot{high});
    CHECK(t.slotsAt(second).at(to) == empty);
    CHECK(workspace.shownPlace() == second);
}

TEST_CASE("a note lands in the column on screen when the song moves on, and then the grid catches up")
{
    GridWithBlock t;
    const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 13}));
    t.playUntilHeard(second);
    CHECK(t.context.workspace.shownPlace() == first);
    t.finger.dragTo(t.centreOf({3, 15}));
    t.finger.release();

    checkOnlyBlockIsAt(t.slotsAt(first), 3, 15);
    CHECK(filledSlots(t.slotsAt(second)) == 0);
    CHECK(t.context.workspace.shownPlace() == second);
    CHECK(filledSlots(t.grid.shownPicture().slots) == 0);
}

TEST_CASE("a press ends without effect when its column goes off the screen")
{
    const SlotPosition note{3, 12}, gap{3, 13};
    for (const auto from : {note, gap})
        for (const auto to : {from, SlotPosition{6, 20}}) { // A tap, and then a drag.
            CAPTURE(from.step);
            CAPTURE(to.step);
            GridWithBlock t;
            const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
            t.context.workspace.showPlace(second);
            t.put({0, 0}, high);
            t.context.workspace.showPlace(first);

            t.finger.press(t.centreOf(from));
            t.finger.dragTo(t.centreOf(to));
            t.context.workspace.undo(); // Shows what it changed, which is in the second column.
            REQUIRE(t.context.workspace.shownPlace() == second);
            t.finger.dragTo(t.centreOf({7, 7}));
            t.finger.release();

            CHECK(t.context.workspace.selection() == GridWithBlock::block);
            CHECK(filledSlots(t.slots()) == 0);
            checkOnlyBlockIsAt(t.slotsAt(first), 3, 12);
        }
}

TEST_CASE("a drag goes on when its column moves to another place in the song")
{
    GridWithBlock t;
    t.context.workspace.togglePlay(); // Then the screen stays with its column, wherever that goes.
    t.hear(1000);
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 14}));
    REQUIRE(t.context.workspace.change(addColumn(0)));
    REQUIRE(t.context.workspace.shownPlace() == 1);
    t.finger.release();
    checkOnlyBlockIsAt(t.slots(), 3, 14);
}

TEST_CASE("a plain mouse drag swaps a note or a selected gap in preview and in one edit")
{
    for (const auto& [source, selected] : {std::pair{Slot{low}, false}, {Slot{low}, true}, {empty, true}}) {
        GridWithBlock t;
        t.put({6, 20}, source);
        t.put({1, 25}, high);
        if (selected)
            t.context.workspace.select(SlotRect::single({6, 20}));
        t.finger.press(t.centreOf({6, 20}));
        t.finger.dragTo(t.centreOf({1, 25}));
        CHECK(t.grid.shownPicture().slots.at({6, 20}) == Slot{high});
        CHECK(t.grid.shownPicture().slots.at({1, 25}) == source);
        CHECK(t.slots().at({1, 25}) == Slot{high});
        t.finger.release();
        CHECK(t.slots().at({6, 20}) == Slot{high});
        CHECK(t.slots().at({1, 25}) == source);
        checkBlockIsAt(t.slots(), 3, 12);
        t.context.workspace.undo();
        CHECK(t.slots().at({6, 20}) == source);
        CHECK(t.slots().at({1, 25}) == Slot{high});
    }
}

TEST_CASE("plain drag outside the note selection draws a box without changing slots")
{
    const SlotPosition from{6, 20};
    for (const SlotPosition to : {SlotPosition{1, 5}, SlotPosition{9, 25}}) {
        GridWithBlock t;
        t.put(to, high);
        const auto before = t.slots();
        const auto box = SlotRect::spanning(from, to);
        t.finger.press(t.centreOf(from));
        t.finger.dragTo(t.centreOf(to));
        CHECK(t.grid.shownPicture().selection == box);
        CHECK(t.grid.shownPicture().slots == before);
        t.finger.release();
        CHECK(t.context.workspace.selection() == box);
        CHECK(t.slots() == before);
    }
}

TEST_CASE("disjoint drag previews overlap, cancels and clamps both clusters together")
{
    TestGrid t;
    t.put({0, 0}, low);
    t.put({0, 1}, Stop{});
    t.put({0, 2}, high);
    t.put({0, 3}, PatternBreak{});
    auto& w = t.context.workspace;
    CellSelection cells;
    cells.click({2, 0}, false, true);
    w.selectCells(cells);
    t.finger.press(t.centreOf({0, 0}));
    t.finger.dragTo(t.centreOf({0, 2}));
    CHECK(t.grid.shownPicture().slots.at({0, 2}) == Slot{low});
    CHECK(t.grid.shownPicture().slots.at({0, 4}) == Slot{high});
    CHECK(t.grid.shownPicture().slots.at({0, 3}) == Slot{PatternBreak{}});
    CHECK(t.slots().at({0, 2}) == Slot{high});
    t.type(KeyPress{KeyPress::escapeKey});
    t.finger.release();
    CHECK(w.selectedCells() == cells);
    CHECK(t.slots().at({0, 0}) == Slot{low});
    t.finger.press(t.centreOf({0, 0}));
    t.finger.dragTo(t.centreOf({0, 31}));
    t.finger.release();
    CHECK(t.slots().at({0, 29}) == Slot{low});
    CHECK(t.slots().at({0, 31}) == Slot{high});
    CHECK(t.slots().at({0, 1}) == Slot{Stop{}});
    CHECK(w.selectedCells().contains(29, 0));
    CHECK_FALSE(w.selectedCells().contains(30, 0));
    w.undo();
    CHECK(t.slots().at({0, 0}) == Slot{low});
    CHECK(t.slots().at({0, 2}) == Slot{high});
}

TEST_CASE("disjoint selection stays put in the preview of an identical swap")
{
    TestGrid t;
    t.put({6, 20}, low);
    t.put({1, 25}, low);
    CellSelection cells;
    cells.click({1, 1}, false, true);
    t.context.workspace.selectCells(cells);
    t.finger.press(t.centreOf({6, 20}));
    t.finger.dragTo(t.centreOf({1, 25}));
    CHECK_FALSE(t.grid.shownPicture().liftedFrom);
    CHECK(t.grid.shownPicture().selection == t.context.workspace.selection());
    t.finger.release();
    CHECK(t.context.workspace.selectedCells() == cells);
}

TEST_CASE("disjoint Forward Delete skips the unselected note")
{
    TestGrid t;
    for (int step : {0, 1, 2})
        t.put({0, step}, low);
    CellSelection cells{{0, 0, 3, 1}};
    cells.click({1, 0}, false, true);
    t.context.workspace.selectCells(cells);
    const auto before = t.slots();
    t.type(KeyPress{KeyPress::deleteKey});
    CHECK(filledSlots(t.slots()) == 1);
    CHECK(t.slots().at({0, 1}) == Slot{low});
    t.context.workspace.undo();
    CHECK(t.slots() == before);
}

TEST_CASE("Offset conflicts resolve in the drag preview and undo with the drop")
{
    TestGrid t;
    const Note late{.offset = NoteOffset{6}};
    t.put({2, 4}, late);
    t.put({2, 8}, late);
    t.put({2, 10}, high);
    const auto before = t.slots();
    t.finger.press(t.centreOf({2, 4}));
    t.finger.dragTo(t.centreOf({2, 9}));
    const auto preview = t.grid.shownPicture().slots;
    CHECK(preview.at({2, 8}) == Slot{Note{}});
    CHECK(preview.at({2, 9}) == Slot{Note{}});
    CHECK(t.slots() == before);
    t.finger.release();
    CHECK(t.slots() == preview);
    t.context.workspace.undo();
    CHECK(t.slots() == before);
}
