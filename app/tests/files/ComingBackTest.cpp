#include "PageBehind.h"

using namespace iconsequence;
using test::AskingPage;
using test::PageBehind;
using AskingBehind = test::HiddenWindow::AskingBehind;

namespace {
constexpr std::array everyWay{AskingBehind::doesNothing, AskingBehind::isTold, AskingBehind::getsFocus};
} // namespace

TEST_CASE("a click that brings the window back never answers the question that came or was there behind")
{
    for (const auto asking : everyWay)
        for (const bool isSomethingFocused : {true, false}) {
            CAPTURE(static_cast<int>(asking));
            CAPTURE(isSomethingFocused);
            PageBehind rig{asking, isSomethingFocused};
            rig.goBehind();
            rig.ask();
            rig.waitUntilAnswersCount();
            rig.comeInFront();
            rig.clickOn("Save");
            rig.hearOfFocus(); // After the click, as on Windows.
            CHECK(rig.given.isEmpty());
            if (!rig.isAsking())
                continue;

            rig.goBehind();
            rig.waitUntilAnswersCount();
            rig.comeInFront();
            rig.hearOfFocus();
            rig.clickOn("Don't save");
            CHECK(rig.given.isEmpty());
            if (!rig.isAsking())
                continue;

            rig.waitUntilAnswersCount();
            rig.clickOn("Don't save");
            CHECK(rig.given == juce::StringArray{"Don't save"});
        }
}

TEST_CASE("a click on Cancel that brings the window back counts, because it changes nothing")
{
    for (const auto asking : everyWay) {
        CAPTURE(static_cast<int>(asking));
        PageBehind rig{asking, true};
        rig.goBehind();
        rig.ask();
        rig.comeInFront();
        rig.clickOn("Cancel");
        CHECK(rig.given == juce::StringArray{"Cancel"});
    }
}

TEST_CASE("when the window is back, Return reaches the question that came behind, but not at once")
{
    for (const auto asking : everyWay)
        for (const bool isSomethingFocused : {true, false}) {
            CAPTURE(static_cast<int>(asking));
            CAPTURE(isSomethingFocused);
            PageBehind rig{asking, isSomethingFocused};
            rig.goBehind();
            rig.ask();
            rig.waitUntilAnswersCount();
            rig.comeInFront();
            rig.hearOfFocus();
            for (int repeat = 0; repeat < 3; ++repeat) // It is held since before.
                rig.returnGoesDown();
            CHECK(rig.given.isEmpty());
            CHECK(rig.panel().isEmpty()); // The focus was on the button for SONG.
            if (!rig.isAsking())
                continue;
            CHECK(rig.answer("Save").hasKeyboardFocus(false));

            rig.returnGoesUp();
            rig.waitUntilAnswersCount();
            rig.returnGoesDown();
            CHECK(rig.given == juce::StringArray{"Save"});
        }
}

TEST_CASE("when a key has brought the window back, the question soon has the keyboard, and the first calm click counts")
{
    for (const auto asking : {AskingBehind::doesNothing, AskingBehind::isTold}) {
        CAPTURE(static_cast<int>(asking));
        PageBehind rig{asking, true};
        rig.goBehind();
        rig.ask();
        REQUIRE_FALSE(rig.answer("Save").hasKeyboardFocus(false));
        rig.comeInFront();
        rig.hearOfFocus();
        // The app looks every tenth of a second whether it is in front. On a slow computer that takes longer.
        for (int more = 0; more < 1000 && !rig.answer("Save").hasKeyboardFocus(false); ++more)
            rig.waitInRealTime(5);
        REQUIRE(rig.answer("Save").hasKeyboardFocus(false));
        rig.waitUntilAnswersCount();
        rig.clickOn("Save");
        CHECK(rig.given == juce::StringArray{"Save"});
    }
}

TEST_CASE("a click does not answer when the app is not in front at that moment, even if nothing has told so before")
{
    PageBehind rig{AskingBehind::getsFocus, true};
    rig.ask();
    rig.waitUntilAnswersCount();
    LastInput::isAppInFront = [] { return false; };
    rig.clickOn("Save");
    CHECK(rig.given.isEmpty());
}

TEST_CASE("a question in a window that was never behind takes an answer after half a second")
{
    AskingPage rig;
    rig.waitInRealTime(520);
    rig.clickOn("Save");
    CHECK(rig.given == juce::StringArray{"Save"});
}

TEST_CASE("when a panel has closed behind another window, Tab goes on from the grid")
{
    PageBehind rig{AskingBehind::doesNothing, true};
    rig.button("Mixer").onClick();
    rig.settle();
    REQUIRE(rig.panel() == "Mixer");
    rig.goBehind();
    rig.button("Mixer").onClick(); // As from a screen reader.
    rig.settle();
    REQUIRE(rig.panel().isEmpty());
    rig.comeInFront();
    rig.hearOfFocus();
    rig.type(juce::KeyPress{juce::KeyPress::tabKey});
    CHECK(juce::Component::getCurrentlyFocusedComponent() == rig.afterGrid());
}
