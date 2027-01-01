#include "../HiddenWindow.h"
#include "TestGrid.h"

#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <array>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotPosition clicked{2, 6}, target{5, 9};

struct GridWithNote : test::TestGrid {
    GridWithNote() { put(clicked, note); }

    bool looksLike(const grid::GridPicture& picture) const
    {
        return grid::changedAreas(grid.slotPlaces(), picture, grid.shownPicture()).isEmpty();
    }

    // Without the click before it, a drag moves the note, because the button is on Move.
    bool dragClones()
    {
        finger.dragTo(centreOf(target));
        const auto& shown = grid.shownPicture().slots;
        return shown.at(clicked) == Slot{note} && shown.at(target) == Slot{note};
    }
};
} // namespace

TEST_CASE("a mouse double-click previews a note once and clears it on the second release")
{
    for (const auto selected : {clicked, target}) {
        CAPTURE(selected == clicked);
        GridWithNote t;
        t.context.workspace.select(SlotRect::single(selected));
        test::HiddenWindow window{t.grid};
        const auto point = t.centreOf(clicked);
        const auto before = t.slots();
        constexpr juce::int64 start = 1'000'000;

        window.pressAt(t.grid, point, start);
        REQUIRE(t.listen(2000) > 0.001f);
        window.releaseAt(t.grid, point, start + 50);
        REQUIRE_FALSE(t.isSounding());
        window.pressAt(t.grid, point, start + 150);
        CHECK(t.listen(2000) < 0.001f);
        CHECK(t.slots() == before);
        window.releaseAt(t.grid, point, start + 200);
        CHECK(t.slots().at(clicked) == Slot{Empty{}});
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("a third click after deleting a note leaves the slot empty")
{
    GridWithNote t;
    t.pressTwice(clicked);
    t.finger.release();
    t.finger.press(t.centreOf(clicked), 200);
    t.finger.release();
    CHECK(t.slots().at(clicked) == Slot{Empty{}});
}

TEST_CASE("only a plain press on the same note, right after a click on it, is a second press")
{
    struct Case {
        std::string what;
        std::function<void(GridWithNote&)> pressIt;
        bool isSecondPress;
    };
    const auto pressHolding = [](int modifiers) {
        return [modifiers](GridWithNote& t) {
            t.tap(clicked);
            t.finger.held = Mods{modifiers};
            t.finger.press(t.centreOf(clicked), 200);
        };
    };
    const std::vector<Case> cases{
        {"right away", [](auto& t) { t.pressTwice(clicked); }, true},
        {"without a click", [](auto& t) { t.finger.press(t.centreOf(clicked)); }, false},
        {"after a click on another slot",
         [](auto& t) {
             t.tap({2, 7});
             t.finger.press(t.centreOf(clicked), 200);
         },
         false},
        {"after a click on the note and one on another slot",
         [](auto& t) {
             t.tap(clicked);
             t.finger.press(t.centreOf({5, 5}), 100);
             t.finger.release();
             t.finger.press(t.centreOf(clicked), 100);
         },
         false},
        {"after a drag that came back",
         [](auto& t) {
             t.finger.press(t.centreOf(clicked));
             t.finger.dragTo(t.centreOf({4, 9}));
             t.finger.releaseAt(t.centreOf(clicked));
             t.finger.press(t.centreOf(clicked), 200);
         },
         false},
        {"after a press that was cancelled",
         [](auto& t) {
             t.finger.press(t.centreOf(clicked));
             t.type(KeyPress{KeyPress::escapeKey});
             t.finger.release();
             t.finger.press(t.centreOf(clicked), 200);
         },
         false},
        {"with Shift", pressHolding(Mods::leftButtonModifier | Mods::shiftModifier), false},
        {"with Ctrl", pressHolding(Mods::leftButtonModifier | Mods::ctrlModifier), false},
        {"with Option", pressHolding(Mods::leftButtonModifier | Mods::altModifier), false},
    };
    for (const auto& [what, pressIt, isSecondPress] : cases) {
        CAPTURE(what);
        GridWithNote t;
        pressIt(t);
        t.finger.held = Mods{Mods::leftButtonModifier};
        CHECK(t.dragClones() == isSecondPress);
    }
}

TEST_CASE("a right drag copies even immediately after a left click")
{
    GridWithNote t;
    t.tap(clicked);
    t.finger.held = Mods{Mods::rightButtonModifier};
    t.finger.press(t.centreOf(clicked), 200);
    CHECK(t.dragClones());
    t.finger.release();
    CHECK(t.slots().at(clicked) == Slot{note});
    CHECK(t.slots().at(target) == Slot{note});
}

TEST_CASE("a second press may come as late as the double-click time that is set")
{
    const juce::ScopeGuard putBack{
        [before = juce::MouseEvent::getDoubleClickTimeout()] { juce::MouseEvent::setDoubleClickTimeout(before); }};
    struct Case {
        int doubleClickTime, waited; // In milliseconds.
        bool isSecondPress;
    };
    for (const auto& [doubleClickTime, waited, isSecondPress] :
         {Case{300, 250, true}, Case{300, 350, false}, Case{600, 500, true}, Case{600, 650, false}}) {
        CAPTURE(doubleClickTime);
        CAPTURE(waited);
        juce::MouseEvent::setDoubleClickTimeout(doubleClickTime);
        GridWithNote t;
        t.tap(clicked);
        t.finger.press(t.centreOf(clicked), waited);
        CHECK(t.dragClones() == isSecondPress);
    }
}

TEST_CASE("the second press counts only in the column of the first")
{
    GridWithNote t;
    const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
    t.context.workspace.showPlace(second);
    t.put(clicked, note);
    t.context.workspace.showPlace(first);

    t.finger.press(t.centreOf(clicked));
    t.playUntilHeard(second);
    t.finger.release(); // Now the grid catches up with the song.
    REQUIRE(t.context.workspace.shownPlace() == second);
    t.finger.press(t.centreOf(clicked), 200);
    CHECK_FALSE(t.dragClones());
}

TEST_CASE("a new column at the same place after Undo and CLONE is no pair")
{
    GridWithNote t;
    REQUIRE(t.context.workspace.change(copyColumn(0)));
    t.context.workspace.showPlace(1);
    t.tap(clicked);

    t.context.workspace.undo();
    REQUIRE(t.context.workspace.shownPlace() == 0);
    REQUIRE(t.context.workspace.change(copyColumn(0)));
    t.context.workspace.showPlace(1);

    t.finger.press(t.centreOf(clicked), 200);
    CHECK_FALSE(t.dragClones());
}

TEST_CASE("a note that was pasted or typed since the click has not been clicked yet, so a drag moves it")
{
    using PutNote = void (*)(Workspace&);
    for (const PutNote putNote :
         {PutNote{[](Workspace& w) { w.paste(); }}, PutNote{[](Workspace& w) { w.enterNote(Pitch{60}); }}})
        for (const auto isDragged : {false, true}) {
            GridWithNote t;
            constexpr SlotPosition written{6, 20}, above{4, 20};
            t.context.workspace.select(SlotRect::single(clicked));
            t.context.workspace.copy();
            t.tap(written); // An empty slot, to say where the note goes.
            putNote(t.context.workspace);
            auto expected = t.slots();
            REQUIRE(std::holds_alternative<Note>(expected.at(written)));

            t.finger.press(t.centreOf(written), 200);
            if (isDragged) {
                t.finger.dragTo(t.centreOf(above));
                std::swap(expected.at(written), expected.at(above));
            }
            t.finger.release();
            CHECK(t.slots() == expected);
        }
}

TEST_CASE("after a click, a second drag to another track clones the note in Move and Copy")
{
    for (const auto button : {DragAction::move, DragAction::copy})
        for (const auto place : {SlotPosition{0, 6}, SlotPosition{1, 7}, SlotPosition{3, 0}, test::lastSlot}) {
            GridWithNote t;
            t.context.workspace.setDragAction(button);
            const auto before = t.slots();
            auto cloned = before;
            cloned.at(place) = note;
            t.pressTwice(clicked);
            t.finger.dragTo(t.centreOf(place));
            CHECK(t.grid.shownPicture().landsAsCopy);
            CHECK(t.grid.shownPicture().slots == cloned);
            CHECK(t.slots() == before); // The song waits for the release.
            CHECK_FALSE(t.isSounding());
            t.finger.release();
            CHECK(t.slots() == cloned);
            CHECK(t.context.workspace.selection() == SlotRect::single(place));
            CHECK(t.context.workspace.dragAction() == button);
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("a clone replaces what is where it lands, and Escape or coming back to the note changes nothing")
{
    GridWithNote t;
    t.put(target, Stop{});
    const auto before = t.slots();
    t.pressTwice(clicked);
    t.finger.dragTo(t.centreOf(target));
    t.type(KeyPress{KeyPress::escapeKey});
    t.finger.release();
    CHECK(t.slots() == before);

    t.pressTwice(clicked);
    t.finger.dragTo(t.centreOf(target));
    t.finger.releaseAt(t.centreOf(clicked));
    CHECK(t.slots() == before);

    t.pressTwice(clicked);
    t.finger.releaseAt(t.centreOf(target)); // Only the release says where.
    CHECK(t.slots().at(target) == Slot{note});
    CHECK(t.slots().at(clicked) == Slot{note});
}

TEST_CASE("after a click, pressing again and dragging inside the slot changes no pitch and gives no stop")
{
    for (const auto way : {juce::Point{0.0f, -10.0f}, juce::Point{12.0f, 0.0f}}) { // Enough for a semitone.
        GridWithNote t;
        t.tap(clicked);
        const auto song = t.context.editor.snapshot();
        const auto shown = t.grid.shownPicture();
        t.finger.press(t.centreOf(clicked), 200);
        t.finger.dragTo(t.centreOf(clicked) + way);
        CHECK(t.looksLike(shown));
        t.finger.release();
        CHECK(t.context.editor.snapshot() == song);
    }
}

TEST_CASE("Shift draws a selection box also after a click, as with Ctrl")
{
    GridWithNote t;
    const auto before = t.slots();
    t.pressTwice(clicked);
    t.finger.held = Mods{Mods::leftButtonModifier | Mods::shiftModifier};
    t.finger.dragTo(t.centreOf(target));
    t.finger.release();
    CHECK(t.slots() == before);
    CHECK(t.context.workspace.selection() == SlotRect::spanning(clicked, target));
}

TEST_CASE("a click on another control between the two presses ends the pair, so the drag moves the note")
{
    test::TestGrid t;
    t.put(clicked, note);
    t.context.workspace.setDragAction(DragAction::copy);
    juce::Component board;
    juce::TextButton moveButton{"Copy"};
    moveButton.onClick = [&] { t.context.workspace.setDragAction(DragAction::move); };
    board.setSize(t.grid.getWidth() + 100, t.grid.getHeight());
    board.addAndMakeVisible(t.grid);
    board.addAndMakeVisible(moveButton);
    t.grid.setBounds(0, 0, t.grid.getWidth(), t.grid.getHeight());
    moveButton.setBounds(t.grid.getWidth() + 10, 10, 80, 30);
    test::HiddenWindow window{board};

    constexpr juce::int64 start = 1'000'000;
    window.clickAt(t.grid, t.centreOf(clicked), start);
    window.clickAt(moveButton, moveButton.getLocalBounds().getCentre().toFloat(), start + 100);
    CHECK(t.context.workspace.dragAction() == DragAction::move);
    window.pressAt(t.grid, t.centreOf(clicked), start + 200);
    window.dragTo(t.grid, t.centreOf(target), start + 220);
    window.releaseAt(t.grid, t.centreOf(target), start + 240);

    CHECK(t.slots().at(clicked) == Slot{Empty{}});
    CHECK(t.slots().at(target) == Slot{note});
}

TEST_CASE("a second press that only shakes is a tap")
{
    GridWithNote t;
    t.tap(clicked);
    const auto song = t.context.editor.snapshot();
    const auto shown = t.grid.shownPicture();
    const auto edge = t.grid.slotPlaces().slot(clicked).getBottomRight();
    t.finger.press(edge - juce::Point{0.5f, 0.5f}, 200);
    t.finger.dragTo(edge + juce::Point{3.0f, 3.0f}); // Over the edge of the slot.
    CHECK(t.looksLike(shown));
    t.finger.release();
    CHECK(t.looksLike(shown));
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("a drag from a stop or a break moves it, also right after a click on it")
{
    for (const auto& slot : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        test::TestGrid t;
        t.put(clicked, slot);
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({5, clicked.step}));
        t.finger.release();
        CHECK(t.slots().at({5, clicked.step}) == slot);
        CHECK(t.slots().at(clicked) == Slot{Empty{}});
    }
}

TEST_CASE("a key can erase the note under the second press, and then there is nothing to drag")
{
    GridWithNote t;
    t.pressTwice(clicked);
    t.type(KeyPress{KeyPress::deleteKey});
    const auto before = t.slots();
    REQUIRE(before.at(clicked) == Slot{Empty{}});
    CHECK_FALSE(t.dragClones());
    t.finger.dragTo(t.centreOf({4, 9}));
    t.finger.release();
    CHECK(t.slots() == before);
}

TEST_CASE("whatever is dragged, the grid shows before the release what the release does")
{
    test::TestGrid t;
    juce::Random dice{1};
    const auto anySlot = [&] { return SlotPosition{dice.nextInt(trackCount), dice.nextInt(stepCount)}; };
    for (int round = 0; round < 400; ++round) {
        auto song = t.context.editor.song();
        for (auto& track : song.patterns.front().slots)
            for (auto& slot : track) {
                const auto kind = dice.nextInt(100);
                slot = kind < 40   ? Slot{Empty{}}
                       : kind < 80 ? Slot{Note{.pitch = Pitch{60 + dice.nextInt(40)}}}
                       : kind < 99 ? Slot{Stop{}}
                                   : Slot{PatternBreak{}};
            }
        REQUIRE(t.context.editor.open(song).ok());
        t.settle();
        t.context.workspace.setDragAction(dice.nextBool() ? DragAction::move : DragAction::copy);
        t.context.workspace.select(SlotRect::spanning(anySlot(), anySlot()));

        const auto from = anySlot();
        const auto isAfterClick = dice.nextBool();
        if (isAfterClick)
            t.tap(from);
        const auto button = std::array{Mods::leftButtonModifier, Mods::middleButtonModifier,
                                       Mods::rightButtonModifier}[static_cast<size_t>(dice.nextInt(3))];
        const auto isRight = button == Mods::rightButtonModifier;
        const auto wouldPutStop = isAfterClick && std::holds_alternative<Empty>(t.slots().at(from));
        t.finger.held = Mods{button};
        t.finger.press(t.centreOf(from), 200);
        if (const auto first = dice.nextInt(3); first == 0) // For the pitch.
            t.finger.dragTo(t.centreOf(from) + juce::Point{0.0f, dice.nextBool() ? 20.0f : -20.0f});
        else if (first == 1) // For the eraser.
            t.finger.dragTo(t.centreOf(from) + juce::Point{5.0f, 0.0f});
        if (button != Mods::leftButtonModifier || wouldPutStop) // A click has no preview.
            t.finger.dragTo(t.centreOf({from.track, from.step == 0 ? 1 : 0}));
        for (int moves = dice.nextInt(4); moves > 0; --moves)
            if (const auto next = anySlot(); !isRight || next != from) // Or it could be a click again.
                t.finger.dragTo(t.centreOf(next));
        if (dice.nextInt(3) == 0) { // Another finger presses a button.
            t.context.workspace.transpose(12);
            t.settle();
        }
        const auto shown = t.grid.shownPicture();
        t.finger.release();
        t.finger.held = Mods{Mods::leftButtonModifier};
        CAPTURE(round);
        CHECK(t.slots() == shown.slots);
    }
}

TEST_CASE("a sideways second press paints the selected note and Escape cancels")
{
    for (const int end : {2, 10}) {
        GridWithNote t;
        t.put({2, (clicked.step + end) / 2}, Stop{});
        t.context.workspace.select(SlotRect::single(clicked));
        const auto before = t.slots();
        auto painted = before;
        for (int step = std::min(end, clicked.step); step <= std::max(end, clicked.step); ++step)
            painted.at({2, step}) = note;
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({2, end}));
        CHECK(t.slots() == before);
        CHECK(t.grid.shownPicture().slots == painted);
        if (end == 2) {
            t.type(KeyPress{KeyPress::escapeKey});
            t.finger.release();
            CHECK(t.slots() == before);
            t.pressTwice(clicked);
            t.finger.dragTo(t.centreOf({2, end}));
        }
        t.finger.release();
        CHECK(t.slots() == painted);
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("a sideways second press paints the pressed note or the prior note from a gap")
{
    const Note prior{.pitch = Pitch{73}, .velocity = Velocity{83}, .glide = true};
    for (const bool startsEmpty : {false, true})
        for (const int end : {2, 10}) {
            CAPTURE(startsEmpty);
            CAPTURE(end);
            test::TestGrid t;
            t.put(target, prior);
            if (!startsEmpty)
                t.put(clicked, note);
            t.put({2, end}, Stop{});
            t.put({3, end}, note);
            t.context.workspace.select(SlotRect::single(target));
            const auto before = t.slots();
            auto painted = before;
            for (int step = std::min(end, clicked.step); step <= std::max(end, clicked.step); ++step)
                painted.at({2, step}) = startsEmpty ? prior : note;

            test::HiddenWindow window{t.grid};
            constexpr juce::int64 start = 1'000'000;
            window.clickAt(t.grid, t.centreOf(clicked), start);
            window.pressAt(t.grid, t.centreOf(clicked), start + 150);
            window.dragTo(t.grid, t.centreOf({2, end}), start + 200);
            CHECK(t.grid.shownPicture().slots == painted);
            CHECK(t.slots() == before);
            window.releaseAt(t.grid, t.centreOf({2, end}), start + 250);
            CHECK(t.slots() == painted);
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("a sideways second press erases only the unselected stop row on release")
{
    for (const int end : {2, 10}) {
        test::TestGrid t;
        t.put(clicked, Stop{});
        t.put({2, end}, Stop{});
        t.put({2, 12}, note);
        t.put({3, end}, note);
        t.context.workspace.select(SlotRect::single(target));
        const auto before = t.slots();
        auto erased = before;
        erased.at(clicked) = Empty{};
        erased.at({2, end}) = Empty{};
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({2, end}));
        CHECK(t.slots() == before);
        CHECK(t.grid.shownPicture().slots == erased);
        t.finger.dragTo(t.centreOf(clicked));
        CHECK(t.grid.shownPicture().slots == before);
        t.finger.dragTo(t.centreOf({3, end}));
        t.finger.release();
        CHECK(t.slots() == erased);
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("Escape cancels a sideways erase from a stop or break")
{
    for (const auto& slot : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        test::TestGrid t;
        t.put(clicked, slot);
        t.put({2, 7}, note);
        t.context.workspace.select(SlotRect::single(target));
        const auto before = t.slots();
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({2, 8}));
        CHECK(t.grid.shownPicture().slots.at(clicked) == Slot{Empty{}});
        CHECK(t.grid.shownPicture().slots.at({2, 7}) == Slot{Empty{}});
        t.type(KeyPress{KeyPress::escapeKey});
        t.finger.release();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("a sideways second press sweeps the original note box from the grabbed stop")
{
    for (const bool cancel : {false, true}) {
        test::TestGrid t;
        t.put(clicked, Stop{});
        t.put({1, 5}, Stop{});
        t.put({1, 11}, note);
        t.put({2, 12}, note);
        t.put({3, 8}, note);
        t.context.workspace.select(SlotRect::spanning({1, 5}, {2, 7}));
        const auto before = t.slots();
        auto erased = before;
        erased.at(clicked) = Empty{};
        erased.at({1, 5}) = Empty{};
        erased.at({1, 11}) = Empty{};
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({2, 10}));
        CHECK(t.grid.shownPicture().slots == erased);
        CHECK(t.slots() == before);
        if (cancel)
            t.type(KeyPress{KeyPress::escapeKey});
        t.finger.release();
        if (!cancel) {
            CHECK(t.slots() == erased);
            t.context.workspace.undo();
        }
        CHECK(t.slots() == before);
    }
}
