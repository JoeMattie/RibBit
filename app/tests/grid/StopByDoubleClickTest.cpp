#include "../HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition clicked{5, 9}, beside{5, 10};
const Slot stop{Stop{}};

SlotGrid withStop(SlotGrid slots)
{
    slots.at(clicked) = stop;
    return slots;
}
} // namespace

TEST_CASE("a double-click on an empty slot places a stop when the second click is let go, in one undo step")
{
    for (const auto isWriting : {true, false}) {
        test::TestGrid t;
        t.openBusyPattern();
        t.put(clicked, Empty{});
        t.context.workspace.setWriting(isWriting);
        t.context.toggles.set(Toggle::moveCursorAfterNote, true);
        const auto before = t.slots();
        t.pressTwice(clicked);
        CHECK(t.slots() == before);
        t.finger.release();
        CHECK(t.slots() == withStop(before));
        CHECK(t.context.workspace.cursor() == clicked); // It does not move on.
        CHECK(t.context.workspace.selection() == SlotRect::single(clicked));

        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("only two plain clicks on the same empty slot, one right after the other, place a stop")
{
    struct Case {
        std::string what;
        std::function<void(test::TestGrid&)> click;
    };
    const auto holding = [](int modifiers) {
        return [modifiers](test::TestGrid& t) {
            t.tap(clicked);
            t.finger.held = Mods{modifiers};
            t.finger.press(t.centreOf(clicked), 200);
            t.finger.release();
        };
    };
    const std::vector<Case> cases{
        {"once", [](auto& t) { t.tap(clicked); }},
        {"twice, slowly",
         [](auto& t) {
             t.tap(clicked);
             t.tap(clicked);
         }},
        {"after a click on another slot",
         [](auto& t) {
             t.tap(beside);
             t.finger.press(t.centreOf(clicked), 200);
             t.finger.release();
         }},
        {"with Shift", holding(Mods::leftButtonModifier | Mods::shiftModifier)},
        {"with the right button", holding(Mods::rightButtonModifier)},
        {"with the middle button", holding(Mods::middleButtonModifier)},
        {"taken back with Escape",
         [](auto& t) {
             t.pressTwice(clicked);
             t.type(juce::KeyPress{juce::KeyPress::escapeKey});
             t.finger.release();
         }},
        {"while Select waits",
         [](auto& t) {
             t.context.workspace.pressSelect();
             t.pressTwice(clicked);
             t.finger.release();
         }},
    };
    for (const auto& [what, click] : cases) {
        CAPTURE(what);
        test::TestGrid t;
        const auto song = t.context.editor.snapshot();
        click(t);
        CHECK(t.context.editor.snapshot() == song);
    }
}

TEST_CASE("a second press on an empty slot that drags draws a box, and one that only shakes places the stop")
{
    test::TestGrid t;
    const auto before = t.slots();
    t.pressTwice(clicked);
    t.finger.dragTo(t.centreOf({7, 12}));
    CHECK(t.grid.shownPicture().isBoxBeingDrawn);
    t.finger.release();
    CHECK(t.slots() == before);
    CHECK(t.context.workspace.selection() == SlotRect::spanning(clicked, {7, 12}));

    const auto corner = t.grid.slotPlaces().slot(clicked).getBottomRight() - juce::Point{0.5f, 0.5f};
    t.tap(clicked);
    t.finger.press(corner, 200);
    t.finger.releaseAt(corner + juce::Point{3.0f, 3.0f}); // Over the edge of the slot.
    CHECK(t.slots() == withStop(before));
}

TEST_CASE("a double-click on a filled slot leaves it as it is, and so does a third click on a new stop")
{
    for (const auto& filling : {Slot{Note{}}, stop, Slot{PatternBreak{}}}) {
        CAPTURE(filling.index());
        test::TestGrid t;
        t.put(clicked, filling);
        const auto song = t.context.editor.snapshot();
        t.pressTwice(clicked);
        t.finger.release();
        CHECK(t.context.editor.snapshot() == song);
    }

    test::TestGrid t;
    t.pressTwice(clicked);
    t.finger.release();
    const auto song = t.context.editor.snapshot();
    t.finger.press(t.centreOf(clicked), 200);
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
    CHECK(t.slots().at(clicked) == stop);
}

TEST_CASE("in a row without a pattern, a double-click makes one with the stop in it, and Undo takes it out again")
{
    test::TestGrid t;
    auto song = t.context.editor.song();
    song.order.front().at(rowOf(clicked.track)).reset();
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    const auto row = static_cast<size_t>(rowOf(clicked.track));
    t.pressTwice(clicked);
    t.finger.release();
    CHECK(t.context.workspace.shownPatterns().patterns.at(row).has_value());
    CHECK(t.slots() == withStop({}));
    t.context.workspace.undo();
    CHECK_FALSE(t.context.workspace.shownPatterns().patterns.at(row).has_value());
}

TEST_CASE("when a click moves the playhead, only the first one of a double-click does")
{
    test::TestGrid t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.tap(clicked);
    REQUIRE(t.context.workspace.playhead().step == clicked.step);
    t.context.workspace.backToStart();
    t.finger.press(t.centreOf(clicked), 200);
    t.finger.release();
    CHECK(t.slots().at(clicked) == stop);
    CHECK(t.context.workspace.playhead().step == 0);
}

TEST_CASE("through a window of JUCE, a double-click and a double tap with a pen or a finger place a stop")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector sources{Source::mouse, Source::pen};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(static_cast<int>(source));
        test::TestGrid t;
        test::HiddenWindow window{t.grid};
        window.releaseAt(t.grid, t.centreOf(clicked), 999'000, source); // JUCE drops the first event of a pen.
        window.clickAt(t.grid, t.centreOf(clicked), 1'000'000, source);
        CHECK(t.slots() == SlotGrid{});
        window.clickAt(t.grid, t.centreOf(clicked), 1'000'200, source);
        CHECK(t.slots() == withStop({}));
    }
}
