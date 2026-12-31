#include "TestGrid.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using test::TestGrid;

TEST_CASE("a tap places the cursor and selects only that slot")
{
    TestGrid t;
    t.selectBox({1, 1}, {4, 9});
    t.tap({6, 30});
    CHECK(t.context.workspace.cursor() == SlotPosition{6, 30});
    CHECK(t.context.workspace.selection() == SlotRect::single({6, 30}));
    CHECK(t.grid.shownPicture().cursor == SlotPosition{6, 30});
    CHECK(std::holds_alternative<Empty>(t.slots().at({6, 30})));
}

TEST_CASE("dragging selects a rectangle in every direction")
{
    const SlotPosition start{3, 10};
    const auto rect = [](int track, int step, int tracks, int steps) {
        return SlotRect{.track = track, .step = step, .tracks = tracks, .steps = steps};
    };
    struct Case {
        SlotPosition end;
        SlotRect expected;
    };
    const auto cases = {Case{{3, 14}, rect(3, 10, 1, 5)}, Case{{3, 6}, rect(3, 6, 1, 5)},
                        Case{{6, 10}, rect(3, 10, 4, 1)}, Case{{0, 10}, rect(0, 10, 4, 1)},
                        Case{{5, 13}, rect(3, 10, 3, 4)}, Case{{1, 8}, rect(1, 8, 3, 3)},
                        Case{{1, 12}, rect(1, 10, 3, 3)}, Case{{7, 0}, rect(3, 0, 5, 11)}};

    TestGrid t;
    for (const auto& [end, expected] : cases) {
        t.selectBox(start, end);
        CHECK(t.context.workspace.selection() == expected);
        CHECK(t.context.workspace.cursor() == SlotPosition{expected.track, expected.step});
        CHECK(t.grid.shownPicture().selection == expected);
    }
}

TEST_CASE("a selection box can shrink and turn round, and selects nothing before it ends")
{
    TestGrid t;
    t.finger.held = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier;
    t.finger.press(t.centreOf({4, 16}));
    t.finger.dragTo(t.centreOf(test::lastSlot));
    t.finger.dragTo(t.centreOf({4, 17}));
    CHECK(t.grid.shownPicture().selection == SlotRect{.track = 4, .step = 16, .tracks = 1, .steps = 2});
    t.finger.dragTo(t.centreOf({3, 15}));
    CHECK(t.grid.shownPicture().selection == SlotRect{.track = 3, .step = 15, .tracks = 2, .steps = 2});
    CHECK(t.grid.shownPicture().cursor == SlotPosition{3, 15});
    CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect{.track = 3, .step = 15, .tracks = 2, .steps = 2});
}

TEST_CASE("dragging a gap moves the whole selection")
{
    TestGrid t;
    t.put({2, 2}, Stop{});
    t.selectBox({2, 2}, {5, 9});
    t.drag({3, 3}, {4, 4});
    CHECK(t.context.workspace.selection() == SlotRect::spanning({3, 3}, {6, 10}));
    CHECK(t.slots().at({3, 3}) == Slot{Stop{}});
    CHECK(t.slots().at({2, 2}) == Slot{Empty{}});
}

TEST_CASE("with Shift a drag draws a selection box even from a note, whatever else is held")
{
    using Mods = juce::ModifierKeys;
    for (const auto others : {0, static_cast<int>(Mods::ctrlModifier), static_cast<int>(Mods::altModifier)}) {
        TestGrid t;
        t.put({2, 2}, Note{.pitch = Pitch{60}});
        t.dragHolding(Mods::leftButtonModifier | Mods::shiftModifier | others, {2, 2}, {5, 9});
        CHECK(t.context.workspace.selection() == SlotRect::spanning({2, 2}, {5, 9}));
        CHECK(t.slots().at({2, 2}) == Slot{Note{.pitch = Pitch{60}}});
        CHECK(t.slots().at({5, 9}) == Slot{Empty{}});
    }
}

TEST_CASE("a drag selects up to where it is let go, also when only the release says where")
{
    TestGrid t;
    t.finger.held = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier;
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({2, 3}));
    t.finger.releaseAt(t.centreOf({4, 5}));
    CHECK(t.context.workspace.selection() == SlotRect{.track = 2, .step = 2, .tracks = 3, .steps = 4});

    t.finger.press(t.centreOf({6, 6}));
    t.finger.releaseAt(t.centreOf({6, 7}));
    CHECK(t.context.workspace.selection() == SlotRect{.track = 6, .step = 6, .tracks = 1, .steps = 2});
}

