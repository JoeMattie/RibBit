#include "AAndBRig.h"

using namespace iconsequence;
using test::a;
using test::b;
using test::DeskRig;
using test::AAndBRig;

// The file of the song that waits in the other place is not written, renamed, moved or deleted from here.

namespace {
// The song in A has this name, and it waits. Tram is in view, in B, with a change that is not saved.
struct BesideOther : AAndBRig {
    explicit BesideOther(const juce::String& waits = "Bus", const juce::String& inView = "Tram")
    {
        if (waits != "Bus")
            saveOpenSongAs(waits);
        DeskRig::putOnDisk(song(waits), "waits");
        waiting = pathTo(song(waits));
        show(b);
        edit(120);
        saveOpenSongAs(inView);
        DeskRig::putOnDisk(song(inView), "in view");
        edit(133);
        keeperB->allSaves.clear();
        REQUIRE(drafts.createDirectory().wasOk());
    }

    // The file that waits is as it was, and nobody has written, moved or deleted it.
    void checkWaiting() const
    {
        CHECK(keeper->files.at(waiting).song.tempo == Tempo(97));
        CHECK(fileOf(waiting).loadFileAsString() == "waits");
        CHECK(keeper->file() == waiting);
        CHECK(std::ranges::find(recycled, fileOf(waiting)) == recycled.end());
    }
    juce::File version(int number) const { return song("Night v" + juce::String{number}); }
    // Files that nobody has open.
    void addVersions(std::initializer_list<int> numbers)
    {
        for (const auto number : numbers) {
            addSong("Night v" + juce::String{number});
            DeskRig::putOnDisk(version(number), "night");
        }
    }

    std::filesystem::path waiting;
    const juce::File drafts = folders.songs.getChildFile("Drafts");
};

juce::String isOpen(const juce::String& name, const juce::String& letter)
{
    return questions::quoted(name + ".rib") + " is open in " + letter + ".";
}
} // namespace

TEST_CASE("the other song: nothing is saved or exported over it")
{
    BesideOther rig;
    SUBCASE("Save as")
    {
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(rig.song("Bus"));
    }
    SUBCASE("Save new") { rig.desk.saveNew(pathTo(rig.folders.songs), "Bus"); }
    SUBCASE("Overwrite") { rig.desk.overwrite(rig.song("Bus"), {}); }
    SUBCASE("Export project file")
    {
        rig.desk.exportProjectFile();
        rig.settle();
        rig.windows->choose(rig.song("Bus"));
    }
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText().contains(isOpen("Bus", "A")));
    rig.answer("Other place");
    rig.windows->choose(rig.song("Ferry"));
    rig.settle();
    CHECK(rig.tempoIn("Ferry") == 133);
    CHECK(rig.keeperB->allSaves.size() == 1);
    rig.checkWaiting();
}

TEST_CASE("the other song: after Cancel, everything is as it was and Save goes into the own file")
{
    BesideOther rig;
    rig.desk.saveNew(pathTo(rig.folders.songs), "Bus");
    rig.settle();
    rig.answer("Cancel");
    CHECK(rig.keeperB->allSaves.empty());
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.canChangeSongs());
    rig.desk.save();
    rig.settle();
    CHECK(rig.tempoIn("Tram") == 133);
    rig.checkWaiting();
}

