#include "songfile/storage/Places.h"
#include "songfile/storage/UsedFolders.h"
#include "songfile/storage/tests/FakeDisk.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <future>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;
using test::TestApp;

namespace {

namespace fs = std::filesystem;
using Paths = std::vector<fs::path>;

// The first folder stands for a drive.
const HomeOfSongs onStick{fs::path("/") / "e" / "App"};
const HomeOfSongs onOtherLetter{fs::path("/") / "f" / "App"};
const HomeOfSongs onComputer{fs::path("/") / "c" / "App"};
const HomeOfSongs documents{fs::path("/") / "c" / "Documents" / "App", true};
const fs::path listFile = fs::path("/") / "c" / "private" / "Places" / "used-folders";

fs::path driveOf(const HomeOfSongs& home)
{
    return home.folder.root_path() / *home.folder.relative_path().begin();
}

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {onStick, onOtherLetter, onComputer, documents})
            static_cast<void>(disk.makeFolder(home.at("Songs")));
        static_cast<void>(disk.makeFolder(listFile.parent_path().parent_path()));
        disk.driveNumbers = {{driveOf(onComputer), "1"}, {driveOf(onStick), "2"}, {driveOf(onOtherLetter), "3"}};
        disk.restart();
    }

    void put(const fs::path& file, std::string contents)
    {
        static_cast<void>(disk.makeFolder(file.parent_path()));
        disk.put(file, std::move(contents));
    }
    void move(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        copy(from, to);
        std::erase_if(disk.files, [&](const auto& file) { return isIn(file.first, from.folder); });
        std::erase_if(disk.folders, [&](const fs::path& folder) { return isIn(folder, from.folder); });
    }
    void copy(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        for (const fs::path& file : disk.filesIn(from.folder))
            put(to.folder / file.lexically_relative(from.folder).generic_u8string(), *disk.at(file));
    }
    static bool isIn(const fs::path& path, const fs::path& folder)
    {
        return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
    }

    bool save(const HomeOfSongs& home, const std::string& name)
    {
        put(home.at(name), "song");
        return UsedFolders(disk, listFile).savedIn(home, home.at(name));
    }
    /// The newest first. Those that are not there are left out.
    Paths used()
    {
        Paths paths;
        const std::vector<UsedFolder> all = UsedFolders(disk, listFile).newestFirst().value();
        for (const UsedFolder& folder : all)
            if (folder.isThere)
                paths.push_back(folder.home.folder);
        return paths;
    }

    FakeDisk disk;
};

} // namespace

TEST_CASE("disk: a file that nobody can look at for a moment is not deleted")
{
    const fs::path file = onComputer.at("Songs/Bus.rib");
    Rig rig;
    rig.put(file, "bus");
    CHECK(!isFileDeleted(rig.disk, file));
    CHECK(isFileDeleted(rig.disk, onComputer.at("Songs/Tram.rib")));
    CHECK(isFileDeleted(rig.disk, onComputer.at("Sounds/Bass.bit"))); // Its folder is not there either.
    rig.disk.restart();
    rig.disk.failOnly(1, DiskResult::unreachable);
    CHECK(!isFileDeleted(rig.disk, file));
}

TEST_CASE("used folders: the one where something was saved last comes first")
{
    Rig rig;
    CHECK(rig.used().empty());
    CHECK(rig.save(documents, "Songs/Bus.rib"));
    CHECK(rig.save(onComputer, "Sounds/Horn.bit"));
    CHECK(rig.used() == Paths{onComputer.folder, documents.folder});
    const std::string list = *rig.disk.at(listFile);
    CHECK(rig.save(onComputer, "Songs/Bus.rib"));
    CHECK(*rig.disk.at(listFile) == list); // It does not grow with every save.
    CHECK(rig.save(documents, "Songs/Bus.rib"));
    CHECK(rig.used() == Paths{documents.folder, onComputer.folder});
    const auto folders = UsedFolders(rig.disk, listFile).newestFirst().value();
    CHECK(folders.at(0).home.isOnlyOurs);
    CHECK(!folders.at(1).home.isOnlyOurs);

    // A file outside says nothing about the home folder.
    CHECK(UsedFolders(rig.disk, listFile).savedIn(onComputer, fs::path("/") / "e" / "Music" / "Bus.rib"));
    CHECK(rig.used() == Paths{documents.folder, onComputer.folder});
}

TEST_CASE("used folders: the note of a home folder says in which other folders songs were saved")
{
    Rig rig;
    CHECK(rig.save(onComputer, "Songs/Bus.rib"));
    CHECK(rig.save(onComputer, "Songs/Band/Tour.rib"));
    CHECK(rig.save(onComputer, "Band/2024/Tour.rib"));
    CHECK(rig.save(onComputer, "Band/2024/Encore.rib"));
    CHECK(rig.save(onComputer, "Beside the app.rib"));
    FolderNote note;
    REQUIRE(readFolderNote(rig.disk, onComputer.folder, note) == DiskResult::done);
    CHECK(note.otherFolders == std::set<std::string>{"", "Band/2024"});
    CHECK(!note.mark.empty());
    const std::string text = *rig.disk.at(noteIn(onComputer.folder));
    CHECK(rig.save(onComputer, "Band/2024/Tour.rib"));
    CHECK(*rig.disk.at(noteIn(onComputer.folder)) == text);
}

