// Where the keyboard is after a press that did not count as an answer.

#include "PageBehind.h"
#include "files/Paths.h"

using namespace iconsequence;
using AskingBehind = test::HiddenWindow::AskingBehind;

namespace {
const juce::KeyPress tab{juce::KeyPress::tabKey}, tabBack{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0};

enum class Click { tooEarly, inRun, bringsWindowBack, bringsWindowBackUnheard, besideTheBox, onTheText };
constexpr std::array everyClick{Click::tooEarly,         Click::inRun,
                                Click::bringsWindowBack, Click::bringsWindowBackUnheard,
                                Click::besideTheBox,     Click::onTheText};

struct RefusingPage : test::PageBehind {
    RefusingPage() : PageBehind(AskingBehind::doesNothing, true) {}

    juce::Component* focused() const { return juce::Component::getCurrentlyFocusedComponent(); }
    QuestionBox& box() { return *test::partOf<QuestionBox>(page); }
    juce::Point<int> placeInBox(juce::Point<int> place) { return page.getLocalPoint(&box(), place); }

    // Looks at the focus while the button is down too, because the frame around it must not jump there and back.
    void press(juce::Point<int> place, const juce::Component& toKeepFocus)
    {
        time += 5000;
        const auto fromMiddle = place - page.getLocalBounds().getCentre();
        window.press(page, time, fromMiddle);
        CHECK(focused() == &toKeepFocus);
        window.release(page, time + 50, fromMiddle);
        settle();
        CHECK(focused() == &toKeepFocus);
    }

    void refuse(Click kind, const juce::Button& wanted)
    {
        const auto& before = *focused();
        const auto place = placeOf(wanted);
        switch (kind) {
        case Click::tooEarly:
            return press(place, before);
        case Click::inRun:
            for (int times = 0; times < 3; ++times)
                press(place, before);
            return;
        case Click::bringsWindowBack:
        case Click::bringsWindowBackUnheard: // JUCE hears of it after the click, as on Windows.
            goBehind();
            waitUntilAnswersCount();
            comeInFront();
            if (kind == Click::bringsWindowBack)
                hearOfFocus();
            press(place, before);
            return hearOfFocus();
        case Click::besideTheBox:
            return press(placeInBox({20, 20}), before);
        case Click::onTheText:
            return press(place.translated(0, -look::size::touchTarget), before);
        }
    }

    void pressReturn()
    {
        returnGoesDown();
        returnGoesUp();
    }
};

struct SavingPage : RefusingPage {
    SavingPage()
    {
        ask();
        REQUIRE(focused() == &answer("Save"));
    }
};
} // namespace

TEST_CASE("after a press that did not count, Return gives the answer that it gave before")
{
    for (const auto kind : everyClick) {
        CAPTURE(static_cast<int>(kind));
        SavingPage rig;
        rig.refuse(kind, rig.answer("Don't save"));
        CHECK(rig.given.isEmpty());
        if (!rig.isAsking())
            continue;
        rig.waitUntilAnswersCount();
        rig.pressReturn();
        CHECK(rig.given == juce::StringArray{"Save"});
    }
}

TEST_CASE("after a press that did not count, Tab goes on from the answer that had the keyboard")
{
    for (const auto kind : everyClick) {
        CAPTURE(static_cast<int>(kind));
        SavingPage rig;
        rig.refuse(kind, rig.answer("Don't save"));
        REQUIRE(rig.isAsking());
        rig.type(tab);
        CHECK(rig.focused() == &rig.answer("Don't save"));
        rig.type(tabBack);
        CHECK(rig.focused() == &rig.answer("Save"));
    }
}

TEST_CASE("a press that did not count leaves the keyboard on the answer to which somebody has gone with Tab")
{
    for (const auto kind : everyClick) {
        CAPTURE(static_cast<int>(kind));
        SavingPage rig;
        rig.type(tab);
        rig.type(tab);
        REQUIRE(rig.focused() == &rig.answer("Cancel"));
        rig.refuse(kind, rig.answer("Don't save"));
        REQUIRE(rig.isAsking());
        rig.pressReturn();
        CHECK(rig.given == juce::StringArray{"Cancel"});
    }
}

