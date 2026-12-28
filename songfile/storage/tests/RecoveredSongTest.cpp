#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/BringOver.h"
#include "songfile/storage/LeftCopies.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::TestApp;

// A song with unsaved work from the last release, whose files were in Documents or beside that one. The new release has
// its home folder beside itself.

namespace {

namespace fs = std::filesystem;

const fs::path drive = fs::path("/") / "c";
const HomeOfSongs documents{drive / "Documents" / "App", true};
const HomeOfSongs older{drive / "App 1"};
const HomeOfSongs newer{drive / "App 2"};
const UserFolders user{drive / "User", drive / "Documents", drive / "private" / "Places"};
const std::string lake = "Songs/Lake.rib";
const fs::path oldLake = documents.at(lake);
const fs::path here = newer.at(lake);
const fs::path desktop = drive / "Desktop";

std::string textOfSong(const std::string& name)
{
    static std::map<std::string, std::string> known;
    std::string& text = known[name];
    if (text.empty())
        text = songToText(*songNamed(name), test::synthRules()).value();
    return text;
}

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {documents, older, newer})
            static_cast<void>(disk.makeFolder(home.at("Songs")));
        static_cast<void>(disk.makeFolder(user.places.parent_path()));
        static_cast<void>(disk.makeFolder(desktop));
        for (const HomeOfSongs& home : {older, newer})
            REQUIRE(!giveMark(disk, home.folder).empty());
    }

    BroughtOver bringOver(const HomeOfSongs& from)
    {
        BroughtOver end = BringOver(disk, newer, user).bringAll(from);
        REQUIRE(end.isComplete);
        return end;
    }

    /// What the last release leaves when it is killed.
    void leaveWork(const std::string& work, const fs::path& file, bool mustStay = false)
    {
        SongFolder stopped{disk, RunFolder::make(disk, TestApp::privateFolder), {}};
        REQUIRE(stopped.copies.write(1, textOfSong(work),
                                     {.title = work,
                                      .original = file,
                                      .keepOriginal = mustStay,
                                      .protectedFile = mustStay ? file : fs::path{}}));
    }

    /// The app is gone from one moment to the next, and starts again.
    void start()
    {
        app.reset();
        disk.killApp();
        app.emplace(disk, newer.folder, user, rules);
    }
    void recover()
    {
        const auto copies = app->leftCopies();
        REQUIRE(copies.size() == 1);
        app->recover(copies[0]);
    }
    /// Says whether that is known.
    bool findFile()
    {
        std::optional<bool> answer;
        app->keeper->findFile([&](bool isKnown) { answer = isKnown; });
        app->finishAll();
        REQUIRE(answer);
        return *answer;
    }
    fs::path file() const { return app->keeper->file(); }
    SaveEnd save(const fs::path& path) { return app->save(path, app->agree(path)); }

    /// All songs outside the app's private folders.
    std::map<fs::path, std::string> songs() const
    {
        std::map<fs::path, std::string> all;
        for (const HomeOfSongs& home : {documents, older, newer})
            for (const fs::path& each : disk.filesIn(home.at("Songs")))
                all[each] = *disk.at(each);
        return all;
    }

    FakeDisk disk;
    SoundRules rules = test::synthRules(); ///< Of the release that starts.
    std::optional<TestApp> app;
};

/// The app cannot read all of the old file, so that one and the one that came from it must stay.
struct PartlyReadRig : Rig {
    explicit PartlyReadRig(const std::string& text) : content(text) { disk.put(oldLake, content); }

    void recoverAndBringOver()
    {
        leaveWork("Work", oldLake, true);
        start();
        recover();
        bringOver(documents);
        CHECK(findFile());
        CHECK(file() == here);
    }
    void checkBoth()
    {
        for (const fs::path& each : {oldLake, here}) {
            CAPTURE(textOf(each));
            for (const SaveEnd& end : {save(each), app->saveCopy(each, app->agree(each))}) {
                CHECK_FALSE(end.saved);
                CHECK(end.error.kind == ErrorKind::refused);
                CHECK(end.error.message.find("not all of it could be read") != std::string::npos);
            }
            CHECK(disk.at(each) == content);
        }
    }
    void killAndCheckBoth()
    {
        start();
        recover();
        CHECK(findFile());
        checkBoth();
    }

