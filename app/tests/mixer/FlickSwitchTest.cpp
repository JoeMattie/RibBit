// The switch of a pedal as a lever: a click flips it, and a hand can drag it over.

#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "mixer/pedals/FootSwitch.h"
#include "mixer/pedals/GrandTouringAmp.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
constexpr float way = 27;          // From one end to the other, on the pedal of the amp.
constexpr int untilItIsOver = 200; // Milliseconds. It takes less than half of that.

// The song is only a flag here.
struct SwitchRig {
    SwitchRig()
    {
        lever.showsLessMovement = [this] { return showsLessMovement; };
        lever.placeNow = [this] { return mixer::SwitchPlace{.isOn = isOn}; };
        lever.onClick = [this] {
            ++clicks;
            if (lever.isStillMeant())
                isOn = !isOn;
            lever.show(isOn);
        };
        lever.standOn(mixer::grandTouringAmp());
        lever.setBounds(mixer::grandTouringAmp()->onField.withZeroOrigin());
        lever.setVisible(true);
        window.emplace(lever);
    }
    // Up is more, as for the lever.
    void press() { window->pressAt(lever, hand = {12, 40}, now += 1000); }
    void dragUp(float by) { window->dragTo(lever, hand = hand.translated(0, -by), now += 10); }
    void release() { window->releaseAt(lever, hand, now += 10); }

    bool isOn = false, showsLessMovement = false;
    int clicks = 0;
    mixer::FootSwitch lever{"On", "Switches it"};
    std::optional<test::HiddenWindow> window;
    juce::Point<float> hand;
    juce::int64 now = 1000;
};
} // namespace

TEST_CASE("a click flips the switch, and the lever goes over by itself")
{
    SwitchRig rig;
    for (const bool isOn : {true, false}) {
        CAPTURE(isOn);
        rig.press();
        rig.dragUp(2); // No hand is quite still.
        rig.release();
        CHECK(rig.isOn == isOn);
        const float end = isOn ? 1.0f : 0.0f;
        CHECK_FALSE(juce::exactlyEqual(rig.lever.leverAt(), end)); // It is on its way.
        test::letTimeGoBy(untilItIsOver);
        CHECK(rig.lever.leverAt() == end);
    }
    CHECK(rig.clicks == 2);
}

TEST_CASE("the lever follows a hand, and goes over by itself once it is past the middle")
{
    SwitchRig rig;
    rig.press();
    rig.dragUp(way / 3);
    CHECK(rig.lever.leverAt() == doctest::Approx(1.0f / 3));
    rig.dragUp(-way / 6);
    CHECK(rig.lever.leverAt() == doctest::Approx(1.0f / 6));
    CHECK(rig.clicks == 0);
    rig.dragUp(way * 5 / 12);
    CHECK(rig.isOn);
    test::letTimeGoBy(untilItIsOver); // The hand is still there.
    CHECK(rig.lever.leverAt() == 1.0f);

    // One press switches once.
    rig.dragUp(-way);
    rig.release();
    test::letTimeGoBy(untilItIsOver);
    CHECK(rig.isOn);
    CHECK(rig.clicks == 1);
    CHECK(rig.lever.leverAt() == 1.0f);

    rig.press();
    rig.dragUp(-way * 2 / 3);
    rig.release();
    test::letTimeGoBy(untilItIsOver);
    CHECK_FALSE(rig.isOn);
    CHECK(rig.lever.leverAt() == 0.0f);
}

TEST_CASE("the lever falls back when the hand lets go before the middle")
{
    SwitchRig rig;
    rig.press();
    rig.dragUp(way * 0.4f);
    rig.release();
    test::letTimeGoBy(untilItIsOver);
    CHECK(rig.clicks == 0);
    CHECK(rig.lever.leverAt() == 0.0f);
}

TEST_CASE("the lever goes back when the press was meant for another song")
{
    SwitchRig rig;
    rig.press();
    rig.isOn = true; // Undo, for example, and the news of it is still on its way.
    rig.dragUp(way * 0.6f);
    rig.release();
    CHECK(rig.isOn);
    test::letTimeGoBy(untilItIsOver);
    CHECK(rig.lever.leverAt() == 1.0f);
}

TEST_CASE("with less movement, the lever is over at once")
{
    SwitchRig rig;
    rig.showsLessMovement = true;
    rig.press();
    rig.release();
    CHECK(rig.lever.leverAt() == 1.0f);
    rig.press();
    rig.dragUp(-way * 0.6f);
    CHECK(rig.lever.leverAt() == 0.0f);
    rig.release();
    CHECK(rig.clicks == 2);
}
