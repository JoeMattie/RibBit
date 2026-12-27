// Select: its first press marks one corner, a click or Step marks the other, and its second press selects all between.

#include "Drawing.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotRect oldSelection{.track = 5, .step = 12, .tracks = 2, .steps = 3};
constexpr SlotPosition firstCorner{5, 12}; // The cursor is there.

struct SelectGrid : test::TestGrid {
    explicit SelectGrid(bool isPlaying = false)
    {
        openBusyPattern();
        workspace.select(oldSelection);
        if (isPlaying)
            workspace.togglePlay();
        hear(1000);
        song = context.editor.snapshot();
    }

    void hover(SlotPosition slot) { finger.moveWithNothingPressed(centreOf(slot)); }

    void stepBy(int steps)
    {
        for (int step = 0; step < std::abs(steps); ++step)
            workspace.letGo(workspace.pressStep(steps > 0 ? 1 : -1));
    }

    void typeArrows(int key, int times)
    {
        for (int press = 0; press < times; ++press)
            type(KeyPress{key});
    }

    // Among the slots. The number of the track beside them is green too.
    std::string colourOfBox() const
    {
        const auto drawn = test::drawGrid(grid.shownPicture());
        const auto slots = grid.slotPlaces().allSlots().toNearestInt();
        const juce::Image::BitmapData pixels{drawn, juce::Image::BitmapData::readOnly};
        bool isRed = false, isGreen = false;
        for (int y = slots.getY(); y < slots.getBottom(); ++y)
            for (int x = slots.getX(); x < slots.getRight(); ++x) {
                const auto colour = pixels.getPixelColour(x, y);
                isRed = isRed || colour == look::colour::ribbitRed;
                isGreen = isGreen || colour == look::colour::ribbitGreen;
            }
        return isRed && isGreen ? "both" : isRed ? "red" : isGreen ? "green" : "none";
    }

    void checkIsRed(const SlotRect& box) const
    {
        CHECK(grid.shownPicture().selection == box);
        CHECK(grid.shownPicture().cursor == SlotPosition{box.track, box.step});
        CHECK(grid.shownPicture().isBoxBeingDrawn);
        CHECK(colourOfBox() == "red");
        CHECK(workspace.isSelecting());
        CHECK(workspace.selection() == oldSelection); // Until the second press.
        checkSongStays();
    }

    void checkIsSelected(const SlotRect& box) const
    {
        CHECK_FALSE(workspace.isSelecting());
        CHECK_FALSE(workspace.isDragging());
        CHECK(workspace.selection() == box);
        CHECK(grid.shownPicture().selection == box);
        CHECK_FALSE(grid.shownPicture().isBoxBeingDrawn);
        CHECK(colourOfBox() == "green");
        checkSongStays();
    }

    void checkSongStays() const
    {
        CHECK(context.editor.snapshot() == song);
        CHECK_FALSE(context.editor.canUndo());
    }

    Workspace& workspace = context.workspace;
    std::shared_ptr<const Song> song;
};

SlotRect boxTo(SlotPosition secondCorner)
{
    return SlotRect::spanning(firstCorner, secondCorner);
}

struct WayToSet {
    std::string name;
    std::function<void(SelectGrid&, SlotPosition)> setCorner; // Only once for each grid.
    bool canChangeTrack = true;
};
const std::vector<WayToSet> waysToSet{
    {"a click", [](auto& t, auto slot) { t.tap(slot); }},
    {"a drag", [](auto& t, auto slot) { t.drag({14, 1}, slot); }},
    {"the arrow keys",
     [](auto& t, auto slot) {
         const int tracks = slot.track - firstCorner.track, steps = slot.step - firstCorner.step;
         t.typeArrows(tracks > 0 ? KeyPress::downKey : KeyPress::upKey, std::abs(tracks));
         t.typeArrows(steps > 0 ? KeyPress::rightKey : KeyPress::leftKey, std::abs(steps));
     }},
    {"Step", [](auto& t, auto slot) { t.stepBy(slot.step - firstCorner.step); }, false}};
} // namespace

TEST_CASE("Select, a second corner and Select again select everything between the corners, and change nothing else")
{
    struct Corner {
        std::string name;
        SlotPosition slot;
    };
    const std::vector<Corner> corners{{"right on the same track", {5, 17}},
                                      {"left on the same track", {5, 3}},
                                      {"the last step", {5, 31}},
                                      {"the first step", {5, 0}},
                                      {"below", {9, 12}},
                                      {"below on the right", {8, 20}},
                                      {"below on the left", {15, 0}},
                                      {"above on the right", {0, 31}},
                                      {"above on the left", {3, 10}}};
    for (const auto& way : waysToSet)
        for (const auto& corner : corners)
            for (const bool isPlaying : {false, true}) {
                if (corner.slot.track != firstCorner.track && !way.canChangeTrack)
                    continue;
                CAPTURE(way.name);
                CAPTURE(corner.name);
                CAPTURE(isPlaying);
                SelectGrid t{isPlaying};
                CHECK(t.colourOfBox() == "green");
                t.workspace.pressSelect();
                t.checkIsRed(SlotRect::single(firstCorner));
                t.hear(1000);
                way.setCorner(t, corner.slot);
                t.hear(1000);
                t.checkIsRed(boxTo(corner.slot));
                t.workspace.pressSelect();
                t.checkIsSelected(boxTo(corner.slot));
                CHECK(t.workspace.isPlaying() == isPlaying);
            }
}

