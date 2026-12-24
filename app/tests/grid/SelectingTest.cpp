#include "TestGrid.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using test::TestGrid;

TEST_CASE("a tap places the cursor and selects only that slot")
{
    TestGrid t;
    t.drag({1, 1}, {4, 9});
    t.tap({6, 30});
    CHECK(t.context.workspace.cursor() == SlotPosition{6, 30});
    CHECK(t.context.workspace.selection() == SlotRect::single({6, 30}));
    CHECK(t.grid.shownPicture().cursor == SlotPosition{6, 30});
    CHECK(std::holds_alternative<Empty>(t.pattern().at({6, 30})));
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
        t.drag(start, end);
        CHECK(t.context.workspace.selection() == expected);
        CHECK(t.context.workspace.cursor() == SlotPosition{expected.track, expected.step});
        CHECK(t.grid.shownPicture().selection == expected);
    }
}

TEST_CASE("a drag can shrink and turn round before it ends")
{
    TestGrid t;
    t.finger.press(t.centreOf({4, 16}));
    t.finger.dragTo(t.centreOf({7, 31}));
    t.finger.dragTo(t.centreOf({4, 17}));
    CHECK(t.context.workspace.selection() == SlotRect{.track = 4, .step = 16, .tracks = 1, .steps = 2});
    t.finger.dragTo(t.centreOf({3, 15}));
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect{.track = 3, .step = 15, .tracks = 2, .steps = 2});
}

TEST_CASE("a drag selects up to where it is let go, also when only the release says where")
{
    TestGrid t;
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({2, 3}));
    t.finger.releaseAt(t.centreOf({4, 5}));
    CHECK(t.context.workspace.selection() == SlotRect{.track = 2, .step = 2, .tracks = 3, .steps = 4});

    t.finger.press(t.centreOf({6, 6}));
    t.finger.releaseAt(t.centreOf({6, 7}));
    CHECK(t.context.workspace.selection() == SlotRect{.track = 6, .step = 6, .tracks = 1, .steps = 2});
}

TEST_CASE("a key that changes the selection ends the drag that was selecting")
{
    TestGrid t;
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({2, 3}));
    t.type(juce::KeyPress{'a', juce::ModifierKeys::commandModifier, 0});
    t.finger.dragTo(t.centreOf({2, 4}));
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::wholePattern());
}

TEST_CASE("a drag that leaves the grid selects up to its edge")
{
    TestGrid t;
    t.dragToPoint({3, 10}, {-400, -400});
    CHECK(t.context.workspace.selection() == SlotRect{.track = 0, .step = 0, .tracks = 4, .steps = 11});
    t.dragToPoint({3, 10}, {9000, 9000});
    CHECK(t.context.workspace.selection() == SlotRect{.track = 3, .step = 10, .tracks = 5, .steps = 22});
}

TEST_CASE("a track number selects its track")
{
    TestGrid t;
    t.finger.press(t.grid.slotPlaces().trackLabel(5).getCentre());
    t.finger.release();
    CHECK(t.context.workspace.selection() == SlotRect::wholeTrack(5));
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

TEST_CASE("tapping moves the playhead only when its toggle is on")
{
    TestGrid t;
    t.tap({0, 9});
    CHECK(t.grid.shownPicture().playheadStep == 0);

    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.tap({0, 9});
    CHECK(t.grid.shownPicture().playheadStep == 9);
}
