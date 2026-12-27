// The arrow keys while Clone waits. Where the copy lands is tested with the Workspace.

#include "TestGrid.h"

#include <doctest/doctest.h>

#include <set>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotPosition source{5, 9}, elsewhere{8, 17};

struct Arrow {
    std::string name;
    int key;
    SlotPosition target;
};
const std::vector arrows{Arrow{"up", KeyPress::upKey, {4, 9}}, Arrow{"down", KeyPress::downKey, {6, 9}},
                         Arrow{"left", KeyPress::leftKey, {5, 8}}, Arrow{"right", KeyPress::rightKey, {5, 10}}};

// A note, and a keyboard that knows which keys are down.
struct ArrowGrid : test::TestGrid {
    explicit ArrowGrid(SlotPosition place = source) : from(place)
    {
        grid.isKeyDown = [this](int key) { return keysDown.contains(key); };
        put(from, note);
        workspace.select(SlotRect::single(from));
        before = context.editor.snapshot();
    }

    // Also what a held key does again and again. Returns whether the grid has used the key.
    bool press(int key, int modifiers = Mods::noModifiers)
    {
        keysDown.insert(key);
        grid.keyStateChanged(true, &grid);
        return grid.keyPressed(KeyPress{key, Mods{modifiers}, 0}, &grid);
    }
    void letGo(int key)
    {
        keysDown.erase(key);
        grid.keyStateChanged(false, &grid);
    }
    void pressClone()
    {
        workspace.pressClone();
        REQUIRE(workspace.isCloning());
    }
    bool hasNote(SlotPosition slot) const { return slots().at(slot) == Slot{note}; }
    void checkIsPlacedAt(SlotPosition slot) const
    {
        CHECK(hasNote(from));
        CHECK(hasNote(slot));
        CHECK_FALSE(workspace.isHalfDone());
        CHECK(workspace.selection() == SlotRect::single(slot));
    }
    void checkWaitsOn() const
    {
        CHECK(workspace.isCloning());
        CHECK(context.editor.snapshot() == before);
        CHECK(workspace.selection() == SlotRect::single(from));
    }

    Workspace& workspace = context.workspace;
    SlotPosition from;
    std::shared_ptr<const Song> before;
    std::set<int> keysDown;
};
} // namespace

TEST_CASE("each arrow places the copy on its side, and nothing hangs on the pointer any more")
{
    for (const auto& arrow : arrows) {
        CAPTURE(arrow.name);
        ArrowGrid t;
        t.finger.moveWithNothingPressed(t.centreOf(elsewhere));
        t.pressClone();
        REQUIRE(t.grid.shownPicture().landsAsCopy);
        CHECK(t.press(arrow.key));
        t.checkIsPlacedAt(arrow.target);
        CHECK_FALSE(t.hasNote(elsewhere));
        CHECK_FALSE(t.grid.shownPicture().landsAsCopy);
        CHECK(t.grid.getMouseCursor() == juce::MouseCursor::NormalCursor);
    }
}

TEST_CASE("a held arrow counts once, and moves the cursor only after it was let go")
{
    for (const auto& arrow : arrows) {
        CAPTURE(arrow.name);
        ArrowGrid t;
        t.pressClone();
        for (int repeats = 0; repeats < 5; ++repeats)
            CHECK(t.press(arrow.key));
        t.checkIsPlacedAt(arrow.target);
        t.keysDown.insert('q');
        t.letGo('q'); // Another key goes up.
        CHECK(t.press(arrow.key));
        t.checkIsPlacedAt(arrow.target);

        t.letGo(arrow.key);
        const SlotPosition next{2 * arrow.target.track - source.track, 2 * arrow.target.step - source.step};
        CHECK(t.press(arrow.key));
        CHECK(t.workspace.cursor() == next);
        CHECK_FALSE(t.hasNote(next));
    }
}

TEST_CASE("an arrow that is held since before the press on Clone places nothing until it is pressed again")
{
    for (const auto& arrow : arrows) {
        CAPTURE(arrow.name);
        ArrowGrid t;
        t.press(arrow.key); // Moves the cursor.
        t.workspace.select(SlotRect::single(source));
        t.pressClone();
        for (int repeats = 0; repeats < 3; ++repeats)
            CHECK(t.press(arrow.key));
        t.checkWaitsOn();
        t.letGo(arrow.key);
        t.checkWaitsOn();
        CHECK(t.press(arrow.key));
        t.checkIsPlacedAt(arrow.target);
    }
}

TEST_CASE("after an arrow with no room for the copy, Clone waits on for another one")
{
    ArrowGrid t{{0, 0}};
    t.pressClone();
    for (const int key : {KeyPress::upKey, KeyPress::leftKey}) {
        CHECK(t.press(key));
        CHECK(t.press(key));
        t.checkWaitsOn();
        t.letGo(key);
    }
    t.press(KeyPress::rightKey);
    t.checkIsPlacedAt({0, 1});
}

TEST_CASE("Clone and an arrow, pressed in turns, go on in that direction")
{
    ArrowGrid t;
    for (int copies = 1; copies <= 3; ++copies) {
        t.pressClone();
        t.press(KeyPress::rightKey);
        t.letGo(KeyPress::rightKey);
        t.checkIsPlacedAt({source.track, source.step + copies});
    }
}

TEST_CASE("an arrow does nothing while the mouse holds the copy on the grid, and the release still places it")
{
    ArrowGrid t;
    t.pressClone();
    t.finger.press(t.centreOf(elsewhere));
    CHECK(t.press(KeyPress::rightKey));
    t.checkWaitsOn();
    t.finger.release();
    t.checkIsPlacedAt(elsewhere);
    CHECK_FALSE(t.hasNote({source.track, source.step + 1}));
}

TEST_CASE("an arrow with Shift, Ctrl, Alt or Cmd places nothing")
{
    for (const int held : {Mods::shiftModifier, Mods::ctrlModifier, Mods::altModifier, Mods::commandModifier}) {
        CAPTURE(held);
        ArrowGrid t;
        t.pressClone();
        CHECK_FALSE(t.press(KeyPress::rightKey, held));
        t.checkWaitsOn();
    }
}

TEST_CASE("the arrows still move the second corner while Select waits, also a held one")
{
    ArrowGrid t;
    t.workspace.pressSelect();
    for (int repeats = 0; repeats < 3; ++repeats)
        CHECK(t.press(KeyPress::rightKey));
    REQUIRE(t.workspace.isSelecting());
    CHECK(t.workspace.openSelection()->box() == SlotRect{source.track, source.step, 1, 4});
}
