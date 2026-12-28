#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "ClickRun.h"
#include "PageRig.h"
#include "RealRig.h"

using namespace iconsequence;

namespace {
constexpr int songsInList = 12;

// The page over real song files, in a window of this size. "Bus" is open and has a change that is not saved.
struct RealPage : test::RealRig {
    RealPage(const AppFolders& usedFolders, juce::Point<int> size) : test::RealRig(usedFolders)
    {
        window.setSize(size.x, size.y);
        page.setSize(size.x, size.y);
        juce::MouseEvent::setDoubleClickTimeout(1000);
        edit(133);
        saveIn(bus);
        for (int copy = 2; copy <= songsInList; ++copy)
            REQUIRE(bus.copyFileTo(folders.songs.getChildFile("Song " + juce::String(copy) + ".rib")));
        REQUIRE(bus.loadFileAsData(saved));
        edit(150);
        click(placeOf(test::PageRig::button(page, "Song")));
        const auto rows = songsInList + 1; // With the way up.
        REQUIRE(waitUntil([&] { return list() != nullptr && list()->getListBoxModel()->getNumRows() == rows; }));
    }
    ~RealPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    juce::ListBox* list()
    {
        auto* songWindow = test::partOf<SongWindow>(page);
        return songWindow != nullptr ? test::partOf<juce::ListBox>(*songWindow) : nullptr;
    }
    QuestionBox* box() { return test::partOf<QuestionBox>(page); }
    bool isAsking() { return box() != nullptr && box()->getTitle().startsWith("You are about to lose changes"); }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }

    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        test::deliverMessages();
    }

    juce::Point<int> placeInRow(int row, int xOnPage, int fromTop = 22)
    {
        return {xOnPage, page.getLocalPoint(list(), list()->getRowPosition(row, true).getTopLeft()).y + fromTop};
    }

    // The second click opens the song, and the others follow just as fast. False when this machine was too slow.
    bool clickFiveTimes(juce::Point<int> place, int pause)
    {
        test::ClickRun run;
        click(place);
        for (int number = 2; number <= 5; ++number) {
            if (!run.waitForNext(pause))
                return false;
            click(place, pause);
            CAPTURE(number);
            REQUIRE(waitUntil([this] { return isAsking(); }));
            REQUIRE(isFileTheSame());
            REQUIRE(isAsking());
            REQUIRE_FALSE(box()->isParentOf(lastPress.part)); // Its answers have a rest of their own, which hides this.
        }
        return true;
    }

    void cancelQuestion()
    {
        press(juce::KeyPress::escapeKey);
        letGoOfKeys();
        REQUIRE(waitUntil([this] { return box() == nullptr; }));
    }

    void press(int key)
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{key});
        test::deliverMessages();
    }
    void letGoOfKeys()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        test::deliverMessages();
    }

    // Long enough for a save, if there was one.
    bool isFileTheSame()
    {
        waitUntil([] { return false; }, 5);
        waitUntil([this] { return !desk.isSaving(); });
        juce::MemoryBlock now;
        return bus.loadFileAsData(now) && now == saved;
    }

    const juce::File bus = folders.songs.getChildFile("Bus.rib");
    juce::MemoryBlock saved; // What is in the file of the open song.
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::int64 time = 1'000'000;
    test::LastPress lastPress;
    PageView page{model};
    test::HiddenWindow window{page};
};

// Presses Return once as soon as a button has the focus.
struct ReturnAtOnce final : juce::FocusChangeListener {
    ReturnAtOnce() { juce::Desktop::getInstance().addFocusChangeListener(this); }
    ~ReturnAtOnce() override { juce::Desktop::getInstance().removeFocusChangeListener(this); }

    void globalFocusChanged(juce::Component* part) override
    {
        if (isWaiting && dynamic_cast<juce::TextButton*>(part) != nullptr) {
            isWaiting = false;
            part->getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        }
    }

    bool isWaiting = false;
};
} // namespace

TEST_CASE("a triple click in the song list never answers whether to save the open song")
{
    juce::Point<int> size{1280, 800};
    SUBCASE("in a window of the usual size") {}
    SUBCASE("in a small window")
    {
        size = {960, 600};
    }
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), size};
    const auto rowsInView = rig.list()->getHeight() / rig.list()->getRowHeight();
    REQUIRE(rowsInView >= 7);
    const auto loseChanges = test::placeInListUnder("Lose changes", rig.page, rig.desk).x;
    const auto cancel = test::placeInListUnder("Cancel", rig.page, rig.desk).x;
    const auto besideQuestion = rig.page.getLocalArea(rig.list(), rig.list()->getLocalBounds()).getRight() - 40;
    for (int row = 1; row < rowsInView; ++row) { // The first one leads to the folder above.
        if (rig.list()->getListBoxModel()->getNameForRow(row).endsWith("open now")) // It does not open again.
            continue;
        CAPTURE(row);
        for (const auto place : {rig.placeInRow(row, loseChanges), rig.placeInRow(row, cancel),
                                 rig.placeInRow(row, loseChanges, 2), rig.placeInRow(row, besideQuestion)}) {
            CAPTURE(place.toString());
            rig.click(place);
            rig.click(place, 150);
            REQUIRE(rig.waitUntil([&] { return rig.isAsking(); }));
            rig.click(place, 150);
            REQUIRE(rig.isFileTheSame());
            REQUIRE(rig.isAsking());
            CHECK(rig.tempo() == Tempo{150});
            rig.cancelQuestion();
        }
    }
}

