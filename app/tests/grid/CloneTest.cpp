// Clone puts a copy of the selected slots on the pointer, and a click in the grid places it.

#include "Drawing.h"
#include "../HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}}, other{.pitch = Pitch{72}}, inTheWay{.pitch = Pitch{48}};
constexpr SlotPosition source{2, 6}, onTheWay{4, 11}, target{8, 17};
constexpr SlotRect block{.track = 2, .step = 6, .tracks = 3, .steps = 4};

SlotRect at(SlotRect rect, SlotPosition topLeft)
{
    rect.track = topLeft.track;
    rect.step = topLeft.step;
    return rect;
}

SlotGrid withCopyAt(SlotGrid slots, const SlotRect& copied, SlotPosition topLeft)
{
    const auto before = slots;
    for (int track = 0; track < copied.tracks; ++track)
        for (int step = 0; step < copied.steps; ++step)
            if (const auto& slot = before.at({copied.track + track, copied.step + step});
                !std::holds_alternative<Empty>(slot))
                slots.at({topLeft.track + track, topLeft.step + step}) = slot;
    return slots;
}

// Three tracks with two notes and a stop. Either all of it is selected, or its first note.
struct CloneGrid : test::TestGrid {
    explicit CloneGrid(bool isBlock = false, bool isPlaying = false)
        : copied(isBlock ? block : SlotRect::single(source))
    {
        put(source, note);
        put({3, 7}, Stop{});
        put({4, 9}, other);
        put({target.track, target.step + 1}, inTheWay); // Under a gap of the block.
        put({target.track + 1, target.step + 1}, inTheWay);
        workspace.select(copied);
        if (isPlaying) {
            workspace.togglePlay();
            hear(3000);
        }
        songBefore = context.editor.snapshot();
        slotsBefore = slots();
        pictureBefore = image();
    }

    void pressClone()
    {
        workspace.pressClone();
        REQUIRE(workspace.isCloning());
    }
    void hover(SlotPosition slot) { finger.moveWithNothingPressed(centreOf(slot)); }
    juce::Image image() const { return test::drawGrid(grid.shownPicture()); }

    // What the grid promises before the click.
    void checkShowsCopyAt(SlotPosition topLeft) const
    {
        const auto& picture = grid.shownPicture();
        CHECK(picture.landsAsCopy);
        CHECK(picture.liftedFrom == copied);
        CHECK(picture.selection == at(copied, topLeft));
        CHECK(picture.slots == withCopyAt(slotsBefore, copied, topLeft));
        CHECK(context.editor.snapshot() == songBefore); // Nothing changes before the click.
    }
    void checkShowsNoCopy() const
    {
        CHECK_FALSE(grid.shownPicture().landsAsCopy);
        CHECK_FALSE(grid.shownPicture().liftedFrom);
        CHECK(grid.shownPicture().slots == slotsBefore);
        CHECK(grid.shownPicture().selection == copied);
    }
    void checkNothingHappened()
    {
        CHECK_FALSE(workspace.isHalfDone());
        CHECK_FALSE(workspace.isDragging());
        checkShowsNoCopy();
        CHECK(context.editor.snapshot() == songBefore);
        CHECK(workspace.selection() == copied);
        CHECK(grid.getMouseCursor() == juce::MouseCursor::NormalCursor);
    }
    void checkIsPlacedAt(SlotPosition topLeft)
    {
        CHECK(slots() == withCopyAt(slotsBefore, copied, topLeft));
        CHECK_FALSE(workspace.isHalfDone());
        CHECK_FALSE(workspace.isDragging());
        CHECK(workspace.selection() == at(copied, topLeft));
        CHECK(workspace.cursor() == topLeft);
        CHECK_FALSE(grid.shownPicture().landsAsCopy);
        CHECK(grid.getMouseCursor() == juce::MouseCursor::NormalCursor);
    }

    Workspace& workspace = context.workspace;
    SlotRect copied;
    std::shared_ptr<const Song> songBefore;
    SlotGrid slotsBefore;
    juce::Image pictureBefore;
};

// Each way of having one or several notes on the pointer.
void forEachCopy(const std::function<void(CloneGrid&)>& check)
{
    for (const bool isBlock : {false, true})
        for (const bool isPlaying : {false, true}) {
            CAPTURE(isBlock);
            CAPTURE(isPlaying);
            CloneGrid t{isBlock, isPlaying};
            t.pressClone();
            check(t);
        }
}
} // namespace

TEST_CASE("the copy follows the pointer over the grid and is gone beside it")
{
    forEachCopy([](CloneGrid& t) {
        t.checkShowsNoCopy(); // The pointer is still on the button.
        for (const auto slot : {source, onTheWay, target}) {
            t.hover(slot);
            t.checkShowsCopyAt(slot);
            CHECK(t.grid.getMouseCursor() == juce::MouseCursor::CopyingCursor);
        }
        t.hear(2000);
        t.checkShowsCopyAt(target);
        t.finger.leave();
        t.checkShowsNoCopy();
        t.hover(onTheWay);
        t.checkShowsCopyAt(onTheWay);
        t.finger.moveWithNothingPressed(t.grid.slotPlaces().trackLabel(3).getCentre());
        t.checkShowsNoCopy();
        CHECK(t.workspace.isCloning());
    });
}