TEST_CASE("before a click, the box follows the pointer over the slots, and the second press takes no notice of that")
{
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        SelectGrid t{isPlaying};
        t.hover({2, 2}); // Before Select, this is nothing.
        CHECK(t.grid.shownPicture().selection == oldSelection);
        t.workspace.pressSelect();
        for (const auto slot : {SlotPosition{9, 20}, SlotPosition{5, 4}, SlotPosition{1, 30}}) {
            t.hover(slot);
            t.checkIsRed(boxTo(slot));
        }
        t.finger.moveWithNothingPressed(t.grid.slotPlaces().trackLabel(3).getCentre());
        t.checkIsRed(SlotRect::single(firstCorner));
        t.hover({9, 20});
        t.finger.leave(); // To the button.
        t.checkIsRed(SlotRect::single(firstCorner));
        t.hover({9, 20});
        t.workspace.pressSelect();
        t.checkIsSelected(SlotRect::single(firstCorner));
    }
}

TEST_CASE("once a corner is set, the pointer moves nothing, and another click or Step sets the corner again")
{
    constexpr SlotPosition corner{5, 16}, next{8, 21};
    for (const auto& way : waysToSet)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(way.name);
            CAPTURE(isPlaying);
            SelectGrid t{isPlaying};
            t.workspace.pressSelect();
            t.hover({9, 20});
            way.setCorner(t, corner); // From the first corner, not from where the pointer is.
            t.checkIsRed(boxTo(corner));
            t.hover({10, 3});
            t.checkIsRed(boxTo(corner));
            t.finger.leave();
            t.checkIsRed(boxTo(corner));

            t.tap(next);
            t.checkIsRed(boxTo(next));
            t.stepBy(-2);
            t.checkIsRed(boxTo({next.track, next.step - 2}));
            t.workspace.pressSelect();
            t.checkIsSelected(boxTo({next.track, next.step - 2}));
        }
}

TEST_CASE("the second corner follows a press until it is let go, and stays on the grid")
{
    SelectGrid t;
    t.workspace.pressSelect();
    t.finger.press(t.centreOf({9, 20}));
    t.checkIsRed(boxTo({9, 20}));
    t.finger.dragTo(t.centreOf({2, 3}));
    t.checkIsRed(boxTo({2, 3}));
    t.finger.dragTo({10'000, 10'000});
    t.checkIsRed(boxTo(test::lastSlot));
    t.finger.releaseAt(t.centreOf({7, 7}));
    t.checkIsRed(boxTo({7, 7}));
    t.workspace.pressSelect();
    t.checkIsSelected(boxTo({7, 7}));
}

TEST_CASE("Step and the arrow keys stop at the edges while Select waits, and do not go round")
{
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        SelectGrid t{isPlaying};
        t.workspace.pressSelect();
        t.stepBy(stepCount);
        t.checkIsRed(boxTo({5, stepCount - 1}));
        t.stepBy(-1);
        t.checkIsRed(boxTo({5, stepCount - 2}));
        t.stepBy(-stepCount);
        t.checkIsRed(boxTo({5, 0}));
        t.typeArrows(KeyPress::rightKey, stepCount + 3);
        t.typeArrows(KeyPress::downKey, trackCount);
        t.checkIsRed(boxTo(test::lastSlot));
        t.typeArrows(KeyPress::leftKey, stepCount + 3);
        t.typeArrows(KeyPress::upKey, trackCount);
        t.checkIsRed(boxTo({0, 0}));
        t.workspace.pressSelect();
        t.checkIsSelected(boxTo({0, 0}));

        t.stepBy(-1); // Now it goes round again.
        CHECK(t.workspace.cursor() == SlotPosition{0, stepCount - 1});
    }
}

