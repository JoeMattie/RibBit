#include "SoundsRig.h"

using namespace iconsequence;
using test::soundCalled;
using test::valueOf;

// The list shows a change at once, and the files follow. So a name can be free in the list while a sound on the disk
// still has it, and keeps it when the drive refuses the change.

namespace {
struct TakenRig : test::SoundsRig {
    TakenRig()
    {
        settle();
        saveNew("A", 0.25);
        settle();
    }

    void saveNew(const char* name, double value) { REQUIRE(own->save({soundCalled(name, value)})); }
    void replace(const char* name, double value) { REQUIRE(own->save({soundCalled(name, value)})); }

    // The app may not give any file this name, or not write at all.
    void refuseTheName(const char* name)
    {
        theDisk.beforeRename = [file = pathTo(fileCalled(name)).filename()](const auto&, const auto& to) {
            return to.filename() == file ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
    }
    void refuseToWrite()
    {
        theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    }
    void refuseToDeleteOnce()
    {
        theDisk.beforeRemoveOurs = [this](const auto&) {
            return deletes++ == 0 ? std::optional{DiskResult::inUse} : std::nullopt;
        };
    }
    void worksAgain()
    {
        answerAgain();
        theDisk.beforeRename = nullptr;
        theDisk.beforeRemoveOurs = nullptr;
    }

    // Every name in the list with the value that this sound has.
    juce::String sounds() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            for (const auto value : {0.25, 0.5, 0.75})
                if (valueOf(preset.sound) == valueOf(soundCalled("", value)))
                    all.add(toText(preset.sound.name) + " " + juce::String(value));
        return all.joinIntoString(", ");
    }

    void checkNowAndAfterARestart(const char* expected)
    {
        CHECK(sounds() == expected);
        restart();
        CHECK(sounds() == expected);
    }

    bool hasHeard(const char* words) const
    {
        return std::ranges::any_of(asked, [&](const auto& one) { return one.first.title.contains(words); });
    }

    bool closes()
    {
        asked.clear();
        mayClose = false;
        own->finish([this](bool may) { mayClose = may; });
        settle();
        return mayClose;
    }

    std::atomic<int> deletes = 0;
    bool mayClose = false;
};
} // namespace

TEST_CASE("a new sound never replaces one that keeps its name because its rename is refused")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.hasHeard("was not renamed"));
    CHECK(rig.hasHeard("A 2"));
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
}

TEST_CASE("a new sound never replaces one whose rename ends late")
{
    for (const auto givesUp : {false, true}) {
        CAPTURE(givesUp);
        TakenRig rig;
        rig.stopAnsweringAbout("B", 0);
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        rig.settle();
        CHECK(rig.sounds() == "A 0.25, A 2 0.5");
        REQUIRE(rig.asked[0].first.title.contains("is not finished"));
        if (givesUp)
            rig.asked[0].second.at(1)();
        rig.settle();
        rig.worksAgain();
        CHECK(rig.closes());
        rig.restart();
        CHECK(rig.sounds() == "A 0.25, A 2 0.5, B 0.25");
    }
}

TEST_CASE("a new sound never replaces one that was not deleted after all")
{
    for (const auto isDeleted : {false, true}) {
        CAPTURE(isDeleted);
        TakenRig rig;
        if (!isDeleted)
            rig.refuseToDeleteOnce();
        REQUIRE(rig.own->remove({"A"}));
        rig.saveNew("A", 0.5);
        rig.settle();
        CHECK(rig.hasHeard("was not deleted") != isDeleted);
        CHECK(rig.hasHeard("A 2") != isDeleted);
        rig.checkNowAndAfterARestart(isDeleted ? "A 0.5" : "A 0.25, A 2 0.5");
    }
}

TEST_CASE("a rename never replaces a sound that was not deleted after all")
{
    TakenRig rig;
    rig.saveNew("X", 0.75);
    rig.settle();
    rig.refuseToDeleteOnce();
    REQUIRE(rig.own->remove({"A"}));
    REQUIRE(rig.own->rename({"X"}, "A"));
    SUBCASE("only the rename")
    {
        rig.settle();
        CHECK(rig.hasHeard("was not deleted"));
        CHECK(rig.hasHeard("was not renamed"));
        rig.checkNowAndAfterARestart("A 0.25, X 0.75");
    }
    SUBCASE("and then Replace on the renamed one")
    {
        rig.replace("A", 0.5);
        rig.settle();
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
    }
}

