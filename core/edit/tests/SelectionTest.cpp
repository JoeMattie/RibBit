#include "core/edit/Selection.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("a selection can be dragged in any direction")
{
    const SlotRect expected{.track = 2, .step = 5, .tracks = 3, .steps = 4};
    CHECK(SlotRect::spanning({2, 5}, {4, 8}) == expected);
    CHECK(SlotRect::spanning({4, 8}, {2, 5}) == expected);
    CHECK(SlotRect::spanning({4, 5}, {2, 8}) == expected);
}

TEST_CASE("a dragged block stops at the edge of the grid")
{
    const SlotRect block{.track = trackCount - 2, .step = 28, .tracks = 1, .steps = 3};
    CHECK(limitToGrid(block, {.tracks = 9, .steps = 9}) == SlotDistance{.tracks = 1, .steps = 1});
    CHECK(limitToGrid(block, {.tracks = -99, .steps = -99}) == SlotDistance{.tracks = 2 - trackCount, .steps = -28});
    CHECK(limitToGrid(block, {.tracks = -1, .steps = 1}) == SlotDistance{.tracks = -1, .steps = 1});
}

TEST_CASE("the cursor wraps on its own track")
{
    CHECK(stepCursor({3, 31}, 1) == SlotPosition{3, 0});
    CHECK(stepCursor({3, 0}, -1) == SlotPosition{3, 31});
}
