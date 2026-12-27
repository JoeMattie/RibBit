#include "../TimeGoesBy.h"
#include "KeyboardRig.h"

#include "controls/LeftShelf.h"
#include "controls/HeldNotes.h"
#include "core/edit/SongCommands.h"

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

    /// Makes a beat 300 ms long, and lets more time than that go by.
    void playAt200() { REQUIRE(app.editor.apply(setTempo(Tempo(200))).ok()); }
    static void letABeatGoBy() { letTimeGoBy(400); }

    Workspace& workspace = app.workspace;
};

/// A HeldNotes alone, with the sound engine of a Rig, for the owners of places and their deadlines.
struct NoteRig : Rig {
    bool sounds() { return run(1000) > 0.0001f; }
    bool soundsAfterRelease()
    {
        runSteps(1);
        return sounds();
    }

    HeldNotes notes{app.engine};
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
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        HeldRig rig;
        rig.put(0, 25, noteWith(60));
        if (isPlaying)
            rig.workspace.togglePlay();
        rig.workspace.hearSlot({0, 25});
        CHECK(rig.sounds());
        rig.fillQueue();
        rig.workspace.letGoOfNotes();
        CHECK(rig.soundsAfter(8)); // The queue is empty now, and the note still sounds.
        rig.waitForTimers();
        CHECK_FALSE(rig.soundsAfter(1));
    }
}