TEST_CASE("Replace goes to the sound that had the name in the list, whatever it is called by then")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    SUBCASE("the new one")
    {
        rig.saveNew("A", 0.5);
        rig.replace("A", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
    SUBCASE("the renamed one")
    {
        rig.saveNew("A", 0.5);
        rig.replace("B", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 2 0.5, B 0.75"); // The old A was still in the way of the new one.
    }
}

TEST_CASE("Delete and Rename go to the sound that had the name in the list too")
{
    TakenRig rig;
    rig.refuseTheName("B");
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    const char* expected = nullptr;
    SUBCASE("Delete the new one")
    {
        REQUIRE(rig.own->remove({"A"}));
        expected = "A 0.25";
    }
    SUBCASE("Rename the new one")
    {
        REQUIRE(rig.own->rename({"A"}, "C"));
        expected = "A 0.25, C 0.5";
    }
    rig.settle();
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("new sounds that meet taken names get the next free ones")
{
    TakenRig rig;
    const char* expected = nullptr;
    SUBCASE("a sound has the next name already")
    {
        rig.saveNew("A 2", 0.75);
        rig.settle();
        rig.refuseTheName("B");
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        expected = "A 0.25, A 2 0.75, A 3 0.5";
    }
    SUBCASE("the next one is saved with the name that the first one gets")
    {
        rig.refuseTheName("B");
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.saveNew("A", 0.5);
        rig.saveNew("A 2", 0.75);
        expected = "A 0.25, A 2 0.5, A 3 0.75";
    }
    rig.settle();
    CHECK(rig.closes());
    rig.checkNowAndAfterARestart(expected);
}

TEST_CASE("a new sound that met a taken name and was not saved can be tried again")
{
    TakenRig rig;
    rig.refuseToWrite();
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.sounds() == "A 0.25, A 2 0.5");
    CHECK(rig.hasHeard("was not saved"));
    CHECK_FALSE(rig.closes());
    CHECK(rig.asked.back().first.title.contains("A 2"));
    rig.worksAgain();
    SUBCASE("at Quit")
    {
        const auto tryAgain = rig.asked.back().second.at(0);
        tryAgain();
        rig.settle();
        CHECK(rig.mayClose);
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
    }
    SUBCASE("with Replace")
    {
        rig.replace("A 2", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
}

TEST_CASE("after Give up of a new sound that met a taken name, both are still there")
{
    TakenRig rig;
    rig.theDisk.beforeRemoveOurs = [](const auto&) { return std::optional{DiskResult::inUse}; };
    rig.stopAnsweringAbout("A 2", 0);
    REQUIRE(rig.own->remove({"A"}));
    rig.saveNew("A", 0.5);
    rig.settle();
    CHECK(rig.sounds() == "A 0.25, A 2 0.5");
    const auto late =
        std::ranges::find_if(rig.asked, [](const auto& one) { return one.first.title.contains("is not finished"); });
    REQUIRE(late != rig.asked.end());
    const auto giveUp = late->second.at(1);
    giveUp();
    rig.settle();
    rig.worksAgain();
    SUBCASE("without doing anything")
    {
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.5");
    }
    SUBCASE("and Replace after that")
    {
        rig.replace("A 2", 0.75);
        rig.settle();
        CHECK(rig.closes());
        rig.checkNowAndAfterARestart("A 0.25, A 2 0.75");
    }
}

TEST_CASE("a new sound is refused when the list has its name, and Replace is not")
{
    TakenRig rig;
    CHECK_FALSE(rig.own->save({soundCalled("a", 0.5)}).ok());
    rig.settle();
    CHECK(rig.sounds() == "A 0.25");
    rig.start(); // The list has not been read yet.
    CHECK_FALSE(rig.own->save({soundCalled("A", 0.5)}).ok());
    rig.settle();
    CHECK_FALSE(rig.own->save({soundCalled("A", 0.5)}).ok());
    rig.settle();
    rig.checkNowAndAfterARestart("A 0.25");
    rig.replace("A", 0.5);
    rig.settle();
    rig.checkNowAndAfterARestart("A 0.5");
    CHECK(rig.files().size() == 1);
}
