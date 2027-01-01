#include "../midi/MidiRig.h"
#include "../HiddenWindow.h"
#include "Checks.h"
#include "KeyboardRig.h"
#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

std::optional<Pitch> keyAt(float x, float y)
{
    return piano::keyAt({x, y}, 0, 14, {1400, 100});
}

} // namespace

TEST_CASE("every pitch has a key, and that key is found where it is drawn")
{
    const juce::Rectangle<float> area{0, 0, 5000, 100};
    for (int value = Pitch::lowest; value <= Pitch::highest; ++value) {
        const Pitch pitch(value);
        const auto key = piano::keyBounds(pitch, 0, piano::whiteKeyCount, area);
        INFO(value);
        CHECK(area.contains(key));
        CHECK(piano::keyAt({key.getCentreX(), key.getBottom() - 1}, 0, piano::whiteKeyCount, area) == pitch);
    }
}

TEST_CASE("black keys lie in front of white ones")
{
    CHECK(keyAt(50, 90) == Pitch(36));  // C-0
    CHECK(keyAt(95, 90) == Pitch(36));  // Below the black key.
    CHECK(keyAt(95, 10) == Pitch(37));  // C#0
    CHECK(keyAt(105, 10) == Pitch(37)); // Its right half.
    CHECK(keyAt(299, 10) == Pitch(40)); // There is no black key between E and F.
    CHECK_FALSE(keyAt(-1, 10));
    CHECK_FALSE(keyAt(50, 101));
}

TEST_CASE("keys are named as in the spec")
{
    CHECK(piano::nameOf(Pitch(36)) == "C-0");
    CHECK(piano::nameOf(Pitch(60)) == "C-2");
    CHECK(piano::nameOf(Pitch(61)) == "C#2");
    CHECK(piano::nameOf(Pitch(120)) == "C-7");
}

TEST_CASE("the octave buttons reach from C-0 to C-7")
{
    KeyboardRig rig;
    const auto showsAll = [&](const juce::String& button) {
        int presses = 0;
        while (find(rig.area, button).isEnabled() && ++presses < 20)
            click(rig.area, button);
        return rig.piano().keysInView();
    };
    CHECK(rig.piano().keysInView().lowest == Pitch(48));
    CHECK(showsAll("Octave down").lowest == Pitch(36));
    CHECK(showsAll("Octave up").highest == Pitch(120));
    CHECK(rig.range().getDescription() == "D-5 to C-7");
}

TEST_CASE("a press on the overview brings the keys under the mouse to the middle, up to both ends")
{
    KeyboardRig rig;
    HiddenWindow window{rig.area};
    auto& range = rig.range();
    const auto shownWithMouseOn = [&](int whiteKey) {
        const float keyWidth = static_cast<float>(range.getWidth()) / piano::whiteKeyCount;
        const int middle = juce::roundToInt((static_cast<float>(whiteKey) + 0.5f) * keyWidth);
        window.click(range, 1000, {middle - range.getWidth() / 2, 0});
        return range.getDescription();
    };
    CHECK(shownWithMouseOn(0) == "C-0 to B-1");
    CHECK(shownWithMouseOn(7) == "C-0 to B-1");
    CHECK(shownWithMouseOn(8) == "D-0 to C-2");
    CHECK(shownWithMouseOn(24) == "F-2 to E-4");
    CHECK(shownWithMouseOn(42) == "C-5 to B-6");
    CHECK(shownWithMouseOn(43) == "D-5 to C-7");
    CHECK(shownWithMouseOn(49) == "D-5 to C-7");
}

