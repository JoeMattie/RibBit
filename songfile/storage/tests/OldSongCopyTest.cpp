#include "songfile/format/OldSongs.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FolderNote.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <utility>

// The first save of a song with 8 tracks keeps its file, because apps from before cannot open the new one.

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::TestApp;

namespace {

namespace fs = std::filesystem;

const fs::path songs = fs::path("/") / "songs";
const fs::path song = songs / "Night loop.rib";
const fs::path kept = songs / "Night loop (8 tracks).rib";
const fs::path second = songs / "Night loop (8 tracks) 2.rib";

struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"), songs, fs::path("/") / "private"};
        disk.put(song, old);
        app.emplace(disk);
    }

    void open()
    {
        app->openFile(song);
        CHECK(!app->keeper->hasUnsavedChanges());
        CHECK(app->keeper->nextSave() == NextSave::goesAhead);
        app->change("Changed");
    }

    void checkThatItWasKeptIn(const fs::path& copy, const SaveEnd& end) const
    {
        CHECK(end.saved);
        CHECK(end.oldSong == copy);
        CHECK(disk.at(copy) == old);
        CHECK(songIn(disk, song) == "Changed");
        const auto now = songFromText(disk.at(song).value(), test::synthRules());
        REQUIRE(now.ok());
        CHECK_FALSE(now.value().report.convertedShape);
    }

    void checkThatNothingWasSaved(const SaveEnd& end) const
    {
        CHECK_FALSE(end.saved);
        CHECK(end.oldSong.empty());
        CHECK_FALSE(end.error.message.empty());
        CHECK(disk.at(song) == old);
    }

    /// The app is gone in the middle of its work, and starts again.
    void killAndStart()
    {
        FakeDisk asItWas = disk;
        asItWas.killApp();
        app.reset();
        disk = asItWas;
        app.emplace(disk);
    }

    const std::string old = test::versionOneFile("Sample.rib");
    FakeDisk disk;
    std::optional<TestApp> app;
};

/// Changes the file just after the look that keepOldSongIn makes, before SafeSave looks again.
void changeAfterTheLook(FakeDisk& disk, const fs::path& file, std::function<void()> change)
{
    disk.beforeCall = [file, change = std::move(change), wasRead = false, isDone = false](
                          const std::string& kind, const fs::path& path) mutable {
        if (wasRead && !isDone) {
            isDone = true;
            change();
        }
        wasRead = wasRead || (kind == "read" && path == file);
    };
}

bool hasBytes(const FakeDisk& disk, const std::string& bytes)
{
    return std::ranges::any_of(disk.files, [&](const auto& file) { return file.second.contents == bytes; });
}

} // namespace

static_assert(opensOldSongs, "Without old songs, this file and OldSongCopy go.");

TEST_CASE("the first save of a song with 8 tracks keeps a copy of its file, and later ones do not")
{
    Rig rig;
    rig.open();
    CHECK(rig.disk.filesIn(songs).size() == 1); // Opening writes nothing.
    rig.checkThatItWasKeptIn(kept, rig.app->save(song));
    const auto list = listSongs(rig.disk, songs);
    REQUIRE(list.ok());
    REQUIRE(list.value().size() == 2);
    CHECK(list.value()[0].file == song); // The newest comes first, and the copy right after it.

    rig.app->change("Changed again");
    CHECK(rig.app->save(song).oldSong.empty());
    CHECK(songIn(rig.disk, song) == "Changed again");
    CHECK(rig.disk.at(kept) == rig.old);
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("a file with the name of the copy stays, and the copy gets a number")
{
    Rig rig;
    rig.open();
    std::string there = "something else";
    SUBCASE("another file") { rig.disk.put(kept, there); }
    SUBCASE("a folder")
    {
        rig.disk.folders.insert(kept);
        there.clear();
    }
    SUBCASE("a link to the song itself, which would hold the new song afterwards")
    {
        rig.disk.links[kept] = song;
        there.clear();
    }
    rig.checkThatItWasKeptIn(second, rig.app->save(song));
    CHECK(rig.disk.at(kept).value_or("") == there);
}

TEST_CASE("another program takes the name of the copy at the last moment: its file stays")
{
    Rig rig;
    rig.open();
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == kept && !rig.disk.has(kept))
            rig.disk.put(kept, "something else");
    };
    const SaveEnd end = rig.app->save(song);
    rig.disk.beforeCall = {};
    rig.checkThatItWasKeptIn(second, end);
    CHECK(rig.disk.at(kept) == "something else");
}

