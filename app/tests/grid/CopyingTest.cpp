#include "TestGrid.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using test::TestGrid;
using Mods = juce::ModifierKeys;

namespace {
const Note low{.pitch = Pitch{48}, .instrument = InstrumentNumber{7}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};
const Slot empty{Empty{}};
constexpr int left = Mods::leftButtonModifier;

// The song has every instrument that the notes here use. A song may refuse a note with any other.
struct SevenInstrumentGrid : TestGrid {
    SevenInstrumentGrid()
    {
        auto song = context.editor.song();
        song.instruments.resize(7);
        REQUIRE(context.editor.open(song).ok());
        settle();
    }
};

struct CopyingGrid : SevenInstrumentGrid {
    CopyingGrid() { context.workspace.setDragAction(DragAction::copy); }

    // One track from its first step, to compare with the examples in the spec.
    std::vector<Slot> steps(int track, int count) const
    {
        std::vector<Slot> result;
        for (int step = 0; step < count; ++step)
            result.push_back(pattern().at({track, step}));
        return result;
    }
};
} // namespace

TEST_CASE("with the button on Copy, one drag copies a note or a break that was not selected")
{
    for (const auto& dragged : {Slot{low}, Slot{PatternBreak{}}}) {
        CopyingGrid t;
        t.put({6, 20}, dragged);
        t.finger.press(t.centreOf({6, 20}));
        t.finger.dragTo(t.centreOf({1, 25}));
        CHECK(t.pattern().at({1, 25}) == empty); // Nothing changes before the release.
        CHECK(t.grid.shownPicture().landsAsCopy);
        CHECK(t.grid.shownPicture().pattern.at({6, 20}) == dragged);
        CHECK(t.grid.shownPicture().pattern.at({1, 25}) == dragged);

        t.finger.release();
        CHECK(t.pattern().at({6, 20}) == dragged);
        CHECK(t.pattern().at({1, 25}) == dragged);
        CHECK(t.context.workspace.cursor() == SlotPosition{1, 25});
        CHECK(t.context.workspace.selection() == SlotRect::single({1, 25}));
        CHECK_FALSE(t.grid.shownPicture().landsAsCopy);

        t.context.workspace.undo();
        CHECK(t.pattern().at({6, 20}) == dragged);
        CHECK(t.pattern().at({1, 25}) == empty);
    }
}

TEST_CASE("the button keeps its setting from one drag to the next")
{
    CopyingGrid t;
    t.put({0, 0}, low);
    t.drag({0, 0}, {1, 1});
    t.drag({1, 1}, {2, 2});
    CHECK(t.context.workspace.dragAction() == DragAction::copy);
    CHECK(t.pattern().at({0, 0}) == Slot{low});
    CHECK(t.pattern().at({1, 1}) == Slot{low});
    CHECK(t.pattern().at({2, 2}) == Slot{low});

    t.context.workspace.setDragAction(DragAction::move);
    t.dragHolding(left | Mods::ctrlModifier, {2, 2}, {3, 3}); // A key counts for one drag only.
    CHECK(t.context.workspace.dragAction() == DragAction::move);
    t.drag({3, 3}, {4, 4});
    t.drag({4, 4}, {5, 5});
    CHECK(t.pattern().at({2, 2}) == Slot{low});
    CHECK(t.pattern().at({3, 3}) == empty);
    CHECK(t.pattern().at({4, 4}) == empty);
    CHECK(t.pattern().at({5, 5}) == Slot{low});
}

TEST_CASE("Ctrl, the right button, and Option on a Mac copy whatever the button says")
{
#if JUCE_MAC
    constexpr bool optionCopies = true;
#else
    constexpr bool optionCopies = false;
#endif
    struct Case {
        std::string held;
        int modifiers;
        bool copies;
    };
    for (const auto& [held, modifiers, copies] :
         {Case{"Ctrl", left | Mods::ctrlModifier, true}, Case{"right button", Mods::rightButtonModifier, true},
          Case{"Option or Alt", left | Mods::altModifier, optionCopies}, Case{"nothing", left, false}})
        for (const auto button : {DragAction::move, DragAction::copy}) {
            CAPTURE(held);
            SevenInstrumentGrid t;
            t.context.workspace.setDragAction(button);
            t.put({2, 2}, low);
            t.dragHolding(modifiers, {2, 2}, {5, 9});
            CHECK(t.pattern().at({5, 9}) == Slot{low});
            CHECK((t.pattern().at({2, 2}) == Slot{low}) == (copies || button == DragAction::copy));
        }
}