    const std::string content;
};

struct DamagedRig : PartlyReadRig {
    DamagedRig() : PartlyReadRig(test::with(textOfSong("Lake"), "\"tempo\": 120", "\"tempo\": 9999")) {}
};

/// Nothing is wrong with the song. It has a pulse of its own width, and the release that starts has no such control.
struct OwnWidthRig : PartlyReadRig {
    OwnWidthRig() : PartlyReadRig(test::fileWithWidth("Sample.rib")) { rules = test::rulesBeforeWidth(); }
};

} // namespace

TEST_CASE("a recovered song belongs to the file that was brought over: Save asks once more, and a kill changes nothing")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.leaveWork("Work", oldLake);
    rig.start();
    rig.recover();
    CHECK(rig.findFile());
    CHECK(rig.file() == oldLake); // Nothing has come yet.
    rig.bringOver(documents);
    CHECK(rig.findFile());
    CHECK(rig.file() == here);
    CHECK(rig.app->keeper->hasUnsavedChanges());
    CHECK(rig.app->keeper->nextSave() == NextSave::asksToReplace);
    CHECK(rig.app->save(here).trouble == SaveTrouble::nameIsTaken); // Nobody has agreed.

    SUBCASE("and Save") {}
    SUBCASE("then the app is killed, and Save")
    {
        rig.app->wait(8);
        rig.start();
        rig.recover();
        CHECK(rig.file() == here); // Its new recovery copy says so.
    }
    SUBCASE("then the app is killed before there is a new recovery copy, and Save")
    {
        rig.start();
        rig.recover();
        CHECK(rig.file() == oldLake);
        CHECK(rig.findFile());
        CHECK(rig.file() == here);
    }
    CHECK(rig.save(here).saved);
    CHECK_FALSE(rig.app->keeper->hasUnsavedChanges());
    CHECK(songIn(rig.disk, here) == "Work");
    rig.app->change("More work");
    CHECK(rig.app->save(here).saved); // It is the song's own now.
    CHECK(songIn(rig.disk, here) == "More work");
    CHECK(songIn(rig.disk, oldLake) == "Lake");
    CHECK(TestApp::offeredAfterKilling(rig.disk).empty());
}