TEST_CASE("a note that is only tried out sounds until it is let go, and is not written")
{
    HeldRig rig;
    REQUIRE(rig.workspace.isWriting());
    const Press press = rig.workspace.pressNote(noteWith(60));
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(press);
    CHECK_FALSE(rig.soundsAfter(1));
    CHECK_FALSE(rig.app.editor.canUndo());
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
    const Press refused = rig.workspace.pressKey(Pitch(60)); // The same pitch, so the same track.
    rig.run(100);
    rig.workspace.letGo(refused);
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(first);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("letting go of a step button does not end a key pressed since on the same track")
{
    HeldRig rig;
    LeftShelf shelf(rig.app);
    KeyboardArea keyboard(rig.app);
    rig.put(0, 1, noteWith(60));
    rig.put(4, 1, noteWith(67));
    rig.workspace.setWriting(false);
    auto& step = find(shelf, "Step forward");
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
    KeyboardArea keyboard(rig.app, letterOnUsKeyboard);
    auto& piano = find<Piano>(keyboard, "Piano keys");
    auto& keys = keyboard.windowKeys();
    bool isHeld = true;
    keys.isKeyDown = [&](int) { return isHeld; };
    click(keyboard, "Computer keys");

    REQUIRE(keys.keyPressed(juce::KeyPress('z'), nullptr));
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

TEST_CASE("while the song plays, a pressed slot and a key on the same track sound together until each is let go")
{
    for (const bool keyEndsFirst : {false, true}) {
        CAPTURE(keyEndsFirst);
        HeldRig rig;
        rig.put(0, 25, noteWith(60));
        rig.workspace.setWriting(false);
        rig.workspace.togglePlay();
        const Press key = rig.workspace.pressKey(Pitch(72));
        rig.workspace.hearSlot({0, 25});
        if (keyEndsFirst)
            rig.workspace.letGo(key);
        else
            rig.workspace.letGoOfNotes();
        CHECK(rig.soundsAfter(8));
        rig.workspace.letGo(key);
        rig.workspace.letGoOfNotes();
        CHECK_FALSE(rig.soundsAfter(1));
    }
}

TEST_CASE("a pitch that is tried out sounds in place of the pressed slot, whether the song plays or not")
{
    for (const bool isPlaying : {false, true}) {
        HeldRig rig;
        rig.put(0, 25, noteWith(60));
        if (isPlaying)
            rig.workspace.togglePlay();
        rig.workspace.hearSlot({0, 25});
        rig.workspace.tryPitches({NotePitch{{0, 25}, Pitch(72)}});
        CHECK(rig.soundsAfter(8));
        CHECK(*rig.noteAt(0, 25) == noteWith(60));
        rig.workspace.letGoOfNotes(); // One is enough for both.
        CHECK_FALSE(rig.soundsAfter(1));
    }
}

TEST_CASE("a step that is heard starts at its own pitch, also when its note has glide on")
{
    const auto heard = [](bool glides) {
        Rig rig;
        rig.app.toggles.set(Toggle::hearStep, true);
        rig.put(0, 1, noteWith(48));
        rig.put(0, 2, Note{.pitch = Pitch(72), .glide = glides});
        rig.app.workspace.stepForward();
        rig.run(1000);
        rig.app.workspace.stepForward();
        std::vector<float> left(3000);
        std::vector<float> right(left.size());
        rig.app.engine.process(left.data(), right.data(), 3000);
        return left;
    };
    CHECK(heard(true) == heard(false));
}

TEST_CASE("a step that play ends before it was ever heard makes no sound at all")
{
    Rig rig;
    rig.app.toggles.set(Toggle::hearStep, true);
    rig.put(0, 1, noteWith(60));
    rig.app.workspace.stepForward();
    rig.app.workspace.togglePlay();
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.run(240) == 0.0f); // From the very first sample, and not only once a fade-out is over.
    CHECK(rig.run(4800) == 0.0f);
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

TEST_CASE("a step sounds for a beat, and an older key does not cut it short")
{
    HeldRig rig;
    rig.playAt200();
    rig.put(0, 1, noteWith(60));
    rig.workspace.setWriting(false);
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.workspace.stepForward();
    rig.workspace.letGo(key);
    rig.waitForTimers();
    CHECK(rig.soundsAfter(1));
    rig.letABeatGoBy();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("at half speed a step sounds for a beat that is twice as long")
{
    HeldRig rig;
    rig.playAt200();
    rig.put(0, 1, noteWith(60));
    rig.workspace.setHalfSpeed(true);
    rig.workspace.stepForward();
    rig.letABeatGoBy();
    CHECK(rig.soundsAfter(1));
    rig.letABeatGoBy();
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a slot without a note, sounded for a beat, does not take its track from a key that is held")
{
    HeldRig rig;
    rig.put(0, 2, Stop{});
    rig.workspace.setWriting(false);
    for (const int step : {1, 2}) {
        CAPTURE(step);
        const Press key = rig.workspace.pressKey(Pitch(60));
        rig.workspace.soundSlotForABeat({0, step});
        CHECK(rig.soundsAfter(1));
        rig.workspace.letGo(key);
        CHECK_FALSE(rig.soundsAfter(1));
    }
}

TEST_CASE("the end of a step's beat does not end a key held since on its track")
{
    HeldRig rig;
    rig.playAt200();
    rig.put(0, 1, noteWith(60));
    rig.workspace.setWriting(false);
    rig.workspace.stepForward();
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.letABeatGoBy();
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(key);
    CHECK_FALSE(rig.soundsAfter(1));
}

TEST_CASE("a note with two owners keeps sounding when one goes, and another pitch takes it over from both")
{
    HeldRig rig;
    const Press first = rig.workspace.pressKey(Pitch(60));
    const Press second = rig.workspace.pressKey(Pitch(60));
    CHECK(rig.soundsAfter(8));
    const auto sent = rig.app.engine.commandsSent();
    rig.workspace.letGo(first);
    CHECK(rig.app.engine.commandsSent() == sent); // No new start, and no key up.
    CHECK(rig.soundsAfter(1));
    const Press other = rig.workspace.pressNote(noteWith(64)); // The same track, another pitch.
    CHECK(rig.soundsAfter(8));
    rig.workspace.letGo(second);
    CHECK(rig.soundsAfter(1)); // The older owner does not end the newer note.
    rig.workspace.letGo(other);
    CHECK_FALSE(rig.soundsAfter(1)); // And the old owners do not come back.
}

TEST_CASE("a key that takes over a preview on its pitch leaves no owner when the keys are up")
{
    NoteRig rig;
    const Note c = noteWith(48);
    const Press preview = rig.notes.newPress();
    const Press first = rig.notes.newPress();
    const Press second = rig.notes.newPress();
    rig.notes.sound(preview, 0, c, Layer::main, std::chrono::milliseconds(500));
    CHECK(rig.sounds());
    rig.notes.sound(first, 0, c, Layer::main, std::nullopt, true);
    rig.notes.sound(second, 0, c, Layer::main, std::nullopt, true);
    rig.notes.letGo(first);
    CHECK(rig.notes.isHeld(0));
    rig.notes.letGo(second);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
    letTimeGoBy(600);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a key that has taken over a preview sounds on past its time and ends when the key is up")
{
    NoteRig rig;
    const Note c = noteWith(48);
    const Press preview = rig.notes.newPress();
    const Press key = rig.notes.newPress();
    rig.notes.sound(preview, 0, c, Layer::main, std::chrono::milliseconds(500));
    rig.notes.sound(key, 0, c, Layer::main, std::nullopt, true);
    letTimeGoBy(600);
    CHECK(rig.notes.isHeld(0));
    CHECK(rig.sounds());
    rig.notes.letGo(key);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a preview on a pitch that a key holds does not end the key, and the key ends it")
{
    NoteRig rig;
    const Note c = noteWith(48);
    const Press key = rig.notes.newPress();
    const Press preview = rig.notes.newPress();
    rig.notes.sound(key, 0, c, Layer::main);
    rig.notes.sound(preview, 0, c, Layer::main, std::chrono::milliseconds(500));
    letTimeGoBy(600);
    CHECK(rig.notes.isHeld(0));
    CHECK(rig.sounds());
    rig.notes.letGo(key);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a preview on the pitch a key holds leaves nothing when the key goes up first")
{
    NoteRig rig;
    const Note c = noteWith(48);
    const Press key = rig.notes.newPress();
    const Press preview = rig.notes.newPress();
    rig.notes.sound(key, 0, c, Layer::main);
    rig.notes.sound(preview, 0, c, Layer::main, std::chrono::milliseconds(500));
    rig.notes.letGo(key);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
    letTimeGoBy(600);
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a copy on the pitch a key holds sounds for its beat after the key goes up")
{
    NoteRig rig;
    const Note c = noteWith(48);
    const Press key = rig.notes.newPress();
    const Press copy = rig.notes.newPress();
    rig.notes.sound(key, 0, c, Layer::main);
    rig.notes.sound(copy, 0, c, Layer::main, std::chrono::milliseconds(500), false, true);
    rig.notes.letGo(key);
    CHECK(rig.soundsAfterRelease());
    letTimeGoBy(600);
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a preview alone still ends by itself")
{
    NoteRig rig;
    const Press preview = rig.notes.newPress();
    rig.notes.sound(preview, 0, noteWith(48), Layer::main, std::chrono::milliseconds(500));
    CHECK(rig.sounds());
    waitInRealTime(600); // The one test of this time limit on a real clock.
    CHECK_FALSE(rig.notes.isHeld(0));
    CHECK_FALSE(rig.soundsAfterRelease());
}

TEST_CASE("a key on the pitch and track of a sound that is tried out ends it when it goes up")
{
    for (const bool isWriting : {true, false}) {
        CAPTURE(isWriting);
        HeldRig rig;
        rig.workspace.setWriting(isWriting);
        const Press first = rig.workspace.pressKey(Pitch(60));
        const Press other = rig.workspace.pressKey(Pitch(64));
        rig.workspace.letGo(first);
        rig.workspace.hearChosenPreset(noteWith(60)); // For half a second, on the track of the cursor.
        const Press again = rig.workspace.pressKey(Pitch(60));
        CHECK(rig.soundsAfter(1));
        rig.workspace.letGo(again);
        rig.workspace.letGo(other);
        CHECK_FALSE(rig.soundsAfter(1));
    }
}

TEST_CASE("a key on the pitch and track of a step that sounds for its beat ends it when it goes up")
{
    for (const bool isWriting : {true, false}) {
        CAPTURE(isWriting);
        HeldRig rig;
        rig.app.toggles.set(Toggle::hearStep, true);
        rig.put(0, 1, noteWith(60));
        rig.workspace.setWriting(isWriting);
        rig.workspace.stepForward();
        const Press key = rig.workspace.pressKey(Pitch(60));
        CHECK(rig.soundsAfter(1));
        rig.workspace.letGo(key);
        CHECK_FALSE(rig.soundsAfter(1));
    }
}