TEST_CASE("without the copy nothing is saved, and the song can still go to another file")
{
    Rig rig;
    rig.open();
    SUBCASE("the copy cannot be written") { rig.disk.failEvery("make file", "Night loop (8 tracks)", DiskResult::full); }
    SUBCASE("the copy cannot get its name") { rig.disk.failEvery("rename", "Night loop (8 tracks)", DiskResult::notAllowed); }
    SUBCASE("the song cannot be read") { rig.disk.failEvery("read", "Night loop.rib", DiskResult::inUse); }
    rig.checkThatNothingWasSaved(rig.app->save(song));
    CHECK_FALSE(rig.disk.has(kept));
    CHECK(rig.app->keeper->hasUnsavedChanges());

    CHECK(rig.app->save(songs / "Other.rib").saved);
    CHECK(rig.disk.at(song) == rig.old);

    rig.disk.repair();
    rig.app->openFile(song);
    rig.app->change("Changed");
    rig.checkThatItWasKeptIn(kept, rig.app->save(song));
}

TEST_CASE("the copy is made and the song is not saved: the next try uses that copy")
{
    Rig rig;
    rig.open();
    rig.disk.failEvery("rename", " backup", DiskResult::inUse); // The song cannot make room for the new one.
    rig.checkThatNothingWasSaved(rig.app->save(song));
    CHECK(rig.disk.at(kept) == rig.old);

    rig.disk.repair();
    rig.checkThatItWasKeptIn(kept, rig.app->save(song));
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("Save after recovering a song with 8 tracks keeps its file")
{
    Rig rig;
    rig.open();
    rig.app->wait(10);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].original == song);
    rig.app->recover(copies[0]);
    CHECK(rig.app->keeper->nextSave() == NextSave::asksToReplace);
    rig.checkThatItWasKeptIn(kept, rig.app->save(song, rig.app->agree(song)));
}

TEST_CASE("Save as over the old song keeps it, however the person gets there, and does nothing without the copy")
{
    Rig rig;
    rig.open();
    SUBCASE("right away, under the name that it has") {}
    SUBCASE("after the song has gone to another file") { REQUIRE(rig.app->save(songs / "Other.rib").saved); }
    REQUIRE_FALSE(rig.disk.has(kept));
    rig.app->change("Changed");

    rig.disk.failEvery("make file", "Night loop (8 tracks)", DiskResult::full);
    rig.checkThatNothingWasSaved(rig.app->save(song, rig.app->agree(song)));
    rig.disk.repair();
    rig.checkThatItWasKeptIn(kept, rig.app->save(song, rig.app->agree(song)));
}

TEST_CASE("Export project file never takes the old song away")
{
    Rig rig;
    rig.open();
    // While it is the song's own file, only Save may replace it.
    rig.checkThatNothingWasSaved(rig.app->saveCopy(song, rig.app->agree(song)));
    CHECK(rig.disk.filesIn(songs).size() == 1);

    REQUIRE(rig.app->save(songs / "Other.rib").saved);
    rig.disk.failEvery("make file", "Night loop (8 tracks)", DiskResult::full);
    rig.checkThatNothingWasSaved(rig.app->saveCopy(song, rig.app->agree(song)));
    rig.disk.repair();
    rig.checkThatItWasKeptIn(kept, rig.app->saveCopy(song, rig.app->agree(song)));
    CHECK(rig.app->keeper->file() == songs / "Other.rib");
}

TEST_CASE("replacing a song with 16 tracks makes no copy")
{
    Rig rig;
    rig.open();
    const fs::path other = songs / "Other.rib";
    REQUIRE(rig.app->save(other).saved);
    REQUIRE(rig.app->saveCopy(songs / "Third.rib").saved);
    CHECK(rig.app->saveCopy(songs / "Third.rib", rig.app->agree(songs / "Third.rib")).oldSong.empty());
    CHECK(rig.app->save(other, rig.app->agree(other)).oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 3);
}