TEST_CASE("used folders: another stick with the same letter is not the one that was used")
{
    Rig rig;
    REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    REQUIRE(rig.used() == Paths{onStick.folder, onComputer.folder});

    SUBCASE("it has nothing from our app")
    {
        rig.disk.files.erase(noteIn(onStick.folder));
        CHECK(rig.used() == Paths{onComputer.folder});
    }
    SUBCASE("it has another copy of the app with songs")
    {
        rig.disk.files.erase(noteIn(onStick.folder));
        REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
        CHECK(rig.used() == Paths{onComputer.folder});
        CHECK(rig.save(onStick, "Songs/Bus.rib"));
        CHECK(rig.used() == Paths{onStick.folder, onComputer.folder});
    }
    SUBCASE("songs were saved on both, and the first one is there again")
    {
        const std::string first = *rig.disk.at(noteIn(onStick.folder));
        rig.disk.files.erase(noteIn(onStick.folder));
        REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
        const std::string second = *rig.disk.at(noteIn(onStick.folder));
        rig.disk.put(noteIn(onStick.folder), first);
        CHECK(rig.used() == Paths{onStick.folder, onComputer.folder});
        const auto folders = UsedFolders(rig.disk, listFile).newestFirst().value();
        REQUIRE(folders.size() == 3);
        CHECK(!folders[0].isThere); // The second stick.
        CHECK(folders[1].isThere);
        rig.disk.put(noteIn(onStick.folder), second);
        CHECK(UsedFolders(rig.disk, listFile).newestFirst().value()[0].isThere);
    }
    SUBCASE("no stick is there")
    {
        rig.disk.removedDrives = {fs::path("/") / "e"};
        CHECK(rig.used() == Paths{onComputer.folder});
        const auto folders = UsedFolders(rig.disk, listFile).newestFirst().value();
        REQUIRE(folders.size() == 2);
        CHECK(folders[0].home.folder == onStick.folder);
        CHECK(!folders[0].isThere);
    }
    SUBCASE("the stick has another letter now, and is used there")
    {
        rig.move(onStick, onOtherLetter);
        CHECK(rig.used() == Paths{onComputer.folder});
        CHECK(rig.save(onOtherLetter, "Songs/Bus.rib"));
        CHECK(rig.used() == Paths{onOtherLetter.folder, onComputer.folder});
        CHECK(UsedFolders(rig.disk, listFile).newestFirst().value().size() == 2);
    }
    SUBCASE("somebody has copied the whole folder, and goes on in both")
    {
        rig.copy(onStick, onOtherLetter);
        CHECK(rig.save(onOtherLetter, "Songs/Bus.rib"));
        CHECK(rig.used() == Paths{onOtherLetter.folder, onStick.folder, onComputer.folder});
    }
}

TEST_CASE("used folders: a copy of a home folder is another one from its first start on")
{
    Rig rig;
    REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    const std::string mark = markOf(rig.disk, onComputer.folder);
    rig.copy(onComputer, onOtherLetter);
    UsedFolders folders(rig.disk, listFile);

    SUBCASE("both are there")
    {
        CHECK(folders.isHere(onOtherLetter));
        const std::string own = markOf(rig.disk, onOtherLetter.folder);
        CHECK(!own.empty());
        CHECK(own != mark);
        CHECK(markOf(rig.disk, onComputer.folder) == mark);
        CHECK(giveMark(rig.disk, onOtherLetter.folder) == own); // And it stays.
        CHECK(folders.isHere(onOtherLetter));
        CHECK(folders.isHere(onComputer));
        CHECK(markOf(rig.disk, onOtherLetter.folder) == own);
        CHECK(markOf(rig.disk, onComputer.folder) == mark);
        CHECK(rig.used() == Paths{onOtherLetter.folder, onStick.folder, onComputer.folder}); // It has songs.
    }
    SUBCASE("there is a copy of the copy")
    {
        CHECK(folders.isHere(onOtherLetter));
        const std::string own = markOf(rig.disk, onOtherLetter.folder);
        rig.copy(onOtherLetter, documents);
        CHECK(folders.isHere(documents)); // Nobody has saved anything in the first copy.
        CHECK(!markOf(rig.disk, documents.folder).empty());
        CHECK(markOf(rig.disk, documents.folder) != own);
        CHECK(markOf(rig.disk, documents.folder) != mark);
        CHECK(markOf(rig.disk, onOtherLetter.folder) == own);
    }
    SUBCASE("the first one is gone, so it was only moved")
    {
        std::erase_if(rig.disk.files, [](const auto& file) { return Rig::isIn(file.first, onComputer.folder); });
        CHECK(folders.isHere(onOtherLetter));
        CHECK(markOf(rig.disk, onOtherLetter.folder) == mark);
        CHECK(rig.used() == Paths{onStick.folder, onOtherLetter.folder});
    }
    SUBCASE("nobody can say whether both paths lead to the same folder")
    {
        rig.disk.failComparisons();
        CHECK(folders.isHere(onOtherLetter));
        CHECK(markOf(rig.disk, onOtherLetter.folder) != mark);
    }
    SUBCASE("nobody can read the note of the first one")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            rig.disk.repair();
            if (kind == "read" && path == noteIn(onComputer.folder))
                rig.disk.failEvery("read", "about", DiskResult::inUse);
        };
        CHECK(folders.isHere(onOtherLetter));
        rig.disk.beforeCall = {};
        rig.disk.repair();
        CHECK(markOf(rig.disk, onOtherLetter.folder) != mark);
    }
    SUBCASE("it cannot be noted, and for a moment it cannot be read either")
    {
        for (int failingReads = 0; failingReads < 6; ++failingReads) {
            CAPTURE(failingReads);
            int readsLeft = failingReads;
            bool wasTried = false;
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (path != noteIn(onOtherLetter.folder))
                    return;
                wasTried = wasTried || kind == "append";
                rig.disk.repair();
                rig.disk.failEvery("append", "about", DiskResult::full);
                if (kind == "read" && wasTried && readsLeft-- > 0)
                    rig.disk.failEvery("read", "about", DiskResult::inUse);
            };
            CHECK(!folders.isHere(onOtherLetter));
            CHECK(wasTried);
            rig.disk.beforeCall = {};
            rig.disk.repair();
            CHECK(markOf(rig.disk, onOtherLetter.folder) == mark);
        }
        CHECK(folders.isHere(onOtherLetter));
        CHECK(markOf(rig.disk, onOtherLetter.folder) != mark);
    }
    SUBCASE("it cannot be noted")
    {
        rig.disk.failEvery("append", "about", DiskResult::full);
        CHECK(!folders.isHere(onOtherLetter));
        CHECK(markOf(rig.disk, onOtherLetter.folder) == mark);
        rig.disk.repair();
        CHECK(folders.isHere(onOtherLetter));
        CHECK(markOf(rig.disk, onOtherLetter.folder) != mark);
    }
}