TEST_CASE("a key writes at the cursor and sounds until it is let go")
{
    KeyboardRig rig;
    rig.app.workspace.tapSlot({3, 7});
    rig.piano().touch(0, Pitch(64));
    CHECK(rig.noteAt(3, 7)->pitch == Pitch(64));
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    rig.piano().touch(0, std::nullopt);
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("with writing off, a key only sounds")
{
    KeyboardRig rig;
    rig.app.workspace.setWriting(false);
    rig.piano().touch(0, Pitch(64));
    CHECK(rig.run(1000) > silent);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("sliding along the keys plays and writes each one")
{
    KeyboardRig rig;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    for (const int pitch : {60, 61, 61, 62})
        rig.piano().touch(0, Pitch(pitch));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(60));
    CHECK(rig.noteAt(0, 1)->pitch == Pitch(61));
    CHECK(rig.noteAt(0, 2)->pitch == Pitch(62));
    CHECK_FALSE(rig.noteAt(0, 3));
}

TEST_CASE("of two fingers on one pitch, the last one counts, because they share a track")
{
    KeyboardRig rig;
    rig.piano().touch(0, Pitch(60));
    rig.piano().touch(1, Pitch(60));
    rig.piano().touch(0, std::nullopt);
    rig.runSteps(4);
    CHECK(rig.run(1000) > silent);
    rig.piano().touch(1, std::nullopt);
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("a held key stops when the cursor has moved to another track")
{
    KeyboardRig rig;
    rig.piano().touch(0, Pitch(60));
    rig.app.workspace.tapSlot({5, 0});
    rig.piano().touch(0, std::nullopt);
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("the keyboard's buttons are named, explained, large enough to tap and do not overlap")
{
    KeyboardRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the computer's keys play notes only when switched on")
{
    KeyboardRig rig;
    CHECK_FALSE(rig.type('z'));
    CHECK_FALSE(rig.app.editor.canUndo());

    click(rig.area, "Computer keys");
    CHECK(rig.type('z')); // The first C on screen.
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    rig.letGo();
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);

    CHECK(rig.type('s'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(49));
    rig.letGo();
    CHECK(rig.type('/'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(64));
    rig.letGo();
}

TEST_CASE("[ and ] change the octave, also with Computer off, and shortcuts are left to others")
{
    KeyboardRig rig;
    for (const bool isOn : {false, true}) {
        CAPTURE(isOn);
        rig.app.toggles.setComputerKeysPlayNotes(isOn);
        for (const auto& [key, view] : {std::pair{']', "C-2 to B-3"}, std::pair{'[', "C-1 to B-2"},
                                        std::pair{'[', "C-0 to B-1"}, std::pair{']', "C-1 to B-2"}}) {
            CHECK(rig.type(key));
            CHECK(rig.type(key)); // It repeats while it is held.
            CHECK(rig.range().getDescription() == view);
            rig.letGo();
        }
    }
    CHECK_FALSE(rig.app.editor.canUndo());

    const juce::KeyPress copy('c', juce::ModifierKeys::commandModifier, 0);
    const juce::KeyPress octaveWithShift(']', juce::ModifierKeys::shiftModifier, 0);
    CHECK_FALSE(rig.area.windowKeys().keyPressed(copy, nullptr));
    CHECK_FALSE(rig.area.windowKeys().keyPressed(octaveWithShift, nullptr));
    CHECK_FALSE(rig.type('q'));
}

TEST_CASE("Pads play locked tracks on press and release before returning to the piano")
{
    KeyboardRig rig;
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    workspace.tapSlot({5, 4});
    workspace.setWriting(true);
    HiddenWindow window{rig.area};
    window.click(find(rig.area, "Pads"), 1000);
    auto& last = find(rig.area, "Pad 16");
    window.press(last, 1200);
    REQUIRE(rig.noteAt(15, 4));
    CHECK(rig.noteAt(15, 4)->instrument == InstrumentNumber{16});
    CHECK(workspace.hasHeldNoteOwners());
    window.dragTo(last, {-12.0f, 10.0f}, 1250);
    CHECK(workspace.hasHeldNoteOwners());
    window.release(last, 1300);
    CHECK_FALSE(workspace.hasHeldNoteOwners());
    workspace.setWriting(false);
    const auto before = rig.app.editor.snapshot();
    window.press(find(rig.area, "Pad 1"), 1500);
    CHECK(workspace.hasHeldNoteOwners());
    click(rig.area, "Keytar");
    CHECK_FALSE(workspace.hasHeldNoteOwners());
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(workspace.isWriting());
    CHECK(workspace.cursor() == SlotPosition{5, 4});
    window.release(find(rig.area, "Pad 1"), 1600);
}

TEST_CASE("Pads release a held piano key and follow the Keytar switch in Options")
{
    KeyboardRig rig;
    rig.app.workspace.setWriting(false);
    auto& piano = rig.piano();
    piano.touch(1, Pitch{60});
    REQUIRE(rig.app.workspace.hasHeldNoteOwners());
    click(rig.area, "Pads");
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    CHECK(piano.isVisible());
    CHECK_FALSE(find(rig.area, "Pads").getToggleState());
    CHECK(find(rig.area, "Keytar").getToggleState());
    piano.lift(1);
}

TEST_CASE("Pads match computer and MIDI positions at middle C regardless of octave and scale")
{
    MidiRig rig(false);
    REQUIRE(rig.app.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    click(rig.area, "Pads");
    click(rig.area, "Octave up");
    rig.app.toggles.setRootAndScale({.root = 7, .scale = static_cast<Scale>(1)});
    constexpr std::string_view letters = "ZXCVBNM,ASDFGHJK";
    for (int i = 0; i < trackCount; ++i) {
        CAPTURE(i);
        rig.cursorOn(7, i + 1);
        const auto letter = letters.at(static_cast<std::size_t>(i));
        rig.press(letter);
        REQUIRE(rig.noteAt(i, i));
        CHECK(rig.noteAt(i, i)->pitch == Pitch{60});
        CHECK(rig.noteAt(i, i)->instrument == InstrumentNumber{i + 1});
        rig.letGoOf(letter);
        rig.cursorOn(7, i + 17);
        rig.hit(36 + i, 87);
        REQUIRE(rig.noteAt(i, i + 16));
        CHECK(rig.noteAt(i, i + 16)->pitch == Pitch{60});
        CHECK(rig.noteAt(i, i + 16)->velocity == Velocity{87});
        rig.letGoOfKey(36 + i);
        CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    }
    rig.hit(35);
    rig.hit(52);
    rig.press('Q');
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
}

TEST_CASE("Pads hold independent sources across an equal pitch chord")
{
    MidiRig rig(false);
    REQUIRE(rig.app.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    rig.cursorOn(5, 1);
    click(rig.area, "Pads");
    rig.press('Z');
    rig.hit(44);
    REQUIRE(rig.noteAt(0, 0));
    REQUIRE(rig.noteAt(8, 0));
    CHECK(rig.noteAt(0, 0)->instrument == InstrumentNumber{1});
    CHECK(rig.noteAt(8, 0)->instrument == InstrumentNumber{9});
    CHECK(rig.cursor() == "5:1");
    rig.hitOnB(44);
    rig.letGoOfKey(44);
    rig.letGoOf('Z');
    CHECK(rig.app.workspace.hasHeldNoteOwners());
    rig.letGoOnB(44);
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
}

TEST_CASE("assign a pad without moving the cursor and undo the assignment")
{
    KeyboardRig rig;
    auto& workspace = rig.app.workspace;
    workspace.tapSlot({5, 4});
    click(rig.area, "Pads");
    auto& last = find(rig.area, "Pad 16");
    REQUIRE(last.getDescription() == "Empty");
    REQUIRE(workspace.change(assignPad(PadNumber{16}, InstrumentNumber{1})));
    rig.deliverChanges();
    CHECK(last.getDescription() == "Instrument 1");
    CHECK(workspace.cursor() == SlotPosition{5, 4});
    workspace.undo();
    rig.deliverChanges();
    CHECK(last.getDescription() == "Empty");
    CHECK(workspace.cursor() == SlotPosition{5, 4});
    workspace.redo();
    workspace.setWriting(true);
    HiddenWindow window{rig.area};
    window.press(last, 1200);
    REQUIRE(rig.noteAt(5, 4));
    CHECK(rig.noteAt(5, 4)->instrument == InstrumentNumber{1});
    window.release(last, 1300);
}