TEST_CASE("somebody puts a song with 8 tracks over the file later: replacing it keeps it, and refusing it writes nothing")
{
    Rig rig;
    rig.open();
    CHECK(rig.app->save(songs / "Other.rib").saved);
    const fs::path other = songs / "Other.rib";
    rig.disk.put(other, rig.old);
    CHECK(rig.app->save(other).trouble == SaveTrouble::nameIsTaken);
    CHECK_FALSE(rig.disk.has(songs / "Other (8 tracks).rib"));

    const SaveEnd end = rig.app->save(other, rig.app->agree(other));
    CHECK(end.saved);
    CHECK(end.oldSong == songs / "Other (8 tracks).rib");
    CHECK(rig.disk.at(end.oldSong) == rig.old);
}

TEST_CASE("an app that is killed at any moment of the first save leaves the old song in one of the two files")
{
    const int calls = [] {
        Rig rig;
        rig.open();
        rig.disk.restart();
        CHECK(rig.app->save(song).saved);
        return rig.disk.calls();
    }();
    REQUIRE(calls > 20);
    for (int call = 1; call <= calls; ++call) {
        CAPTURE(call);
        for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
            Rig rig;
            rig.open();
            rig.disk.restart();
            rig.disk.stopAt(call, moment);
            try {
                static_cast<void>(rig.app->save(song));
            } catch (const test::Stopped&) {
            }
            FakeDisk after = rig.disk;
            after.restart();
            after.killApp();
            TestApp next(after);
            static_cast<void>(next.leftCopies()); // Settles what the save left.
            CHECK((after.at(song) == rig.old || after.at(kept) == rig.old));
            CHECK(after.has(song));
        }
    }
}

TEST_CASE("another stick has the same song with 8 tracks: a save that was cut short waits for its own one")
{
    int cutShort = 0;
    int tidiedUp = 0;
    bool wasStopped = true;
    for (int call = 1; wasStopped; ++call) {
        for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
            CAPTURE(call);
            Rig rig;
            rig.app.emplace(rig.disk, songs);
            rig.open();
            rig.disk.restart();
            rig.disk.stopAt(call, moment);
            wasStopped = false;
            try {
                static_cast<void>(rig.app->save(song));
            } catch (const test::Stopped&) {
                wasStopped = true;
            }
            if (!wasStopped)
                rig.disk.restart(); // Or else it stops the app while it closes.
            FakeDisk disk = rig.disk;
            disk.restart();
            disk.killApp();

            const auto takeOut = [&] {
                decltype(disk.files) stick;
                for (const fs::path& file : disk.filesIn(songs)) {
                    stick[file] = disk.files.at(file);
                    disk.takeAway(file);
                }
                return stick;
            };
            const auto hasTemporary = [&] {
                return std::ranges::any_of(disk.filesIn(songs), [](const fs::path& file) {
                    return textOf(file.filename()).find(".saving") != std::string::npos;
                });
            };
            const bool isCutShort = hasTemporary();
            cutShort += isCutShort;
            const auto first = takeOut();
            for (const fs::path& file : {song, kept})
                disk.put(file, rig.old);
            disk.put(noteIn(songs), "{\"mark\":\"of the other stick\"}\n");
            static_cast<void>(TestApp(disk, songs).leftCopies()); // Settles what the save left, if it can.
            CHECK(disk.at(song) == rig.old);
            CHECK(disk.at(kept) == rig.old);

            static_cast<void>(takeOut());
            disk.files.insert(first.begin(), first.end());
            TestApp next(disk, songs);
            static_cast<void>(next.leftCopies());
            const bool isTold = std::ranges::any_of(next.troubles, [](const KeeperTrouble& each) {
                return each.kind == KeeperTrouble::Kind::filesLeft;
            });
            CHECK(hasTemporary() == isTold); // Before the note has its content, nothing shows that it is the app's.
            tidiedUp += isCutShort && !hasTemporary();
            CHECK((disk.at(song) == rig.old || disk.at(kept) == rig.old));
            CHECK(disk.has(song));
        }
    }
    CHECK(cutShort > 10);
    CHECK(tidiedUp > 5);
}