TEST_CASE("used folders: a home folder on another drive is another one, also while the first drive is out")
{
    const fs::path stick = driveOf(onStick);
    const fs::path otherLetter = driveOf(onOtherLetter);
    Rig rig;
    rig.disk.driveNumbers = {{stick, "4711"}, {otherLetter, "815"}, {driveOf(onComputer), "1"}};
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    const std::string mark = markOf(rig.disk, onStick.folder);
    UsedFolders folders(rig.disk, listFile);
    HomeOfSongs home = onComputer;
    bool isAnother = true;
    SUBCASE("the stick is out")
    {
        rig.copy(onStick, onComputer);
        rig.disk.removedDrives.insert(stick);
    }
    SUBCASE("another stick has its letter")
    {
        rig.copy(onStick, onComputer);
        std::erase_if(rig.disk.files, [](const auto& file) { return Rig::isIn(file.first, onStick.folder); });
        rig.disk.driveNumbers[stick] = "815";
    }
    SUBCASE("another stick has its letter and a copy of the folder")
    {
        rig.disk.driveNumbers[stick] = "815";
        home = onStick;
    }
    SUBCASE("it is the same stick with another letter")
    {
        rig.copy(onStick, onOtherLetter);
        rig.disk.removedDrives.insert(stick);
        rig.disk.driveNumbers[otherLetter] = "4711";
        home = onOtherLetter;
        isAnother = false;
    }
    SUBCASE("it was moved, because it is gone from the stick")
    {
        rig.copy(onStick, onComputer);
        std::erase_if(rig.disk.files, [](const auto& file) { return Rig::isIn(file.first, onStick.folder); });
        std::erase_if(rig.disk.folders, [](const fs::path& folder) { return Rig::isIn(folder, onStick.folder); });
        isAnother = false;
    }
    SUBCASE("nobody knows the number of its drive")
    {
        rig.copy(onStick, onComputer);
        rig.disk.removedDrives.insert(stick);
        rig.disk.driveNumbers.erase(driveOf(onComputer));
    }
    FakeDisk withoutLook = rig.disk; // Somebody saves before the app has looked where it is.
    withoutLook.put(home.at("Songs/Tram.rib"), "song");
    CHECK(UsedFolders(withoutLook, listFile).savedIn(home, home.at("Songs/Tram.rib")));
    CHECK((markOf(withoutLook, home.folder) != mark) == isAnother);

    CHECK(folders.isHere(home));
    const std::string own = markOf(rig.disk, home.folder);
    CHECK((own != mark) == isAnother);
    CHECK(rig.save(home, "Songs/Tram.rib"));
    CHECK(folders.isHere(home));
    CHECK(markOf(rig.disk, home.folder) == own); // And it stays.
}

TEST_CASE("used folders: nobody can say the number of the drive at one start, and the folder keeps its mark")
{
    Rig rig;
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    const std::string mark = markOf(rig.disk, onStick.folder);
    const auto numbers = std::exchange(rig.disk.driveNumbers, {});
    CHECK(UsedFolders(rig.disk, listFile).isHere(onStick));
    CHECK(markOf(rig.disk, onStick.folder) == mark);
    rig.disk.driveNumbers = numbers;
    CHECK(UsedFolders(rig.disk, listFile).isHere(onStick));
    CHECK(markOf(rig.disk, onStick.folder) == mark);
}

