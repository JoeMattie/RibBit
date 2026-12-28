#include "../HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
struct HoldRig : SynthRig {
    HoldRig() : SynthRig(controlTable(), builtInPresets()) { openPage(); }

    HoldToHearButton& button() { return dynamic_cast<HoldToHearButton&>(inTitle("Hold to hear")); }
    bool isHeard() { return run(4800) > 0.01f; }

    void pressWithScreenReader()
    {
        REQUIRE(button().createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::press));
    }
};
} // namespace

TEST_CASE("hold to hear sounds for as long as it is held")
{
    HoldRig rig;
    CHECK_FALSE(rig.isHeard());
    Pointer pointer{rig.button()};
    pointer.press();
    CHECK(rig.isHeard());
    rig.run(3 * 48000);
    CHECK(rig.isHeard());
    pointer.release();
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("hold to hear ends by itself when the time of the sound's length is over")
{
    HoldRig rig;
    rig.instrument.set(controlInfo(Control::lengthMs), 200);
    Pointer pointer{rig.button()};
    pointer.press();
    CHECK(rig.isHeard());
    rig.run(48000 / 2);
    CHECK_FALSE(rig.isHeard());
    pointer.release();
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("no note is left sounding, whatever ends the hold")
{
    HoldRig rig;
    Pointer pointer{rig.button()};
    pointer.press();
    REQUIRE(rig.isHeard());

    SUBCASE("the release never arrives")
    {
        test::waitInRealTime(300); // The real mouse is not down, which is how a lost release looks.
    }
    SUBCASE("the page closes")
    {
        rig.closePage();
    }
    SUBCASE("the button is hidden")
    {
        rig.button().setVisible(false);
    }
    SUBCASE("the instrument goes away")
    {
        rig.instrument.open(2); // The empty slot.
        rig.settle();
    }
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("hold to hear sounds for as long as a pen holds it, although no button of a mouse is down")
{
    constexpr auto pen = juce::MouseInputSource::InputSourceType::pen;
    HoldRig rig;
    test::HiddenWindow window{rig.page->titleRow()};
    window.click(rig.button(), 1000, {}, pen); // The first event of a new source can be lost.
    window.press(rig.button(), 2000, {}, pen);
    juce::ModifierKeys::currentModifiers = {}; // As Windows answers. Without a real window, JUCE answers from here.
    test::waitInRealTime(300);                 // The button looks several times whether it is still held.
    CHECK(rig.isHeard());
    window.release(rig.button(), 3000, {}, pen);
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("the return key holds a note, until the button loses the focus")
{
    HoldRig rig;
    auto& button = rig.button();
    CHECK(button.keyPressed(juce::KeyPress{juce::KeyPress::returnKey}));
    CHECK(button.keyPressed(juce::KeyPress{juce::KeyPress::returnKey})); // The key repeats.
    CHECK(rig.isHeard());
    button.focusLost(juce::Component::focusChangedDirectly);
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("the return key comes up")
{
    HoldRig rig;
    auto& button = rig.button();
    CHECK(button.keyPressed(juce::KeyPress{juce::KeyPress::returnKey}));
    CHECK(rig.isHeard());
    button.keyStateChanged(false); // No key is really down.
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("choosing a preset plays a short note that ends by itself, also when the page closes first")
{
    HoldRig rig;
    test::press(rig.page->titleRow(), "Next sound");
    CHECK(rig.isHeard());
    SUBCASE("the page stays open")
    {
        test::waitInRealTime(700);
    }
    SUBCASE("the page closes")
    {
        rig.closePage();
        test::letTimeGoBy(700);
    }
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("a held note and a short one never end each other")
{
    HoldRig rig;
    Pointer pointer{rig.button()};
    pointer.press();
    REQUIRE(rig.isHeard());

    SUBCASE("the short one sounds on when the held one is let go")
    {
        rig.pressWithScreenReader();
        pointer.release();
        rig.run(4800); // Longer than a note that was let go needs to fade.
        CHECK(rig.isHeard());
        test::letTimeGoBy(700);
    }
    SUBCASE("the held one sounds on when the time of an earlier short one is over")
    {
        pointer.release();
        test::press(rig.page->titleRow(), "Next sound");
        pointer.press();
        test::letTimeGoBy(700);
        CHECK(rig.isHeard());
        pointer.release();
    }
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("a note that cannot be let go at once is let go later, also when the page is gone")
{
    HoldRig rig;
    Pointer{rig.button()}.press();
    REQUIRE(rig.isHeard());
    while (rig.app.engine.keyUp(7)) {
        // Fills the queue to the sound thread, as if that were far behind.
    }
    rig.closePage();
    CHECK(rig.isHeard());
    test::letTimeGoBy(100);
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("hold to hear writes nothing, and never ends the note of a key that was pressed later")
{
    HoldRig rig;
    const auto before = rig.app.workspace.shownSlots();
    Pointer pointer{rig.button()};
    pointer.press();
    CHECK(rig.app.workspace.shownSlots() == before);

    rig.app.workspace.setWriting(false);
    const auto key = rig.app.workspace.pressKey(Pitch{64});
    pointer.release();
    rig.run(48000);
    CHECK(rig.isHeard());
    rig.app.workspace.letGo(key);
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("a held note sounds on when the song starts to play")
{
    HoldRig rig;
    Pointer pointer{rig.button()};
    pointer.press();
    REQUIRE(rig.isHeard());
    rig.app.workspace.togglePlay();
    rig.playStepByStep(4);
    REQUIRE(rig.app.workspace.isPlaying());
    CHECK(rig.isHeard());
    pointer.release();
    CHECK_FALSE(rig.isStillSounding()); // The song itself is empty.
}

TEST_CASE("a control that is changed while a note is held is heard at once")
{
    HoldRig rig;
    const auto& volume = controlInfo(Control::volume);
    Pointer pointer{rig.button()};
    pointer.press();
    REQUIRE(rig.isHeard());
    rig.instrument.set(volume, 0);
    rig.run(4800);
    CHECK_FALSE(rig.isHeard());
    rig.instrument.set(volume, 1);
    CHECK(rig.isHeard());
    pointer.release();
    CHECK_FALSE(rig.isStillSounding());
}

TEST_CASE("a screen reader says the name of the button, and plays a short note")
{
    HoldRig rig;
    CHECK(rig.button().createAccessibilityHandler()->getTitle() == "Hold to hear");
    rig.pressWithScreenReader();
    CHECK(rig.isHeard());
    test::waitInRealTime(700);
    CHECK_FALSE(rig.isStillSounding());
}
