#include "TestGrid.h"
#include "grid/GridKeys.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using juce::KeyPress;
using test::TestGrid;

namespace {
KeyPress withCommand(int key, int moreModifiers = 0)
{
    return {key, juce::ModifierKeys::commandModifier | moreModifiers, 0};
}
const Note note{.pitch = Pitch{64}};
} // namespace

TEST_CASE("arrows move the cursor, round the ends of a track but not past the first or last one")
{
    TestGrid t;
    t.tap({0, 31});
    t.type(KeyPress{KeyPress::rightKey});
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 0});
    t.type(KeyPress{KeyPress::leftKey});
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 31});
    t.type(KeyPress{KeyPress::upKey});
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 31});
    for (int press = 0; press < 10; ++press)
        t.type(KeyPress{KeyPress::downKey});
    CHECK(t.context.workspace.cursor() == SlotPosition{7, 31});
}

TEST_CASE("delete and backspace clear the selection, and undo and redo work")
{
    for (const auto key : {KeyPress::deleteKey, KeyPress::backspaceKey}) {
        TestGrid t;
        t.put({1, 1}, note);
        t.put({2, 2}, Stop{});
        t.selectBox({1, 1}, {2, 2});

        t.type(KeyPress{key});
        CHECK(t.pattern().at({1, 1}) == Slot{Empty{}});
        CHECK(t.pattern().at({2, 2}) == Slot{Empty{}});
        t.type(withCommand('z'));
        CHECK(t.pattern().at({1, 1}) == Slot{note});
        CHECK(t.grid.shownPicture().pattern.at({1, 1}) == Slot{note});
        t.type(withCommand('y'));
        CHECK(t.pattern().at({1, 1}) == Slot{Empty{}});
        t.type(withCommand('z'));
        t.type(withCommand('z', juce::ModifierKeys::shiftModifier));
        CHECK(t.pattern().at({1, 1}) == Slot{Empty{}});
    }
}

TEST_CASE("select all, copy and cut")
{
    TestGrid t;
    t.put({7, 31}, note);
    t.type(withCommand('a'));
    CHECK(t.context.workspace.selection() == SlotRect::wholePattern());

    CHECK_FALSE(t.context.workspace.canPaste());
    t.type(withCommand('c'));
    CHECK(t.context.workspace.canPaste());
    CHECK(t.pattern().at({7, 31}) == Slot{note});
    t.type(withCommand('x'));
    CHECK(t.pattern().at({7, 31}) == Slot{Empty{}});
}

TEST_CASE("a block that was cut is pasted at the cursor, and each is one step to undo")
{
    TestGrid t;
    t.put({1, 4}, note);
    t.put({2, 6}, Stop{});
    t.selectBox({1, 4}, {2, 6});
    t.type(withCommand('x'));
    CHECK(t.pattern().at({1, 4}) == Slot{Empty{}});
    CHECK(t.pattern().at({2, 6}) == Slot{Empty{}});

    t.tap({5, 20});
    t.type(withCommand('v'));
    CHECK(t.pattern().at({5, 20}) == Slot{note});
    CHECK(t.pattern().at({6, 22}) == Slot{Stop{}});
    CHECK(t.grid.shownPicture().pattern.at({5, 20}) == Slot{note});
    CHECK(t.context.workspace.cursor() == SlotPosition{5, 23});

    t.type(withCommand('z'));
    CHECK(t.pattern().at({5, 20}) == Slot{Empty{}});
    CHECK(t.pattern().at({1, 4}) == Slot{Empty{}});
    t.type(withCommand('z'));
    CHECK(t.pattern().at({1, 4}) == Slot{note});
    CHECK(t.pattern().at({2, 6}) == Slot{Stop{}});
}

TEST_CASE("keys that belong to others are left alone")
{
    TestGrid t;
    for (const auto& key : {KeyPress{'z'}, KeyPress{'a'}, KeyPress{KeyPress::spaceKey}, KeyPress{KeyPress::escapeKey},
                            KeyPress{KeyPress::tabKey}, withCommand('s')})
        CHECK_FALSE(grid::handleKey(key, t.context.workspace));
}

TEST_CASE("keys reach the grid when something else on the page was used last")
{
    TestGrid t;
    juce::Component window; // Never shown, so it takes no focus from anyone.
    window.setSize(1280, 800);
    window.addToDesktop(juce::ComponentPeer::windowIsTemporary);
    window.addAndMakeVisible(t.grid);

    REQUIRE(window.getPeer() != nullptr);
    CHECK(window.getPeer()->handleKeyPress(KeyPress{KeyPress::rightKey}));
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 1});

    window.removeChildComponent(&t.grid);
    CHECK_FALSE(window.getPeer()->handleKeyPress(KeyPress{KeyPress::rightKey}));
}
