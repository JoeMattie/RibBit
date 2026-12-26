#include "QuickPage.h"
#include "shell/LastInput.h"

using namespace iconsequence;

// "Delete the copies" can throw away the only copy of a song. So it asks "Really delete?" in the same place, and only a
// second press that is meant counts.

namespace {
// The question has been there long enough for every answer to count.
struct PageWithLostSongs : test::QuestionPage {
    PageWithLostSongs()
    {
        SongsToBringBack songs;
        songs.lost.home.folder = pathOf("/Old/App");
        songs.songs = {{"Songs/Bus.rib", {}}, {"Songs/Tram.rib", {}}};
        const auto remember = [this](const char* answer) { return [this, answer] { given.add(answer); }; };
        desk.ask(questions::bringBackSongs(songs, {}), {remember("Bring back"), remember("Delete"), remember("Later")});
        settle();
        REQUIRE(isAsking());
        remove = &answer("Delete the copies");
        waitUntilAnswersCount();
    }
    ~PageWithLostSongs() { comeInFront(); }

    // Longer than a double click, for a press that starts the wait again.
    void waitUntilAnswersCount() { wait(1020); }
    void clickOnDelete(int millisecondsLater = 5000) { click(placeOf(*remove), millisecondsLater); }
    bool asksAgain() const { return remove != nullptr && remove->getButtonText() == "Really delete?"; }

    void goBehind()
    {
        LastInput::isAppInFront = [] { return false; };
        window.loseFocus();
        settle();
    }
    void comeInFront()
    {
        LastInput::isAppInFront = [] { return true; };
        window.comeInFront();
    }

    juce::Component::SafePointer<juce::Button> remove; // Goes with the question.
};
} // namespace

TEST_CASE("a run of quick clicks on Delete the copies deletes nothing, and a calm one after it does")
{
    PageWithLostSongs rig;
    rig.clickOnDelete();
    for (int more = 0; more < 4; ++more) {
        rig.clickOnDelete(150);
        CHECK(rig.asksAgain());
    }
    CHECK(rig.given.isEmpty());
    rig.waitUntilAnswersCount();
    rig.clickOnDelete();
    CHECK(rig.given == juce::StringArray{"Delete"});
}

TEST_CASE("Return on Delete the copies deletes nothing, however long it is held")
{
    PageWithLostSongs rig;
    rig.remove->grabKeyboardFocus();
    rig.settle();
    for (int repeat = 0; repeat < 8; ++repeat) {
        rig.returnGoesDown();
        rig.wait(200);
    }
    CHECK(rig.asksAgain());
    CHECK(rig.given.isEmpty());
    CHECK(rig.answer("Later").hasKeyboardFocus(false));
    rig.returnGoesUp();
    rig.returnGoesDown();
    CHECK(rig.given == juce::StringArray{"Later"});
}

TEST_CASE("clicks on Delete the copies that do not count leave Return on an answer that deletes nothing")
{
    PageWithLostSongs rig;
    const auto pressReturn = [&] {
        rig.waitUntilAnswersCount();
        rig.returnGoesDown();
    };
    REQUIRE(rig.answer("Bring back").hasKeyboardFocus(false));
    SUBCASE("before the first one counts")
    {
        rig.goBehind(); // After that, every answer waits again.
        rig.comeInFront();
        rig.window.regainFocus();
        rig.settle();
        rig.clickOnDelete();
        CHECK_FALSE(rig.asksAgain());
        CHECK(rig.answer("Bring back").hasKeyboardFocus(false));
        pressReturn();
        CHECK(rig.given == juce::StringArray{"Bring back"});
    }
    SUBCASE("while it asks again")
    {
        rig.clickOnDelete();
        REQUIRE(rig.asksAgain());
        CHECK(rig.answer("Later").hasKeyboardFocus(false));
        for (int more = 0; more < 3; ++more) {
            rig.clickOnDelete(150);
            CHECK(rig.answer("Later").hasKeyboardFocus(false));
        }
        pressReturn();
        CHECK(rig.given == juce::StringArray{"Later"});
    }
}

TEST_CASE("Really delete? waits again when the window comes back from behind another program")
{
    PageWithLostSongs rig;
    rig.clickOnDelete();
    REQUIRE(rig.asksAgain());
    rig.goBehind();
    rig.waitUntilAnswersCount();
    rig.comeInFront();
    SUBCASE("with a click on it")
    {
        rig.clickOnDelete();
    }
    SUBCASE("in another way, and the click comes a moment later")
    {
        rig.window.regainFocus();
        rig.settle();
        rig.clickOnDelete();
    }
    CHECK(rig.asksAgain());
    CHECK(rig.given.isEmpty());
    rig.waitUntilAnswersCount();
    rig.clickOnDelete();
    CHECK(rig.given == juce::StringArray{"Delete"});
}
