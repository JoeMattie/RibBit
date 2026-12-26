#include "songfile/storage/SongPlace.h"
#include "songfile/storage/BringOver.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <string>

using namespace iconsequence;
using test::FakeDisk;

// Where a song is whose file was in the home folder of another copy of the app.

namespace {

namespace fs = std::filesystem;
using Is = SongPlace::Is;

const fs::path drive = fs::path("/") / "c";
const HomeOfSongs documents{drive / "Documents" / "App", true};
const HomeOfSongs older{drive / "App 1"};
const HomeOfSongs newer{drive / "App 2"};
const UserFolders user{drive / "User", drive / "Documents", drive / "private" / "Places"};
const std::string lake = "Songs/Lake.rib";

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {documents, older, newer})
            static_cast<void>(disk.makeFolder(home.at("Songs")));
        static_cast<void>(disk.makeFolder(user.places.parent_path()));
        for (const HomeOfSongs& home : {older, newer}) // Older releases have left no note in Documents.
            REQUIRE(!giveMark(disk, home.folder).empty());
    }

    void put(const HomeOfSongs& home, const std::string& name, std::string contents)
    {
        static_cast<void>(disk.makeFolder(home.at(name).parent_path()));
        disk.put(home.at(name), std::move(contents));
    }
    void bringOver(const HomeOfSongs& from) { REQUIRE(BringOver(disk, newer, user).bringAll(from).isComplete); }
    SongPlace placeOf(const fs::path& file)
    {
        return placeOfSong(disk, {newer, {newer.folder}, documents.folder}, file);
    }

    /// Lets each call of a look fail, one after the other. The answer must be the right one or none at all.
    void checkFailures(const fs::path& file)
    {
        disk.restart();
        const SongPlace right = placeOf(file);
        const int calls = disk.calls();
        CHECK(calls > 0);
        for (const DiskResult result : {DiskResult::inUse, DiskResult::notAllowed, DiskResult::unreachable})
            for (int failing = 1; failing <= calls; ++failing) {
                CAPTURE(failing);
                disk.restart();
                disk.failOnly(failing, result);
                const SongPlace found = placeOf(file);
                CAPTURE(static_cast<int>(found.is));
                CHECK((found.is == Is::nobodyKnows || (found.is == right.is && found.file == right.file)));
                disk.repair();
            }
    }

    FakeDisk disk;
};

} // namespace

TEST_CASE("place of a song: it has come here, whatever its name is now")
{
    Rig rig;
    std::string name = lake;
    bool isSame = true;
    HomeOfSongs from = documents;
    SUBCASE("from Documents") {}
    SUBCASE("from beside another copy of the app")
    {
        from = older;
    }
    SUBCASE("another song has its name")
    {
        rig.put(newer, lake, "another lake");
        name = "Songs/Lake 2.rib";
    }
    rig.put(from, lake, "lake");
    rig.bringOver(from);
    SUBCASE("nobody has changed it") {}
    SUBCASE("somebody has gone on with it")
    {
        rig.put(newer, name, "lake, and more");
        isSame = false;
    }
    SUBCASE("somebody has given it a new name")
    {
        rig.disk.takeAway(newer.at(name));
        name = "Songs/Sea.rib";
        rig.put(newer, name, "lake");
    }
    const SongPlace found = rig.placeOf(from.at(lake));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at(name));
    CHECK(found.isSame == isSame);
    rig.checkFailures(from.at(lake));
}

TEST_CASE("place of a song: of two equal ones, each has its own")
{
    Rig rig;
    rig.put(older, lake, "lake");
    rig.put(older, "Songs/A copy.rib", "lake");
    rig.bringOver(older);
    CHECK(rig.placeOf(older.at(lake)).file == newer.at(lake));
    CHECK(rig.placeOf(older.at("Songs/A copy.rib")).file == newer.at("Songs/A copy.rib"));
}

TEST_CASE("place of a song: somebody has copied it here by hand")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.put(newer, "Songs/Band/Lake.rib", "lake");
    const SongPlace found = rig.placeOf(documents.at(lake));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at("Songs/Band/Lake.rib"));
    CHECK(found.isSame);
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: it has not come here")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    SUBCASE("there is none with its name") {}
    SUBCASE("another song here has its name")
    {
        rig.put(newer, lake, "another lake");
    }
    SUBCASE("it was changed there after it came here")
    {
        rig.bringOver(documents);
        rig.put(documents, lake, "a later lake");
    }
    CHECK(rig.placeOf(documents.at(lake)).is == Is::elsewhere);
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: nothing is left that it could belong to")
{
    Rig rig;
    rig.put(older, lake, "lake");
    rig.put(older, "Songs/Creek.rib", "creek");
    rig.bringOver(older);
    SUBCASE("it was deleted here")
    {
        rig.disk.takeAway(newer.at(lake));
    }
    SUBCASE("it was deleted there")
    {
        rig.disk.takeAway(older.at(lake));
    }
    SUBCASE("the whole folder was deleted there")
    {
        for (const fs::path& file : rig.disk.filesIn(older.folder))
            rig.disk.takeAway(file);
        rig.disk.folders.erase(older.at("Songs"));
        rig.disk.folders.erase(older.folder);
    }
    CHECK(rig.placeOf(older.at(lake)).is == Is::gone);
    rig.checkFailures(older.at(lake));
}

TEST_CASE("place of a song: a folder that always keeps the app out does not keep a song from its file")
{
    Rig rig;
    const fs::path file = drive / "Closed" / "Open" / "Lake.rib";
    static_cast<void>(rig.disk.makeFolder(file.parent_path()));
    rig.disk.put(file, "lake");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        rig.disk.repair();
        if (kind == "look" && path == noteIn(drive / "Closed"))
            rig.disk.failEvery("look", textOf(path.filename()), DiskResult::notAllowed);
    };
    CHECK(rig.placeOf(file).is == Is::itsOwn);
    rig.disk.beforeCall = {};
}

TEST_CASE("place of a song: a song in this home folder, or in no home folder, stays where it is")
{
    Rig rig;
    fs::path file;
    SUBCASE("in this one")
    {
        file = newer.at(lake);
    }
    SUBCASE("on the desktop")
    {
        file = drive / "Desktop" / "Lake.rib";
    }
    static_cast<void>(rig.disk.makeFolder(file.parent_path()));
    rig.disk.put(file, "lake");
    rig.put(newer, "Songs/The same.rib", "lake");
    CHECK(rig.placeOf(file).is == Is::itsOwn);
    if (file != newer.at(lake)) // For this one, its path is enough.
        rig.checkFailures(file);
    rig.disk.takeAway(file); // Save puts it there again, as always.
    CHECK(rig.placeOf(file).is == Is::itsOwn);
    if (file != newer.at(lake))
        rig.checkFailures(file);
    CHECK(rig.placeOf({}).is == Is::itsOwn);
}