TEST_CASE("a drag that leaves the grid selects up to its edge")
{
    TestGrid t;
    t.finger.held = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier;
    t.dragToPoint({3, 10}, {-400, -400});
    CHECK(t.context.workspace.selection() == SlotRect{.track = 0, .step = 0, .tracks = 4, .steps = 11});
    t.dragToPoint({3, 10}, {9000, 9000});
    CHECK(t.context.workspace.selection() == SlotRect{.track = 3, .step = 10, .tracks = trackCount - 3, .steps = 22});
}

TEST_CASE("a track number selects its track")
{
    TestGrid t;
    t.finger.press(t.grid.slotPlaces().trackLabel(5).getCentre());
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::wholeTrack(5));
}

TEST_CASE("only the release makes a tap count")
{
    TestGrid t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.put({2, 4}, Note{.pitch = Pitch{60}, .velocity = Velocity{37}});
    t.finger.press(t.centreOf({2, 4}));
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 0});
    CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    CHECK(t.context.workspace.velocity() == Velocity{127});
    CHECK(t.context.workspace.playhead().step == 0);

    t.finger.release();
    CHECK(t.context.workspace.cursor() == SlotPosition{2, 4});
    CHECK(t.context.workspace.selection() == SlotRect::single({2, 4}));
    CHECK(t.context.workspace.velocity() == Velocity{37});
    CHECK(t.context.workspace.playhead().step == 4);
}

TEST_CASE("tapping a note moves the velocity slider to its loudness")
{
    TestGrid t;
    t.put({2, 4}, Note{.pitch = Pitch{60}, .velocity = Velocity{37}});
    t.tap({2, 4});
    CHECK(t.context.workspace.velocity() == Velocity{37});
    t.tap({2, 5});
    CHECK(t.context.workspace.velocity() == Velocity{37});
}

TEST_CASE("tapping moves the playhead only when its toggle is on, and dragging never does")
{
    TestGrid t;
    t.tap({0, 9});
    CHECK(t.context.workspace.playhead().step == 0);

    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.put({0, 9}, Stop{});
    t.drag({0, 9}, {0, 12}); // A stop that moves, and then a selection box.
    t.selectBox({3, 9}, {4, 12});
    CHECK(t.context.workspace.playhead().step == 0);
    t.tap({0, 9});
    CHECK(t.context.workspace.playhead().step == 9);
}

TEST_CASE("while playing, a tap on or after a break does all but the jump")
{
    constexpr int oneStep = 5513; // At 120 beats per minute.
    TestGrid t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.put({0, 16}, PatternBreak{});
    t.put({5, 20}, Note{.pitch = Pitch{60}, .velocity = Velocity{37}});
    t.context.workspace.togglePlay();
    t.listen(oneStep / 2);
    REQUIRE(t.context.workspace.playhead().step == 0);

    t.tap({5, 20});
    CHECK(t.context.workspace.selection() == SlotRect::single({5, 20}));
    CHECK(t.context.workspace.velocity() == Velocity{37});
    t.listen(oneStep);
    CHECK(t.context.workspace.playhead().step == 1);

    t.drag({5, 20}, {5, 8});
    t.listen(oneStep);
    CHECK(t.context.workspace.playhead().step == 2);

    t.tap({5, 8});
    t.listen(oneStep);
    CHECK(t.context.workspace.playhead().step == 8);
}

TEST_CASE("a tap jumps in the column that was pressed, even if the song has moved on since")
{
    constexpr int oneStep = 5513;
    TestGrid t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
    t.context.workspace.showPlace(second);
    t.put({0, 4}, PatternBreak{}); // Before the tapped step, but in the other column.
    t.context.workspace.showPlace(first);

    t.finger.press(t.centreOf({3, 8}));
    t.playUntilHeard(second);
    t.finger.release();
    CHECK(t.context.workspace.cursor() == SlotPosition{3, 8});
    t.listen(oneStep);
    CHECK(t.context.workspace.playhead().place == first);
    CHECK(t.context.workspace.playhead().step == 8);
    CHECK(t.context.workspace.shownPlace() == first);
}