TEST_CASE("the other song: a Save that comes while RibBit looks at the disk for its file goes ahead after that")
{
    BesideOther rig;
    const auto ferry = rig.addSong("Ferry");
    DeskRig::putOnDisk(ferry, "ferry");
    const auto chooseAndSave = [&rig](const juce::File& file, bool mayReplace) {
        rig.settle();
        rig.windows->choose(file, mayReplace);
        rig.desk.save();
        rig.settle();
    };
    auto own = juce::String{"Tram"};
    SUBCASE("before Save as")
    {
        own = "Quay";
        rig.desk.saveAs();
        chooseAndSave(rig.song(own), false);
        CHECK(rig.desk.file() == rig.song(own));
        CHECK(rig.keeperB->allSaves.size() == 1);
    }
    SUBCASE("before Export project file")
    {
        rig.desk.exportProjectFile();
        chooseAndSave(rig.song("Quay"), false);
        CHECK(rig.tempoIn("Quay") == 133);
    }
    SUBCASE("before Export project file, over a file that is there")
    {
        rig.desk.exportProjectFile();
        chooseAndSave(ferry, true);
        CHECK(rig.tempoIn("Ferry") == 133);
    }
    SUBCASE("before an export that is refused")
    {
        rig.desk.exportProjectFile();
        chooseAndSave(rig.song("Bus"), false);
        CHECK(rig.asked() == "Nothing was saved.");
        rig.answer("Cancel");
    }
    SUBCASE("before Rename")
    {
        own = "Quay";
        rig.desk.rename(own);
        rig.desk.save();
        rig.settle();
        CHECK(rig.keeperB->allSaves.size() == 1);
    }
    SUBCASE("before a Rename that is refused")
    {
        rig.desk.rename("Bus");
        rig.desk.save();
        rig.settle();
        CHECK(rig.keeperB->allSaves.empty());
        rig.answer("OK");
    }
    SUBCASE("before the question of Overwrite")
    {
        rig.desk.overwrite(ferry, {});
        rig.desk.save();
        rig.settle();
        CHECK(rig.keeperB->allSaves.empty());
        own = "Ferry";
        rig.answer("Overwrite");
        CHECK(rig.tempoIn("Tram") == 120);
    }
    SUBCASE("before the question of Delete")
    {
        rig.desk.deleteSong(ferry);
        rig.desk.save();
        rig.settle();
        CHECK(rig.keeperB->allSaves.empty());
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
        }
        SUBCASE("Delete")
        {
            rig.answer("Delete");
            CHECK(rig.recycled == std::vector{ferry});
        }
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.tempoIn(own) == 133);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.checkWaiting();
}

TEST_CASE("the other song: a Save that comes before a Save as is refused does not go into the old file")
{
    BesideOther rig;
    const auto open = rig.song("Bus");
    SUBCASE("Save as, and Cancel")
    {
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(open, false);
        rig.desk.save();
        rig.settle();
        CHECK(rig.asked() == "Nothing was saved.");
        rig.answer("Cancel");
    }
    SUBCASE("Save as, then another place, and then none after all")
    {
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(open, false);
        rig.desk.save();
        rig.settle();
        CHECK(rig.asked() == "Nothing was saved.");
        rig.answer("Other place");
        rig.windows->cancel();
        rig.settle();
    }
    SUBCASE("Overwrite, and Cancel")
    {
        rig.desk.overwrite(open, {});
        rig.desk.save();
        rig.settle();
        CHECK(rig.asked() == "Nothing was saved.");
        rig.answer("Cancel");
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.keeperB->allSaves.empty());
    CHECK(rig.tempoIn("Tram") == 120);
    CHECK(rig.desk.hasUnsavedChanges());
    rig.checkWaiting();
}

TEST_CASE("the other song: a Save that waits does not ask for a name again after Cancel")
{
    AAndBRig rig;
    rig.show(b);
    rig.edit(133);
    rig.desk.save();
    rig.settle();
    rig.windows->choose(rig.song("Bus"));
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    rig.answer("Cancel");
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeperB->allSaves.empty());
}

TEST_CASE("the other song: a file that may be it is not replaced either")
{
    BesideOther rig;
    rig.spareDisk.cannotCompare = [](const auto&) { return true; };
    rig.desk.saveNew(pathTo(rig.drafts), "Bus");
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText().contains("may be the song that is open in A"));
    CHECK(rig.askedText().contains("its drive does not answer"));
    CHECK(rig.keeperB->allSaves.empty());
}

TEST_CASE("the other song: Save New Version takes the number after it, also when its file is gone")
{
    BesideOther rig{"Night v2", "Night v1"};
    REQUIRE(rig.version(2).deleteFile());
    rig.desk.saveNewVersion();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == rig.version(3));
    CHECK(rig.tempoIn("Night v3") == 133);
    CHECK(rig.tempoIn("Night v2") == 97);
}

