#include "Checks.h"

#include "keyboard/KeyRange.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;

struct KeyboardRig : Rig {
    KeyboardRig()
    {
        const auto place = layout::areaBounds().keyboard;
        area.setSize(place.getWidth(), place.getHeight());
    }

    /// Presses a key of the computer, or lets go of all of them. Returns whether it was used.
    bool type(char key)
    {
        area.windowKeys().isKeyDown = [](int) { return true; };
        return area.windowKeys().keyPressed(juce::KeyPress(key), nullptr);
    }
    void letGo()
    {
        area.windowKeys().isKeyDown = [](int) { return false; };
        area.windowKeys().keyStateChanged(false, nullptr);
    }

    Piano& piano() { return find<Piano>(area, "Piano keys"); }

    KeyboardArea area{app};
};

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
        return rig.piano().firstWhiteKey();
    };
    CHECK(piano::pitchOfWhiteKey(rig.piano().firstWhiteKey()) == Pitch(48));
    CHECK(piano::pitchOfWhiteKey(showsAll("Octave down")) == Pitch(36));
    CHECK(piano::pitchOfWhiteKey(showsAll("Octave up") + piano::whiteKeysShown - 1) == Pitch(120));
    CHECK(find<KeyRange>(rig.area, "Range of the piano keys").getDescription() == "D-5 to C-7");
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
    click(rig.area, "Write notes");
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

TEST_CASE("of two keys held on one track, the last one counts")
{
    KeyboardRig rig;
    rig.piano().touch(0, Pitch(60));
    rig.piano().touch(1, Pitch(67));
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

TEST_CASE("a touch counts from when the finger moved, not from when the screen got to it")
{
    KeyboardRig rig;
    std::vector<double> ages;
    rig.piano().onTouch = [&](int, std::optional<Pitch>, Piano::Moment when) {
        ages.push_back(std::chrono::duration<double, std::milli>(LiveEngine::Clock::now() - when).count());
    };
    const auto touchFrom = [&](int millisecondsAgo) {
        const auto then = juce::Time::getCurrentTime() - juce::RelativeTime::milliseconds(millisecondsAgo);
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        return juce::MouseEvent(source, {20.0f, 60.0f}, {}, 0, 0, 0, 0, 0, &rig.piano(), &rig.piano(), then,
                                {20.0f, 60.0f}, then, 1, false);
    };
    juce::Component& keys = rig.piano();
    keys.mouseDown(touchFrom(80));
    keys.mouseUp(touchFrom(30));
    keys.mouseDown(touchFrom(-50)); // The computer's clock was set back.
    REQUIRE(ages.size() == 3);
    CHECK(ages[0] == doctest::Approx(80).epsilon(0.2));
    CHECK(ages[1] == doctest::Approx(30).epsilon(0.4));
    CHECK(ages[2] >= 0);
}

TEST_CASE("the keyboard's buttons are named, explained, large enough to tap and do not overlap")
{
    KeyboardRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the computer's keys play notes only when switched on")
{
    KeyboardRig rig;
    CHECK_FALSE(rig.type('a'));
    CHECK_FALSE(rig.app.editor.canUndo());

    click(rig.area, "Computer keys");
    CHECK(rig.type('a')); // The first C on screen.
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    rig.letGo();
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);

    CHECK(rig.type('w'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(49));
    CHECK(rig.type(';'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(64));
    rig.letGo();
}

TEST_CASE("Z and X change the octave, and shortcuts are left to others")
{
    KeyboardRig rig;
    click(rig.area, "Computer keys");
    CHECK(rig.type('x'));
    rig.letGo();
    CHECK(rig.type('a'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(60));
    rig.letGo();
    CHECK(rig.type('z'));
    rig.letGo();
    CHECK(rig.type('a'));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    rig.letGo();

    const juce::KeyPress copy('c', juce::ModifierKeys::commandModifier, 0);
    const juce::KeyPress selectAll('a', juce::ModifierKeys::commandModifier, 0);
    CHECK_FALSE(rig.area.windowKeys().keyPressed(copy, nullptr));
    CHECK_FALSE(rig.area.windowKeys().keyPressed(selectAll, nullptr));
    CHECK_FALSE(rig.type('q'));
}
