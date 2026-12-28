#include "songfile/storage/SongPlace.h"
#include "songfile/storage/BringOver.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>

using namespace iconsequence;
using test::FakeDisk;

// What has become of a file from the home folder of another copy of the app. Only what bringing over has noted counts.

namespace {

namespace fs = std::filesystem;
using Is = SongPlace::Is;

const fs::path drive = fs::path("/") / "c";
const HomeOfSongs documents{drive / "Documents" / "App", true};
const HomeOfSongs older{drive / "App 1"};
const HomeOfSongs newer{drive / "App 2"};
const UserFolders user{drive / "User", drive / "Documents", drive / "private" / "Places"};
const std::string lake = "Songs/Lake.rib";
const std::string creek = "Songs/Creek.rib";
const std::string backup = "Songs/Backup/Lake.rib";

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
    SongPlace placeOf(const fs::path& file) { return placeOfSong(disk, newer.folder, user, file); }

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

TEST_CASE("place of a song: it is the noted one, whatever is in that now")
{
    Rig rig;
    std::string name = lake;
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
    SUBCASE("deep inside, and with an equal song beside it")
    {
        name = "Songs/1/2/3/4/5/6/Lake.rib";
        rig.put(documents, "Songs/1/2/3/4/5/6/A copy.rib", "lake");
    }
    const std::string nameThere = name == "Songs/Lake 2.rib" ? lake : name;
    rig.put(from, nameThere, "lake");
    rig.put(from, creek, "lake"); // Equal, but other songs.
    rig.put(from, backup, "lake");
    rig.bringOver(from);
    SUBCASE("nobody has changed it") {}
    SUBCASE("somebody has gone on with it")
    {
        rig.put(newer, name, "lake, and more");
    }
    const SongPlace found = rig.placeOf(from.at(nameThere));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at(name));
    CHECK(rig.placeOf(from.at(creek)).file == newer.at(creek));
    CHECK(rig.placeOf(from.at(backup)).file == newer.at(backup));
    rig.checkFailures(from.at(nameThere));
}

TEST_CASE("place of a song: the noted one is not there any more, and an equal one never takes its place")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.put(documents, creek, "lake");
    rig.put(documents, backup, "lake");
    rig.bringOver(documents);
    SUBCASE("somebody has deleted it") {}
    SUBCASE("somebody has given it a new name")
    {
        rig.put(newer, "Songs/Sea.rib", "lake");
    }
    SUBCASE("a link leads from its place to a song somewhere else")
    {
        rig.put(older, lake, "lake");
        rig.disk.links[newer.at(lake)] = older.at(lake);
    }
    SUBCASE("a link leads from its place to another song here")
    {
        rig.disk.links[newer.at(lake)] = newer.at(creek);
    }
    rig.disk.takeAway(newer.at(lake));
    CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: nothing is noted about this file")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    fs::path file = documents.at(lake);
    SUBCASE("it has not come") {}
    SUBCASE("another song here has its name")
    {
        rig.put(newer, lake, "another lake");
    }
    SUBCASE("somebody has copied it here by hand")
    {
        rig.put(newer, "Songs/Band/Lake.rib", "lake");
        rig.bringOver(documents);
    }
    SUBCASE("it was changed there after it came here")
    {
        rig.bringOver(documents);
        rig.put(documents, lake, "a later lake");
    }
    SUBCASE("an equal one with the same name has come from another folder")
    {
        rig.put(older, lake, "lake");
        rig.bringOver(documents);
        rig.bringOver(older);
        file = older.at(lake);
    }
    SUBCASE("it is on the desktop, and an equal one with the same name has come")
    {
        rig.bringOver(documents);
        file = drive / "Desktop" / "Lake.rib";
        static_cast<void>(rig.disk.makeFolder(file.parent_path()));
        rig.disk.put(file, "lake");
    }
    CHECK(rig.placeOf(file).is == Is::asBefore);
    rig.checkFailures(file);
}