TEST_CASE("the other song: a song that waits cannot be saved over the one in view")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.edit(144);
    rig.saveOpenSongAs("Tram");
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Other place");
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    CHECK(rig.askedText().contains(isOpen("Tram", "B")));
    rig.answer("Cancel");
    CHECK(rig.tempoIn("Tram") == 144);
    CHECK(rig.desk.hasUnsavedChanges(a));
}

TEST_CASE("the other song: the file that it is being saved into belongs to it already")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.edit(144);
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Other place");
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(rig.song("Ferry"));
    rig.settle();
    REQUIRE(rig.keeper->isSaving());

    rig.desk.saveNew(pathTo(rig.folders.songs), "Ferry");
    rig.settle();
    CHECK(rig.askedText().contains(isOpen("Ferry", "A")));
    CHECK(rig.keeperB->allSaves.empty());
    rig.answer("Cancel");
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.tempoIn("Ferry") == 133);
    CHECK_FALSE(rig.desk.hasUnsavedChanges(a));
    CHECK(rig.desk.hasUnsavedChanges(b));
}

TEST_CASE("the other song: no song gets its name, and a new title for all versions is for none of them")
{
    SUBCASE("a single song")
    {
        BesideOther rig;
        rig.desk.rename("Bus");
        rig.settle();
        CHECK(rig.asked() == questions::quoted("Tram (B)") + " was not renamed.");
        CHECK(rig.askedText() == isOpen("Bus", "A"));
        rig.answer("OK");
        CHECK(rig.desk.title() == "Tram");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.keeperB->allSaves.empty());
        rig.checkWaiting();

        rig.desk.rename("Ferry");
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.title() == "Ferry");
    }
    SUBCASE("several versions")
    {
        BesideOther rig{"Night v2", "Night v1"};
        rig.addVersions({3});
        rig.desk.renameAll("Day v1", {{pathTo(rig.version(3)), pathTo(rig.song("Day v3"))},
                                      {pathTo(rig.version(2)), pathTo(rig.song("Day v2"))}});
        rig.settle();
        CHECK(rig.asked() == "No version was renamed.");
        CHECK(rig.askedText() ==
              "This is about " + questions::quoted("Night v1 (B)") + ".\n" + isOpen("Night v2", "A"));
        rig.answer("OK");
        CHECK(rig.desk.file() == rig.version(1));
        CHECK(rig.keeperB->allSaves.empty());
        CHECK(rig.keeper->files.contains(pathTo(rig.version(3))));
        rig.checkWaiting();
    }
}

