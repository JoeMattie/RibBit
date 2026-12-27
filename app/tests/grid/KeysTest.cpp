#include "TestGrid.h"
#include "grid/GridKeys.h"

#include <doctest/doctest.h>

#include <chrono>
#include <functional>

using namespace iconsequence;
using juce::KeyPress;
using test::TestGrid;

namespace {
KeyPress withCommand(int key, int moreModifiers = 0)
{
    return {key, juce::ModifierKeys::commandModifier | moreModifiers, 0};
}
const Note note{.pitch = Pitch{64}};

/// Waits for something that a timer does. Returns whether it came. A busy computer can be late with it.
bool waitUntil(const std::function<bool()>& isSo)
{
    constexpr int longestWait = 100, milliseconds = 50;
    for (int waited = 0; waited < longestWait && !isSo(); ++waited) {
        juce::Thread::sleep(milliseconds);
        juce::Timer::callPendingTimersSynchronously();
    }
    return isSo();
}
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
    for (int press = 0; press < trackCount; ++press)
        t.type(KeyPress{KeyPress::downKey});
    CHECK(t.context.workspace.cursor() == test::lastSlot);
}

TEST_CASE("Delete clears the selection, and undo and redo work")
{
    TestGrid t;
    t.put({1, 1}, note);
    t.put({2, 2}, Stop{});
    t.selectBox({1, 1}, {2, 2});

    t.type(KeyPress{KeyPress::deleteKey});
    CHECK(t.slots().at({1, 1}) == Slot{Empty{}});
    CHECK(t.slots().at({2, 2}) == Slot{Empty{}});
    t.type(withCommand('z'));
    CHECK(t.slots().at({1, 1}) == Slot{note});
    CHECK(t.grid.shownPicture().slots.at({1, 1}) == Slot{note});
    t.type(withCommand('y'));
    CHECK(t.slots().at({1, 1}) == Slot{Empty{}});
    t.type(withCommand('z'));
    t.type(withCommand('z', juce::ModifierKeys::shiftModifier));
    CHECK(t.slots().at({1, 1}) == Slot{Empty{}});
}

TEST_CASE("Backspace erases to the left of the selection and moves it there, and Undo brings both back")
{
    TestGrid t;
    for (const int step : {2, 3, 4})
        t.put({1, step}, note);
    t.selectBox({1, 4}, {2, 6});
    const auto selected = [&t] { return t.grid.shownPicture().selection; };
    t.type(KeyPress{KeyPress::backspaceKey});
    CHECK(t.slots().at({1, 4}) == Slot{note});
    CHECK(t.slots().at({1, 3}) == Slot{Empty{}});
    CHECK(selected() == SlotRect::spanning({1, 3}, {2, 3}));
    t.type(KeyPress{KeyPress::backspaceKey});
    CHECK(t.slots().at({1, 2}) == Slot{Empty{}});
    CHECK(selected() == SlotRect::spanning({1, 2}, {2, 2}));
    t.type(withCommand('z'));
    t.type(withCommand('z'));
    CHECK(t.slots().at({1, 2}) == Slot{note});
    CHECK(t.slots().at({1, 3}) == Slot{note});
    CHECK(selected() == SlotRect::spanning({1, 4}, {2, 6}));
}

TEST_CASE("the frame of what Backspace and Delete erase is red at once, and green again by itself")
{
    for (const int key : {KeyPress::backspaceKey, KeyPress::deleteKey}) {
        CAPTURE(key);
        TestGrid t;
        auto now = LiveEngine::Clock::time_point{};
        t.context.workspace.keyClock = [&now] { return now; };
        for (const int step : {3, 4})
            t.put({1, step}, note);
        t.selectBox({1, 4}, {2, 4});
        CHECK(t.grid.shownPicture().redness == 0);
        t.type(KeyPress{key});
        CHECK(t.grid.shownPicture().redness == 1);
        now += std::chrono::milliseconds{600};
        CHECK(waitUntil([&t] { return t.grid.shownPicture().redness < 1; }));
        CHECK(t.grid.shownPicture().redness == doctest::Approx(0.5));
        now += std::chrono::milliseconds{400};
        CHECK(waitUntil([&t] { return t.grid.shownPicture().redness == 0; }));
    }
}

TEST_CASE("select all, copy and cut")
{
    TestGrid t;
    t.put(test::lastSlot, note);
    t.type(withCommand('a'));
    CHECK(t.context.workspace.selection() == SlotRect::wholeGrid());

    CHECK_FALSE(t.context.workspace.canPaste());
    t.type(withCommand('c'));
    CHECK(t.context.workspace.canPaste());
    CHECK(t.slots().at(test::lastSlot) == Slot{note});
    t.type(withCommand('x'));
    CHECK(t.slots().at(test::lastSlot) == Slot{Empty{}});
}

TEST_CASE("a block that was cut is pasted at the cursor, and each is one step to undo")
{
    TestGrid t;
    t.put({1, 4}, note);
    t.put({2, 6}, Stop{});
    t.selectBox({1, 4}, {2, 6});
    t.type(withCommand('x'));
    CHECK(t.slots().at({1, 4}) == Slot{Empty{}});
    CHECK(t.slots().at({2, 6}) == Slot{Empty{}});

    t.tap({5, 20});
    t.type(withCommand('v'));
    CHECK(t.slots().at({5, 20}) == Slot{note});
    CHECK(t.slots().at({6, 22}) == Slot{Stop{}});
    CHECK(t.grid.shownPicture().slots.at({5, 20}) == Slot{note});
    CHECK(t.context.workspace.cursor() == SlotPosition{5, 23});

    t.type(withCommand('z'));
    CHECK(t.slots().at({5, 20}) == Slot{Empty{}});
    CHECK(t.slots().at({1, 4}) == Slot{Empty{}});
    t.type(withCommand('z'));
    CHECK(t.slots().at({1, 4}) == Slot{note});
    CHECK(t.slots().at({2, 6}) == Slot{Stop{}});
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
