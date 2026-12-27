// Shift with the arrow keys moves a note while a hand plays on the keys of the screen, on the computer's keyboard and
// by MIDI.

#include "PlayedPage.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct CarryingPage : PlayedPage {
    explicit CarryingPage(Keys keysToPlay) : PlayedPage(keysToPlay)
    {
        auto& grid = *partOf<GridArea>(page);
        grid.isKeyDown = [](int) { return false; };
        grid.modifiersNow = [this] {
            return juce::ModifierKeys{isShiftDown ? juce::ModifierKeys::shiftModifier : 0};
        };
        put(0, 2, Note{.pitch = Pitch{60}});
        app.workspace.tapSlot({0, 2});
        start = app.editor.song();
    }

    void moveRight()
    {
        isShiftDown = true;
        type(juce::KeyPress{juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier, 0});
    }
    void letGoOfShift()
    {
        isShiftDown = false;
        window.getPeer()->handleKeyUpOrDown(false);
    }

    Song start;
};

} // namespace

TEST_CASE("a key pressed while Shift moves a note is only heard, also when Shift goes up while it still waits")
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        CarryingPage rig{keys};
        rig.moveRight();
        REQUIRE(rig.app.workspace.isCarrying());
        const auto moved = rig.app.editor.song();
        CHECK(rig.notesOn(3) == std::vector{60});
        rig.down(c);
        rig.after(200);
        rig.down(e);
        const bool isHeard = keys != Keys::ofComputer; // With Shift, a letter plays nothing.
        REQUIRE(rig.app.workspace.hasWaitingKeys() == isHeard);
        rig.after(50);
        REQUIRE(rig.app.workspace.hasWaitingKeys() == isHeard);
        rig.letGoOfShift();
        CHECK_FALSE(rig.app.workspace.isCarrying());
        CHECK(rig.isAnyKeyDown() == isHeard);
        rig.after(300);
        CHECK(rig.app.editor.song() == moved);
        rig.up(e);
        rig.up(c);
        CHECK(rig.app.editor.song() == moved);
        CHECK_FALSE(rig.isAnyKeyDown());
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.start);
    }
}

TEST_CASE("a key pressed after Shift has gone up writes as always, while one from before is still held")
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        CarryingPage rig{keys};
        rig.moveRight();
        const auto moved = rig.app.editor.song();
        rig.down(c);
        rig.after(200);
        rig.letGoOfShift();
        CHECK(rig.app.editor.song() == moved);
        rig.down(e);
        rig.after(300);
        CHECK(rig.notesOn(3) == std::vector{e});
        rig.up(e);
        rig.up(c);
        CHECK(rig.notesOn(3) == std::vector{e});
        CHECK_FALSE(rig.isAnyKeyDown());
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == moved);
        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == rig.start);
    }
}
