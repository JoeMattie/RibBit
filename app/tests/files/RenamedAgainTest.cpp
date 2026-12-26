#include "SoundsRig.h"
#include "TwoCopies.h"
#include "files/Question.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
// The rename of A to B has written B, but the drive has stopped before the app could know that. Since then, the file of
// A has gone.
struct RenameCutShort : SoundsRig {
    explicit RenameCutShort(bool isChangedSince = false)
    {
        settle();
        REQUIRE(own->save({soundCalled("A")}));
        settle();
        stopAnsweringAbout("B", 0);
        REQUIRE(own->rename({"A"}, "B"));
        settle();
        REQUIRE(names() == "A");
        REQUIRE(fileCalled("B").existsAsFile());
        if (isChangedSince) {
            REQUIRE(replace({soundCalled("A", 0.75)}));
            settle();
        }
        REQUIRE(fileCalled("A").deleteFile());
        answerAgain();
        asked.clear();
    }

    int calls = 0;
};

bool wasTold(const SoundsRig& rig, const juce::String& title)
{
    return std::ranges::any_of(rig.asked, [&](const auto& one) { return one.first.title == title; });
}

// The home folder is on a stick. Another one with a copy of everything can take its place.
struct OnStick : SoundsRig {
    enum class Stick { first, second, none };

    OnStick()
    {
        const auto home = disk.folder.getChildFile("Stick");
        folders.home = home;
        folders.homeInDocuments = disk.folder.getChildFile("Documents/App");
        folders.songs = home.getChildFile("Songs");
        folders.exports = home.getChildFile("Exports");
        folders.sounds = home.getChildFile("Sounds");
        const auto isOnStick = [home](const std::filesystem::path& path) {
            return fileOf(path) == home || fileOf(path).isAChildOf(home);
        };
        theDisk.isOut = [this, isOnStick](const auto& path) { return stick == Stick::none && isOnStick(path); };
        theDisk.driveNow = [this, isOnStick](const auto& path) -> std::string {
            return isOnStick(path) ? (stick == Stick::first ? "first" : "second") : "of the computer";
        };
        restart();
    }

    std::atomic<Stick> stick = Stick::first;
};

const auto notSaved = "The sound " + questions::quoted("Bass") + " was not saved as a file.";
const auto notRenamed = "The sound " + questions::quoted("Bass") + " was not renamed.";

// Each lets one step of writing a sound fail.
struct Step {
    std::string name;
    std::function<void(RenameCutShort&)> fail;
};

const std::vector<Step>& stepsOfWriting()
{
    const auto isSaveNote = [](const std::filesystem::path& file) { return toText(textOf(file)).contains("Saves"); };
    const auto isIn = [](const RenameCutShort& rig, const std::filesystem::path& file) {
        return fileOf(file).isAChildOf(rig.folders.sounds);
    };
    static const std::vector<Step> steps{
        {"the note of the save",
         [=](RenameCutShort& rig) {
             rig.theDisk.insteadOfMakeFile = [=](const auto& file) {
                 return isSaveNote(file) ? std::optional{DiskResult::full} : std::nullopt;
             };
         }},
        {"the new file",
         [=](RenameCutShort& rig) {
             rig.theDisk.insteadOfMakeFile = [=, &rig](const auto& file) {
                 return isIn(rig, file) ? std::optional{DiskResult::notAllowed} : std::nullopt;
             };
         }},
        {"what is in it",
         [=](RenameCutShort& rig) {
             rig.theDisk.beforeMakeFile = [=, &rig](const auto& file) {
                 rig.theDisk.writesUntilFull = isIn(rig, file) ? std::optional{0} : std::nullopt;
             };
         }},
        {"the line that it is complete",
         [=](RenameCutShort& rig) {
             // The note of the first try can still get its last line. Without that, the app would not know the file.
             const auto earlier = rig.folders.saves.findChildFiles(juce::File::findFiles, true);
             REQUIRE_FALSE(earlier.isEmpty());
             rig.theDisk.insteadOfAppend = [=](const auto& file) {
                 return isSaveNote(file) && !earlier.contains(fileOf(file)) ? std::optional{DiskResult::full}
                                                                            : std::nullopt;
             };
         }},
        {"its name",
         [](RenameCutShort& rig) {
             rig.theDisk.beforeRename = [&rig](const auto&, const auto& to) {
                 return to == pathTo(rig.fileCalled("B")) && ++rig.calls == 1 ? std::optional{DiskResult::inUse}
                                                                              : std::nullopt;
             };
         }},
    };
    return steps;
}
} // namespace