TEST_CASE("the other song: it is not moved, and the others go without it")
{
    BesideOther rig{"Night v2"};
    rig.addVersions({1, 3});
    std::vector<SeveralFilesEnd> ends;
    const auto move = [&](std::initializer_list<int> versions) {
        std::vector<juce::File> songs;
        for (const auto each : versions)
            songs.push_back(rig.version(each));
        rig.desk.moveSongs(songs, rig.drafts, [&](const SeveralFilesEnd& end) { ends.push_back(end); });
        rig.settle();
    };
    SUBCASE("alone")
    {
        move({2});
        CHECK(rig.desk.question() == nullptr);
        REQUIRE(ends.size() == 1);
        CHECK(ends.front().done.empty());
        REQUIRE(ends.front().stayed.size() == 1);
        CHECK(ends.front().stayed.front().why.error.message == "It is open in A.");
    }
    SUBCASE("with others")
    {
        move({1, 2, 3});
        CHECK(rig.asked() == "2 of 3 versions are in Drafts.");
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines == juce::StringArray{"Night v2.rib: It is open in A."});
        CHECK(rig.desk.question()->answers.size() == 1); // To try again makes no sense.
        rig.answer("OK");
        REQUIRE(ends.size() == 1);
        for (const auto version : {1, 3}) {
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.version(version))));
            CHECK(rig.keeper->files.contains(pathTo(rig.drafts.getChildFile(rig.version(version).getFileName()))));
        }
    }
    SUBCASE("with others, and something is in the way of one of them")
    {
        DeskRig::putOnDisk(rig.drafts.getChildFile("Night v3.rib"), "theirs");
        move({1, 2, 3});
        CHECK(rig.asked() == "None of 3 versions are in Drafts.");
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines.size() == 3);
        CHECK(rig.desk.question()->lines.contains("Night v2.rib: It is open in A."));
        rig.answer("OK");
        for (const auto version : {1, 3})
            CHECK(rig.keeper->files.contains(pathTo(rig.version(version))));
    }
    SUBCASE("with others, one of which goes at the second try")
    {
        const auto inTheWay = pathTo(rig.addSong("Drafts/Night v3")); // The desk does not see it before the move.
        move({1, 2, 3});
        CHECK(rig.asked() == "1 of 3 versions are in Drafts.");
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines.size() == 2);
        rig.answer("Try again");
        CHECK(rig.asked() == "1 of 3 versions are in Drafts."); // And both that stay are still named.
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines.size() == 2);
        CHECK(rig.desk.question()->lines.contains("Night v2.rib: It is open in A."));
        rig.keeper->files.erase(inTheWay);
        rig.answer("Try again");
        CHECK(rig.desk.question() == nullptr); // Everybody knows about the one that stays.
        REQUIRE(ends.size() == 1);
        CHECK(ends.front().done.size() == 2);
        CHECK(ends.front().stayed.size() == 1);
    }
    rig.checkWaiting();
    CHECK(rig.desk.canChangeSongs());
}

TEST_CASE("the other song: after Try again, those that went before still count")
{
    BesideOther rig{"Another way/Night v3"};
    rig.addVersions({1, 3});
    rig.addSong("Drafts/Night v3"); // In the way, and the desk does not see it before the move.
    rig.desk.moveSongs({rig.version(1), rig.version(3)}, rig.drafts, [](const SeveralFilesEnd&) {});
    rig.settle();
    REQUIRE(rig.asked() == "1 of 2 versions are in Drafts.");
    rig.spareDisk.cannotCompare = [](const auto&) { return true; };
    rig.answer("Try again");
    CHECK(rig.asked() == "1 of 2 versions are in Drafts.");
    REQUIRE(rig.desk.question() != nullptr);
    REQUIRE(rig.desk.question()->lines.size() == 1);
    CHECK(rig.desk.question()->lines[0].startsWith("Night v3.rib: It may be the song that is open in A."));
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
    rig.checkWaiting();
}

TEST_CASE("the other song: it is not deleted, and the question about the others names it")
{
    BesideOther rig{"Night v2"};
    rig.addVersions({1, 3});
    const auto stays = questions::quoted("Night v2.rib") + " stays. It is open in A.";
    SUBCASE("alone")
    {
        rig.askToDelete(rig.version(2));
        CHECK(rig.asked() == questions::quoted("Night v2.rib") + " was not deleted.");
        CHECK(rig.askedText() == "It is open in A.");
        rig.answer("OK");
        CHECK(rig.recycled.empty());
    }
    SUBCASE("with one more")
    {
        rig.desk.deleteVersions("Night", {rig.version(1), rig.version(2)});
        rig.settle();
        CHECK(rig.asked().contains(questions::quoted("Night v1.rib")));
        CHECK(rig.askedText().startsWith(stays));
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{rig.version(1)});
    }
    SUBCASE("with several")
    {
        rig.desk.deleteVersions("Night", {rig.version(1), rig.version(2), rig.version(3)});
        rig.settle();
        CHECK(rig.asked().startsWith("Move 2 versions of " + questions::quoted("Night")));
        CHECK(rig.askedText().startsWith(stays));
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines == juce::StringArray{"Night v1.rib", "Night v3.rib"});
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{rig.version(1), rig.version(3)});
    }
    CHECK(rig.desk.question() == nullptr);
    rig.checkWaiting();
}