TEST_CASE("used folders: a folder was always on this drive only if every use of it had the number of the drive")
{
    Rig rig;
    const auto isAlways = [&] {
        return UsedFolders(rig.disk, listFile).isAlwaysOnThisDrive(onStick, markOf(rig.disk, onStick.folder));
    };
    REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
    CHECK(!isAlways()); // Nobody has used it yet.
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    CHECK(isAlways());
    const auto numbers = std::exchange(rig.disk.driveNumbers, {});
    CHECK(!isAlways());
    rig.disk.driveNumbers[driveOf(onStick)] = "another one";
    CHECK(!isAlways());
    rig.disk.driveNumbers = numbers;
    CHECK(isAlways());
}

TEST_CASE("used folders: two folders on a stick have one mark in the list already, and the stick gets another letter")
{
    const fs::path stick = driveOf(onStick);
    const fs::path letterNow = driveOf(onOtherLetter);
    const HomeOfSongs second{letterNow / "Second"};
    Rig rig;
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    const std::string mark = markOf(rig.disk, onStick.folder);
    // As a release has done it that did not look for the first folder under the new letter.
    const std::string first = *rig.disk.at(listFile);
    rig.move(onStick, {stick / "Second"});
    REQUIRE(UsedFolders(rig.disk, listFile).isHere({stick / "Second"}));
    const std::string both = *rig.disk.at(listFile);
    REQUIRE(both.starts_with(first));
    REQUIRE(both != first);
    rig.copy({stick / "Second"}, onStick);

    rig.move({stick}, {letterNow});
    rig.disk.driveNumbers[letterNow] = rig.disk.driveNumbers.at(stick);
    rig.disk.driveNumbers.erase(stick);
    rig.disk.removedDrives.insert(stick);
    CHECK(UsedFolders(rig.disk, listFile).isHere(second));
    CHECK(markOf(rig.disk, second.folder) != mark);
    CHECK(markOf(rig.disk, letterNow / onStick.folder.lexically_relative(stick)) == mark);
}

TEST_CASE("used folders: a copy on the same stick is another one, also when the stick has another letter by then")
{
    const fs::path stick = driveOf(onStick);
    const fs::path letterNow = driveOf(onOtherLetter);
    const HomeOfSongs secondThen{stick / "Second"};
    const HomeOfSongs second{letterNow / "Second"};
    const HomeOfSongs firstNow{letterNow / onStick.folder.lexically_relative(stick)};
    for (const bool isNumberKnown : {true, false})
        for (const bool isAnotherInPlace : {true, false})
            for (const bool isMoved : {true, false}) {
                CAPTURE(isNumberKnown);
                CAPTURE(isAnotherInPlace);
                CAPTURE(isMoved);
                Rig rig;
                if (!isNumberKnown)
                    rig.disk.driveNumbers.erase(stick);
                REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
                REQUIRE(rig.save(onComputer, "Songs/Tram.rib"));
                const std::string mark = markOf(rig.disk, onStick.folder);
                isMoved ? rig.move(onStick, secondThen) : rig.copy(onStick, secondThen);
                rig.move({stick}, {letterNow});
                rig.disk.driveNumbers.erase(letterNow);
                if (isNumberKnown)
                    rig.disk.driveNumbers[letterNow] = "2";
                rig.disk.driveNumbers.erase(stick);
                if (isAnotherInPlace) {
                    static_cast<void>(rig.disk.makeFolder(stick));
                    if (isNumberKnown)
                        rig.disk.driveNumbers[stick] = "4";
                } else {
                    rig.disk.removedDrives.insert(stick);
                }
                UsedFolders folders(rig.disk, listFile);
                CHECK(folders.isHere(second));
                const bool isCertainlyTheSame = isMoved && isNumberKnown;
                CHECK((markOf(rig.disk, second.folder) == mark) == isCertainlyTheSame);
                if (isCertainlyTheSame)
                    CHECK(rig.used() == Paths{onComputer.folder, second.folder}); // Its turn stays.
                if (isMoved)
                    continue;
                CHECK(folders.isHere(firstNow)); // The first one keeps its mark when it is certain.
                CHECK((markOf(rig.disk, firstNow.folder) == mark) == isNumberKnown);
                CHECK(markOf(rig.disk, firstNow.folder) != markOf(rig.disk, second.folder));
            }
}

