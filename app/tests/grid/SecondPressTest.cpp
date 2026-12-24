#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotPosition clicked{2, 6};

struct GridWithNote : test::TestGrid {
    GridWithNote() { put(clicked, note); }

    bool looksLike(const grid::GridPicture& picture) const
    {
        return grid::changedAreas(grid.slotPlaces(), picture, grid.shownPicture()).isEmpty();
    }

    // Two semitones, and not yet out of the slot. So only a drag of the pitch does something.
    bool dragsPitch()
    {
        finger.dragTo(centreOf(clicked) - juce::Point{0.0f, 17.0f});
        return grid.shownPicture().pattern.at(clicked) == Slot{Note{.pitch = Pitch{62}}};
    }
};
} // namespace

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
        {"for the third time",
         [](auto& t) {
             t.pressTwice(clicked);
             t.finger.release();
             t.finger.press(t.centreOf(clicked), 200);
         },
         true},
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
        {"with the right button", pressHolding(Mods::rightButtonModifier), false},
    };
    for (const auto& [what, pressIt, isSecondPress] : cases) {
        CAPTURE(what);
        GridWithNote t;
        pressIt(t);
        t.finger.held = Mods{Mods::leftButtonModifier};
        CHECK(t.dragsPitch() == isSecondPress);
    }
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
        CHECK(t.dragsPitch() == isSecondPress);
    }
}

TEST_CASE("the second press counts only in the pattern of the first")
{
    GridWithNote t;
    const auto first = t.context.workspace.shownPatternId(), second = t.addPattern();
    t.context.workspace.showPattern(second, 1);
    t.put(clicked, note);
    t.context.workspace.showPattern(first, 0);

    t.finger.press(t.centreOf(clicked));
    t.playUntilHeard(second);
    t.finger.release(); // Now the grid catches up with the song.
    REQUIRE(t.context.workspace.shownPatternId() == second);
    t.finger.press(t.centreOf(clicked), 200);
    CHECK_FALSE(t.dragsPitch());
}

TEST_CASE("a note that was pasted or typed since the click has not been clicked yet, so a drag moves it")
{
    using PutNote = void (*)(Workspace&);
    for (const PutNote putNote :
         {PutNote{[](Workspace& w) { w.paste(); }}, PutNote{[](Workspace& w) { w.enterNote(Pitch{60}); }}})
        for (const auto isDragged : {false, true}) {
            GridWithNote t;
            constexpr SlotPosition target{6, 20}, above{4, 20};
            t.context.workspace.select(SlotRect::single(clicked));
            t.context.workspace.copy();
            t.tap(target); // An empty slot, to say where the note goes.
            putNote(t.context.workspace);
            auto expected = t.pattern();
            REQUIRE(std::holds_alternative<Note>(expected.at(target)));

            t.finger.press(t.centreOf(target), 200);
            if (isDragged) {
                t.finger.dragTo(t.centreOf(above));
                std::swap(expected.at(target), expected.at(above));
            }
            t.finger.release();
            CHECK(t.pattern() == expected);
        }
}

TEST_CASE("when Undo brings back another note under the second press, a drag up or down moves that note")
{
    constexpr SlotPosition above{0, clicked.step};
    GridWithNote t;
    t.put(clicked, Note{.pitch = Pitch{72}});
    t.pressTwice(clicked);
    t.type(KeyPress{'z', Mods::commandModifier, 0});
    auto expected = t.pattern();
    REQUIRE(expected.at(clicked) == Slot{note});
    CHECK_FALSE(t.dragsPitch());
    t.finger.dragTo(t.centreOf(above));
    t.finger.release();
    std::swap(expected.at(clicked), expected.at(above));
    CHECK(t.pattern() == expected);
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

TEST_CASE("a movement sideways after the second press moves, copies or selects, like any drag from the note")
{
    for (const auto action : {DragAction::move, DragAction::copy}) {
        GridWithNote t;
        t.context.workspace.setDragAction(action);
        const auto before = t.pattern();
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf(clicked) + juce::Point{5.0f, 2.0f});
        CHECK_FALSE(t.dragsPitch()); // It has been decided.
        t.finger.dragTo(t.centreOf({5, 12}));
        t.finger.release();
        CHECK(t.pattern().at({5, 12}) == Slot{note});
        CHECK((t.pattern().at(clicked) == Slot{note}) == (action == DragAction::copy));
        t.context.workspace.undo();
        CHECK(t.pattern() == before);
    }

    GridWithNote t;
    const auto before = t.pattern();
    t.pressTwice(clicked);
    t.finger.held = Mods{Mods::leftButtonModifier | Mods::shiftModifier};
    t.finger.dragTo(t.centreOf({3, 9}));
    t.finger.release();
    CHECK(t.pattern() == before);
    CHECK(t.context.workspace.selection() == SlotRect::spanning(clicked, {3, 9}));
}

TEST_CASE("a stop and a break have no pitch, so a drag from them moves them, also right after a click")
{
    for (const auto& slot : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        test::TestGrid t;
        t.put(clicked, slot);
        t.pressTwice(clicked);
        t.finger.dragTo(t.centreOf({5, clicked.step}));
        t.finger.release();
        CHECK(t.pattern().at({5, clicked.step}) == slot);
        CHECK(t.pattern().at(clicked) == Slot{Empty{}});
    }
}

TEST_CASE("a key can erase the note under the second press, and then there is no pitch to drag")
{
    GridWithNote t;
    t.pressTwice(clicked);
    t.type(KeyPress{KeyPress::deleteKey});
    const auto before = t.pattern();
    REQUIRE(before.at(clicked) == Slot{Empty{}});
    CHECK_FALSE(t.dragsPitch());
    t.finger.release();
    CHECK(t.pattern() == before);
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
        if (dice.nextBool())
            t.tap(from);
        t.finger.press(t.centreOf(from), 200);
        if (dice.nextBool()) // Up or down first, for the pitch.
            t.finger.dragTo(t.centreOf(from) + juce::Point{0.0f, dice.nextBool() ? 20.0f : -20.0f});
        for (int moves = dice.nextInt(4); moves > 0; --moves)
            t.finger.dragTo(t.centreOf(anySlot()));
        if (dice.nextInt(3) == 0) { // Another finger presses a button.
            t.context.workspace.transpose(12);
            t.settle();
        }
        const auto shown = t.grid.shownPicture();
        t.finger.release();
        CAPTURE(round);
        CHECK(t.pattern() == shown.pattern);
    }
}