// Each once right after the song has got its place, and once after a kill, when its recovery copy names the file here.
TEST_CASE("something happens to the file here before the first save of a recovered song: Save finds that out")
{
    const fs::path sea = newer.at("Songs/Sea.rib");
    const fs::path outside = desktop / "Lake.rib";
    enum class Then { asksForName, asksToReplace };
    struct Change {
        std::string what;
        std::function<void(FakeDisk&)> happens;
        Then then;
    };
    const std::vector<Change> changes{
        {"nothing", [](FakeDisk&) {}, Then::asksToReplace},
        {"changed", [](FakeDisk& disk) { disk.put(here, textOfSong("Lake 2")); }, Then::asksToReplace},
        {"deleted", [](FakeDisk& disk) { disk.takeAway(here); }, Then::asksForName},
        {"renamed",
         [&](FakeDisk& disk) {
             disk.takeAway(here);
             disk.put(sea, textOfSong("Lake"));
         },
         Then::asksForName},
        {"renamed and changed",
         [&](FakeDisk& disk) {
             disk.takeAway(here);
             disk.put(sea, textOfSong("Sea"));
         },
         Then::asksForName},
        {"a link to an equal song somewhere else",
         [&](FakeDisk& disk) {
             disk.takeAway(here);
             disk.put(outside, textOfSong("Lake"));
             disk.links[here] = outside;
         },
         Then::asksForName},
        {"a link to an equal song here, or a folder around it has become one",
         [&](FakeDisk& disk) {
             disk.takeAway(here);
             disk.put(sea, textOfSong("Lake"));
             disk.links[here] = sea;
         },
         Then::asksForName},
        {"deleted, and another song was brought over into its name",
         [&](FakeDisk& disk) {
             disk.takeAway(here);
             disk.put(older.at("Songs/Lake.rib"), textOfSong("Another"));
             REQUIRE(BringOver(disk, newer, user).bringAll(older).isComplete);
             REQUIRE(songIn(disk, here) == "Another");
         },
         Then::asksForName},
    };
    for (const Change& change : changes)
        for (const bool isKilled : {false, true}) {
            CAPTURE(change.what);
            CAPTURE(isKilled);
            Rig rig;
            rig.disk.put(oldLake, textOfSong("Lake"));
            rig.bringOver(documents);
            rig.leaveWork("Work", oldLake);
            rig.start();
            rig.recover();
            CHECK(rig.findFile());
            REQUIRE(rig.file() == here);
            rig.app->wait(8);
            if (!isKilled)
                change.happens(rig.disk);
            else {
                rig.disk.killApp();
                change.happens(rig.disk);
                rig.start();
                rig.recover();
            }
            const auto before = rig.songs();
            CHECK(rig.findFile());
            CHECK(rig.app->keeper->hasUnsavedChanges());
            if (change.then == Then::asksToReplace) {
                CHECK(rig.app->keeper->nextSave() == NextSave::asksToReplace);
                CHECK(rig.file() == here);
                CHECK(rig.save(here).saved);
                CHECK(songIn(rig.disk, here) == "Work");
            } else {
                CHECK(rig.app->keeper->nextSave() == NextSave::asksForName);
                CHECK(rig.file().empty());
                const fs::path free = newer.at("Songs/Free.rib");
                CHECK(rig.app->save(free).saved);
                CHECK(songIn(rig.disk, free) == "Work");
                for (const auto& [path, content] : before)
                    CHECK(rig.disk.at(path) == content);
            }
            CHECK(songIn(rig.disk, oldLake) == "Lake");
            CHECK_FALSE(rig.app->keeper->hasUnsavedChanges());
        }
}

TEST_CASE("a song keeps its file, although that was brought over")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    SUBCASE("somebody has opened it there")
    {
        rig.bringOver(documents);
        rig.start();
        rig.app->openFile(oldLake);
    }
    SUBCASE("it was saved there before the songs came")
    {
        rig.leaveWork("Work", oldLake);
        rig.start();
        rig.recover();
        CHECK(rig.save(oldLake).saved);
        rig.bringOver(documents);
    }
    SUBCASE("a save of it is running when that is found")
    {
        rig.leaveWork("Work", oldLake);
        rig.bringOver(documents);
        rig.start();
        rig.recover();
        rig.app->keeper->findFile([](bool) {});
        rig.app->keeper->save(oldLake, rig.app->agree(oldLake), [](const SaveEnd& end) { CHECK(end.saved); });
        rig.app->finishAll();
        CHECK(songIn(rig.disk, oldLake) == "Work");
    }
    CHECK(rig.findFile());
    CHECK(rig.file() == oldLake);
    CHECK(rig.app->keeper->nextSave() == NextSave::goesAhead);
}

TEST_CASE("a Save as of a recovered song runs while its file comes, and fails: the next look finds the file here")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.disk.put(desktop / "Taken.rib", textOfSong("Taken"));
    rig.leaveWork("Work", oldLake);
    rig.start();
    rig.recover();
    rig.bringOver(documents);
    std::optional<bool> isKnown;
    rig.app->keeper->findFile([&](bool is) { isKnown = is; });
    rig.app->keeper->save(desktop / "Taken.rib", {}, [](const SaveEnd& end) { CHECK_FALSE(end.saved); });
    rig.app->finishAll();
    CHECK(isKnown == false);
    CHECK(rig.file() == oldLake);
    CHECK(rig.findFile());
    CHECK(rig.file() == here);
}

TEST_CASE("the note of the home folder cannot be read: nobody knows the file of a recovered song until it can")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.bringOver(documents);
    rig.leaveWork("Work", oldLake);
    rig.start();
    rig.recover();
    rig.disk.failEvery("read", "about-this-folder", DiskResult::inUse);
    CHECK_FALSE(rig.findFile());
    CHECK(rig.file() == oldLake);
    CHECK(rig.app->keeper->hasUnsavedChanges());
    rig.disk.repair();
    CHECK(rig.findFile());
    CHECK(rig.file() == here);
}