TEST_CASE("Escape and a right click bring the old selection back, whatever has been marked by then")
{
    struct Stage {
        std::string name;
        std::function<void(SelectGrid&)> reach;
    };
    const std::vector<Stage> stages{
        {"the first corner", [](auto&) {}},
        {"the pointer over the grid", [](auto& t) { t.hover({9, 20}); }},
        {"a click", [](auto& t) { t.tap({9, 20}); }},
        {"Step", [](auto& t) { t.stepBy(4); }},
        {"a finger that is still down", [](auto& t) { t.finger.press(t.centreOf({9, 20})); }}};
    const std::vector<Stage> cancels{{"Escape", [](auto& t) { t.type(KeyPress{KeyPress::escapeKey}); }},
                                     {"a right click", [](auto& t) {
                                          const auto before = t.finger.held;
                                          t.pressRight({7, 2});
                                          t.finger.held = before;
                                      }}};
    for (const auto& stage : stages)
        for (const auto& cancel : cancels)
            for (const bool isPlaying : {false, true}) {
                CAPTURE(stage.name);
                CAPTURE(cancel.name);
                CAPTURE(isPlaying);
                SelectGrid t{isPlaying};
                const auto before = test::drawGrid(t.grid.shownPicture());
                t.workspace.pressSelect();
                stage.reach(t);
                cancel.reach(t);
                const auto checkIsOver = [&] {
                    CHECK_FALSE(t.workspace.isSelecting());
                    CHECK(t.workspace.selection() == oldSelection);
                    CHECK(t.workspace.cursor() == firstCorner);
                    CHECK(test::largestDifference(test::drawGrid(t.grid.shownPicture()), before) == 0);
                    t.checkSongStays();
                };
                checkIsOver();
                t.finger.dragTo(t.centreOf({3, 3}));
                t.finger.release();
                t.hover({12, 12});
                checkIsOver();
                t.tap({10, 5}); // A click is a click again.
                CHECK(t.workspace.selection() == SlotRect::single({10, 5}));
            }
}

TEST_CASE("the middle button, and a press beside the slots, set no corner, also when they go on to other slots")
{
    for (const bool hasCorner : {false, true}) {
        CAPTURE(hasCorner);
        SelectGrid t;
        t.workspace.pressSelect();
        if (hasCorner)
            t.tap({8, 16});
        const auto box = hasCorner ? boxTo({8, 16}) : SlotRect::single(firstCorner);
        const auto& places = t.grid.slotPlaces();
        for (const auto beside : {places.trackLabel(3).getCentre(), places.header(8).getCentre()}) {
            t.finger.press(beside);
            t.finger.dragTo(t.centreOf({9, 20}));
            t.finger.releaseAt(beside);
            t.checkIsRed(box);
        }
        t.finger.held = Mods{Mods::middleButtonModifier};
        t.drag({9, 20}, {10, 22});
        t.finger.leave();
        t.checkIsRed(box);
    }
}

TEST_CASE("a click for the second corner is silent, and Step lets its step be heard as always")
{
    for (const bool isHeard : {false, true}) {
        CAPTURE(isHeard);
        SelectGrid t;
        t.context.toggles.set(Toggle::hearTappedNote, true);
        t.context.toggles.set(Toggle::hearStep, isHeard);
        t.workspace.pressSelect();
        t.finger.press(t.centreOf({2, 15})); // On a note.
        CHECK(t.listen(4000) < 0.001f);
        t.finger.release();
        CHECK_FALSE(t.isSounding());
        const auto step = t.workspace.pressStep(1); // Beside other notes on step 17.
        CHECK((t.listen(4000) > 0.001f) == isHeard);
        t.workspace.letGo(step);
        t.checkIsRed(boxTo({2, 16}));
    }
}

TEST_CASE("while Select waits, Step sounds the step of the second corner and not that of the cursor")
{
    for (const bool isWithKey : {false, true})
        for (const int stepWithNote : {firstCorner.step, firstCorner.step + 1}) {
            CAPTURE(isWithKey);
            CAPTURE(stepWithNote);
            SelectGrid t;
            t.context.toggles.set(Toggle::hearStep, true);
            SlotGrid slots;
            slots.at({3, stepWithNote}) = Note{};
            t.openPattern(slots);
            t.workspace.select(SlotRect::single(firstCorner));
            t.workspace.pressSelect();
            if (isWithKey)
                t.type(KeyPress{KeyPress::rightKey});
            else
                t.workspace.pressStep(1);
            CHECK((t.listen(4000) > 0.001f) == (stepWithNote != firstCorner.step));
        }
}

TEST_CASE("the grid stays at its column until Select is done, although the song plays on in the next one")
{
    SelectGrid t;
    const int first = t.workspace.shownPlace(), next = t.addColumn();
    t.workspace.select(oldSelection);
    t.song = t.context.editor.snapshot();
    const auto shown = t.workspace.shownPatterns();
    t.workspace.togglePlay();
    t.workspace.pressSelect();
    t.playUntilHeard(next);
    CHECK(t.workspace.shownPlace() == first);
    t.tap({8, 20});
    CHECK(t.workspace.shownPatterns() == shown);
    t.checkIsRed(boxTo({8, 20}));
    t.workspace.pressSelect();
    CHECK(t.workspace.selection() == boxTo({8, 20}));
    CHECK(t.workspace.shownPlace() == next); // As after a box that is drawn with the mouse.
}