TEST_CASE("place of a song: two old folders have a song of this name, and each has its own place")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.put(older, lake, "another lake");
    rig.bringOver(documents);
    SUBCASE("both are here")
    {
        rig.bringOver(older);
        CHECK(rig.placeOf(documents.at(lake)).file == newer.at(lake));
        CHECK(rig.placeOf(older.at(lake)).file == newer.at("Songs/Lake 2.rib"));
    }
    SUBCASE("somebody has deleted the first one, so the second one has got its name")
    {
        rig.disk.takeAway(newer.at(lake));
        rig.bringOver(older);
        CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
        CHECK(rig.placeOf(older.at(lake)).file == newer.at(lake));
    }
    rig.checkFailures(documents.at(lake));
    rig.checkFailures(older.at(lake));
}

TEST_CASE("place of a song: capital letters can be the only difference between two songs")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.put(documents, "Songs/lake.rib", "a small lake");
    rig.bringOver(documents);
    std::set<fs::path> places;
    for (const std::string& name : {lake, std::string("Songs/lake.rib")}) {
        const SongPlace found = rig.placeOf(documents.at(name));
        REQUIRE(found.is == Is::here);
        CHECK(rig.disk.at(found.file) == rig.disk.at(documents.at(name)));
        places.insert(found.file);
    }
    CHECK(places.size() == 2);
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: the disk here does not care about capital letters, and another song has got the name")
{
    Rig rig;
    const std::string small = "Songs/lake.rib";
    rig.put(documents, lake, "lake");
    rig.put(older, small, "a small lake");
    rig.bringOver(documents);
    rig.disk.takeAway(newer.at(lake));
    rig.bringOver(older);
    rig.disk.links[newer.at(lake)] = newer.at(small); // As such a disk answers.
    CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
    CHECK(rig.placeOf(older.at(small)).file == newer.at(small));
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: the old file is deleted, and it is still noted where it has come to")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.bringOver(documents);
    SUBCASE("only the file") {}
    SUBCASE("the whole folder")
    {
        rig.disk.folders.erase(documents.at("Songs"));
        rig.disk.folders.erase(documents.folder);
    }
    rig.disk.takeAway(documents.at(lake));
    const SongPlace found = rig.placeOf(documents.at(lake));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at(lake));
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("place of a song: somebody has gone on with the old file, so it has come twice, and the last time counts")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.bringOver(documents);
    rig.put(documents, lake, "a later lake");
    rig.bringOver(documents);
    SUBCASE("it is still there") {}
    SUBCASE("somebody has deleted it since then")
    {
        rig.disk.takeAway(documents.at(lake));
    }
    const SongPlace found = rig.placeOf(documents.at(lake));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at("Songs/Lake 2.rib"));
    rig.checkFailures(documents.at(lake));
}

TEST_CASE("all files here that came from one old file, in whatever state")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.put(older, lake, "another lake");
    rig.bringOver(documents);
    rig.bringOver(older); // As Lake 2.
    rig.put(documents, lake, "a later lake");
    rig.bringOver(documents);
    rig.put(documents, lake, "the last lake"); // This has not come.
    const auto from = [&](const HomeOfSongs& home) {
        return filesFrom(rig.disk, newer.folder, user, home.at(lake)).value();
    };
    CHECK(from(documents) == std::vector{newer.at(lake), newer.at("Songs/Lake 3.rib")});
    CHECK(from(older) == std::vector{newer.at("Songs/Lake 2.rib")});
    CHECK(filesFrom(rig.disk, newer.folder, user, newer.at(lake)).value().empty());
    rig.disk.failEvery("read", "about-this-folder", DiskResult::inUse);
    CHECK_FALSE(filesFrom(rig.disk, newer.folder, user, documents.at(lake)).has_value());
}

TEST_CASE("place of a song: the folder around it has become a link to another folder here, so it is gone")
{
    Rig rig;
    const std::string inBand = "Songs/Band/Lake.rib";
    rig.put(documents, inBand, "lake");
    rig.bringOver(documents);
    const fs::path file = rig.placeOf(documents.at(inBand)).file;
    REQUIRE(file == newer.at(inBand));
    const fs::path other = newer.at("Songs/Other/Lake.rib");
    rig.put(newer, "Songs/Other/Lake.rib", "lake"); // Equal, but another song.
    rig.disk.takeAway(file);
    rig.disk.links[file] = other; // As a link in the place of Band answers.
    CHECK(rig.placeOf(documents.at(inBand)).is == Is::gone);
    rig.checkFailures(documents.at(inBand));
}