TEST_CASE_TEMPLATE("not all of a song could be read: neither its old file nor the one that came from it is replaced",
                   PartlyRead, DamagedRig, OwnWidthRig)
{
    PartlyRead rig;
    SUBCASE("somebody has opened it there")
    {
        rig.bringOver(documents);
        rig.start();
        rig.app->openFile(oldLake);
    }
    SUBCASE("it was recovered before the songs came")
    {
        rig.recoverAndBringOver();
    }
    SUBCASE("it was recovered after that")
    {
        rig.bringOver(documents);
        rig.leaveWork("Work", oldLake, true);
        rig.start();
        rig.recover();
        CHECK(rig.findFile());
        CHECK(rig.file() == here);
    }
    CHECK(rig.app->keeper->nextSave() == NextSave::asksForName);
    rig.app->change("More work");
    rig.app->wait(8);
    rig.checkBoth();
    rig.killAndCheckBoth();
}

TEST_CASE("a pulse of a width that this release does not know: the song in the app's folder stays, a new one keeps it")
{
    OwnWidthRig rig;
    rig.bringOver(documents);
    rig.start();
    rig.app->openFile(here);
    CHECK(rig.file() == here);
    CHECK(rig.app->keeper->nextSave() == NextSave::asksForName);
    for (const SaveEnd& end : {rig.app->save(here), rig.save(here), rig.app->saveCopy(here, rig.app->agree(here))})
        CHECK(end.error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(here) == rig.content);

    const fs::path free = newer.at("Songs/Free.rib");
    const fs::path exported = desktop / "Free.rib";
    CHECK(rig.app->saveCopy(exported).saved);
    CHECK(rig.app->save(free).saved);
    CHECK(rig.app->keeper->nextSave() == NextSave::goesAhead);
    // That release writes its own version number, and all else is the same.
    const auto expected = test::with(rig.content, "\"formatVersion\": 3", "\"formatVersion\": 2");
    for (const fs::path& each : {free, exported})
        CHECK(test::withoutAppVersion(*rig.disk.at(each)) == test::withoutAppVersion(expected));
    CHECK(rig.disk.at(here) == rig.content);
}

TEST_CASE("somebody recovers another song during the look for the first one's file: that answer does not count")
{
    Rig rig;
    const fs::path oldCreek = documents.at("Songs/Creek.rib");
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.disk.put(oldCreek, textOfSong("Creek"));
    rig.bringOver(documents);
    rig.leaveWork("Lake work", oldLake);
    rig.leaveWork("Creek work", oldCreek);
    rig.start();
    auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 2);
    if (copies[0].original != oldLake)
        std::swap(copies[0], copies[1]);
    std::optional<ReadSong> creek;
    rig.app->keeper->recover(copies[1], [&](Result<ReadSong> read) { creek = std::move(read).value(); });
    rig.app->finishAll();
    REQUIRE(creek);
    rig.app->recover(copies[0]);
    rig.app->keeper->findFile([](bool) {});
    REQUIRE(rig.app->step(TestApp::Lane::saves)); // The look has ended, but its answer has not arrived yet.
    rig.app->keeper->songOpened(std::make_shared<const Song>(creek->song), creek->origin);
    rig.app->finishAll();
    CHECK(rig.file() == oldCreek);
    CHECK(rig.findFile());
    CHECK(rig.file() == newer.at("Songs/Creek.rib"));
}

TEST_CASE("the songs come while a recovered song is saved into its old file: it stays there")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.leaveWork("Work", oldLake);
    rig.start();
    rig.recover();
    std::optional<SaveEnd> end;
    rig.app->keeper->save(oldLake, rig.app->agree(oldLake), [&](const SaveEnd& each) { end = each; });
    rig.app->keeper->findFile([](bool) {});
    REQUIRE(rig.app->step(TestApp::Lane::saves)); // The save, and the look comes after it.
    REQUIRE(songIn(rig.disk, oldLake) == "Work");
    rig.bringOver(documents);
    rig.app->finishAll();
    REQUIRE(end);
    CHECK(end->saved);
    CHECK(rig.file() == oldLake);
    rig.app->change("More work");
    CHECK(rig.app->save(rig.file()).saved);
    CHECK(songIn(rig.disk, oldLake) == "More work");
    CHECK(songIn(rig.disk, here) == "Work");
}

