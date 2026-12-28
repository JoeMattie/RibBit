#include "TestGrid.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const AutomationNote dull{.changes = {{"instrument.1.cutoff", 400.0}}};
constexpr SlotPosition filled{5, 8}, empty{5, 12};

// A pattern with many notes, turned over, with one automation note.
struct BackGrid : test::TestGrid {
    BackGrid()
    {
        openBusyPattern();
        REQUIRE(context.editor.apply(setAutomationNote(context.workspace.shownPlace(), filled, dull)).ok());
        settle();
        context.workspace.showSide(PatternSide::automation);
        front = slots();
    }
    Automation back() const { return context.workspace.shownAutomation(); }

    SlotGrid front;
};
} // namespace

TEST_CASE("on the back, a double-click on an empty slot places an automation note, in one undo step")
{
    BackGrid t;
    t.pressTwice(empty);
    CHECK(t.back().size() == 1);
    t.finger.release();
    CHECK(t.back() == Automation{{filled, dull}, {empty, {}}});
    CHECK(t.slots() == t.front);
    CHECK(t.context.workspace.cursor() == empty);
    t.context.workspace.undo();
    CHECK(t.back().size() == 1);
}

TEST_CASE("on the back, the pointer moves, copies and erases automation notes, and the notes stay")
{
    struct Case {
        const char* what;
        void (*act)(BackGrid&);
        Automation after;
    };
    const std::vector<Case> cases{
        {"a tap", [](BackGrid& t) { t.tap(filled); }, {{filled, dull}}},
        {"a drag", [](BackGrid& t) { t.drag(filled, {6, 10}); }, {{{6, 10}, dull}}},
        {"a drag after a click",
         [](BackGrid& t) {
             t.pressTwice(filled);
             t.finger.dragTo(t.centreOf({6, 10}));
             t.finger.release();
         },
         {{filled, dull}, {{6, 10}, dull}}},
        {"a drag with the wheel pressed",
         [](BackGrid& t) {
             t.pressMiddle(filled);
             t.finger.dragTo(t.centreOf({6, 10}));
             t.finger.release();
         },
         {{filled, dull}, {{6, 10}, dull}}},
        {"a right click on it",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.release();
         },
         {}},
        {"a right click elsewhere",
         [](BackGrid& t) {
             t.tap(filled);
             t.pressRight(empty);
             t.finger.release();
         },
         {{filled, dull}, {empty, dull}}},
        {"the right button to the right",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.dragTo(t.centreOf({5, 11}));
             t.finger.release();
         },
         {}},
        {"the right button downwards",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.dragTo(t.centreOf({7, 8}));
             t.finger.release();
         },
         {{filled, dull}, {{7, 8}, dull}}},
        {"the wheel",
         [](BackGrid& t) {
             juce::MouseWheelDetails up{};
             up.deltaY = 60.0f / 256.0f; // One notch on Windows. On a Mac, any movement is one.
             t.finger.turnWheel(t.centreOf(filled), up);
         },
         {{filled, dull}}},
    };
    for (const auto& each : cases) {
        CAPTURE(each.what);
        BackGrid t;
        t.put(filled, Note{}); // On the front, all of these would do something to it.
        const auto front = t.slots();
        each.act(t);
        CHECK(t.back() == each.after);
        CHECK(t.slots() == front);
        CHECK_FALSE(t.context.workspace.isDragging());
    }
}

TEST_CASE("a drag on the back shows what the release will do")
{
    BackGrid t;
    t.finger.press(t.centreOf(filled));
    t.finger.dragTo(t.centreOf({6, 10}));
    CHECK(t.grid.shownPicture().back == Automation{{{6, 10}, dull}});
    CHECK(t.grid.shownPicture().slots == t.front);
    CHECK(t.back() == Automation{{filled, dull}});
    t.finger.release();
    CHECK(t.back() == Automation{{{6, 10}, dull}});
}

TEST_CASE("a press ends when the pattern is turned over")
{
    BackGrid t;
    t.context.workspace.putAutomationNote(empty);
    t.finger.press(t.centreOf(filled));
    t.context.workspace.showSide(PatternSide::notes);
    CHECK(t.context.workspace.side() == PatternSide::automation); // Not by a button, while the grid is held.
    t.finger.release();

    t.context.workspace.showSide(PatternSide::notes);
    t.put({2, 2}, Note{});
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({3, 3}));
    t.context.workspace.undo(); // The note.
    t.context.workspace.undo(); // The automation note, on the other side.
    REQUIRE(t.context.workspace.side() == PatternSide::automation);
    CHECK_FALSE(t.context.workspace.isDragging());
    const auto back = t.back();
    t.finger.release();
    CHECK(t.back() == back);
}

TEST_CASE("the first click on one side and the second on the other are not a double-click")
{
    BackGrid t;
    t.context.workspace.showSide(PatternSide::notes);
    t.put(empty, Empty{});
    t.tap(empty);
    t.context.workspace.showSide(PatternSide::automation);
    t.finger.press(t.centreOf(empty), 200);
    t.finger.release();
    CHECK(t.back().size() == 1);
}

TEST_CASE("the tooltip on the back says what an automation note changes")
{
    BackGrid t;
    CHECK(t.grid.tooltipAt(t.centreOf(filled)) == "Instrument 1, Cutoff: 400 Hz");
    CHECK(t.grid.tooltipAt(t.centreOf(empty)).isEmpty());
    t.context.workspace.putAutomationNote(empty);
    CHECK(t.grid.tooltipAt(t.centreOf(empty)) == "Changes nothing yet");

    // The song has Sync off, and this note switches it on for its Gap.
    const AutomationNote inTime{
        .changes = {{"effect.2.reverb.gap_steps", 1.5}, {"effect.2.reverb.gap_sync", std::string{"on"}}}};
    REQUIRE(t.context.editor.apply(setEffect(1, Reverb{})).ok());
    REQUIRE(t.context.editor.apply(setAutomationNote(t.context.workspace.shownPlace(), empty, inTime)).ok());
    CHECK(t.grid.tooltipAt(t.centreOf(empty)) == "FX 2 Reverb, Gap: 1.5 steps\nFX 2 Reverb, Gap sync: On");
    t.context.workspace.showSide(PatternSide::notes);
    CHECK(t.grid.tooltipAt(t.centreOf(filled)).isEmpty());
}

TEST_CASE("only the slots that change on the back are drawn again, and all of them when the pattern is turned over")
{
    const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
    BackGrid t;
    auto before = t.grid.shownPicture();
    auto after = before;
    CHECK(grid::changedAreas(places, before, after).isEmpty());
    after.back->insert_or_assign({9, 20}, AutomationNote{});
    const auto one = grid::changedAreas(places, before, after).getBounds();
    CHECK(one.contains(places.slot({9, 20}).getSmallestIntegerContainer()));
    CHECK(one.getWidth() < 60);
    after = before;
    after.armed = filled;
    CHECK(grid::changedAreas(places, before, after).getBounds().contains(places.slot(filled).getSmallestIntegerContainer()));
    after.back.reset();
    after.armed.reset();
    CHECK(grid::changedAreas(places, before, after).getBounds().contains(places.allSlots().getSmallestIntegerContainer()));
}