TEST_CASE("a click places the copy as one step to undo, and the selection goes with it")
{
    forEachCopy([](CloneGrid& t) {
        t.hover(onTheWay);
        t.hover(target);
        t.finger.press(t.centreOf(target));
        t.checkShowsCopyAt(target); // It lands when the button is let go.
        t.finger.release();
        t.checkIsPlacedAt(target);
        t.workspace.undo();
        CHECK(*t.context.editor.snapshot() == *t.songBefore);
        CHECK(t.workspace.selection() == at(t.copied, target)); // As after a drag.
    });
}

TEST_CASE("a finger, which nothing follows, shows the copy where it touches and places it where it lifts")
{
    forEachCopy([](CloneGrid& t) {
        t.finger.press(t.centreOf(onTheWay));
        t.checkShowsCopyAt(onTheWay);
        t.finger.dragTo(t.centreOf(target));
        t.checkShowsCopyAt(target);
        t.finger.release();
        t.checkIsPlacedAt(target);
    });
}

TEST_CASE("the copy stops at the edges of the grid, as in a drag")
{
    for (const bool isLetGoBeside : {false, true}) {
        CAPTURE(isLetGoBeside);
        CloneGrid t{true};
        t.pressClone();
        const SlotPosition last{trackCount - block.tracks, stepCount - block.steps};
        t.hover(test::lastSlot);
        t.checkShowsCopyAt(last);
        t.finger.press(t.centreOf(test::lastSlot));
        const auto beside = juce::Point{t.grid.getWidth() + 40, t.grid.getHeight() + 40}.toFloat();
        t.finger.releaseAt(isLetGoBeside ? beside : t.centreOf(test::lastSlot));
        t.checkIsPlacedAt(last);
    }
}

TEST_CASE("the gaps of the copy leave the notes under them alone, whatever the switch for pasting says")
{
    for (const bool gapsErase : {false, true}) {
        CAPTURE(gapsErase);
        CloneGrid t{true};
        t.context.toggles.set(Toggle::pastedGapsErase, gapsErase);
        t.pressClone();
        t.hover(target);
        t.checkShowsCopyAt(target);
        t.tap(target);
        t.checkIsPlacedAt(target);
        CHECK(t.slots().at({target.track, target.step + 1}) == Slot{inTheWay});  // Under a gap.
        CHECK(t.slots().at({target.track + 1, target.step + 1}) == Slot{Stop{}}); // Under the stop.
    }
}

TEST_CASE("a click where the original is ends Clone and changes nothing")
{
    forEachCopy([](CloneGrid& t) {
        const auto step = t.context.editor.undoStepNumber();
        t.hover(source);
        t.tap(source);
        t.checkNothingHappened();
        CHECK(t.context.editor.undoStepNumber() == step);
    });
}

TEST_CASE("whatever ends Clone puts the copy away and changes nothing, also while the button is down")
{
    struct Cancel {
        std::string name;
        std::function<void(CloneGrid&)> happens;
        bool canComeDuringPress = true;
    };
    const std::vector<Cancel> cancels{
        {"Escape", [](auto& t) { t.type(KeyPress{KeyPress::escapeKey}); }},
        {"a panel that opens", [](auto& t) { t.workspace.cancelHalfDone(); }}, // As the page does.
        {"a second press", [](auto& t) { t.workspace.pressClone(); }, false},
        {"a right click",
         [](auto& t) {
             t.finger.held = Mods{Mods::rightButtonModifier};
             t.tap(source); // It would erase this note.
             t.finger.held = Mods{Mods::leftButtonModifier};
         },
         false},
    };
    for (const auto& cancel : cancels)
        forEachCopy([&](CloneGrid& t) {
            CAPTURE(cancel.name);
            t.hover(target);
            cancel.happens(t);
            t.checkNothingHappened();
            if (!t.workspace.isPlaying())
                CHECK(test::largestDifference(t.image(), t.pictureBefore) == 0);
            t.hover(onTheWay);
            t.checkNothingHappened();
            if (!cancel.canComeDuringPress)
                return;
            t.pressClone();
            t.finger.press(t.centreOf(target));
            cancel.happens(t);
            t.checkNothingHappened();
            t.finger.release();
            t.checkNothingHappened();
        });
}

TEST_CASE("the middle button and the number of a track place no copy and leave it on the pointer")
{
    CloneGrid t;
    t.pressClone();
    t.finger.held = Mods{Mods::middleButtonModifier};
    t.drag(source, target);
    t.finger.held = Mods{Mods::leftButtonModifier};
    t.finger.press(t.grid.slotPlaces().trackLabel(3).getCentre());
    t.finger.release();
    CHECK(t.context.editor.snapshot() == t.songBefore);
    CHECK(t.workspace.selection() == t.copied);
    CHECK(t.workspace.isCloning());
    t.tap(target);
    t.checkIsPlacedAt(target);
}