TEST_CASE("a recovered song belongs to the file here: Export project file does not replace that one")
{
    Rig rig;
    rig.disk.put(oldLake, textOfSong("Lake"));
    rig.bringOver(documents);
    rig.leaveWork("Work", oldLake);
    rig.start();
    rig.recover();
    CHECK(rig.findFile());
    REQUIRE(rig.file() == here);
    CHECK(rig.app->saveCopy(here, rig.app->agree(here)).error.kind == ErrorKind::refused);
    CHECK(songIn(rig.disk, here) == "Lake");
}

TEST_CASE("a link to an equal song comes right after the look for the file: Save replaces nothing")
{
    enum class Comes { never, beforeTheLook, afterTheLook };
    for (const Comes comes : {Comes::never, Comes::beforeTheLook, Comes::afterTheLook}) {
        CAPTURE(comes);
        Rig rig;
        rig.disk.put(oldLake, textOfSong("Lake"));
        if (comes == Comes::beforeTheLook)
            rig.bringOver(documents);
        rig.leaveWork("Work", oldLake);
        rig.start();
        rig.recover();
        CHECK(rig.findFile());
        const fs::path file = rig.file();
        REQUIRE(file == (comes == Comes::beforeTheLook ? here : oldLake));
        if (comes == Comes::afterTheLook)
            rig.bringOver(documents);
        const fs::path sea = file.parent_path() / "Sea.rib";
        rig.disk.put(sea, textOfSong("Lake"));
        rig.disk.links[file] = sea;
        CHECK(rig.save(file).error.kind == ErrorKind::refused);
        CHECK(songIn(rig.disk, sea) == "Lake");
        CHECK(songIn(rig.disk, oldLake) == "Lake");
        CHECK(rig.app->keeper->hasUnsavedChanges());
        CHECK(rig.findFile());
        CHECK(rig.app->keeper->nextSave() == NextSave::asksForName);
    }
}

TEST_CASE("not all of a song could be read: no file of the app's folder is replaced, whatever the note says")
{
    for (const bool canReadNote : {false, true}) {
        CAPTURE(canReadNote);
        DamagedRig rig;
        rig.recoverAndBringOver();
        const fs::path sea = newer.at("Songs/Sea.rib");
        const fs::path outside = desktop / "Other.rib";
        const fs::path otherWay = desktop / "Way.rib"; // It leads into the folder.
        rig.disk.put(sea, textOfSong("Sea"));
        rig.disk.put(outside, textOfSong("Other"));
        rig.disk.links[otherWay] = sea;
        rig.disk.failComparisons();
        CHECK(rig.save(outside).error.kind == ErrorKind::refused);
        rig.disk.repair();
        if (!canReadNote)
            rig.disk.failEvery("read", "about-this-folder", DiskResult::inUse);
        for (const fs::path& each : {here, sea, otherWay}) {
            CAPTURE(textOf(each));
            CHECK(rig.save(each).error.kind == ErrorKind::refused);
        }
        CHECK(rig.disk.at(here) == rig.content);
        CHECK(songIn(rig.disk, sea) == "Sea");
        CHECK(rig.save(outside).saved);
        CHECK(rig.app->save(desktop / "Free.rib").saved);
        rig.app->change("Even more work");
        CHECK(rig.app->save(desktop / "Free.rib").saved); // It has made this one itself.
    }
}