TEST_CASE("a rename is tried again and fails: the file of the first try stays, and the list has it")
{
    for (const auto& step : stepsOfWriting()) {
        CAPTURE(step.name);
        RenameCutShort rig{true};
        const auto before = rig.fileCalled("B").loadFileAsString();
        step.fail(rig);
        REQUIRE(rig.own->rename({"A"}, "B"));
        rig.settle();
        CHECK(rig.fileCalled("B").loadFileAsString() == before);
        CHECK(wasTold(rig, "The sound " + questions::quoted("A") + " was not renamed."));
        CHECK(rig.names() == "A, B");

        rig.theDisk.beforeMakeFile = nullptr;
        rig.theDisk.insteadOfMakeFile = nullptr;
        rig.theDisk.insteadOfAppend = nullptr;
        rig.theDisk.beforeRename = nullptr;
        rig.theDisk.writesUntilFull = std::nullopt;
        rig.restart();
        CHECK(rig.names() == "B");
    }
}

TEST_CASE("a rename is cut short, and the next one to another name fails: the file of the first one stays")
{
    for (const auto& step : stepsOfWriting()) {
        CAPTURE(step.name);
        RenameCutShort rig;
        const auto before = rig.fileCalled("B").loadFileAsString();
        step.fail(rig);
        if (step.name == "its name")
            rig.theDisk.beforeRename = [&rig](const auto&, const auto& to) {
                return to == pathTo(rig.fileCalled("C")) ? std::optional{DiskResult::inUse} : std::nullopt;
            };
        REQUIRE(rig.own->rename({"A"}, "C"));
        rig.settle();
        CHECK(rig.fileCalled("B").loadFileAsString() == before);
        CHECK_FALSE(rig.fileCalled("C").exists());
        CHECK(wasTold(rig, "The sound " + questions::quoted("A") + " was not renamed."));
        CHECK(rig.names() == "A, B");
    }
}

TEST_CASE("a rename is tried again when its first try has written the very sound: nothing is written")
{
    RenameCutShort rig;
    const auto before = rig.fileCalled("B").loadFileAsString();
    rig.theDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::full}; };
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.names() == "B");
    CHECK_FALSE(wasTold(rig, "The sound " + questions::quoted("A") + " was not renamed."));
    CHECK(rig.fileCalled("B").loadFileAsString() == before);
    CHECK(rig.files().size() == 1);
}

TEST_CASE("a rename is tried again with new settings and works: there is one file with these")
{
    RenameCutShort rig{true};
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.names() == "B");
    CHECK(rig.files().size() == 1);
    rig.restart();
    CHECK(rig.names() == "B");
    CHECK(valueOf(rig.own->all().front().sound) == valueOf(soundCalled("", 0.75)));
}

