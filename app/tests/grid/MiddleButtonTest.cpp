// A drag with the middle button clones, as one with Ctrl does. A click with it does nothing.

#include "../HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, right = Mods::rightButtonModifier;
constexpr SlotPosition source{2, 6}, target{5, 9};
const Note note{.pitch = Pitch{60}};
const Slot empty{Empty{}};

struct MiddleGrid : test::TestGrid {
    explicit MiddleGrid(const Slot& slot = note)
    {
        put(source, slot);
        context.workspace.select(SlotRect::single({0, 0}));
        finger.held = Mods{middle};
    }
    std::shared_ptr<const Song> song() const { return context.editor.snapshot(); }
};
} // namespace

TEST_CASE("a drag with the middle button clones what is in the slot, whatever the Move/Copy button says")
{
    for (const auto& dragged : {Slot{note}, Slot{Stop{}}, Slot{PatternBreak{}}})
        for (const auto button : {DragAction::move, DragAction::copy}) {
            MiddleGrid t{dragged};
            t.context.workspace.setDragAction(button);
            const auto before = t.song();
            t.finger.press(t.centreOf(source));
            t.finger.dragTo(t.centreOf(target));
            CHECK(t.song() == before); // Nothing changes before the release.
            CHECK(t.grid.shownPicture().landsAsCopy);
            CHECK(t.grid.getMouseCursor() == juce::MouseCursor::CopyingCursor);
            t.finger.release();
            CHECK(t.slots().at(source) == dragged);
            CHECK(t.slots().at(target) == dragged);
            CHECK(t.context.workspace.selection() == SlotRect::single(target));
            t.context.workspace.undo();
            CHECK(*t.song() == *before);
        }
}

TEST_CASE("the middle button takes the whole selection along, and only the note when that is outside of it")
{
    const Note other{.pitch = Pitch{72}};
    for (const bool isSelected : {true, false}) {
        CAPTURE(isSelected);
        MiddleGrid t;
        t.put({source.track + 1, source.step + 2}, other);
        const auto area = SlotRect::spanning(source, {source.track + 1, source.step + 2});
        t.context.workspace.select(isSelected ? area : SlotRect::single({source.track + 1, source.step + 2}));
        t.drag(source, target);
        CHECK(t.slots().at(source) == Slot{note});
        CHECK(t.slots().at(target) == Slot{note});
        CHECK((t.slots().at({target.track + 1, target.step + 2}) == Slot{other}) == isSelected);
    }
}

TEST_CASE("a drag with the middle button draws a selection box from an empty slot, and with Shift from any slot")
{
    MiddleGrid t;
    const auto before = t.song();
    t.drag({1, 4}, target);
    CHECK(t.context.workspace.selection() == SlotRect::spanning({1, 4}, target));
    t.dragHolding(middle | Mods::shiftModifier, source, target);
    CHECK(t.context.workspace.selection() == SlotRect::spanning(source, target));
    CHECK(t.song() == before);
}

TEST_CASE("a click with the middle button does nothing and makes no sound, also when the hand shakes")
{
    struct Case {
        std::string where;
        SlotPosition slot;
    };
    for (const auto& [where, slot] : {Case{"a note", source}, Case{"a stop", {8, 8}}, Case{"an empty slot", {1, 4}},
                                      Case{"a note in the selection", {9, 9}}})
        for (const float shake : {0.0f, 3.0f}) {
            CAPTURE(where);
            CAPTURE(shake);
            MiddleGrid t;
            t.put({8, 8}, Stop{});
            t.put({9, 9}, note);
            t.context.workspace.select(SlotRect::spanning({9, 9}, {10, 12}));
            const auto before = t.song();
            const auto selection = t.context.workspace.selection();
            const auto cursor = t.context.workspace.cursor();
            const auto rim = t.grid.slotPlaces().slot(slot).getTopLeft() + juce::Point{1.0f, 1.0f};
            t.finger.press(rim);
            CHECK_FALSE(t.isSounding());
            t.finger.dragTo(rim - juce::Point{shake, shake}); // Over the rim, into other slots.
            t.finger.release();
            CHECK_FALSE(t.isSounding());
            CHECK(t.song() == before);
            CHECK(t.context.workspace.selection() == selection);
            CHECK(t.context.workspace.cursor() == cursor);
        }
}

TEST_CASE("a click with the middle button on the number of a track selects nothing")
{
    MiddleGrid t;
    const auto label = t.centreOf({3, 0}).withX(4);
    t.finger.press(label);
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    t.finger.held = Mods{left};
    t.finger.press(label);
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::wholeTrack(3));
}

TEST_CASE("a click with the middle button is not the first half of a click and another press")
{
    MiddleGrid t;
    t.tap(source);
    t.finger.held = Mods{left};
    t.finger.press(t.centreOf(source), 200);
    t.finger.dragTo(t.centreOf(target));
    t.finger.release();
    CHECK(t.slots().at(source) == empty); // Moved, because the button is on Move.
}

TEST_CASE("the button that began the press counts, and one that comes down after it changes nothing")
{
    struct Case {
        int first, second;
        bool stays;
    };
    for (const auto& [first, second, stays] : {Case{left, middle, false}, Case{left, right, false},
                                               Case{middle, left, true}, Case{middle, right, true}})
        for (const bool firstGoesUpFirst : {true, false}) {
            CAPTURE(first);
            CAPTURE(second);
            CAPTURE(firstGoesUpFirst);
            MiddleGrid t;
            t.finger.held = Mods{first};
            t.finger.press(t.centreOf(source));
            t.finger.held = Mods{first | second};
            t.finger.dragTo(t.centreOf({3, 7}));
            t.finger.held = Mods{firstGoesUpFirst ? second : first};
            t.finger.dragTo(t.centreOf(target));
            t.finger.release(); // JUCE says so once all buttons are up.
            CHECK(t.slots().at(target) == Slot{note});
            CHECK((t.slots().at(source) == Slot{note}) == stays);
        }
}

TEST_CASE("Escape ends a drag with the middle button")
{
    MiddleGrid t;
    const auto before = t.song();
    t.finger.press(t.centreOf(source));
    t.finger.dragTo(t.centreOf(target));
    t.type(KeyPress{KeyPress::escapeKey});
    CHECK_FALSE(t.grid.shownPicture().landsAsCopy);
    t.finger.dragTo(t.centreOf({6, 12}));
    t.finger.release();
    CHECK(t.song() == before);
}

TEST_CASE("Tab does not take the focus away from a press, so Escape still ends the drag that follows")
{
    MiddleGrid t;
    const auto before = t.song();
    juce::Component page;
    juce::TextEditor text; // It keeps Escape for itself.
    page.setSize(t.grid.getWidth(), t.grid.getHeight() + 30);
    page.addAndMakeVisible(t.grid);
    page.addAndMakeVisible(text);
    text.setBounds(0, t.grid.getHeight(), 100, 30);
    {
        test::HiddenWindow window{page};
        window.pressAt(t.grid, t.centreOf(source), 5000);
        REQUIRE(t.grid.hasKeyboardFocus(false));
        window.getPeer()->handleKeyPress(KeyPress{KeyPress::tabKey});
        window.dragTo(t.grid, t.centreOf(target), 5100);
        window.getPeer()->handleKeyPress(KeyPress{KeyPress::escapeKey});
        window.releaseAt(t.grid, t.centreOf(target), 5200);
        CHECK(t.song() == before);

        window.getPeer()->handleKeyPress(KeyPress{KeyPress::tabKey}); // With nothing pressed, it goes on as ever.
        CHECK(text.hasKeyboardFocus(true));
    }
    page.removeAllChildren();
}