TEST_CASE_TEMPLATE("not all of a song could be read, and the note here is deleted: files in Songs and Exports stay",
                   PartlyRead, DamagedRig, OwnWidthRig)
{
    for (const bool isRecovered : {false, true})
        for (const bool hasNewNote : {false, true}) {
            CAPTURE(isRecovered);
            CAPTURE(hasNewNote);
            PartlyRead rig;
            rig.bringOver(documents);
            const fs::path exported = newer.at("Exports/Existing.rib");
            REQUIRE(rig.disk.makeFolder(exported.parent_path()) == DiskResult::done);
            rig.disk.put(exported, textOfSong("Existing project"));
            if (isRecovered)
                rig.leaveWork("Work", oldLake, true);
            rig.disk.takeAway(noteIn(newer.folder));
            if (hasNewNote)
                REQUIRE(!giveMark(rig.disk, newer.folder).empty());
            rig.start();
            if (isRecovered)
                rig.recover();
            else
                rig.app->openFile(oldLake);
            CHECK(rig.findFile());
            for (const fs::path& target : {here, exported}) {
                CAPTURE(textOf(target));
                const auto before = rig.disk.at(target);
                REQUIRE(before);
                CHECK(rig.app->saveCopy(target, rig.app->agree(target)).error.kind == ErrorKind::refused);
                CHECK(rig.disk.at(target) == before);
                CHECK(rig.save(target).error.kind == ErrorKind::refused);
                CHECK(rig.disk.at(target) == before);
            }
            CHECK(rig.disk.at(oldLake) == rig.content);
            const fs::path free = newer.at("Songs/Free.rib");
            CHECK(rig.app->save(free).saved);
            rig.app->change("More work");
            CHECK(rig.app->save(free).saved); // It has made this one itself.
            CHECK(songIn(rig.disk, free) == "More work");
            const fs::path freeExport = newer.at("Exports/Free.rib");
            CHECK(rig.app->saveCopy(freeExport, {}).saved);
            rig.app->change("Even more work");
            CHECK(rig.app->saveCopy(freeExport, rig.app->agree(freeExport)).error.kind == ErrorKind::refused);
            CHECK(songIn(rig.disk, freeExport) == "More work");
        }
}

TEST_CASE("not all of a song could be read, and nobody can say whether another name leads to the file here: it stays")
{
    DamagedRig rig;
    rig.recoverAndBringOver();
    rig.disk.drivesThatIgnoreCase.insert(drive);
    rig.disk.takeAway(oldLake); // So this cannot be the old file.
    const fs::path small = newer.at("Songs/lake.rib");
    const Agreed agreed = rig.app->agree(small);
    REQUIRE(agreed);
    rig.disk.failComparisons();
    CHECK(rig.app->save(small, agreed).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(here) == rig.content);
}

TEST_CASE("not all of a song could be read, and after Save as to another place, both files still stay")
{
    DamagedRig rig;
    rig.recoverAndBringOver();
    CHECK(rig.app->save(desktop / "Free.rib").saved);
    rig.checkBoth();
    rig.app->change("Even more work");
    rig.app->wait(8);
    rig.killAndCheckBoth();
    CHECK(rig.file() == desktop / "Free.rib");
}

TEST_CASE("not all of a song could be read, and the old file was replaced since then: the one here still stays")
{
    DamagedRig rig;
    rig.bringOver(documents);
    rig.leaveWork("Work", oldLake, true);
    rig.disk.put(oldLake, textOfSong("Another"));
    rig.start();
    rig.recover();
    CHECK(rig.findFile());
    for (const fs::path& each : {oldLake, here})
        CHECK(rig.save(each).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(here) == rig.content);
    CHECK(songIn(rig.disk, oldLake) == "Another");
}

TEST_CASE("not all of a song could be read, and the file here is deleted: its name is free, and Save can go on there")
{
    DamagedRig rig;
    rig.bringOver(documents);
    rig.disk.takeAway(here);
    rig.leaveWork("Work", oldLake, true);
    rig.start();
    rig.recover();
    CHECK(rig.findFile());
    CHECK(rig.app->keeper->nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(here).saved);
    rig.app->change("More work");
    CHECK(rig.app->save(here).saved);
    rig.app->change("Even more work");
    rig.app->wait(8);
    rig.start();
    rig.recover();
    CHECK(rig.findFile());
    CHECK(rig.file() == here);
    CHECK(rig.save(here).saved);
    CHECK(songIn(rig.disk, here) == "Even more work");
}