TEST_CASE("four or five clicks in the song list never answer whether to save the open song, however long they take")
{
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), {1280, 800}};
    juce::MouseEvent::setDoubleClickTimeout(test::ClickRun::doubleClick);
    const auto loseChanges = test::placeInListUnder("Lose changes", rig.page, rig.desk);
    const auto rowUnder = rig.list()->getRowContainingPosition(1, rig.list()->getLocalPoint(&rig.page, loseChanges).y);
    for (int row = rowUnder - 1; row <= rowUnder + 1; ++row) {
        CAPTURE(row);
        for (const int pause : {60, 150, 350, 400}) { // The clicks with the last two go on for more than a second.
            CAPTURE(pause);
            for (int tries = 1; !rig.clickFiveTimes(rig.placeInRow(row, loseChanges.x), pause); ++tries) {
                REQUIRE(tries < 10);
                if (rig.box() != nullptr)
                    rig.cancelQuestion();
            }
            rig.cancelQuestion();
        }
    }
}

TEST_CASE("Return that opens a song never saves over the file of the open one, pressed twice or held")
{
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), {1280, 800}};
    const auto row = rig.list()->getRowPosition(5, true).getCentre();
    rig.click(rig.page.getLocalPoint(rig.list(), row));
    rig.press(juce::KeyPress::returnKey);
    REQUIRE(rig.waitUntil([&] { return rig.isAsking(); }));

    SUBCASE("twice")
    {
        rig.letGoOfKeys();
        rig.press(juce::KeyPress::returnKey);
        rig.letGoOfKeys();
    }
    SUBCASE("three times")
    {
        for (int more = 0; more < 2; ++more) {
            rig.letGoOfKeys();
            rig.press(juce::KeyPress::returnKey);
        }
        rig.letGoOfKeys();
    }
    SUBCASE("held")
    {
        juce::MouseEvent::setDoubleClickTimeout(100);
        for (int repeat = 0; repeat < 5; ++repeat) {
            test::letTimeGoBy(repeat == 0 ? 200 : 30); // A key waits a while before it repeats.
            rig.press(juce::KeyPress::returnKey);
        }
        rig.letGoOfKeys();
    }
    CHECK(rig.isFileTheSame());
    REQUIRE(rig.isAsking());
    CHECK(rig.tempo() == Tempo{150});

    juce::MouseEvent::setDoubleClickTimeout(0); // As if the time of a double click had gone by.
    test::letTimeGoBy(1100); // The last press that did not count began a wait of its own.
    rig.press(juce::KeyPress::returnKey);
    CHECK(rig.waitUntil([&] { return rig.box() == nullptr && !rig.desk.hasUnsavedChanges(); }));
    CHECK_FALSE(rig.isFileTheSame());
}

TEST_CASE("Return that comes in the moment in which the question appears does not answer it")
{
    ReturnAtOnce second; // Hears of the focus before the page does, because it is older.
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), {1280, 800}};
    rig.click(rig.page.getLocalPoint(rig.list(), rig.list()->getRowPosition(5, true).getCentre()));
    SUBCASE("the warning about unsaved changes")
    {
        second.isWaiting = true;
        rig.press(juce::KeyPress::returnKey);
        REQUIRE(rig.waitUntil([&] { return !second.isWaiting; }));
        CHECK(rig.isFileTheSame());
        CHECK(rig.isAsking());
    }
    SUBCASE("a message, whose OK has no rest of its own")
    {
        rig.saveIn(rig.bus);
        for (const auto& file : rig.folders.songs.findChildFiles(juce::File::findFiles, false, "Song *.rib"))
            REQUIRE(file.replaceWithText("Not a song"));
        second.isWaiting = true;
        rig.press(juce::KeyPress::returnKey);
        REQUIRE(rig.waitUntil([&] { return !second.isWaiting; }));
        rig.waitUntil([] { return false; }, 20);
        REQUIRE(rig.box() != nullptr);
        CHECK_FALSE(rig.isAsking());
    }
}
