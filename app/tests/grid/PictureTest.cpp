#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using grid::GridPicture;
using test::drawGrid;
using test::keepToLookAt;

TEST_CASE("pictures to check by eye")
{
    GridPicture picture{.pattern = test::busyPattern(),
                        .cursor = {2, 5},
                        .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
                        .playheadStep = 12,
                        .playheadStyle = PlayheadStyle::box,
                        .liftedFrom = std::nullopt};
    keepToLookAt(drawGrid(picture, 2.0f), "busy-box");
    keepToLookAt(drawGrid(picture, 1.0f), "busy-box-100");
    keepToLookAt(drawGrid(picture, 0.6f), "busy-box-smallest");
    picture.playheadStyle = PlayheadStyle::lineBehindNotes;
    keepToLookAt(drawGrid(picture, 2.0f), "busy-line-behind");
    picture.playheadStyle = PlayheadStyle::lineInFrontOfNotes;
    keepToLookAt(drawGrid(picture, 2.0f), "busy-line-in-front");
    picture.playheadStyle = PlayheadStyle::dash;
    keepToLookAt(drawGrid(picture, 2.0f), "busy-dash");
    keepToLookAt(drawGrid(GridPicture{.pattern = {}, .cursor = {}, .selection = {}, .playheadStep = 0}, 2.0f), "empty");

    // A block being dragged, shown where it will land.
    picture.playheadStyle = PlayheadStyle::box;
    picture.liftedFrom = picture.selection;
    picture.selection.track = 5;
    picture.selection.step = 18;
    picture.cursor = {5, 18};
    keepToLookAt(drawGrid(picture, 2.0f), "moving");
}

TEST_CASE("a picture of the whole page with notes")
{
    test::TestGrid t;
    auto song = t.context.editor.song();
    auto busy = test::busyPattern();
    busy.id = song.order.front();
    song.patterns.front() = busy;
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    t.selectBox({4, 8}, {6, 12});

    PageView page{t.model};
    page.setSize(1920, 1200);
    keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()), "page");
}