// Whatever people have done with the songs in both folders, Save after Recover changes one file at most: the one that
// came last from the song's old file as it is now, or that old file itself, or a new one.
TEST_CASE("recovered songs at random: Save never goes into the wrong song")
{
    struct Came {
        fs::path from;
        std::string content;
        fs::path to;
        bool isReplaced = false;
    };
    int savedHere = 0;
    int savedThere = 0;
    int savedAsNew = 0;
    for (unsigned seed = 1; seed <= 1'500; ++seed) {
        CAPTURE(seed);
        std::mt19937 random(seed);
        const auto oneOf = [&](const auto& all) { return all[random() % all.size()]; };
        const auto happens = [&](unsigned times, unsigned outOf) { return random() % outOf < times; };
        const std::vector<std::string> names{"Songs/Lake.rib", "Songs/Creek.rib", "Songs/Band/Lake.rib",
                                             "Songs/Lake 2.rib"};
        const std::vector<std::string> states{"A", "B", "C"};
        const std::vector<HomeOfSongs> oldHomes{documents, older};

        Rig rig;
        for (const HomeOfSongs& home : {documents, older, newer}) {
            static_cast<void>(rig.disk.makeFolder(home.at("Songs/Band")));
            for (const std::string& name : names)
                if (happens(1, home.folder == newer.folder ? 6 : 2))
                    rig.disk.put(home.at(name), textOfSong(oneOf(states)));
        }
        // The test finds out without the note what has come.
        std::vector<Came> came;
        const auto bringOver = [&](const HomeOfSongs& from) {
            const auto before = rig.songs();
            const BroughtOver end = rig.bringOver(from);
            std::map<std::string, std::string> newNames;
            for (const NewName& each : end.newNames)
                newNames[each.got] = each.wanted;
            for (const auto& [path, content] : rig.songs()) {
                if (before.contains(path))
                    continue;
                const std::string name = path.lexically_relative(newer.folder).generic_string();
                const auto renamed = newNames.find(name);
                const fs::path old = from.at(renamed == newNames.end() ? name : renamed->second);
                for (Came& each : came)
                    each.isReplaced = each.isReplaced || (each.to == path && each.from != old);
                came.push_back({old, content, path});
            }
        };
        for (int step = 0; step < 6; ++step) {
            const HomeOfSongs home = oneOf(oldHomes);
            const fs::path changed = (happens(2, 3) ? newer : home).at(oneOf(names));
            if (happens(1, 2))
                bringOver(home);
            else if (happens(1, 3))
                rig.disk.takeAway(changed);
            else
                rig.disk.put(changed, textOfSong(oneOf(states)));
        }

        if (!came.empty() && happens(1, 4)) // Deleted, or renamed.
            rig.disk.takeAway(oneOf(came).to);

        const fs::path file = oneOf(oldHomes).at(oneOf(names));
        rig.leaveWork("Work", file);
        rig.start();
        rig.recover();
        if (happens(1, 2))
            bringOver(oneOf(oldHomes));
        REQUIRE(rig.findFile());
        const auto before = rig.songs();
        fs::path expected = file;
        for (const Came& each : came)
            if (each.from == file && (!before.contains(file) || before.at(file) == each.content))
                expected = each.isReplaced || !before.contains(each.to) ? fs::path{} : each.to;
        CAPTURE(textOf(file));
        CAPTURE(textOf(expected));
        CHECK(rig.file() == expected);
        ++(expected.empty() ? savedAsNew : expected == file ? savedThere : savedHere);

        CHECK((rig.app->keeper->nextSave() == NextSave::asksForName) == expected.empty());
        const fs::path target = rig.file().empty() ? newer.at("Songs/New.rib") : rig.file();
        REQUIRE(rig.save(target).saved);
        for (const auto& [path, content] : rig.songs())
            CHECK((path == target || (before.contains(path) && before.at(path) == content)));
        for (const auto& [path, content] : before)
            CHECK(rig.disk.has(path));
        CHECK(songIn(rig.disk, target) == "Work");
    }
    CHECK(savedHere > 200);
    CHECK(savedThere > 200);
    CHECK(savedAsNew > 50);
}