TEST_CASE("a song file missing at the look and back at the save is not replaced")
{
    Rig rig;
    rig.open();
    rig.disk.takeAway(song);
    changeAfterTheLook(rig.disk, song, [&] { rig.disk.put(song, rig.old); });
    const SaveEnd end = rig.app->save(song);
    rig.disk.beforeCall = {};
    CHECK_FALSE(end.saved);
    CHECK(end.trouble == SaveTrouble::nameIsTaken);
    CHECK(end.error.message == "This file has been changed since you opened or saved it.");
    CHECK(end.oldSong.empty());
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(hasBytes(rig.disk, rig.old));
    CHECK(rig.app->keeper->hasUnsavedChanges());
}

TEST_CASE("a song file with other contents at the look and the known ones at the save is not replaced")
{
    Rig rig;
    rig.open();
    const std::string other = test::with(rig.old, "\"tempo\": 133", "\"tempo\": 99");
    rig.disk.put(song, other);
    changeAfterTheLook(rig.disk, song, [&] { rig.disk.put(song, rig.old); });
    const SaveEnd end = rig.app->save(song);
    rig.disk.beforeCall = {};
    CHECK_FALSE(end.saved);
    CHECK(end.trouble == SaveTrouble::nameIsTaken);
    CHECK(end.error.message == "This file has been changed since you opened or saved it.");
    CHECK(end.oldSong.empty());
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(hasBytes(rig.disk, rig.old));
    CHECK(rig.app->keeper->hasUnsavedChanges());
}

TEST_CASE("a song file known at the look and missing at the save is saved with its copy")
{
    Rig rig;
    rig.open();
    changeAfterTheLook(rig.disk, song, [&] { rig.disk.takeAway(song); });
    const SaveEnd end = rig.app->save(song);
    rig.disk.beforeCall = {};
    rig.checkThatItWasKeptIn(kept, end);
    CHECK(end.trouble == SaveTrouble::none);
    CHECK(end.error.message.empty());
    CHECK(hasBytes(rig.disk, rig.old));
    CHECK_FALSE(rig.app->keeper->hasUnsavedChanges());
}

TEST_CASE("a missing agreed file that is back at the save is not replaced")
{
    Rig rig;
    rig.open();
    REQUIRE(rig.app->save(songs / "Other.rib").saved);
    rig.app->change("Changed again");
    const Agreed agreed = rig.app->agree(song);
    REQUIRE(agreed.has_value());
    CHECK(*agreed == checksumOf(rig.old));
    rig.disk.takeAway(song);
    changeAfterTheLook(rig.disk, song, [&] { rig.disk.put(song, rig.old); });
    const SaveEnd end = rig.app->save(song, agreed);
    rig.disk.beforeCall = {};
    CHECK_FALSE(end.saved);
    CHECK(end.trouble == SaveTrouble::nameIsTaken);
    CHECK(end.error.message == "There is already a file with this name.");
    CHECK(end.oldSong.empty());
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(hasBytes(rig.disk, rig.old));
    CHECK(rig.app->keeper->hasUnsavedChanges());
}

TEST_CASE("an agreed old song that is copied and then replaced by the known one is not replaced")
{
    Rig rig;
    rig.open();
    const std::string other = test::with(rig.old, "\"tempo\": 133", "\"tempo\": 99");
    rig.disk.put(song, other);
    const Agreed agreed = rig.app->agree(song);
    REQUIRE(agreed.has_value());
    CHECK(*agreed == checksumOf(other));
    changeAfterTheLook(rig.disk, song, [&] { rig.disk.put(song, rig.old); });
    const SaveEnd end = rig.app->save(song, agreed);
    rig.disk.beforeCall = {};
    CHECK_FALSE(end.saved);
    CHECK(end.trouble == SaveTrouble::nameIsTaken);
    CHECK(end.error.message == "This file has been changed since you opened or saved it.");
    CHECK(end.oldSong.empty());
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(rig.disk.at(kept) == other);
    CHECK(hasBytes(rig.disk, rig.old));
    CHECK(rig.app->keeper->hasUnsavedChanges());
}