TEST_CASE("used folders: only the last place of a home folder says whether it has moved again or was copied")
{
    for (const bool isKnown : {true, false}) { // The numbers of the drives.
        CAPTURE(isKnown);
        const fs::path stick = onStick.folder.parent_path();
        Rig rig;
        if (isKnown)
            rig.disk.driveNumbers = {{stick, "2"}, {onComputer.folder.parent_path(), "1"}};
        const auto start = [&](const HomeOfSongs& home) {
            CHECK(UsedFolders(rig.disk, listFile).isHere(home));
            return markOf(rig.disk, home.folder);
        };
        REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
        const std::string mark = markOf(rig.disk, onComputer.folder);
        rig.move(onComputer, onStick);
        REQUIRE(start(onStick) == mark);
        const HomeOfSongs again{onComputer.folder.parent_path() / "Music" / "App"};

        FakeDisk before = rig.disk;
        // It goes back to where it was before, and nobody can look on the stick.
        rig.copy(onStick, onComputer);
        rig.disk.removedDrives.insert(stick);
        const std::string own = start(onComputer);
        CHECK(own != mark);
        rig.disk.removedDrives.clear();
        CHECK(start(onStick) == mark);
        CHECK(start(onComputer) == own);

        // It is only on the computer again, moves once more there, and the stick is out.
        rig.disk = std::move(before);
        rig.move(onStick, onComputer);
        CHECK(start(onComputer) == mark);
        rig.disk.removedDrives.insert(stick);
        CHECK(start(onComputer) == mark);
        rig.move(onComputer, again);
        CHECK(start(again) == mark);
        CHECK(rig.used() == Paths{again.folder});
    }
}

TEST_CASE("used folders: to start the app in a folder does not make it the one that was used last")
{
    Rig rig;
    REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
    REQUIRE(rig.save(onStick, "Songs/Bus.rib"));
    UsedFolders folders(rig.disk, listFile);
    const std::string list = *rig.disk.at(listFile);

    SUBCASE("it is where it was")
    {
        CHECK(folders.isHere(onComputer));
        CHECK(*rig.disk.at(listFile) == list);
    }
    SUBCASE("nothing was ever saved in it")
    {
        CHECK(folders.isHere(documents)); // Without a mark.
        REQUIRE(!giveMark(rig.disk, documents.folder).empty());
        CHECK(folders.isHere(documents));
        CHECK(*rig.disk.at(listFile) == list);
    }
    SUBCASE("somebody has moved it")
    {
        rig.move(onComputer, onOtherLetter);
        CHECK(rig.used() == Paths{onStick.folder});
        CHECK(folders.isHere(onOtherLetter));
        CHECK(rig.used() == Paths{onStick.folder, onOtherLetter.folder});
        CHECK(folders.newestFirst().value().size() == 2); // The old place does not count any more.
        const std::string longer = *rig.disk.at(listFile);
        CHECK(folders.isHere(onOtherLetter));
        CHECK(*rig.disk.at(listFile) == longer);

        rig.move(onOtherLetter, onComputer); // And back again.
        CHECK(folders.isHere(onComputer));
        CHECK(rig.used() == Paths{onStick.folder, onComputer.folder});
        CHECK(folders.newestFirst().value().size() == 2);
        CHECK(rig.save(onComputer, "Songs/Tram.rib"));
        CHECK(rig.used() == Paths{onComputer.folder, onStick.folder});
    }
    SUBCASE("songs are brought into it, or somebody says No there")
    {
        CHECK(folders.isInUse(onComputer));
        CHECK(rig.used() == Paths{onComputer.folder, onStick.folder});
        CHECK(folders.isInUse(onOtherLetter)); // This one had no mark.
        CHECK(rig.used() == Paths{onOtherLetter.folder, onComputer.folder, onStick.folder});
        CHECK(!folders.hasNo());
        CHECK(folders.saidNo(onOtherLetter));
        CHECK(folders.hasNo());
        CHECK(rig.save(onStick, "Songs/Tram.rib"));
        CHECK(folders.hasNo()); // For ever.
    }
    SUBCASE("the list cannot be read or written just now")
    {
        rig.move(onComputer, onOtherLetter);
        for (const char* kind : {"read", "append"}) {
            CAPTURE(kind);
            rig.disk.failEvery(kind, "used", DiskResult::inUse);
            CHECK(!folders.isHere(onOtherLetter));
            CHECK(!folders.isInUse(onOtherLetter));
            CHECK(!folders.saidNo(onOtherLetter));
            CHECK(folders.hasNo() == (kind == std::string("read"))); // Nobody can tell.
            rig.disk.repair();
        }
        CHECK(!folders.hasNo());
        CHECK(rig.used() == Paths{onStick.folder});
    }
}

TEST_CASE("used folders: each has the number of its drive from when it was used")
{
    Rig rig;
    const fs::path drive = fs::path("/") / "c";
    rig.disk.driveNumbers[drive] = "4711";
    CHECK(rig.save(onComputer, "Songs/Bus.rib"));
    rig.disk.driveNumbers.clear();
    CHECK(rig.save(documents, "Songs/Bus.rib"));
    rig.disk.driveNumbers[drive] = "815"; // Another one is in its place.
    const auto folders = UsedFolders(rig.disk, listFile).newestFirst().value();
    REQUIRE(folders.size() == 2);
    CHECK(folders.at(0).drive.empty());
    CHECK(folders.at(1).drive == "4711");
}