TEST_CASE("what is held counts when the pointer first reaches another slot, and not before or after")
{
    constexpr int withCtrl = left | Mods::ctrlModifier, withShift = left | Mods::shiftModifier;
    enum class Result { moves, copies, selects };
    struct Case {
        int atPress, atFirstSlot, later;
        Result result;
    };
    for (const auto& [atPress, atFirstSlot, later, result] :
         {Case{left, withCtrl, left, Result::copies}, Case{left, withCtrl, withShift, Result::copies},
          Case{left, withShift, left, Result::selects}, Case{left, withShift, withCtrl, Result::selects},
          Case{withCtrl, left, left, Result::moves}, Case{withCtrl, left, withCtrl, Result::moves},
          Case{withShift, left, left, Result::moves}, Case{withShift, left, withShift, Result::moves}})
        for (const auto onlyTheReleaseSaysWhere : {false, true}) {
            CAPTURE(atPress);
            CAPTURE(atFirstSlot);
            CAPTURE(later);
            CAPTURE(onlyTheReleaseSaysWhere);
            SevenInstrumentGrid t;
            t.put({2, 2}, low);
            t.finger.held = Mods{atPress};
            t.finger.press(t.centreOf({2, 2}));
            t.finger.held = Mods{atFirstSlot};
            t.finger.dragTo(t.centreOf({2, 2}) + juce::Point{5.0f, 5.0f}); // Still the same slot.
            if (!onlyTheReleaseSaysWhere) {
                t.finger.dragTo(t.centreOf({2, 3}));
                t.finger.held = Mods{later};
                t.finger.dragTo(t.centreOf({4, 7}));
            }
            t.finger.releaseAt(t.centreOf({5, 9}));

            const auto selects = result == Result::selects;
            CHECK((t.pattern().at({2, 2}) == Slot{low}) == (result != Result::moves));
            CHECK((t.pattern().at({5, 9}) == Slot{low}) == !selects);
            CHECK(t.context.workspace.selection() ==
                  (selects ? SlotRect::spanning({2, 2}, {5, 9}) : SlotRect::single({5, 9})));
        }
}

TEST_CASE("the Move/Copy button also counts when the pointer first reaches another slot")
{
    SevenInstrumentGrid t;
    t.put({2, 2}, low);
    t.finger.press(t.centreOf({2, 2}));
    t.context.workspace.setDragAction(DragAction::copy);
    t.finger.dragTo(t.centreOf({2, 3}));
    t.context.workspace.setDragAction(DragAction::move);
    t.finger.dragTo(t.centreOf({5, 9}));
    t.finger.release();
    CHECK(t.pattern().at({2, 2}) == Slot{low});
    CHECK(t.pattern().at({5, 9}) == Slot{low});
}

TEST_CASE("a tap with the right button is a tap, and an empty slot begins a selection box")
{
    SevenInstrumentGrid t;
    t.put({2, 2}, low);
    t.finger.held = Mods{Mods::rightButtonModifier};
    t.tap({2, 2});
    CHECK(t.context.workspace.selection() == SlotRect::single({2, 2}));
    t.drag({4, 4}, {5, 5});
    CHECK(t.context.workspace.selection() == SlotRect::spanning({4, 4}, {5, 5}));
}

TEST_CASE("copying a selection onto part of itself, as in the first example of the spec")
{
    CopyingGrid t;
    const Slot c{Note{.pitch = Pitch{60}}}, d{Note{.pitch = Pitch{62}}}, e{Note{.pitch = Pitch{64}}},
        f{Note{.pitch = Pitch{65}}};
    t.put({0, 0}, c);
    t.put({0, 2}, d);
    t.put({0, 3}, e);
    t.put({0, 4}, f);
    t.selectBox({0, 0}, {0, 2});
    t.drag({0, 0}, {0, 2});
    CHECK(t.steps(0, 5) == std::vector<Slot>{c, empty, c, e, d});
    CHECK(t.context.workspace.selection() == SlotRect{.track = 0, .step = 2, .tracks = 1, .steps = 3});
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 2});
    t.context.workspace.undo();
    CHECK(t.steps(0, 5) == std::vector<Slot>{c, empty, d, e, f});
}

TEST_CASE("dragging a hold mark and a break, as in the second example of the spec")
{
    CopyingGrid t;
    const Slot c{Note{.pitch = Pitch{60}}}, mark{Hold{}}, end{PatternBreak{}};
    t.put({0, 0}, c);
    t.put({0, 1}, mark);
    t.put({0, 2}, mark);
    t.put({0, 3}, end);
    t.selectBox({0, 2}, {0, 3});
    t.drag({0, 2}, {0, 3});
    CHECK(t.steps(0, 5) == std::vector<Slot>{c, mark, mark, mark, end});
    t.context.workspace.undo();

    t.context.workspace.setDragAction(DragAction::move);
    t.selectBox({0, 2}, {0, 3});
    t.drag({0, 2}, {0, 3});
    CHECK(t.steps(0, 5) == std::vector<Slot>{c, mark, empty, mark, end});
}

TEST_CASE("a copied block stops at the edges, and coming back to the start copies nothing")
{
    CopyingGrid t;
    t.put({3, 12}, low);
    t.put({4, 14}, high);
    t.selectBox({3, 12}, {4, 14});
    const auto before = t.pattern();
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo({9000, 9000});
    CHECK(t.grid.shownPicture().selection == SlotRect{.track = 6, .step = 29, .tracks = 2, .steps = 3});
    t.finger.dragTo(t.centreOf({3, 12}));
    CHECK_FALSE(t.grid.shownPicture().landsAsCopy);
    t.finger.release();
    CHECK(t.pattern() == before);

    t.dragToPoint({3, 12}, {-900, -900});
    CHECK(t.pattern().at({0, 0}) == Slot{low});
    CHECK(t.pattern().at({1, 2}) == Slot{high});
    CHECK(t.pattern().at({3, 12}) == Slot{low});
}

TEST_CASE("copying by dragging leaves what Copy holds alone")
{
    CopyingGrid t;
    t.put({0, 0}, high);
    t.put({2, 2}, low);
    t.tap({0, 0});
    t.context.workspace.copy();
    t.drag({2, 2}, {5, 9});
    t.tap({7, 0});
    t.context.workspace.paste();
    CHECK(t.pattern().at({7, 0}) == Slot{high});
}
