#include "FaderMouse.h"
#include "mixer/VolumeFader.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using mixer::VolumeFader;
using test::FaderMouse;

namespace {
struct FaderRig {
    FaderRig() { fader.setSize(52, 120); }

    int amount() const { return fader.volume().value(); }

    VolumeFader fader{Volume{80}};
    FaderMouse mouse{fader};
};
} // namespace

TEST_CASE("the amount is the position squared")
{
    FaderRig rig;
    CHECK(rig.fader.valueToProportionOfLength(100) == doctest::Approx(1.0));
    CHECK(rig.fader.valueToProportionOfLength(80) == doctest::Approx(0.894).epsilon(0.001));
    CHECK(rig.fader.valueToProportionOfLength(50) == doctest::Approx(0.707).epsilon(0.001));
    CHECK(rig.fader.valueToProportionOfLength(25) == doctest::Approx(0.5));
    CHECK(rig.fader.valueToProportionOfLength(0) == doctest::Approx(0.0));
}

TEST_CASE("a tap changes nothing, at any amount and even when it slips a little")
{
    FaderRig rig;
    for (int amount = 0; amount <= 100; ++amount) {
        CAPTURE(amount);
        rig.fader.show(Volume{amount});
        rig.mouse.press(20.0f);
        rig.mouse.moveTo(23.0f);
        rig.mouse.release();
        CHECK(rig.amount() == amount);
    }
}

TEST_CASE("the fader moves as far as the hand, wherever it was grabbed")
{
    FaderRig rig;
    rig.fader.show(Volume{25}); // Halfway up.
    const float quarter = rig.fader.travel() / 4;

    for (const float start : {10.0f, 60.0f, 110.0f}) {
        CAPTURE(start);
        rig.fader.show(Volume{25});
        rig.mouse.press(start);
        rig.mouse.moveTo(start - 5.0f); // Up to here it could still be a tap.
        CHECK(rig.amount() == 25);
        rig.mouse.moveTo(start - 5.0f - quarter);
        CHECK(rig.amount() == 56); // 0.75 squared.
        rig.mouse.moveTo(start - 5.0f + quarter);
        CHECK(rig.amount() == 6); // 0.25 squared.
        rig.mouse.release();
    }
}

TEST_CASE("one quick movement counts in full, less the part that could be a tap")
{
    FaderRig rig;
    const auto after = [&](float movedUp) {
        const float position = 0.5f + (movedUp - 5.0f * (movedUp > 0 ? 1.0f : -1.0f)) / rig.fader.travel();
        return juce::roundToInt(100.0f * position * position);
    };
    for (const float end : {40.0f, 110.0f}) {
        CAPTURE(end);
        rig.fader.show(Volume{25}); // Halfway up.
        rig.mouse.press(80.0f);
        rig.mouse.moveTo(end);
        CHECK(rig.amount() == after(80.0f - end));
        rig.mouse.release();
        CHECK(rig.amount() == after(80.0f - end));
    }
}

TEST_CASE("a movement that only arrives with the release counts too")
{
    FaderRig rig;
    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.moveTo(40.0f);
    rig.mouse.release();
    const int expected = rig.amount();
    REQUIRE(expected > 25);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.releaseAt(40.0f);
    CHECK(rig.amount() == expected);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.moveTo(60.0f);
    rig.mouse.releaseAt(40.0f);
    CHECK(rig.amount() == expected);

    rig.fader.show(Volume{25});
    rig.mouse.press(80.0f);
    rig.mouse.releaseAt(77.0f);
    CHECK(rig.amount() == 25);
}

TEST_CASE("a drag past either end stops there")
{
    FaderRig rig;
    rig.mouse.drag(-500.0f);
    CHECK(rig.amount() == 100);
    rig.mouse.drag(500.0f);
    CHECK(rig.amount() == 0);
}

TEST_CASE("a double-click brings the usual amount back")
{
    FaderRig rig;
    rig.fader.show(Volume{12});
    rig.mouse.doubleClick();
    CHECK(rig.amount() == 80);
}

TEST_CASE("the arrow keys change it by one percent")
{
    FaderRig rig;
    CHECK(rig.fader.getWantsKeyboardFocus());
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    CHECK(rig.amount() == 81);
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.amount() == 79);

    rig.fader.show(Volume{100});
    rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey});
    CHECK(rig.amount() == 100);
    rig.fader.show(Volume{0});
    rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey});
    CHECK(rig.amount() == 0);
}

TEST_CASE("the space bar is left for Play")
{
    FaderRig rig;
    CHECK_FALSE(rig.fader.keyPressed(juce::KeyPress{juce::KeyPress::spaceKey}));
}

TEST_CASE("a notch of the wheel is one percent, and small movements of a trackpad add up")
{
    FaderRig rig;
    rig.mouse.turnWheel(1);
    CHECK(rig.amount() == 81);
    rig.mouse.turnWheel(-2);
    CHECK(rig.amount() == 79);
    for (int part = 1; part < 8; ++part) {
        rig.mouse.swipe(0.125f);
        CHECK(rig.amount() == 79);
    }
    rig.mouse.swipe(0.125f);
    CHECK(rig.amount() == 80);
    rig.mouse.swipe(3);
    CHECK(rig.amount() == 83);
    rig.mouse.turnWheel(100);
    CHECK(rig.amount() == 100);
    rig.mouse.turnWheel(-1);
    CHECK(rig.amount() == 99);
    rig.mouse.turnWheel(-200);
    CHECK(rig.amount() == 0);
    rig.mouse.turnWheel(1);
    CHECK(rig.amount() == 1);
}

TEST_CASE("the wheel ignores the inertial tail after the fingers leave the trackpad")
{
    FaderRig rig;
    for (int event = 0; event < 4; ++event)
        rig.mouse.swipeInertial(-1);
    CHECK(rig.amount() == 80);
    rig.mouse.turnWheel(-1);
    CHECK(rig.amount() == 79);
}