TEST_CASE("place of a song: capital letters are the only difference to where a link leads, and the disk has both names")
{
    Rig rig;
    const std::string small = "Songs/lake.rib";
    rig.put(documents, lake, "lake");
    rig.bringOver(documents);
    rig.put(newer, small, "a small lake");
    rig.disk.links[newer.at(lake)] = newer.at(small); // The folder still lists the link itself.
    CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
    rig.checkFailures(documents.at(lake));
    rig.disk.failEvery("list", "Songs", DiskResult::notAllowed);
    CHECK(rig.placeOf(documents.at(lake)).is == Is::nobodyKnows);
}

TEST_CASE("place of a song: another one may have its name here in small letters, and nobody can compare them")
{
    Rig rig;
    const std::string small = "Songs/lake.rib";
    rig.put(documents, lake, "lake");
    rig.put(older, small, "a small lake");
    rig.bringOver(documents);
    rig.disk.takeAway(newer.at(lake));
    rig.bringOver(older);
    rig.disk.drivesThatIgnoreCase = {drive};
    rig.disk.links[newer.at(lake)] = newer.at(small); // Such a disk answers with the names that it has.
    CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
    rig.disk.failComparisons();
    CHECK(rig.placeOf(documents.at(lake)).is == Is::nobodyKnows);
}

TEST_CASE("place of a song: the disk does not care about capital letters, and something here is written in another way")
{
    Rig rig;
    const std::string noted = "Songs/Band/Lake.rib";
    rig.put(documents, noted, "lake");
    rig.bringOver(documents);
    std::string now;
    SUBCASE("the song")
    {
        now = "Songs/Band/LAKE.rib";
    }
    SUBCASE("the folder around it")
    {
        now = "Songs/band/Lake.rib";
    }
    rig.disk.takeAway(newer.at(noted));
    rig.disk.folders.erase(newer.at("Songs/Band"));
    rig.put(newer, now, "lake");
    rig.disk.drivesThatIgnoreCase = {drive};
    rig.disk.links[newer.at(noted)] = newer.at(now); // Such a disk answers with the names that it has.
    const SongPlace found = rig.placeOf(documents.at(noted));
    CHECK(found.is == Is::here);
    CHECK(found.file == newer.at(now));
    rig.checkFailures(documents.at(noted));
}

TEST_CASE("place of a song: a file of this home folder is where it is, unless somebody has taken it away")
{
    Rig rig;
    rig.put(newer, lake, "lake");
    CHECK(rig.placeOf(newer.at(lake)).is == Is::here);
    CHECK(rig.placeOf(newer.at(lake)).file == newer.at(lake));
    const HomeOfSongs link{drive / "Link"}; // To the home folder itself. That is no link in the place of a song.
    rig.disk.links[link.folder] = newer.folder;
    rig.disk.links[link.at(lake)] = newer.at(lake);
    CHECK(placeOfSong(rig.disk, link.folder, user, newer.at(lake)).file == newer.at(lake));
    rig.checkFailures(newer.at(lake));
    SUBCASE("deleted")
    {
        rig.disk.takeAway(newer.at(lake));
        rig.checkFailures(newer.at(lake));
    }
    SUBCASE("a link to another song here")
    {
        rig.put(newer, creek, "lake");
        rig.disk.links[newer.at(lake)] = newer.at(creek);
    }
    CHECK(rig.placeOf(newer.at(lake)).is == Is::gone);
}

TEST_CASE("place of a song: its file here was deleted, and another song was brought over into the name")
{
    Rig rig;
    rig.put(documents, lake, "lake");
    rig.bringOver(documents);
    rig.disk.takeAway(newer.at(lake));
    SUBCASE("a later state of the same one")
    {
        rig.put(documents, lake, "a later lake");
        rig.bringOver(documents);
        CHECK(rig.placeOf(newer.at(lake)).is == Is::here);
    }
    SUBCASE("one from another folder")
    {
        rig.put(older, lake, "another lake");
        rig.bringOver(older);
        CHECK(rig.placeOf(documents.at(lake)).is == Is::gone);
        CHECK(rig.placeOf(newer.at(lake)).is == Is::gone);
        CHECK(rig.placeOf(older.at(lake)).file == newer.at(lake));
    }
    REQUIRE(rig.disk.at(newer.at(lake)));
    rig.checkFailures(newer.at(lake));
}

