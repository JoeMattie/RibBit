#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>

using namespace iconsequence;
using juce::KeyPress;
using test::Finger;
using test::TestGrid;

namespace {
constexpr SlotPosition tapped{2, 6};
const Note note{.pitch = Pitch{60}};

struct GridWithNote : TestGrid {
    GridWithNote() { put(tapped, note); }
    void hold() { finger.press(centreOf(tapped)); }
};
} // namespace

TEST_CASE("a tapped note sounds until it is let go, after a short and after a long hold")
{
    GridWithNote t;
    t.hold();
    CHECK(t.listen(2000) > 0.001f);
    t.finger.release();
    CHECK_FALSE(t.isSounding());

    t.hold();
    for (int halfSecond = 0; halfSecond < 8; ++halfSecond)
        CHECK(t.isSounding());
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("a held note also ends when its release never arrives")
{
    struct Case {
        std::string whatHappens;
        std::function<void(GridWithNote&)> happen;
    };
    juce::Component window, otherWindow;
    const auto cases = {
        Case{"escape cancels the drag", [](auto& t) { t.type(KeyPress{KeyPress::escapeKey}); }},
        Case{"the mouse moves with nothing pressed",
             [](auto& t) { t.finger.moveWithNothingPressed(t.centreOf({0, 0})); }},
        Case{"another app comes to the front", [](auto& t) { t.grid.globalFocusChanged(nullptr); }},
        Case{"another window comes to the front", [&](auto& t) { t.grid.globalFocusChanged(&otherWindow); }},
        Case{"a key selects something else", [](auto& t) { t.type(KeyPress{KeyPress::downKey}); }},
        Case{"another pattern comes on screen",
             [](auto& t) { t.context.workspace.showPattern(t.addPattern(), std::nullopt); }},
        Case{"the grid leaves its window", [&](auto& t) { window.removeChildComponent(&t.grid); }},
        Case{"the next press is on an empty slot", [](auto& t) { t.finger.press(t.centreOf({7, 31})); }},
        Case{"the next press is on a track number",
             [](auto& t) { t.finger.press(t.grid.slotPlaces().trackLabel(5).getCentre()); }},
    };
    for (const auto& [whatHappens, happen] : cases) {
        CAPTURE(whatHappens);
        GridWithNote t;
        window.addChildComponent(t.grid);
        t.hold();
        REQUIRE(t.isSounding());
        happen(t);
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("a held note ends when the grid itself goes away")
{
    GridWithNote t;
    {
        GridArea shortLived{t.context};
        shortLived.setBounds(t.grid.getBounds());
        Finger{shortLived}.press(t.centreOf(tapped));
        REQUIRE(t.isSounding());
    }
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("a held note goes on when something else in the same window gets the focus")
{
    GridWithNote t;
    juce::Component window, neighbour;
    window.addChildComponent(t.grid);
    window.addChildComponent(neighbour);
    t.hold();
    t.grid.globalFocusChanged(&neighbour);
    CHECK(t.isSounding());
    t.finger.release();
}

TEST_CASE("a late release never cuts a note that the song has started since")
{
    GridWithNote t;
    t.put({tapped.track, 0}, Note{.pitch = Pitch{48}});
    t.hold();
    REQUIRE(t.isSounding());
    t.context.workspace.togglePlay();
    REQUIRE(t.listen(2000) > 0.001f);
    t.finger.release();
    CHECK(t.isSounding()); // The song's note on step 1 lasts until step 7.
}

TEST_CASE("the notes of a step sound until the arrow key is let go")
{
    const SlotPosition before{tapped.track, tapped.step - 1};
    GridWithNote t;
    t.tap(before);
    t.type(KeyPress{KeyPress::rightKey});
    CHECK(t.isSounding());
    CHECK(t.isSounding());
    t.grid.keyStateChanged(false, &t.grid);
    CHECK_FALSE(t.isSounding());

    t.tap(before);
    t.type(KeyPress{KeyPress::rightKey});
    REQUIRE(t.isSounding());
    t.grid.globalFocusChanged(nullptr);
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("letting go of an arrow key does not cut a note that is held on the grid")
{
    GridWithNote t;
    t.type(KeyPress{KeyPress::rightKey});
    t.hold();
    t.grid.keyStateChanged(false, &t.grid);
    CHECK(t.isSounding());
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}