TEST_CASE("Replace: an own sound on another stick stays, and the app says so")
{
    OnStick rig;
    REQUIRE(rig.own->save({soundCalled("Bass", 0.25)}));
    rig.settle();
    const auto before = rig.fileCalled("Bass").loadFileAsString();
    rig.stick = OnStick::Stick::second;
    REQUIRE(rig.replace({soundCalled("Bass", 0.75)}));
    rig.settle();
    CHECK(rig.fileCalled("Bass").loadFileAsString() == before);
    CHECK(rig.files().size() == 1);
    CHECK(wasTold(rig, notSaved));

    SUBCASE("the first stick is back")
    {
        rig.stick = OnStick::Stick::first;
    }
    SUBCASE("it is meant for the one that is there") {}
    rig.asked.clear();
    REQUIRE(rig.replace({soundCalled("Bass", 0.75)}));
    rig.settle();
    CHECK(rig.asked.empty());
    CHECK(rig.fileCalled("Bass").loadFileAsString() != before);
    CHECK(rig.files().size() == 1);
}

TEST_CASE("Rename: an own sound on another stick keeps its name, and the app says so")
{
    OnStick rig;
    REQUIRE(rig.own->save({soundCalled("Bass")}));
    rig.settle();
    rig.stick = OnStick::Stick::second;
    REQUIRE(rig.own->rename({"Bass"}, "Kick"));
    rig.settle();
    CHECK(rig.names() == "Bass");
    CHECK(rig.fileCalled("Bass").exists());
    CHECK(rig.files().size() == 1);
    CHECK(wasTold(rig, notRenamed));

    SUBCASE("the first stick is back")
    {
        rig.stick = OnStick::Stick::first;
    }
    SUBCASE("it is meant for the one that is there") {}
    rig.asked.clear();
    REQUIRE(rig.own->rename({"Bass"}, "Kick"));
    rig.settle();
    CHECK(rig.asked.empty());
    CHECK(rig.names() == "Kick");
    CHECK(rig.fileCalled("Kick").exists());
    CHECK(rig.files().size() == 1);
}

TEST_CASE("Replace, Rename and Delete while the stick is out say that, and work at once when it is back")
{
    OnStick rig;
    REQUIRE(rig.own->save({soundCalled("Bass", 0.25)}));
    rig.settle();
    std::function<Status()> change;
    SUBCASE("Replace")
    {
        change = [&] { return rig.replace({soundCalled("Bass", 0.75)}); };
    }
    SUBCASE("Rename")
    {
        change = [&] { return rig.own->rename({"Bass"}, "Kick"); };
    }
    SUBCASE("Delete")
    {
        change = [&] { return rig.own->remove({"Bass"}); };
    }
    const auto before = rig.fileCalled("Bass").loadFileAsString();
    rig.stick = OnStick::Stick::none;
    REQUIRE(change());
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.text.startsWith("The folder cannot be found. Its drive may have been taken out."));
    CHECK(rig.fileCalled("Bass").loadFileAsString() == before);

    rig.stick = OnStick::Stick::first;
    rig.asked.clear();
    REQUIRE(change());
    rig.settle();
    CHECK(rig.asked.empty());
    CHECK(rig.fileCalled("Bass").loadFileAsString() != before);
}

TEST_CASE("a rename is tried again when another stick has come in: the equal file there stays")
{
    OnStick rig;
    rig.theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    REQUIRE(rig.own->save({soundCalled("A")})); // It has no file.
    rig.settle();
    rig.theDisk.beforeRename = nullptr;
    rig.stopAnsweringAbout("B", 0);
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    REQUIRE(rig.fileCalled("B").existsAsFile());
    REQUIRE(rig.names() == "A");
    const auto identity = rig.fileCalled("B").getFileIdentifier();
    rig.answerAgain();

    // The app looks how the first rename has ended before it writes Z.
    rig.theDisk.beforeMakeFile = [&](const auto&) { rig.stick = OnStick::Stick::second; };
    REQUIRE(rig.own->save({soundCalled("Z")}));
    REQUIRE(rig.own->rename({"A"}, "B"));
    rig.settle();
    CHECK(rig.fileCalled("B").getFileIdentifier() == identity);
    CHECK(rig.fileCalled("B 2").existsAsFile());
    CHECK(rig.files().size() == 3);
}
