#include "PageBehind.h"

using namespace iconsequence;
using AskingBehind = test::HiddenWindow::AskingBehind;

// An answer that asks "Really delete?" is pressed while nobody can see it: with the mouse still down from before, or by
// a screen reader. When the window is back, the keyboard must not be on it, or Return would throw something away.

namespace {
enum class Away { behindAnother, minimised, minimisedWithKeyboard };
enum class PressedBy { mouse, screenReader };

// The keyboard is on an answer that asks again, and every answer counts by now.
struct AnswerPressedBehind : test::PageBehind {
    AnswerPressedBehind(const Question& question, const juce::String& label, AskingBehind asking)
        : PageBehind(asking, true)
    {
        const auto remember = [this](const juce::String& answer) { return [this, answer] { given.add(answer); }; };
        std::vector<std::function<void()>> then;
        for (const auto& each : question.answers)
            then.push_back(remember(each.label));
        desk.ask(question, std::move(then));
        settle();
        REQUIRE(isAsking());
        risky = &answer(label);
        safe = &answer(question.answers[static_cast<size_t>(question.escape)].label);
        waitUntilAnswersCount();
        goTo(*risky);
    }

    void goTo(juce::Component& part) // As with Tab.
    {
        part.grabKeyboardFocus();
        settle();
        REQUIRE(part.hasKeyboardFocus(false));
    }
    void goAway(Away away)
    {
        if (away != Away::minimisedWithKeyboard)
            goBehind();
        window.isMinimised = away != Away::behindAnother;
    }
    void comeBack()
    {
        window.isMinimised = false;
        comeInFront();
        hearOfFocus();
    }
    // JUCE does not always tell that the window is back, so the app looks for itself, ten times a second.
    void waitForNextLook()
    {
        constexpr int mostTries = 40;
        for (int tries = 0; tries < mostTries && !safe->hasKeyboardFocus(false); ++tries)
            wait(50);
    }
    void pressWhileAway(PressedBy how, Away away)
    {
        if (how == PressedBy::mouse)
            window.press(*risky, time += 5000);
        goAway(away);
        if (how == PressedBy::mouse)
            window.release(*risky, time += 3000);
        else
            pressByScreenReader();
        settle();
    }
    void pressByScreenReader()
    {
        const auto handler = static_cast<juce::Component&>(*risky).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
    }

    juce::Component::SafePointer<juce::Button> risky; // Both go with the question.
    juce::Component::SafePointer<juce::Button> safe;
};

Question lostSongs()
{
    SongsToBringBack songs;
    songs.lost.home.folder = pathOf("/Old/App");
    songs.songs = {{"Songs/Bus.rib", {}}, {"Songs/Tram.rib", {}}};
    return questions::bringBackSongs(songs, {});
}

// The box can show any question, so the answers that ask again also stand first and last here.
Question madeUp()
{
    return {.title = "Two answers ask again",
            .text = "One stands first, and one last.",
            .lines = {},
            .answers = {{"Empty", true, "Really empty?"}, {"Keep"}, {"Burn", true, "Really burn?"}},
            .escape = 1};
}

void checkThatReturnIsSafe(const Question& question, Away away, AskingBehind asking)
{
    int tried = 0;
    for (const auto& answer : question.answers) {
        if (answer.askAgain.isEmpty())
            continue;
        for (const auto how : {PressedBy::mouse, PressedBy::screenReader}) {
            CAPTURE(answer.label);
            CAPTURE(away == Away::minimised);
            CAPTURE(static_cast<int>(asking));
            CAPTURE(how == PressedBy::screenReader);
            AnswerPressedBehind rig{question, answer.label, asking};
            rig.pressWhileAway(how, away);
            REQUIRE(rig.risky->getButtonText() == answer.askAgain);
            rig.comeBack();
            rig.waitForNextLook();
            CHECK(rig.safe->hasKeyboardFocus(false));
            rig.waitUntilAnswersCount();
            rig.returnGoesDown();
            CHECK(rig.given == juce::StringArray{question.answers[static_cast<size_t>(question.escape)].label});
            ++tried;
        }
    }
    CHECK(tried > 0);
}
} // namespace

TEST_CASE("Return never deletes the copies when somebody pressed that answer behind another window")
{
    for (const auto asking : {AskingBehind::doesNothing, AskingBehind::isTold, AskingBehind::getsFocus})
        checkThatReturnIsSafe(lostSongs(), Away::behindAnother, asking);
}

TEST_CASE("Return never deletes the copies when it comes before the app has noticed that its window is back")
{
    for (const auto how : {PressedBy::mouse, PressedBy::screenReader}) {
        CAPTURE(how == PressedBy::screenReader);
        AnswerPressedBehind rig{lostSongs(), "Delete the copies", AskingBehind::isTold};
        rig.pressWhileAway(how, Away::behindAnother);
        rig.comeBack();
        REQUIRE(rig.risky->hasKeyboardFocus(false)); // Nobody has moved it yet.
        rig.returnGoesDown();
        CHECK(rig.given.isEmpty());
        CHECK(rig.safe->hasKeyboardFocus(false));
    }
}

TEST_CASE("Return never deletes the copies when somebody pressed that answer in a minimised window")
{
    checkThatReturnIsSafe(lostSongs(), Away::minimised, AskingBehind::doesNothing);
}

// Nobody knows yet whether Windows ever leaves it there.
TEST_CASE("Return never deletes the copies when somebody pressed that answer in a minimised window with the keyboard")
{
    for (const auto how : {PressedBy::mouse, PressedBy::screenReader})
        for (const bool isToldOfFocus : {false, true}) {
            CAPTURE(how == PressedBy::screenReader);
            CAPTURE(isToldOfFocus);
            AnswerPressedBehind rig{lostSongs(), "Delete the copies", AskingBehind::doesNothing};
            rig.pressWhileAway(how, Away::minimisedWithKeyboard);
            REQUIRE(rig.risky->getButtonText() == "Really delete?");
            rig.window.isMinimised = false;
            if (isToldOfFocus)
                rig.hearOfFocus();
            rig.waitUntilAnswersCount();
            CHECK_FALSE(rig.risky->hasKeyboardFocus(false));
            rig.returnGoesDown();
            CHECK_FALSE(rig.given.contains("Delete the copies"));
        }
}

TEST_CASE("Return never gives any other answer that asks again when somebody pressed it while the window was away")
{
    for (const auto away : {Away::behindAnother, Away::minimised})
        checkThatReturnIsSafe(madeUp(), away, AskingBehind::doesNothing);
}

TEST_CASE("Return gives an answer that asks again once somebody has gone back to it, also after another window")
{
    for (const auto away : {Away::behindAnother, Away::minimised}) {
        CAPTURE(away == Away::minimised);
        AnswerPressedBehind rig{lostSongs(), "Delete the copies", AskingBehind::doesNothing};
        rig.pressWhileAway(PressedBy::screenReader, away);
        rig.comeBack();
        rig.goTo(*rig.risky);
        rig.goAway(away);
        rig.comeBack();
        CHECK(rig.risky->hasKeyboardFocus(false));
        rig.waitUntilAnswersCount();
        rig.returnGoesDown();
        CHECK(rig.given == juce::StringArray{"Delete the copies"});
    }
}