TEST_CASE("place of a song: it stays in the old folder, and only a link in its place counts as another file")
{
    Rig rig;
    rig.put(older, lake, "lake");
    const fs::path file = older.at(lake);
    CHECK(rig.placeOf(file).is == Is::asBefore);
    rig.disk.notJudged.insert(file); // As in the folder of a cloud.
    CHECK(rig.placeOf(file).is == Is::asBefore);
    rig.disk.links[file] = older.at(creek);
    CHECK(rig.placeOf(file).is == Is::gone);
    CHECK(placeOfSong(rig.disk, {}, user, file).is == Is::gone);
}

TEST_CASE("place of a song: an extra directory separator does not make the old file a link")
{
    Rig rig;
    rig.put(older, lake, "lake");
    CHECK(rig.placeOf(older.at("Songs//Lake.rib")).is == Is::asBefore);
}

TEST_CASE("place of a song: it stays in the old folder, but a folder around it there leads to another one now")
{
    const std::string inBand = "Songs/Band/Lake.rib";
    for (const HomeOfSongs& home : {older, documents}) // Older releases have left no note in Documents.
        for (const bool isLink : {false, true}) {
            CAPTURE(isLink);
            Rig rig;
            rig.put(home, inBand, "lake");
            rig.put(home, "Songs/Other/Lake.rib", "another lake");
            const HomeOfSongs link{drive / "Link"}; // Further up, people can always have had one.
            rig.disk.links[link.at(inBand)] = home.at(inBand);
            rig.disk.links[link.folder] = home.folder;
            if (isLink) // As a link in the place of Band answers.
                rig.disk.links[home.at(inBand)] = home.at("Songs/Other/Lake.rib");
            CHECK(rig.placeOf(home.at(inBand)).is == (isLink ? Is::gone : Is::asBefore));
            rig.checkFailures(home.at(inBand));
            if (!isLink)
                CHECK(rig.placeOf(link.at(inBand)).is == Is::asBefore);
        }
}

TEST_CASE("place of a song: it stays in the old folder, and a link there differs only in capital letters")
{
    Rig rig;
    const std::string small = "Songs/lake.rib";
    rig.put(older, small, "a small lake");
    rig.disk.links[older.at(lake)] = older.at(small);
    CHECK(rig.placeOf(older.at(lake)).is == Is::asBefore); // The disk has only one name, so it is the same file.
    rig.put(older, lake, "lake");
    rig.disk.links[older.at(lake)] = older.at(small); // The folder still lists the link itself.
    CHECK(rig.placeOf(older.at(lake)).is == Is::gone);
    rig.disk.failEvery("list", "Songs", DiskResult::notAllowed);
    CHECK(rig.placeOf(older.at(lake)).is == Is::nobodyKnows);
}

TEST_CASE("a song is in the folder of another copy of the app, or not, or nobody can say")
{
    Rig rig;
    const auto isElsewhere = [&](const fs::path& file) {
        return isInOtherHome(rig.disk, {newer.folder}, documents.folder, file);
    };
    CHECK(isElsewhere(documents.at(lake)) == true);
    CHECK(isElsewhere(older.at(lake)) == true);
    CHECK(isElsewhere(older.at("Songs/1/2/3/4/5/6/7/8/Lake.rib")) == true);
    CHECK(isElsewhere(newer.at(lake)) == false);
    CHECK(isElsewhere(drive / "Desktop" / "Lake.rib") == false);
    rig.disk.failEvery("look", "about-this-folder", DiskResult::notAllowed);
    CHECK(isElsewhere(documents.at(lake)) == true);
    CHECK_FALSE(isElsewhere(older.at(lake)).has_value());
}