TEST_CASE("used folders: a folder with songs gets its turn from the first start in it")
{
    Rig rig;
    REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
    UsedFolders folders(rig.disk, listFile);
    const auto wereOnlyStarted = [&] {
        Paths paths;
        const std::vector<UsedFolder> all = folders.newestFirst().value();
        for (const UsedFolder& each : all)
            if (each.wasOnlyStarted)
                paths.push_back(each.home.folder);
        return paths;
    };
    SUBCASE("somebody has copied songs into it by hand")
    {
        rig.put(onStick.at("Songs/Bus.rib"), "song");
        CHECK(folders.isHere(onStick));
        CHECK(rig.used() == Paths{onStick.folder, onComputer.folder});
        CHECK(wereOnlyStarted() == Paths{onStick.folder});

        CHECK(rig.save(onComputer, "Songs/Tram.rib"));
        CHECK(folders.isHere(onStick)); // Later starts do not count.
        CHECK(rig.used() == Paths{onComputer.folder, onStick.folder});
        rig.move(onStick, onOtherLetter);
        CHECK(folders.isHere(onOtherLetter));
        CHECK(rig.used() == Paths{onComputer.folder, onOtherLetter.folder});
        CHECK(wereOnlyStarted() == Paths{onOtherLetter.folder});
        CHECK(rig.save(onOtherLetter, "Songs/Tram.rib"));
        CHECK(rig.used() == Paths{onOtherLetter.folder, onComputer.folder});
        CHECK(wereOnlyStarted().empty());
    }
    SUBCASE("there are only sounds in it")
    {
        rig.put(onStick.at("Sounds/Bass.bit"), "sound");
        CHECK(folders.isHere(onStick));
        CHECK(wereOnlyStarted() == Paths{onStick.folder});
    }
    SUBCASE("there is nothing in it")
    {
        rig.put(onStick.at("Songs/desktop.ini"), "made by the system");
        CHECK(folders.isHere(onStick));
        CHECK(rig.used() == Paths{onComputer.folder});
        CHECK(!rig.disk.has(noteIn(onStick.folder)));
    }
    SUBCASE("it is the one in Documents, where every copy of the app looks anyway")
    {
        rig.put(documents.at("Songs/Bus.rib"), "song");
        CHECK(folders.isHere(documents));
        CHECK(rig.used() == Paths{onComputer.folder});
    }
    SUBCASE("it cannot be noted just now")
    {
        rig.put(onStick.at("Songs/Bus.rib"), "song");
        rig.disk.failEvery("append", "used", DiskResult::full);
        CHECK(!folders.isHere(onStick));
        rig.disk.repair();
        CHECK(folders.isHere(onStick));
        CHECK(wereOnlyStarted() == Paths{onStick.folder});
    }
}

TEST_CASE("used folders: a stop or a failure at any step loses no other folder, and the next save notes it")
{
    for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
        for (int step = 1;; ++step) {
            CAPTURE(step);
            Rig rig;
            REQUIRE(rig.save(documents, "Songs/Bus.rib"));
            rig.disk.restart();
            rig.disk.stopAt(step, moment);
            bool wasStopped = false;
            try {
                static_cast<void>(rig.save(onComputer, "Band/Bus.rib"));
            } catch (const Stopped&) {
                wasStopped = true;
            }
            rig.disk.restart();
            const Paths used = rig.used();
            CHECK(std::ranges::count(used, documents.folder) == 1);
            CHECK(rig.save(onComputer, "Band/Bus.rib"));
            CHECK(rig.used() == Paths{onComputer.folder, documents.folder});
            FolderNote note;
            REQUIRE(readFolderNote(rig.disk, onComputer.folder, note) == DiskResult::done);
            CHECK(note.otherFolders == std::set<std::string>{"Band"});
            if (!wasStopped)
                break;
        }
    }
    int steps = 0;
    for (bool hasFailed = true; hasFailed; ++steps) {
        const int step = steps + 1;
        CAPTURE(step);
        Rig rig;
        REQUIRE(rig.save(documents, "Songs/Bus.rib"));
        rig.disk.restart();
        rig.disk.failFrom(step, DiskResult::full);
        static_cast<void>(rig.save(onComputer, "Songs/Bus.rib"));
        hasFailed = rig.disk.calls() >= step;
        rig.disk.repair();
        CHECK(rig.save(onComputer, "Songs/Bus.rib"));
        CHECK(rig.used() == Paths{onComputer.folder, documents.folder});
    }
    CHECK(steps > 10);
}

TEST_CASE("used folders: a list that cannot be read is not taken for a new one")
{
    Rig rig;
    REQUIRE(rig.save(documents, "Songs/Bus.rib"));
    REQUIRE(rig.save(onComputer, "Songs/Bus.rib"));
    const std::string list = *rig.disk.at(listFile);
    rig.disk.failEvery("read", "used-folders", DiskResult::inUse);
    CHECK(!rig.save(onComputer, "Songs/Tram.rib"));
    CHECK(rig.disk.at(listFile) == list);
    rig.disk.repair();
    CHECK(rig.save(documents, "Songs/Tram.rib"));
    CHECK(rig.used() == Paths{documents.folder, onComputer.folder});
}

