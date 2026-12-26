#include "../DoubleClickTime.h"
#include "../Messages.h"
#include "../synth/HiddenWindow.h"
#include "controls/DeliberatePress.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
using Source = juce::MouseInputSource::InputSourceType;

// A button that has just started to warn, in a window that nobody sees. Every losing button of the app asks the same
// way whether a click was meant.
struct WarningButton {
    WarningButton()
    {
        window.setSize(136, look::size::touchTarget);
        button.setBounds(window.getLocalBounds());
        button.onClick = [this] {
            ++clicks;
            losses += press.wasMeant() ? 1 : 0;
        };
        button.grabKeyboardFocus();
        press.warningAppears();
    }

    static void wait(int milliseconds)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        while (juce::Time::getMillisecondCounter() < end) {
            juce::Thread::sleep(2);
            test::deliverMessages();
        }
    }

    // Comes again and again while the key is held.
    void returnGoesDown()
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        test::deliverMessages();
    }

    void returnGoesUp()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        test::deliverMessages();
    }

    void pressReturn()
    {
        returnGoesDown();
        returnGoesUp();
    }

    void pressByScreenReader()
    {
        auto handler = static_cast<juce::Component&>(button).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        test::deliverMessages();
    }

    void letGo()
    {
        window.press(button, 1700, {1, 0}); // A hand is never quite still.
        window.release(button, 1800, {1, 0});
        test::deliverMessages();
    }

    juce::TextButton button{"Delete"};
    DeliberatePress press{button};
    test::HiddenWindow window{button};
    int clicks = 0, losses = 0;
};
} // namespace

TEST_CASE("a press that began too early loses nothing when the mouse lets go, whatever else has pressed the button")
{
    WarningButton rig;
    int clicksInBetween = 1;
    rig.window.press(rig.button, 1000);
    SUBCASE("nothing else")
    {
        clicksInBetween = 0;
        rig.wait(700);
    }
    SUBCASE("Return, too early as well")
    {
        rig.wait(100);
        rig.pressReturn();
        rig.wait(600);
    }
    SUBCASE("Return, later")
    {
        rig.wait(600);
        rig.pressReturn();
        rig.wait(150);
    }
    SUBCASE("a screen reader, early and later")
    {
        rig.wait(100);
        rig.pressByScreenReader();
        rig.wait(500);
        rig.pressByScreenReader();
        rig.wait(150);
        clicksInBetween = 2;
    }
    SUBCASE("a pen, which lets go first")
    {
        rig.window.release(rig.button, 1010, {}, Source::pen); // JUCE only gets to know the pen here.
        rig.wait(600);
        rig.window.click(rig.button, 1600, {}, Source::pen);
        rig.wait(150);
    }
    CHECK(rig.clicks == clicksInBetween);
    CHECK(rig.losses == 0);
    rig.letGo();
    CHECK(rig.clicks == clicksInBetween + 1);
    CHECK(rig.losses == 0);

    rig.window.click(rig.button, 3000);
    CHECK(rig.losses == 1); // The next press counts again.
}

TEST_CASE("a warning that comes while the mouse holds the button does not take that press, and takes the next one")
{
    WarningButton rig;
    rig.wait(600);
    rig.window.press(rig.button, 1000);
    rig.press.warningAppears();
    rig.wait(600);
    rig.letGo();
    CHECK(rig.clicks == 1);
    CHECK(rig.losses == 0);
    rig.pressReturn();
    CHECK(rig.losses == 1);
}

TEST_CASE("somebody who goes on pressing loses nothing until there has been a rest")
{
    WarningButton rig;
    std::function<void()> press = [&] { rig.window.click(rig.button, 1000); };
    SUBCASE("with the mouse") {}
    SUBCASE("with Return")
    {
        press = [&] { rig.pressReturn(); };
    }
    SUBCASE("with a screen reader")
    {
        press = [&] { rig.pressByScreenReader(); };
    }
    for (int number = 1; number <= 4; ++number) {
        rig.wait(250);
        press();
        CHECK(rig.clicks == number);
        CHECK(rig.losses == 0);
    }
    rig.wait(600);
    press();
    CHECK(rig.losses == 1);
}

TEST_CASE("a press that never reached the button starts the wait again")
{
    const test::DoubleClickTime time{0}; // The wait is half a second all the same.
    WarningButton rig;
    rig.wait(600); // Longer than half a second since the warning.
    rig.press.pressWasLost();
    rig.pressReturn();
    CHECK(rig.clicks == 1);
    CHECK(rig.losses == 0);
    rig.wait(600);
    rig.pressReturn();
    CHECK(rig.losses == 1);
}

