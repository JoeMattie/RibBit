#include "Rig.h"

#include "controls/ControlsArea.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct HeldRig : Rig {
    bool sounds() { return run(1000) > 0.0001f; }
    bool soundsAfter(int steps)
    {
        runSteps(steps);
        return sounds();
    }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("a key that is let go while the engine has no room falls silent a moment later")
{
    HeldRig rig;
    rig.fillQueue(1);
    const Press press = rig.workspace.pressKey(Pitch(60)); // Takes the last place.
    rig.workspace.letGo(press);
    CHECK(rig.soundsAfter(8)); // Sound is back, and nobody has told the note to end.
    rig.waitForTimers();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a pressed slot that is let go while the queue is full stops without any more input")
{
    HeldRig rig;
    rig.put(0, 5, noteWith(60));
    rig.workspace.hearSlot({0, 5});
    CHECK(rig.sounds());
    rig.fillQueue();
    rig.workspace.letGoOfNotes();
    CHECK(rig.soundsAfter(8)); // The queue is empty now, and the note still sounds.
    rig.waitForTimers();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("letting go late does not end a newer note on that track")
{
    HeldRig rig;
    rig.fillQueue(1);
    rig.workspace.letGo(rig.workspace.pressKey(Pitch(60)));
    rig.run(100);
    const Press newer = rig.workspace.pressKey(Pitch(64));
    rig.waitForTimers();
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(newer);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a key that the engine has no room for leaves the note before it alone")
{
    HeldRig rig;
    rig.fillQueue(1);
    const Press first = rig.workspace.pressKey(Pitch(60));
    const Press refused = rig.workspace.pressKey(Pitch(64));
    rig.run(100);
    rig.workspace.letGo(refused);
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(first);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("letting go of a step button does not end a key pressed since on the same track")
{
    HeldRig rig;
    ControlsArea controls(rig.app);
    KeyboardArea keyboard(rig.app);
    rig.put(0, 1, noteWith(60));
    rig.put(4, 1, noteWith(67));
    rig.workspace.setWriting(false);
    auto& step = find(controls, "Step forward");
    auto& piano = find<Piano>(keyboard, "Piano keys");

    step.onClick();
    piano.touch(0, Pitch(72));
    step.onStateChange(); // The button is up.
    CHECK(rig.soundsAfter(8));
    piano.touch(0, std::nullopt);
    CHECK_FALSE(rig.soundsAfter(1)); // The step's own note on the other track has ended too.
}

TEST_CASE("letting go of a key of the computer does not end the same note played on screen since")
{
    HeldRig rig;
    KeyboardArea keyboard(rig.app);
    auto& piano = find<Piano>(keyboard, "Piano keys");
    auto& keys = keyboard.windowKeys();
    bool isHeld = true;
    keys.isKeyDown = [&](int) { return isHeld; };
    click(keyboard, "Computer keys");

    REQUIRE(keys.keyPressed(juce::KeyPress('a'), nullptr));
    piano.touch(0, rig.noteAt(0, 0)->pitch);
    isHeld = false;
    keys.keyStateChanged(false, nullptr);
    CHECK(rig.soundsAfter(8));
    piano.touch(0, std::nullopt);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a pressed slot and a key on the same track each end only their own note")
{
    HeldRig rig;
    rig.put(0, 5, noteWith(60));
    rig.workspace.setWriting(false);

    rig.workspace.hearSlot({0, 5});
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.workspace.setDragging(false);
    CHECK(rig.soundsAfter(8));

    rig.workspace.hearSlot({0, 5});
    rig.workspace.letGo(key);
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGoOfNotes();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a note that is being changed sounds in place of the pressed slot, and only while stopped")
{
    HeldRig rig;
    rig.put(0, 5, noteWith(60));
    rig.workspace.hearSlot({0, 5});
    rig.workspace.hearNote(0, noteWith(72));
    CHECK(rig.soundsAfter(8));
    CHECK(*rig.noteAt(0, 5) == noteWith(60));
    rig.workspace.letGoOfNotes(); // One is enough for both.
    CHECK_FALSE(rig.soundsAfter(1));

    rig.workspace.togglePlay();
    rig.workspace.hearNote(1, noteWith(72));
    CHECK_FALSE(rig.sounds()); // The song is still on step 1.
}

TEST_CASE("play ends a step that still sounds for its beat")
{
    HeldRig rig;
    rig.put(0, stepCount - 1, noteWith(60));
    rig.workspace.stepBack(); // From step 1 round to the last one.
    CHECK(rig.soundsAfter(1));
    rig.workspace.togglePlay();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("play does not end a key held since on the track of that step")
{
    HeldRig rig;
    rig.put(0, stepCount - 1, noteWith(60));
    rig.workspace.setWriting(false);
    rig.workspace.stepBack();
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.runSteps(1);
    rig.workspace.togglePlay();
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(key);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a step that sounds for a beat is not cut short by an older key")
{
    HeldRig rig;
    rig.put(0, 1, noteWith(60));
    rig.workspace.setWriting(false);
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.workspace.stepForward();
    rig.workspace.letGo(key);
    CHECK(rig.soundsAfter(2));
    CHECK_FALSE(rig.soundsAfter(4));
}