TEST_CASE("used folders: two copies of the app save their first song at the same moment")
{
    bool wereTwo = true;
    for (int step = 1; wereTwo; ++step) {
        CAPTURE(step);
        Rig rig;
        rig.put(onStick.at("Songs/Bus.rib"), "song");
        rig.put(onComputer.at("Songs/Bus.rib"), "song");
        int calls = 0;
        wereTwo = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            CHECK(UsedFolders(rig.disk, listFile).savedIn(onComputer, onComputer.at("Songs/Bus.rib")));
        };
        CHECK(UsedFolders(rig.disk, listFile).savedIn(onStick, onStick.at("Songs/Bus.rib")));
        rig.disk.beforeCall = {};
        const Paths used = rig.used();
        CHECK(std::ranges::count(used, onStick.folder) == 1);
        CHECK(std::ranges::count(used, onComputer.folder) == (wereTwo ? 1 : 0));
    }
}

TEST_CASE("used folders: two copies of the app in the same folder save their first song at the same moment")
{
    bool wereTwo = true;
    for (int step = 1; wereTwo; ++step) {
        CAPTURE(step);
        Rig rig;
        rig.put(onStick.at("Band/Bus.rib"), "song");
        rig.put(onStick.at("Films/Car.rib"), "song");
        int calls = 0;
        wereTwo = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            CHECK(UsedFolders(rig.disk, listFile).savedIn(onStick, onStick.at("Band/Bus.rib")));
        };
        CHECK(UsedFolders(rig.disk, listFile).savedIn(onStick, onStick.at("Films/Car.rib")));
        rig.disk.beforeCall = {};
        CHECK(rig.used() == Paths{onStick.folder});
        FolderNote note;
        REQUIRE(readFolderNote(rig.disk, onStick.folder, note) == DiskResult::done);
        CHECK(note.otherFolders.contains("Films"));
        CHECK(note.otherFolders.contains("Band") == wereTwo);
    }
}

TEST_CASE("places: a file in a home folder is found again when the folder has been moved")
{
    Rig rig;
    const fs::path song = onStick.at("Songs/Band/Bus.rib");
    rig.put(song, "bus");
    const auto place = Places(rig.disk, onStick.folder).placeOf(song);
    REQUIRE(place);
    CHECK(place->name == "Songs/Band/Bus.rib");
    CHECK(Places(rig.disk, onStick.folder).placeOf(song) == place);
    CHECK(Places(rig.disk, onStick.folder).find(song, *place) == song);

    SUBCASE("it has not been moved, but another copy of the app looks for it")
    {
        CHECK(Places(rig.disk, onComputer.folder).find(song, *place) == song);
    }
    SUBCASE("the stick has another letter")
    {
        rig.move(onStick, onOtherLetter);
        CHECK(Places(rig.disk, onOtherLetter.folder).find(song, *place) == onOtherLetter.at("Songs/Band/Bus.rib"));
    }
    SUBCASE("another stick has the old letter now")
    {
        rig.move(onStick, onOtherLetter);
        rig.put(song, "a bus of somebody else");
        CHECK(Places(rig.disk, onOtherLetter.folder).find(song, *place) == onOtherLetter.at("Songs/Band/Bus.rib"));
        CHECK(!Places(rig.disk, onComputer.folder).find(song, *place));
        CHECK(!Places(rig.disk, onStick.folder).find(song, *place));
    }
    SUBCASE("no stick is there")
    {
        rig.disk.removedDrives = {fs::path("/") / "e"};
        CHECK(Places(rig.disk, onComputer.folder).find(song, *place) == song);
    }
    SUBCASE("somebody has copied the whole folder")
    {
        rig.copy(onStick, onOtherLetter);
        CHECK(Places(rig.disk, onOtherLetter.folder).find(song, *place) == song);
    }
}

namespace {

/// The app on the stick, and a song there. An app that goes without asking leaves its recovery copy, as after a crash.
struct UnsavedOnStick : Rig {
    UnsavedOnStick()
    {
        static_cast<void>(disk.makeFolder(song.parent_path()));
        TestApp app(disk, onStick.folder);
        app.open("Bus 1");
        REQUIRE(app.save(song).saved);
    }

    void changeAndStop(const SongOrigin* origin = nullptr)
    {
        TestApp app(disk, onStick.folder);
        if (origin == nullptr)
            app.openFile(song);
        else
            app.open("Bus 1", *origin);
        app.change("Bus 2");
        app.wait(60);
    }
    LeftCopy leftFor(const HomeOfSongs& home)
    {
        TestApp next(disk, home.folder);
        const auto left = next.leftCopies();
        REQUIRE(left.size() == 1);
        CHECK(test::songIn(disk, left[0].copy) == "Bus 2");
        return left[0];
    }

    const fs::path song = onStick.at("Songs/Band/Bus.rib");
    const fs::path songOnOtherLetter = onOtherLetter.at("Songs/Band/Bus.rib");
};

} // namespace