TEST_CASE("a press that began in time counts, also when another one is lost before the mouse lets go")
{
    WarningButton rig;
    rig.wait(600);
    rig.window.press(rig.button, 1000);
    rig.press.pressWasLost();
    rig.letGo();
    CHECK(rig.losses == 1);
}

TEST_CASE("a warning that comes right after a lost press waits as long as a double click")
{
    const test::DoubleClickTime time{1000};
    WarningButton rig;
    rig.press.pressWasLost();
    rig.press.warningAppears(); // As when a question is drawn for the first time.
    rig.wait(520);
    rig.pressReturn();
    CHECK(rig.clicks == 1);
    CHECK(rig.losses == 0);
    rig.wait(1100);
    rig.pressReturn();
    CHECK(rig.losses == 1);
}

TEST_CASE("a warning that a press has just brought waits as long as a double click")
{
    const test::DoubleClickTime time{1000};
    WarningButton rig;
    std::function<void()> press = [&] { rig.window.click(rig.button, 1000); };
    SUBCASE("with the mouse") {}
    SUBCASE("with Return")
    {
        press = [&] { rig.pressReturn(); };
    }
    SUBCASE("with a screen reader")
    {
        press = [&] { rig.pressByScreenReader(); };
    }
    rig.wait(600);
    press();
    REQUIRE(rig.losses == 1);
    rig.press.warningAppears(); // As when Delete becomes Really delete?
    rig.wait(600);
    press();
    CHECK(rig.losses == 1);
    rig.wait(1100);
    press();
    CHECK(rig.losses == 2);
}

TEST_CASE("a click leaves the keyboard where it is, so that Return never presses a button whose click did not count")
{
    WarningButton rig;
    rig.window.setWantsKeyboardFocus(true);
    rig.window.grabKeyboardFocus();
    rig.window.click(rig.button, 1000);
    test::deliverMessages();
    REQUIRE(rig.clicks == 1);
    REQUIRE(rig.losses == 0);
    CHECK(rig.window.hasKeyboardFocus(false));
    rig.wait(600);
    rig.pressReturn();
    CHECK(rig.losses == 0);
}

TEST_CASE("the keyboard comes back to a button only when it does not warn any more")
{
    for (const bool stillWarns : {true, false}) {
        CAPTURE(stillWarns);
        WarningButton rig;
        rig.window.setWantsKeyboardFocus(true);
        REQUIRE(rig.button.hasKeyboardFocus(false));
        rig.window.loseFocus();
        rig.press.warningAppears();
        rig.press.moveOldFocusTo(rig.window);
        if (!stillWarns)
            rig.press.warningAppears(); // As when it says Delete again.
        rig.window.regainFocus();
        test::deliverMessages();
        CHECK(rig.button.hasKeyboardFocus(false) == !stillWarns);
        CHECK(rig.window.hasKeyboardFocus(false) == stillWarns);
    }
}

TEST_CASE("a button that warns gets the keyboard back with the window only when it was the last one to have it")
{
    for (const bool hasLeft : {true, false}) {
        CAPTURE(hasLeft);
        WarningButton rig;
        rig.window.setWantsKeyboardFocus(true);
        rig.press.moveOldFocusTo(rig.window);
        test::deliverMessages();
        REQUIRE(rig.window.hasKeyboardFocus(false));
        rig.button.grabKeyboardFocus(); // Somebody goes there, and that counts.
        test::deliverMessages();
        rig.window.loseFocus();
        rig.window.regainFocus();
        test::deliverMessages();
        CHECK(rig.button.hasKeyboardFocus(false));

        if (hasLeft)
            rig.window.grabKeyboardFocus();
        test::deliverMessages();
        juce::Component::unfocusAllComponents(); // As when a part goes grey.
        test::deliverMessages();
        rig.window.loseFocus();
        rig.window.regainFocus();
        test::deliverMessages();
        CHECK(rig.button.hasKeyboardFocus(false) == !hasLeft);
        CHECK(rig.window.hasKeyboardFocus(false) == hasLeft);
    }
}

TEST_CASE("a screen reader can lead the keyboard to a button that warns, also when nothing has it")
{
    WarningButton rig;
    rig.window.setWantsKeyboardFocus(true);
    juce::Component::unfocusAllComponents();
    test::deliverMessages();
    rig.press.moveOldFocusTo(rig.window);
    rig.button.grabKeyboardFocus();
    test::deliverMessages();
    CHECK(rig.button.hasKeyboardFocus(false));
}