TEST_CASE("keys that are held and the Move/Copy button make no difference to a copy on the pointer")
{
    for (const int keys : {static_cast<int>(Mods::shiftModifier), static_cast<int>(Mods::altModifier),
#if JUCE_MAC
                           static_cast<int>(Mods::commandModifier)
#else
                           static_cast<int>(Mods::ctrlModifier)
#endif
         })
        for (const auto button : {DragAction::move, DragAction::copy}) {
            CAPTURE(keys);
            CAPTURE((button == DragAction::copy));
            CloneGrid t{true};
            t.workspace.setDragAction(button);
            t.pressClone();
            t.finger.held = Mods{Mods::leftButtonModifier | keys};
            t.finger.press(t.centreOf(target));
            t.checkShowsCopyAt(target);
            t.finger.changeKeys(Mods::noModifiers);
            t.checkShowsCopyAt(target);
            t.finger.release();
            t.checkIsPlacedAt(target);
        }
}

TEST_CASE("the copy goes into the pattern on screen, although the song has moved on, and then the grid catches up")
{
    CloneGrid t{true};
    t.addColumn();
    t.slotsBefore = t.slots();
    t.workspace.togglePlay();
    t.pressClone();
    t.playUntilHeard(1);
    CHECK(t.workspace.shownPlace() == 0);
    t.hover(target);
    t.tap(target);
    CHECK(t.slotsAt(0) == withCopyAt(t.slotsBefore, t.copied, target));
    CHECK(t.slotsAt(1) == SlotGrid{});
    CHECK(t.workspace.shownPlace() == 1);
}

TEST_CASE("a drag right after the click moves the new copy")
{
    CloneGrid t;
    t.pressClone();
    t.tap(target);
    t.finger.press(t.centreOf(target), 200); // As fast as a double click.
    t.finger.dragTo(t.centreOf(onTheWay));
    t.finger.release();
    CHECK(t.slots() == withCopyAt(t.slotsBefore, t.copied, onTheWay));
}

TEST_CASE("the pointer changes at once with Clone and with Escape, while the mouse stands still")
{
    struct PointerOnScreen final : juce::LookAndFeel_V4 {
        juce::MouseCursor getMouseCursorFor(juce::Component& component) override
        {
            return shown = juce::LookAndFeel_V4::getMouseCursorFor(component);
        }
        juce::MouseCursor shown;
    };
    CloneGrid t;
    PointerOnScreen pointer;
    t.grid.setLookAndFeel(&pointer);
    {
        test::HiddenWindow window{t.grid};
        window.releaseAt(t.grid, t.centreOf(target), 5000); // It only moves there.
        CHECK(pointer.shown == juce::MouseCursor::NormalCursor);
        t.pressClone(); // As with Return on the button.
        CHECK(pointer.shown == juce::MouseCursor::CopyingCursor);
        t.checkShowsCopyAt(target);
        window.getPeer()->handleKeyPress(KeyPress{KeyPress::escapeKey});
        CHECK(pointer.shown == juce::MouseCursor::NormalCursor);
        t.checkNothingHappened();
    }
    t.grid.setLookAndFeel(nullptr);
}

TEST_CASE("disjoint Clone Right keeps the originals and copies past the last cluster")
{
    test::TestGrid t;
    t.put({0, 2}, note);
    t.put({0, 4}, other);
    t.put({0, 3}, inTheWay);
    t.put({0, 7}, inTheWay);
    auto& w = t.context.workspace;
    CellSelection cells{{4, 0, 1, 1}};
    cells.select({1, 0, 2, 1}, {1, 0}, true);
    w.selectCells(cells);
    const auto before = t.slots();
    SUBCASE("Clone and the Right arrow")
    {
        w.pressClone();
        t.type(KeyPress{KeyPress::rightKey});
        CHECK_FALSE(w.isCloning());
    }
    SUBCASE("Clone to the right") { w.cloneToTheRight(); }
    auto expected = before;
    expected.at({0, 6}) = note;
    expected.at({0, 8}) = other;
    CHECK(t.slots() == expected);
    CHECK(w.selectedCells() == cells.translated(4, 0));
    w.undo();
    CHECK(t.slots() == before);
    CHECK(w.selectedCells() == cells);
    w.redo();
    CHECK(t.slots() == expected);
    CHECK(w.selectedCells() == cells.translated(4, 0));
}

TEST_CASE("disjoint Clone Left at the edge keeps only the cluster that fits")
{
    test::TestGrid t;
    t.put({0, 2}, note);
    t.put({0, 4}, other);
    auto& w = t.context.workspace;
    CellSelection cells{{4, 0, 1, 1}};
    cells.select({1, 0, 2, 1}, {1, 0}, true);
    w.selectCells(cells);
    const auto before = t.slots();
    w.pressClone();
    t.type(KeyPress{KeyPress::leftKey});
    CHECK(t.slots().at({0, 0}) == Slot{other});
    CHECK(w.selectedCells() == CellSelection{});
    w.undo();
    CHECK(t.slots() == before);
    CHECK(w.selectedCells() == cells);
}