TEST_CASE("places: a recovery copy knows its song when the stick has another letter")
{
    UnsavedOnStick rig;
    SUBCASE("the song was opened from its file")
    {
        rig.changeAndStop();
    }
    SUBCASE("the song got its file by a save after it was opened")
    {
        TestApp app(rig.disk, onStick.folder);
        app.open("New song");
        const auto agreed = app.agree(rig.song);
        REQUIRE(app.save(rig.song, agreed).saved);
        app.change("Bus 2");
        app.wait(60);
    }
    CHECK(rig.leftFor(onStick).original == rig.song);

    rig.move(onStick, onOtherLetter);
    CHECK(rig.leftFor(onOtherLetter).original == rig.songOnOtherLetter);

    // An ordinary Save goes into the song on the stick.
    TestApp next(rig.disk, onOtherLetter.folder);
    const auto left = next.leftCopies();
    REQUIRE(left.size() == 1);
    next.recover(left[0]);
    CHECK(next.save(rig.songOnOtherLetter, next.agree(rig.songOnOtherLetter)).saved);
    CHECK(test::songIn(rig.disk, rig.songOnOtherLetter) == "Bus 2");
    CHECK(!rig.disk.has(rig.song));
}

TEST_CASE("places: a recovery copy does not go into a song on another stick with the same letter")
{
    UnsavedOnStick rig;
    rig.changeAndStop();
    rig.move(onStick, onOtherLetter);
    rig.put(rig.song, "a song of somebody else");
    CHECK(rig.leftFor(onComputer).original.empty());
    CHECK(rig.leftFor(onStick).original.empty());
    CHECK(rig.leftFor(onOtherLetter).original == rig.songOnOtherLetter);
    CHECK(rig.disk.at(rig.song) == "a song of somebody else");
}

TEST_CASE("places: a recovery copy still knows the file that must stay as it is")
{
    UnsavedOnStick rig;
    const SongOrigin origin{.file = rig.song, .keepOriginal = true, .protectedFile = rig.song};
    rig.changeAndStop(&origin);
    rig.move(onStick, onOtherLetter);
    const LeftCopy left = rig.leftFor(onOtherLetter);
    CHECK(left.keepOriginal);
    CHECK(left.protectedFile == rig.songOnOtherLetter);
}

TEST_CASE("places: a drive that refuses the mark is asked only now and then, and copies are written all the same")
{
    UnsavedOnStick rig;
    rig.disk.takeAway(noteIn(onStick.folder));
    rig.disk.failEvery("make file", "about-this-folder", DiskResult::notAllowed);
    Places places(rig.disk, onStick.folder);
    CHECK(!places.placeOf(rig.song));
    const int calls = rig.disk.calls();
    for (int copy = 2; copy <= 10; ++copy)
        CHECK(!places.placeOf(rig.song));
    CHECK(rig.disk.calls() == calls);
    CHECK(!places.placeOf(rig.song));
    CHECK(rig.disk.calls() > calls);

    rig.changeAndStop();
    CHECK(!rig.disk.has(noteIn(onStick.folder)));
    CHECK(rig.leftFor(onStick).original == rig.song);

    rig.disk.repair(); // Another program had the note open.
    bool isKnown = false;
    for (int copy = 1; copy <= 10; ++copy)
        isKnown = places.placeOf(rig.song).has_value();
    CHECK(isKnown);
}

TEST_CASE("places: a slow drive holds up only who has to ask it")
{
    Rig rig;
    Places places(rig.disk, onStick.folder);
    std::future<std::optional<PlaceInHome>> other;
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
        if (other.valid())
            return;
        other = std::async(std::launch::async, [&] { return places.placeOf(onStick.at("Songs/Tram.rib")); });
        CHECK(other.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
    };
    CHECK(places.placeOf(onStick.at("Songs/Bus.rib")));
    CHECK(other.valid());
}

TEST_CASE("places: files outside the home folder have none, and without a home folder nothing is written")
{
    Rig rig;
    CHECK(!Places(rig.disk, onComputer.folder).placeOf(onStick.at("Songs/Bus.rib")));
    CHECK(!Places(rig.disk, onComputer.folder).placeOf({}));
    CHECK(!Places(rig.disk, {}).placeOf(onStick.at("Songs/Bus.rib")));
    CHECK(rig.disk.files.empty());
}

TEST_CASE("places: a file is inside a folder, whatever path leads there, and nobody guesses")
{
    Rig rig;
    const std::string lake = "Songs/Band/Lake.rib";
    for (const HomeOfSongs& home : {onComputer, onStick, onOtherLetter})
        rig.put(home.at(lake), "lake");
    rig.disk.links[onOtherLetter.folder] = onComputer.folder; // A mapped drive.
    const auto isIn = [&](const fs::path& folder, const fs::path& file) { return isFileInFolder(rig.disk, folder, file); };
    CHECK(isIn(onComputer.folder, onComputer.at(lake)) == true);
    CHECK(isIn(onComputer.folder, onComputer.at("Songs/Not there.rib")) == true);
    CHECK(isIn(onComputer.folder, onOtherLetter.at(lake)) == true);
    CHECK(isIn(onComputer.folder, onStick.at(lake)) == false);
    CHECK(isIn({}, onStick.at(lake)) == false);
    CHECK(isIn(onComputer.at("Not there"), onStick.at(lake)) == false);
    rig.disk.failComparisons();
    CHECK(isIn(onComputer.folder, onComputer.at(lake)) == true);
    CHECK_FALSE(isIn(onComputer.folder, onStick.at(lake)).has_value());
}