TEST_CASE("a click on Don't save that came too early or brought the window back, and Return after it, save the song")
{
    for (const auto kind : {Click::tooEarly, Click::bringsWindowBack, Click::bringsWindowBackUnheard}) {
        CAPTURE(static_cast<int>(kind));
        RefusingPage rig;
        rig.saveOpenSongAs("Bus");
        rig.edit(133);
        rig.desk.newSong();
        rig.settle();
        REQUIRE(rig.asked().contains("Save changes"));
        rig.refuse(kind, rig.answer("Don't save"));
        rig.waitUntilAnswersCount();
        if (rig.isAsking())
            rig.pressReturn();
        CHECK_FALSE(rig.isAsking());
        CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song.tempo == Tempo{133});
    }
}

TEST_CASE("in no question does Return after a press that did not count give an answer that loses something")
{
    using namespace questions;
    const std::vector<Question> all{losesChangesByOpening("Bus", "Tram"),
                                    saveChanges("Bus"),        copyStaysBehind(),
                                    fileChangedOnDisk("Bus"),  nameIsTaken("Bus"),
                                    replaceWithRecovered("Bus"), deleteSong("Bus", true),
                                    exportStillRuns("Bus"),    recoverSong({}),
                                    soundsWouldBeLost({"Bass", "Air"}, Error{ErrorKind::cannotWrite, "Because."})};
    for (const auto& question : all) {
        CAPTURE(question.title);
        RefusingPage rig;
        std::optional<bool> hasLost;
        std::vector<std::function<void()>> answers;
        juce::String losing;
        for (const auto& answer : question.answers) {
            answers.push_back([&hasLost, loses = answer.losesSomething] { hasLost = loses; });
            if (answer.losesSomething)
                losing = answer.label;
        }
        rig.desk.ask(question, answers);
        rig.settle();
        REQUIRE(rig.isAsking());
        rig.refuse(Click::tooEarly, rig.answer(losing));
        CHECK_FALSE(hasLost.has_value());
        rig.waitUntilAnswersCount();
        rig.pressReturn();
        CHECK(hasLost == false);
    }
}

TEST_CASE("after a question that came while another program was in front, the keyboard is where it was before")
{
    for (const auto asking : {AskingBehind::doesNothing, AskingBehind::isTold, AskingBehind::getsFocus}) {
        CAPTURE(static_cast<int>(asking));
        test::PageBehind rig{asking, true};
        auto& loop = rig.button("Loop");
        loop.grabKeyboardFocus();
        rig.goBehind();
        rig.ask();
        rig.comeInFront();
        rig.hearOfFocus();
        // The app looks every tenth of a second whether it is in front. On a slow computer that takes longer.
        for (int more = 0; more < 1000 && !rig.answer("Save").hasKeyboardFocus(false); ++more)
            rig.waitInRealTime(5);
        REQUIRE(rig.answer("Save").hasKeyboardFocus(false));
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        REQUIRE_FALSE(rig.isAsking());
        CHECK(juce::Component::getCurrentlyFocusedComponent() == &loop);
    }
}

TEST_CASE("a click into the list of details moves the keyboard there, and Return gives no answer from there")
{
    RefusingPage rig;
    int given = 0;
    const auto count = [&given] { ++given; };
    const Error why{ErrorKind::cannotWrite, "Because."};
    rig.desk.ask(questions::soundsWouldBeLost({"Bass", "Air"}, why), {count, count, count});
    rig.settle();
    REQUIRE(rig.isAsking());
    auto& details = *test::partOf<juce::TextEditor>(rig.box());
    rig.click(rig.placeOf(details));
    CHECK(details.hasKeyboardFocus(false));
    rig.waitUntilAnswersCount();
    rig.pressReturn();
    CHECK(given == 0);
    CHECK(rig.isAsking());
}
