#include "songfile/storage/GivenUp.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;

namespace {

namespace fs = std::filesystem;
using Moment = FakeDisk::Moment;
using Names = std::vector<std::string>;

// The first folder stands for a drive.
const fs::path computer = fs::path("/") / "c";
const HomeOfSongs older{computer / "user" / "Downloads" / "App 1"};
const HomeOfSongs newer{computer / "user" / "Downloads" / "App 2"};
const HomeOfSongs moved{computer / "user" / "Music" / "App"};
const HomeOfSongs onStick{fs::path("/") / "e" / "App"};
const UserFolders user{computer / "user", computer / "user" / "Documents", computer / "private" / "Places"};
const fs::path spare = computer / "private" / "Spare";

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {older, newer, onStick})
            makeFolder(home.at("Songs"));
        makeFolder(user.places.parent_path());
        disk.driveNumbers[computer] = "computer";
        disk.restart();
    }

    void makeFolder(const fs::path& folder)
    {
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        disk.folders.insert(folder.root_path());
    }

    SpareCopies app(const HomeOfSongs& home)
    {
        SpareCopies copies(disk, spare, home, user, limit);
        copies.today = [this] { return today; };
        copies.isOnRemovableDrive = isOnRemovableDrive;
        copies.removesByItself = removesByItself;
        if (isWhole)
            copies.isWhole = isWhole;
        return copies;
    }

    void put(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        makeFolder(home.at(name).parent_path());
        disk.put(home.at(name), contents);
    }
    bool save(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        SpareCopies copies = app(home);
        return save(copies, home, name, contents);
    }
    /// The same in an app that has been running for a while.
    bool save(SpareCopies& app, const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        const auto last = disk.at(home.at(name));
        put(home, name, contents);
        return app.keep(home.at(name), last ? std::optional(checksumOf(*last)) : std::nullopt, checksumOf(contents));
    }
    /// Rename in the app saves the song first. The copies have not heard of any of it yet. Returns what was in it.
    std::optional<Checksum> renameOnDisk(const HomeOfSongs& home, const std::string& from, const std::string& to,
                                         const std::string& contents)
    {
        const Checksum last = checksumOf(*disk.at(home.at(from)));
        disk.takeAway(home.at(from));
        put(home, to, contents);
        return last;
    }
    bool rename(SpareCopies& app, const HomeOfSongs& home, const std::string& from, const std::string& to,
                const std::string& contents)
    {
        const auto last = renameOnDisk(home, from, to, contents);
        return app.renamed(home.at(from), home.at(to), last, checksumOf(contents));
    }
    /// As in the list of songs in the app.
    bool deleteInApp(const HomeOfSongs& home, const std::string& name)
    {
        const Checksum content = checksumOf(*disk.at(home.at(name)));
        disk.takeAway(home.at(name));
        return app(home).forget(home.at(name), content);
    }
    void deleteFolder(const fs::path& folder)
    {
        std::erase_if(disk.files, [&](const auto& file) { return isIn(file.first, folder); });
        std::erase_if(disk.folders, [&](const fs::path& each) { return isIn(each, folder); });
    }
    void moveFolder(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        makeFolder(to.at("Songs"));
        for (const fs::path& file : disk.filesIn(from.folder)) {
            const auto old = disk.files.at(file);
            put(to, nameIn(file, from.folder), old.contents);
            disk.files.at(to.folder / file.lexically_relative(from.folder)).changed = old.changed;
        }
        deleteFolder(from.folder);
    }

    /// In Explorer.
    void copyFolder(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        makeFolder(to.at("Songs"));
        for (const fs::path& file : disk.filesIn(from.folder))
            put(to, nameIn(file, from.folder), *disk.at(file));
    }
    /// A stick with everything on it.
    void changeLetter(const fs::path& from, const fs::path& to)
    {
        for (const fs::path& file : disk.filesIn(from)) {
            makeFolder((to / file.lexically_relative(from)).parent_path());
            disk.files[to / file.lexically_relative(from)] = disk.files.at(file);
        }
        makeFolder(to);
        deleteFolder(from);
        if (const auto number = disk.driveNumbers.extract(from))
            disk.driveNumbers[to] = number.mapped();
    }

    /// The first part of a start. Says which songs the app would ask about.
    std::optional<SongsToBringBack> start(const HomeOfSongs& home)
    {
        app(home).start();
        return app(home).nextToBringBack();
    }
    Names askedAt(const HomeOfSongs& home)
    {
        const auto asked = start(home);
        return asked ? namesOf(asked->songs) : Names{};
    }
    /// Somebody answers "Bring back" to every question.
    std::vector<NewName> bringAllBack(const HomeOfSongs& home)
    {
        std::vector<NewName> names;
        app(home).start();
        while (const auto asked = app(home).nextToBringBack()) {
            const BroughtOver end = app(home).bringBack(*asked);
            REQUIRE(end.isComplete);
            names.insert(names.end(), end.newNames.begin(), end.newNames.end());
        }
        app(home).tidy();
        return names;
    }

    static bool isIn(const fs::path& path, const fs::path& folder)
    {
        return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
    }
    static bool isSong(const fs::path& file)
    {
        return file.extension() == ".rib" || file.extension() == ".bit" || file.extension() == ".pedal";
    }
    static std::string nameIn(const fs::path& file, const fs::path& folder)
    {
        std::string name = textOf(file.lexically_relative(folder));
        std::ranges::replace(name, '\\', '/');
        return name;
    }
    static Names namesOf(const std::vector<FileInFolder>& songs)
    {
        Names names;
        for (const FileInFolder& song : songs)
            names.push_back(song.name);
        return names;
    }
    /// Every song, sound and preset in this folder, with its content.
    std::map<std::string, std::string> songsIn(const fs::path& folder) const
    {
        std::map<std::string, std::string> songs;
        for (const fs::path& file : disk.filesIn(folder))
            if (isSong(file))
                songs[nameIn(file, folder)] = *disk.at(file);
        return songs;
    }
    /// The content of all copies.
    Names copies(const fs::path& folder = spare) const
    {
        Names all;
        for (const fs::path& file : disk.filesIn(folder))
            if (isSong(file))
                all.push_back(*disk.at(file));
        std::ranges::sort(all);
        return all;
    }

    FakeDisk disk;
    std::chrono::sys_days today = std::chrono::year(2027) / 1 / 5;
    std::uint64_t limit = SpareCopies::usualLimit;
    std::function<bool(const fs::path&)> isOnRemovableDrive;
    std::function<bool(const std::string&, const std::string&)> isWhole;
    bool removesByItself = false; ///< As in a later release.
};

using Songs = std::map<std::string, std::string>;

auto countOf(const Songs& songs, const std::string& contents)
{
    return std::ranges::count(songs, contents, &Songs::value_type::second);
}

/// Does the work once for each way in which the app can stop or a drive can fail at one of its calls, each time with
/// everything as it is in `ready`. When `then` looks, the app is closed and the drive works again.
void withTroubleAtEachCall(const Rig& ready, const std::function<void(Rig&)>& work,
                           const std::function<void(Rig&)>& then)
{
    Rig whole = ready;
    work(whole);
    REQUIRE(whole.disk.calls() > 0);
    for (const auto& [call, moment] : whole.disk.stops()) {
        CAPTURE(whole.disk.call(call));
        CAPTURE(static_cast<int>(moment));
        Rig rig = ready;
        rig.disk.stopAt(call, moment);
        CHECK_THROWS_AS(work(rig), Stopped);
        rig.disk.restart();
        rig.disk.killApp();
        then(rig);
    }
    for (const DiskResult result : {DiskResult::full, DiskResult::inUse, DiskResult::unreachable})
        for (int call = 1; call <= whole.disk.calls(); ++call) {
            CAPTURE(whole.disk.call(call));
            CAPTURE(static_cast<int>(result));
            Rig rig = ready;
            rig.disk.failFrom(call, result);
            work(rig);
            rig.disk.repair();
            then(rig);
        }
}

/// The same, but only one call fails each time, such as when another program looks at a file for a moment.
void withOneFailure(const Rig& ready, const std::function<void(Rig&)>& work, const std::function<void(Rig&)>& then)
{
    Rig whole = ready;
    work(whole);
    REQUIRE(whole.disk.calls() > 0);
    then(whole);
    for (const DiskResult result : {DiskResult::inUse, DiskResult::unreachable})
        for (int call = 1; call <= whole.disk.calls(); ++call) {
            CAPTURE(call);
            CAPTURE(static_cast<int>(result));
            Rig rig = ready;
            rig.disk.failOnly(call, result);
            work(rig);
            CAPTURE(rig.disk.call(std::min(call, rig.disk.calls())));
            rig.disk.repair();
            then(rig);
        }
}

/// Without their order.
Names sorted(Names names)
{
    std::ranges::sort(names);
    return names;
}

/// Each of these contents is still somewhere in the app's private folder.
bool hasCopiesOf(const Rig& rig, const Names& contents)
{
    return std::ranges::includes(rig.copies(), contents);
}

} // namespace

TEST_CASE("spare copies: the newest state of each song is kept")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tour.rib", "tour"));
    CHECK(rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.copies() == Names{"bus with a roof", "tour"});
    CHECK(rig.save(newer, "Songs/Bus.rib", "another bus")); // One more home folder has the same name in it.
    CHECK(rig.copies() == Names{"another bus", "bus with a roof", "tour"});

    // What is not a song in this home folder has no copy.
    CHECK(rig.save(older, "Exports/Bus.wav", "a sound file"));
    rig.disk.put(computer / "user" / "Bus.rib", "elsewhere");
    CHECK(rig.app(older).keep(computer / "user" / "Bus.rib", {}));
    CHECK(rig.app(older).keep(older.at("Songs/Not there.rib"), {}));
    CHECK(rig.copies() == Names{"another bus", "bus with a roof", "tour"});
    // While the folders are there, nobody is asked.
    CHECK(rig.askedAt(older).empty());
    CHECK(rig.askedAt(newer).empty());
}

TEST_CASE("spare copies: a home folder is gone, and its songs come back into another one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tour.rib", "tour"));
    CHECK(rig.save(older, "Beside the app.rib", "beside"));
    CHECK(rig.save(newer, "Songs/Bus.rib", "another bus"));
    const int date = rig.disk.files.at(older.at("Songs/Band/Tour.rib")).changed;
    rig.deleteFolder(older.folder);

    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Beside the app.rib", "Songs/Band/Tour.rib", "Songs/Bus.rib"});
    CHECK(asked->lost.home.folder == older.folder);
    CHECK(!asked->lost.isHomeThere);
    CHECK(!asked->isAgreed);
    const BroughtOver end = rig.app(newer).bringBack(*asked);
    CHECK(end.isComplete);
    CHECK(end.files == 3);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
    const Songs all{{"Beside the app.rib", "beside"},
                    {"Songs/Band/Tour.rib", "tour"},
                    {"Songs/Bus 2.rib", "bus"},
                    {"Songs/Bus.rib", "another bus"}};
    CHECK(rig.songsIn(newer.folder) == all);
    CHECK(rig.disk.files.at(newer.at("Songs/Band/Tour.rib")).changed == date);

    CHECK(!rig.app(newer).nextToBringBack());
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"another bus", "beside", "bus", "tour"}); // Those of the new folder now.
    CHECK(rig.disk.filesIn(spare / "lost").empty());
    CHECK(rig.askedAt(newer).empty());
    // And that one can go as well.
    rig.deleteFolder(newer.folder);
    rig.makeFolder(moved.folder);
    CHECK(rig.bringAllBack(moved).empty());
    CHECK(rig.songsIn(moved.folder) == all);
}

TEST_CASE("spare copies: a new copy of the app in the place of the old one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    rig.makeFolder(older.folder);
    SUBCASE("without any song") {}
    SUBCASE("with a song already") { CHECK(rig.save(older, "Songs/Car.rib", "car")); }
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
    CHECK(rig.bringAllBack(older).empty());
    CHECK(rig.songsIn(older.folder).at("Songs/Bus.rib") == "bus");
}

TEST_CASE("spare copies: songs come back into a home folder that is not there yet, and neither is the one around it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    const HomeOfSongs later{computer / "user" / "Later" / "App"};
    CHECK(rig.askedAt(later) == Names{"Songs/Bus.rib"});
    CHECK(rig.bringAllBack(later).empty());
    CHECK(rig.songsIn(later.folder) == Songs{{"Songs/Bus.rib", "bus"}});
}

TEST_CASE("spare copies: only the Songs folder is gone")
{
    Rig rig;
    // One has come from an older release, so the note says that it is known here.
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(newer, "Beside the app.rib", "beside"));
    rig.app(newer).tidy();
    rig.deleteFolder(newer.at("Songs"));
    const Songs all{{"Beside the app.rib", "beside"}, {"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}};

    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    CHECK(asked->lost.isHomeThere);
    SUBCASE("they come back at once")
    {
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(rig.songsIn(newer.folder) == all);
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("somebody saves a new song with an old name before that")
    {
        rig.app(newer).tidy(); // After "Later".
        CHECK(rig.save(newer, "Songs/Bus.rib", "a new bus"));
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.bringAllBack(newer) == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
        CHECK(rig.songsIn(newer.folder).at("Songs/Bus.rib") == "a new bus");
        CHECK(rig.songsIn(newer.folder).at("Songs/Bus 2.rib") == "bus");
    }
    SUBCASE("it is deleted a second time before that")
    {
        rig.app(newer).tidy();
        CHECK(rig.save(newer, "Songs/Bus.rib", "a new bus"));
        rig.deleteFolder(newer.at("Songs"));
        rig.bringAllBack(newer);
        const Songs now = rig.songsIn(newer.folder);
        CHECK(now.size() == 4);
        CHECK(countOf(now, "bus") == 1);
        CHECK(countOf(now, "a new bus") == 1);
    }
    SUBCASE("somebody takes it out of the Recycle Bin")
    {
        rig.put(newer, "Songs/Bus.rib", "bus");
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        rig.put(newer, "Songs/Tram.rib", "tram");
        CHECK(rig.askedAt(newer).empty());
        rig.app(newer).tidy();
        CHECK(rig.copies() == Names{"beside", "bus", "tram", "tram"}); // The older folder has one of them.
    }
}

TEST_CASE("spare copies: only the Songs folder is gone, and then somebody moves the rest or copies it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.app(newer).tidy();
    CHECK(rig.deleteInApp(newer, "Songs/Car.rib"));
    rig.deleteFolder(older.folder);
    rig.deleteFolder(newer.at("Songs"));
    REQUIRE(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    SUBCASE("they are offered in the new place")
    {
        rig.moveFolder(newer, moved);
        rig.deleteFolder(moved.at("Songs"));
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.bringAllBack(moved).empty());
        CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("they are offered in a copy of the folder, too")
    {
        rig.put(moved, "about-this-folder.txt", *rig.disk.at(noteIn(newer.folder)));
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
}

TEST_CASE("spare copies: nobody is asked when the folder was moved")
{
    Rig rig;
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.moveFolder(newer, moved);
    CHECK(rig.askedAt(moved).empty());
    rig.app(moved).tidy();
    CHECK(rig.copies() == Names{"bus"});
    // It is still known by its new place, and only the newest state counts.
    CHECK(rig.save(moved, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.askedAt(older).empty());
    rig.deleteFolder(moved.folder);
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
    CHECK(rig.copies() == Names{"bus with a roof"});
}

TEST_CASE("spare copies: nobody is asked when the folder was moved, although an older app has noticed it first")
{
    Rig rig;
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.moveFolder(newer, moved);
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"}); // Nobody can know yet where it is.
    CHECK(rig.askedAt(moved).empty());
    CHECK(rig.askedAt(older).empty());
}

TEST_CASE("spare copies: nobody is asked when somebody deletes an old release after its songs have come over")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus with a roof")); // The old state is still in the old copy.
    CHECK(rig.deleteInApp(newer, "Songs/Tram.rib"));
    rig.app(newer).tidy();
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.copies(spare / "kept") == Names{"bus with a roof", "car"}); // Also one that was never saved here.
    CHECK(rig.copies(spare / "missing") == Names{"bus", "tram"}); // Nobody has said so for the old folder.

    // The next release does not find the deleted one either, when both folders are gone.
    rig.deleteFolder(newer.folder);
    rig.makeFolder(moved.folder);
    CHECK(rig.bringAllBack(moved).empty());
    CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Bus.rib", "bus with a roof"}, {"Songs/Car.rib", "car"}});
}

TEST_CASE("spare copies: a song that was deleted in the last release does not come back from an older one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.put(moved, "Songs/Tram.rib", "tram");
    rig.app(moved).tidy();
    CHECK(rig.deleteInApp(moved, "Songs/Tram.rib"));
    CHECK(rig.save(moved, "Songs/Bus.rib", "bus"));
    rig.put(newer, "Songs/Bus.rib", "bus");
    rig.deleteFolder(older.folder);
    rig.deleteFolder(moved.folder);
    SUBCASE("")
    {
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("while the app cannot note that")
    {
        rig.disk.failEvery("append", "about", DiskResult::full);
        CHECK(rig.askedAt(newer).empty());
        rig.disk.repair();
        CHECK(rig.askedAt(newer).empty());
    }
    CHECK(rig.copies(spare / "missing") == Names{"tram", "tram"}); // One for each folder.
}

TEST_CASE("spare copies: a song that was deleted in the app never comes back")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    SUBCASE("when its folder goes later")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("when the Songs folder goes later")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("when it was here and in the folder that is gone")
    {
        rig.put(newer, "Songs/Bus.rib", "bus");
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        CHECK(rig.copies(spare / "missing") == Names{"bus"}); // Nobody has said anything about the older folder.
    }
    SUBCASE("when both folders are gone, and the older one still had it")
    {
        CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
        rig.app(newer).tidy();
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        CHECK(rig.save(newer, "Songs/Car.rib", "car"));
        rig.deleteFolder(older.folder);
        rig.deleteFolder(newer.folder);
        rig.makeFolder(moved.folder);
        CHECK(rig.bringAllBack(moved).empty());
        CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Car.rib", "car"}, {"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("when it had come back a moment ago, and others are still on their way")
    {
        rig.deleteFolder(older.at("Songs"));
        const auto asked = rig.start(older);
        REQUIRE(asked);
        rig.disk.failEvery("make file", "Tram", DiskResult::full);
        CHECK(!rig.app(older).bringBack(*asked).isComplete);
        rig.disk.repair();
        REQUIRE(rig.songsIn(older.folder) == Songs{{"Songs/Bus.rib", "bus"}});
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.bringAllBack(older);
        CHECK(rig.songsIn(older.folder) == Songs{{"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("when an older folder still has it and goes later")
    {
        rig.put(newer, "Songs/Bus.rib", "bus"); // Somebody has copied it by hand.
        rig.app(newer).tidy();
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("but another one that was saved there meanwhile keeps its copy")
    {
        const Checksum old = checksumOf("bus");
        CHECK(rig.save(older, "Songs/Bus.rib", "a new bus"));
        CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), old)); // It did not work before that.
        CHECK(rig.copies() == Names{"a new bus", "tram"});
    }
    SUBCASE("when nobody could read it before, but then its copy stays")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), std::nullopt));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        CHECK(rig.copies(spare / "missing") == Names{"bus"});
    }
}

TEST_CASE("spare copies: a song that somebody deletes in the app and takes out of the Recycle Bin is not deleted")
{
    const std::string bus = "Songs/Bus.rib";
    for (const HomeOfSongs& last : {older, newer, moved}) // Where the app runs at the end.
        for (const std::string& comesFromOlder : {bus, std::string("Songs/Car.rib")})
            for (const bool isStarted : {true, false}) // Before the folder goes.
                for (const fs::path& goes : {newer.folder, newer.at("Songs")})
                    for (const bool isOlderGone : {true, false}) {
                        CAPTURE(last.folder);
                        CAPTURE(comesFromOlder);
                        CAPTURE(isStarted);
                        CAPTURE(goes);
                        CAPTURE(isOlderGone);
                        Rig rig;
                        rig.makeFolder(moved.folder);
                        CHECK(rig.save(older, comesFromOlder, "bus"));
                        CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
                        CHECK(rig.save(newer, bus, "bus"));
                        CHECK(rig.deleteInApp(newer, bus));
                        rig.put(newer, bus, "bus");
                        if (isStarted)
                            CHECK(rig.bringAllBack(newer).empty());
                        if (isOlderGone)
                            rig.deleteFolder(older.folder);
                        rig.deleteFolder(goes);
                        const Names copies = rig.copies();
                        REQUIRE(std::ranges::find(copies, "bus") != copies.end());
                        rig.bringAllBack(last);
                        // Without a start in between, the app only knows that somebody has deleted it.
                        CHECK((countOf(rig.songsIn(last.folder), "bus") > 0 || !isOlderGone || !isStarted));
                        CHECK((countOf(rig.songsIn(computer / "user"), "bus") > 0 || !isStarted));
                    }
}

TEST_CASE("spare copies: what somebody does in Explorer counts from the next start on")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.disk.takeAway(older.at("Songs/Tram.rib"));
    rig.put(older, "Songs/Old/Old tram.rib", "Tram");
    rig.put(older, "Songs/Band/New.rib", "from a friend");
    SUBCASE("in the folder of this app") { CHECK(rig.askedAt(older).empty()); }
    SUBCASE("in another one") { CHECK(rig.askedAt(newer).empty()); }
    rig.app(older).tidy();
    // The name says where the copy is and since when, so that a person can put it back.
    const Songs missing{{"2027-01-05/Songs/Bus.rib", "Bus"}};
    CHECK(rig.songsIn(spare / "missing") == missing);
    CHECK(rig.copies() == Names{"Bus", "Car", "Tram", "from a friend"});

    SUBCASE("somebody puts it back by hand")
    {
        rig.put(older, "Songs/Bus.rib", "Bus");
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "missing") == Names{"Bus"}); // It stays, although there is another copy now.
        CHECK(rig.copies(spare / "kept") == Names{"Bus", "Car", "Tram", "from a friend"});
        // Then it can be lost like any other.
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer).size() == 4);
    }
    SUBCASE("it is saved again")
    {
        CHECK(rig.save(older, "Songs/Bus.rib", "a new bus"));
        rig.app(older).tidy();
        CHECK(rig.songsIn(spare / "missing") == missing);
        CHECK(rig.copies() == Names{"Bus", "Car", "Tram", "a new bus", "from a friend"});
    }
    SUBCASE("later the whole folder goes, and the missing one is in the question, too")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer).size() == 4);
        CHECK(rig.bringAllBack(newer).empty());
        const Songs all{{"Songs/Band/New.rib", "from a friend"},
                        {"Songs/Bus.rib", "Bus"},
                        {"Songs/Car.rib", "Car"},
                        {"Songs/Old/Old tram.rib", "Tram"}};
        CHECK(rig.songsIn(newer.folder) == all);
        CHECK(rig.disk.filesIn(spare / "missing").empty());
    }
}

TEST_CASE("spare copies: the app asks when at least half of the songs, of the sounds or of the presets are gone")
{
    struct Case {
        int songs;
        int gone;
        bool isAsked;
    };
    const std::vector<Case> cases{{1, 1, true}, {2, 1, true},  {3, 1, false}, {3, 2, true}, {4, 1, false},
                                  {4, 2, true}, {5, 2, false}, {5, 3, true},  {9, 4, false}, {9, 5, true}};
    const std::vector<std::pair<std::string, std::string>> kinds{{"Songs/%.rib", "Sounds/%.bit"},
                                                                 {"Sounds/%.bit", "Songs/%.rib"},
                                                                 {"Effects/Delay/%.pedal", "Sounds/%.bit"},
                                                                 {"Songs/%.rib", "Effects/Delay/%.pedal"}};
    for (const auto& [kind, other] : kinds)
        for (const auto& [songs, gone, isAsked] : cases) {
            CAPTURE(kind);
            CAPTURE(songs);
            CAPTURE(gone);
            const auto named = [](std::string name, int number) {
                return name.replace(name.find('%'), 1, std::to_string(number));
            };
            Rig rig;
            for (int number = 0; number < songs; ++number)
                CHECK(rig.save(older, named(kind, number), "this " + std::to_string(number)));
            for (int number = 0; number < 20; ++number) // They do not count for it.
                CHECK(rig.save(older, named(other, number), "other " + std::to_string(number)));
            for (int number = 0; number < gone; ++number)
                rig.disk.takeAway(older.at(named(kind, number)));
            CHECK(rig.askedAt(older).size() == static_cast<std::size_t>(isAsked ? gone : 0));
            CHECK(rig.copies().size() == static_cast<std::size_t>(songs + 20));
        }
}

TEST_CASE("spare copies: a missing song without a question takes part in a later one")
{
    Rig rig;
    for (const char* name : {"A", "B", "C", "D", "E"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    CHECK(rig.save(older, "Sounds/Bass.bit", "bass"));
    CHECK(rig.save(older, "Sounds/Air.bit", "air"));
    CHECK(rig.save(older, "Sounds/Lead.bit", "lead"));
    rig.disk.takeAway(older.at("Songs/A.rib"));
    rig.disk.takeAway(older.at("Sounds/Bass.bit"));
    CHECK(rig.askedAt(older).empty());
    CHECK(rig.copies(spare / "missing") == Names{"A", "bass"});
    rig.today += std::chrono::days(10);
    SUBCASE("of the same folder")
    {
        rig.disk.takeAway(older.at("Songs/B.rib"));
        rig.disk.takeAway(older.at("Songs/C.rib"));
        Names asked = rig.askedAt(older);
        std::ranges::sort(asked);
        CHECK(asked == Names{"Songs/A.rib", "Songs/B.rib", "Songs/C.rib"});
        CHECK(rig.copies(spare / "missing") == Names{"bass"}); // The sounds are apart from them.
        CHECK(rig.bringAllBack(older).empty());
        CHECK(rig.songsIn(older.folder).size() == 7);
    }
    SUBCASE("but not when its copy is gone by then")
    {
        CHECK(rig.app(older).forget(older.at("Songs/A.rib"), checksumOf("A")));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer).size() == 7); // With the sound.
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(countOf(rig.songsIn(newer.folder), "A") == 0);
    }
}

TEST_CASE("spare copies: half of the songs are gone, and the app is stopped before it has put all of them aside" *
          doctest::test_suite("slow") * doctest::skip())
{
    const auto prepare = [](Rig& rig) {
        for (const char* name : {"A", "B", "C", "D"})
            REQUIRE(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
        rig.disk.takeAway(older.at("Songs/A.rib"));
        rig.disk.takeAway(older.at("Songs/B.rib"));
        rig.disk.restart();
    };
    Rig whole;
    prepare(whole);
    whole.app(older).start();
    for (int call = 1; call <= whole.disk.calls(); ++call)
        for (const Moment moment : {Moment::before, Moment::during, Moment::after}) {
            CAPTURE(whole.disk.call(call));
            Rig rig;
            prepare(rig);
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(rig.app(older).start(), Stopped);
            rig.disk.restart();
            rig.disk.killApp();
            Names asked = rig.askedAt(older);
            std::ranges::sort(asked);
            CHECK(asked == Names{"Songs/A.rib", "Songs/B.rib"});
        }
}

TEST_CASE("spare copies: one song was missing already, the whole folder goes, and the next start stops or fails")
{
    const Names contents{"A", "B", "C", "D", "E"};
    Rig ready;
    for (const std::string& name : contents)
        REQUIRE(ready.save(older, "Songs/" + name + ".rib", name));
    ready.disk.takeAway(older.at("Songs/A.rib"));
    REQUIRE(ready.askedAt(older).empty());
    REQUIRE(ready.copies(spare / "missing") == Names{"A"});
    ready.deleteFolder(older.folder);
    ready.disk.restart();

    const auto start = [](Rig& rig) { static_cast<void>(rig.start(newer)); };
    withTroubleAtEachCall(ready, start, [&](Rig& rig) {
        start(rig);
        CHECK(sorted(rig.askedAt(newer)) ==
              Names{"Songs/A.rib", "Songs/B.rib", "Songs/C.rib", "Songs/D.rib", "Songs/E.rib"});
        CHECK(hasCopiesOf(rig, contents));
    });
}

TEST_CASE("spare copies: a start stops or fails while it puts missing songs aside")
{
    const Names contents{"A", "B", "C", "D", "E"};
    Rig ready;
    for (const std::string& name : contents)
        REQUIRE(ready.save(older, "Songs/" + name + ".rib", name));
    ready.disk.takeAway(older.at("Songs/A.rib"));
    ready.disk.takeAway(older.at("Songs/B.rib"));
    ready.disk.restart();

    bool isFolderGone = false;
    SUBCASE("then the whole folder goes, and the question names them, too") { isFolderGone = true; }
    SUBCASE("the folder stays, and nobody is asked about them") {}
    withTroubleAtEachCall(
        ready, [](Rig& rig) { static_cast<void>(rig.start(older)); },
        [&](Rig& rig) {
            if (isFolderGone)
                rig.deleteFolder(older.folder);
            const Names all{"Songs/A.rib", "Songs/B.rib", "Songs/C.rib", "Songs/D.rib", "Songs/E.rib"};
            CHECK(sorted(rig.askedAt(isFolderGone ? newer : older)) == (isFolderGone ? all : Names{}));
            CHECK(hasCopiesOf(rig, contents));
        });
}

TEST_CASE("spare copies: one of two equal songs is deleted in the app, a step of that fails, and later the folder goes")
{
    const std::string other = "Songs/Band/The same bus.rib"; // Such as after Save as.
    Rig ready;
    REQUIRE(ready.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(ready.save(older, other, "bus"));
    REQUIRE(ready.save(older, "Songs/Tram.rib", "tram"));
    ready.disk.takeAway(older.at("Songs/Bus.rib"));
    ready.disk.restart();

    bool isForgotten = false;
    const auto forget = [&isForgotten](Rig& rig) {
        isForgotten = false; // Also when the app is stopped.
        isForgotten = rig.app(older).forget(older.at("Songs/Bus.rib"), checksumOf("bus"));
    };
    const auto deleteFolder = [&](Rig& rig) {
        if (!isForgotten) // The app tries again.
            forget(rig);
        CHECK(isForgotten);
        rig.deleteFolder(older.folder);
        const Names asked = rig.askedAt(newer);
        CHECK(std::ranges::count(asked, other) == 1);
        CHECK(std::ranges::count(asked, "Songs/Tram.rib") == 1);
        CHECK(hasCopiesOf(rig, {"bus", "tram"}));
    };
    withTroubleAtEachCall(ready, forget, deleteFolder);
    withOneFailure(ready, forget, deleteFolder);
}

TEST_CASE("spare copies: a song is deleted in the app, and nobody can judge the folder with an equal one")
{
    const std::string other = "Songs/Band/The same bus.rib";
    Rig rig;
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(rig.save(older, other, "bus"));
    rig.disk.notJudged.insert(older.at("Songs/Band"));
    CHECK(!rig.deleteInApp(older, "Songs/Bus.rib"));
    rig.disk.notJudged.clear();
    CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), checksumOf("bus")));
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer) == Names{other});
}

TEST_CASE("spare copies: a song is deleted in the app, and a link leads to the songs of another place")
{
    Rig rig;
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.makeFolder(computer / "Music");
    rig.disk.folders.insert(older.at("Songs/Music"));
    rig.disk.links[older.at("Songs/Music")] = computer / "Music";
    CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
}

TEST_CASE("spare copies: a song has another name now, and just then something cannot be read")
{
    const std::string name = "Songs/Band/Omnibus.rib";
    Rig ready;
    for (const char* each : {"Bus", "Tram", "Car", "Boat"})
        REQUIRE(ready.save(older, "Songs/" + std::string(each) + ".rib", each));
    ready.disk.takeAway(older.at("Songs/Bus.rib"));
    ready.put(older, name, "Bus");
    ready.disk.restart();
    HomeOfSongs home = older;
    SUBCASE("the folder is in use") {}
    SUBCASE("another one is in use") { home = newer; }
    const auto start = [&](Rig& rig) { rig.app(home).start(); };
    const auto deleteFolder = [&](Rig& rig) {
        CHECK(rig.copies(spare / "missing").empty()); // Nobody has deleted anything.
        CHECK(rig.copies(spare / "lost").empty());
        start(rig);
        rig.deleteFolder(older.folder);
        CHECK(sorted(rig.askedAt(onStick)) == Names{name, "Songs/Boat.rib", "Songs/Car.rib", "Songs/Tram.rib"});
    };
    withTroubleAtEachCall(ready, start, deleteFolder);
    withOneFailure(ready, start, deleteFolder);
    for (const auto& [kind, part] : {std::pair("read", "Omnibus"), std::pair("list", "Band"),
                                     std::pair("list folders", "Songs"), std::pair("read", "Bus.rib")}) {
        CAPTURE(std::string(kind));
        CAPTURE(std::string(part));
        Rig rig = ready;
        rig.disk.failEvery(kind, part, DiskResult::inUse);
        start(rig);
        rig.disk.repair();
        deleteFolder(rig);
    }
}

TEST_CASE("spare copies: something cannot be read while songs come back to a stick, and then that folder goes, too" *
          doctest::test_suite("slow") * doctest::skip())
{
    const HomeOfSongs next{onStick.folder.parent_path() / "App 2"}; // On the same stick.
    Rig ready;
    ready.disk.driveNumbers[onStick.folder.parent_path()] = "stick";
    ready.isOnRemovableDrive = [](const fs::path& folder) { return Rig::isIn(folder, onStick.folder.parent_path()); };
    ready.makeFolder(next.at("Songs"));
    REQUIRE(ready.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(ready.save(older, "Songs/Tram.rib", "tram"));
    ready.deleteFolder(older.folder);
    const auto asked = ready.start(onStick);
    REQUIRE(asked);
    ready.disk.restart();
    const auto bringBack = [&](Rig& rig) { static_cast<void>(rig.app(onStick).bringBack(*asked)); };
    const auto deleteFolder = [&](Rig& rig) {
        rig.bringAllBack(onStick);
        const Songs here = rig.songsIn(onStick.folder);
        CHECK(countOf(here, "bus") >= 1);
        CHECK(countOf(here, "tram") >= 1);
        rig.deleteFolder(onStick.folder);
        const Names names = rig.askedAt(next);
        CHECK(std::ranges::count(names, "Songs/Bus.rib") == 1);
        CHECK(std::ranges::count(names, "Songs/Tram.rib") == 1);
    };
    withTroubleAtEachCall(ready, bringBack, deleteFolder);
    withOneFailure(ready, bringBack, deleteFolder);
}

/// Another program has written something else into the song, so nobody has said that its last state may go.
TEST_CASE("spare copies: the last state cannot be put aside, and the new one has to wait")
{
    Rig rig;
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.put(older, "Songs/Bus.rib", "bus from another program");
    rig.disk.restart();
    Rig whole = rig;
    whole.app(older).tidy();
    REQUIRE(hasCopiesOf(whole, {"bus", "bus from another program"}));
    for (const DiskResult why : {DiskResult::inUse, DiskResult::notAllowed})
        for (int call = 1; call <= whole.disk.calls(); ++call) {
            CAPTURE(whole.disk.call(call));
            Rig one = rig;
            one.disk.failFrom(call, why);
            one.app(older).tidy();
            CHECK(hasCopiesOf(one, {"bus"}));
            one.disk.repair();
            one.app(older).tidy();
            CHECK(hasCopiesOf(one, {"bus", "bus from another program"}));
        }
}

/// Both songs have the same size, and nobody can read the one that was put aside.
TEST_CASE("spare copies: nobody can read a missing copy of the same size, and the last state is put aside all the same")
{
    Rig rig;
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(rig.save(older, "Songs/Car.rib", "car"));
    REQUIRE(rig.deleteInApp(older, "Songs/Car.rib"));
    REQUIRE(rig.copies(spare / "missing") == Names{"car"});
    rig.put(older, "Songs/Bus.rib", "bus from another program");
    rig.disk.failEvery("read", "Car.rib", DiskResult::inUse);
    rig.app(older).tidy();
    CHECK(hasCopiesOf(rig, {"bus"}));
    rig.disk.repair();
    rig.app(older).tidy();
    CHECK(hasCopiesOf(rig, {"bus", "bus from another program", "car"}));
}

/// Somebody has copied a whole stick, and puts the other one in while the app runs. Nobody can read the number of that
/// one. The song on the first one is not the song that is saved now.
TEST_CASE("spare copies: a copy from one stick does not count for the next one with its letter")
{
    const fs::path stick = onStick.folder.parent_path();
    Rig rig;
    rig.disk.driveNumbers[stick] = "4711";
    SpareCopies app = rig.app(onStick);
    REQUIRE(rig.save(app, onStick, "Songs/Bus.rib", "bus"));
    rig.disk.driveNumbers.erase(stick);
    static_cast<void>(rig.save(app, onStick, "Songs/Bus.rib", "bus with a roof"));
    CHECK(hasCopiesOf(rig, {"bus"}));
}

/// The system says no number for any drive, also not for the one of the app's private folder.
TEST_CASE("spare copies: two drives without a number are not the same drive")
{
    Rig rig;
    rig.disk.driveNumbers.clear();
    REQUIRE(rig.save(onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus with a roof")); // This can be the other one of two equal sticks.
    CHECK(rig.copies() == Names{"bus", "bus with a roof"});
}

/// The app has only seen that the copy is the same as the song on this stick. It can be the copy of the other one.
TEST_CASE("spare copies: a copy that was there already was not written by this run of the app")
{
    const fs::path stick = onStick.folder.parent_path();
    Rig rig;
    rig.disk.driveNumbers[stick] = "";
    REQUIRE(rig.save(onStick, "Songs/Bus.rib", "bus"));
    SpareCopies app = rig.app(onStick); // It starts with the other one of two equal sticks.
    REQUIRE(rig.save(app, onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(app, onStick, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.copies() == Names{"bus", "bus with a roof"});
}

/// Two copies of the app run, each with one of two equal sticks, and the system says no number.
TEST_CASE("spare copies: another copy of the app has written a copy since then, and that one stays")
{
    const fs::path stick = onStick.folder.parent_path();
    Rig rig;
    rig.disk.driveNumbers[stick] = "";
    SpareCopies app = rig.app(onStick);
    REQUIRE(rig.save(app, onStick, "Songs/Bus.rib", "bus"));
    REQUIRE(rig.save(onStick, "Songs/Bus.rib", "bus with a bar")); // The other app.
    CHECK(rig.save(app, onStick, "Songs/Bus.rib", "bus with a roof"));
    CHECK(std::ranges::count(rig.copies(), "bus with a bar") == 1);
}

TEST_CASE("spare copies: a deleted song is noted late, one call fails, and another song has its name by then")
{
    Rig ready;
    REQUIRE(ready.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(ready.save(older, "Songs/Tram.rib", "tram"));
    ready.disk.takeAway(older.at("Songs/Bus.rib"));
    REQUIRE(ready.save(older, "Songs/Bus.rib", "a new one"));
    ready.disk.restart();
    bool isForgotten = false;
    const auto forget = [&](Rig& rig) {
        isForgotten = rig.app(older).forget(older.at("Songs/Bus.rib"), checksumOf("bus"));
    };
    withOneFailure(ready, forget, [&](Rig& rig) {
        if (!isForgotten)
            forget(rig);
        CHECK(isForgotten);
        rig.deleteFolder(older.folder);
        const auto asked = rig.start(newer);
        REQUIRE(asked);
        Names contents;
        for (const FileInFolder& song : asked->songs)
            contents.push_back(*rig.disk.at(asked->lost.copies.at(song.name)));
        CHECK(sorted(contents) == Names{"a new one", "tram"});
    });
}

TEST_CASE("spare copies: another program has a song that has just come back, and its copy belongs to it at once")
{
    Rig rig;
    rig.makeFolder(newer.at("Songs"));
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        rig.disk.repair();
        if (kind == "read" && path == newer.at("Songs/Bus.rib"))
            rig.disk.failEvery("read", "Bus.rib", DiskResult::inUse);
    };
    CHECK(rig.app(newer).bringBack(*asked).files == 1);
    rig.disk.beforeCall = {};
    rig.disk.repair();
    CHECK(rig.copies(spare / "kept") == Names{"bus"});
    CHECK(rig.copies() == Names{"bus"});
}

TEST_CASE("spare copies: nobody could read the number of a stick for a moment, and later the folder on it goes")
{
    const fs::path stick = onStick.folder.parent_path();
    const HomeOfSongs next{stick / "App 2"};
    Rig rig;
    rig.isOnRemovableDrive = [&](const fs::path& folder) { return Rig::isIn(folder, stick); };
    rig.makeFolder(next.at("Songs"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    rig.disk.driveNumbers[stick] = "stick";
    SUBCASE("after a start") { rig.app(onStick).start(); }
    SUBCASE("after a save") { CHECK(rig.save(onStick, "Songs/Bus.rib", "bus")); }
    rig.deleteFolder(onStick.folder);
    CHECK(rig.askedAt(next) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: one call fails, and still the app does not ask about a song that somebody has deleted")
{
    Rig ready;
    for (const char* name : {"Bus", "Tram", "Car"})
        REQUIRE(ready.save(older, "Songs/" + std::string(name) + ".rib", name));
    for (const char* name : {"Bus", "Tram"})
        REQUIRE(ready.save(newer, "Songs/" + std::string(name) + ".rib", name));
    REQUIRE(ready.deleteInApp(newer, "Songs/Bus.rib"));
    ready.deleteFolder(older.folder);
    ready.disk.restart();
    Names asked;
    const auto start = [&](Rig& rig) { asked = rig.askedAt(newer); };
    withOneFailure(ready, start, [&](Rig& rig) {
        CHECK(std::ranges::find(asked, "Songs/Bus.rib") == asked.end());
        CHECK(rig.askedAt(newer) == Names{"Songs/Car.rib"});
    });
}

TEST_CASE("spare copies: songs that are lost cannot be listed, and that is not the same as none")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(newer, "Songs/Band/Tram.rib", "tram"));
    const std::string mark = markOf(rig.disk, newer.folder);
    rig.deleteFolder(older.folder);
    rig.deleteFolder(newer.folder);
    CHECK(rig.app(moved).start());
    SpareCopies app = rig.app(moved);
    CHECK(app.start());
    rig.disk.failEvery("list", "Band", DiskResult::inUse);
    CHECK(!app.marksOfLost());
    CHECK(!app.nextToBringBack());
    CHECK(!app.isDoneWith(mark));
    const auto list = app.unreadableList();
    REQUIRE(list);
    CHECK(list->file == spare / "lost"); // The names of the folders in there say nothing to a person.
    rig.disk.repair();
    CHECK(!app.unreadableList());
    CHECK(app.marksOfLost().value().size() == 2);
    const auto asked = app.nextToBringBack();
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Band/Tram.rib"});
}

TEST_CASE("spare copies: somebody deletes the copies, and one of the songs is perhaps back already")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.put(newer, "Songs/From a friend/Omnibus.rib", "bus");
    bool canTellOfTram = true;
    SUBCASE("it cannot be read") { rig.disk.failEvery("read", "Omnibus", DiskResult::inUse); }
    SUBCASE("its folder cannot be listed")
    {
        rig.disk.failEvery("list", "From a friend", DiskResult::inUse);
        canTellOfTram = false; // It could be in there, too.
    }
    CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
    rig.disk.repair();
    GivenUp given(rig.disk, spare / "given-up");
    REQUIRE(given.read());
    CHECK(!given.why(checksumOf("bus"), 1));
    CHECK((given.why(checksumOf("tram"), 1) == GivenUp::Why::deleted) == canTellOfTram);
    CHECK(rig.askedAt(newer).empty());
}

TEST_CASE("spare copies: a song was deleted in the app, and nobody can say whether there is a new one with its name")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    SpareCopies app = rig.app(older);
    CHECK(app.start());
    rig.disk.failEvery("look", "Bus.rib", DiskResult::unreachable);
    CHECK(!app.forget(older.at("Songs/Bus.rib"), {}));
    CHECK(rig.copies(spare / "missing").empty());
    rig.disk.repair();
    CHECK(app.forget(older.at("Songs/Bus.rib"), {}));
    CHECK(rig.copies(spare / "kept") == Names{"bus", "tram"});
}

TEST_CASE("spare copies: a song was changed outside the app, its next copy fails, and then the folder goes")
{
    Rig ready;
    REQUIRE(ready.save(older, "Songs/Bus.rib", "bus"));
    REQUIRE(ready.save(older, "Songs/Tram.rib", "tram"));
    ready.put(older, "Songs/Bus.rib", "a bus from another program");
    ready.disk.restart();

    bool isKept = false;
    const auto save = [&isKept](Rig& rig) {
        isKept = false; // Also when the app is stopped.
        isKept = rig.save(older, "Songs/Bus.rib", "bus with a roof");
    };
    withTroubleAtEachCall(ready, save, [&isKept](Rig& rig) {
        rig.deleteFolder(older.folder);
        CHECK(sorted(rig.askedAt(newer)) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(hasCopiesOf(rig, isKept ? Names{"bus", "bus with a roof", "tram"} : Names{"bus", "tram"}));
        rig.bringAllBack(newer);
        const Songs here = rig.songsIn(newer.folder);
        CHECK(countOf(here, "bus") + countOf(here, "bus with a roof") == 1);
        CHECK((!isKept || countOf(here, "bus with a roof") == 1));
        CHECK(countOf(here, "tram") == 1);
    });
}

TEST_CASE("spare copies: nobody can say yet whether half of the songs are gone")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car", "Boat"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.disk.failEvery("look", "Tram", DiskResult::inUse);
    SpareCopies app = rig.app(older);
    app.start();
    Names expected;
    SUBCASE("one more is gone")
    {
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        CHECK(!app.nextToBringBack());
        CHECK(rig.save(app, older, "Songs/Car.rib", "Car with a roof")); // This does not have to wait.
        expected = {"Songs/Bus.rib", "Songs/Tram.rib"};
    }
    SUBCASE("it is there") {}
    CHECK(rig.disk.filesIn(spare / "missing").empty());
    rig.disk.repair();
    const auto asked = app.nextToBringBack();
    Names names = asked ? Rig::namesOf(asked->songs) : Names{};
    std::ranges::sort(names);
    CHECK(names == expected);
    CHECK(rig.copies(spare / "missing") == (expected.empty() ? Names{"Bus"} : Names{}));
}

TEST_CASE("spare copies: while a folder inside Songs is closed the app decides nothing, and asks once it opens")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Band/Car", "Band/Boat"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
    for (const char* name : {"Car", "Boat"})
        rig.disk.failEvery("look", name, DiskResult::notAllowed);
    for (int start = 0; start < 2; ++start) {
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "kept").size() == 4);
    }
    bool isCarGone = false;
    SUBCASE("then a song in there is gone as well") { isCarGone = true; }
    SUBCASE("then the others are there") {}
    if (isCarGone)
        rig.disk.takeAway(older.at("Songs/Band/Car.rib"));
    rig.disk.repair();
    Names asked = rig.askedAt(older);
    std::ranges::sort(asked);
    CHECK(asked == (isCarGone ? Names{"Songs/Band/Car.rib", "Songs/Bus.rib"} : Names{}));
    CHECK(rig.copies(spare / "missing") == (isCarGone ? Names{} : Names{"Bus"}));
    CHECK(rig.copies().size() == 4);
}

TEST_CASE("spare copies: another home folder with the same song does not shorten the 30 days")
{
    Rig rig;
    rig.removesByItself = true;
    for (const char* name : {"A", "B", "C"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.app(newer).tidy();
    rig.disk.takeAway(newer.at("Songs/A.rib"));
    rig.app(newer).tidy();
    rig.app(older).tidy();
    CHECK(rig.copies(spare / "missing") == Names{"A"});
    rig.deleteFolder(newer.folder); // So it is part of this question, too.
    CHECK(rig.askedAt(older).empty()); // Nobody has to ask, because all of them are here.
    rig.deleteFolder(older.folder);
    rig.bringAllBack(moved);
    CHECK(rig.songsIn(moved.folder).size() == 3);
}

TEST_CASE("spare copies: only a save in the app says that nobody wants the old state")
{
    for (const bool isInApp : {true, false}) {
        CAPTURE(isInApp);
        Rig rig;
        for (const char* name : {"A", "B"})
            CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
        CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
        rig.app(newer).tidy();
        if (isInApp)
            CHECK(rig.save(newer, "Songs/A.rib", "A with a roof"));
        else
            rig.put(newer, "Songs/A.rib", "A with a roof");
        rig.app(newer).tidy();
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == (isInApp ? Names{} : Names{"Songs/A.rib"}));
    }
}

TEST_CASE("spare copies: a song gets another name in the app, and its copy follows")
{
    for (const std::string to : {"Songs/Late bus.rib", "Songs/Band/Bus.rib", "Late bus.rib"})
        for (const std::string contents : {"bus", "bus with a roof"})
            for (const bool isOnlySong : {true, false})
                for (const bool isJustStarted : {true, false}) {
                    CAPTURE(to);
                    CAPTURE(contents);
                    CAPTURE(isOnlySong);
                    CAPTURE(isJustStarted);
                    Rig rig;
                    SpareCopies runs = rig.app(older);
                    CHECK(rig.save(runs, older, "Songs/Bus.rib", "bus"));
                    Songs all{{to, contents}};
                    if (!isOnlySong)
                        for (const std::string name : {"Songs/Car.rib", "Songs/Tram.rib"}) {
                            CHECK(rig.save(runs, older, name, name));
                            all[name] = name;
                        }
                    SpareCopies started = rig.app(older);
                    CHECK(rig.rename(isJustStarted ? started : runs, older, "Songs/Bus.rib", to, contents));
                    CHECK(rig.copies().size() == all.size());
                    CHECK(rig.askedAt(older).empty());
                    rig.app(older).tidy();
                    CHECK(rig.copies().size() == all.size());

                    rig.deleteFolder(older.folder);
                    CHECK(rig.bringAllBack(newer).empty());
                    CHECK(rig.songsIn(newer.folder) == all);
                }
}

TEST_CASE("spare copies: a song is renamed again and again, and no old state stays among the copies")
{
    Rig rig;
    rig.isOnRemovableDrive = [](const fs::path&) { return true; };
    SpareCopies app = rig.app(onStick); // On a drive without a number, only the app itself knows its own copies.
    CHECK(rig.save(app, onStick, "Songs/Bus 0.rib", "state 0"));
    for (int turn = 1; turn <= 5; ++turn) {
        const auto name = [](int number) { return "Songs/Bus " + std::to_string(number) + ".rib"; };
        CHECK(rig.rename(app, onStick, name(turn - 1), name(turn), "state " + std::to_string(turn)));
        CHECK(rig.copies() == Names{"state " + std::to_string(turn)});
    }
}

TEST_CASE("spare copies: another song has the old name before the copies hear that the first one was renamed")
{
    for (const bool isInOrder : {true, false})
        for (const std::string others : {"car", "bus"}) { // Also one with the same content.
            CAPTURE(isInOrder);
            CAPTURE(others);
            Rig rig;
            SpareCopies app = rig.app(older);
            CHECK(rig.save(app, older, "Songs/Bus.rib", "bus"));
            const auto last = rig.renameOnDisk(older, "Songs/Bus.rib", "Songs/Late bus.rib", "bus with a roof");
            rig.put(older, "Songs/Bus.rib", others);
            const auto hearOfRename = [&] {
                CHECK(app.renamed(older.at("Songs/Bus.rib"), older.at("Songs/Late bus.rib"), last,
                                  checksumOf("bus with a roof")));
            };
            if (isInOrder)
                hearOfRename();
            CHECK(app.keep(older.at("Songs/Bus.rib"), {}, checksumOf(others)));
            if (!isInOrder)
                hearOfRename();
            CHECK(rig.askedAt(older).empty());
            const Songs all{{"Songs/Bus.rib", others}, {"Songs/Late bus.rib", "bus with a roof"}};
            CHECK(rig.songsIn(older.folder) == all);
            rig.deleteFolder(older.folder);
            CHECK(rig.bringAllBack(newer).empty());
            CHECK(rig.songsIn(newer.folder) == all);
        }
}

TEST_CASE("spare copies: a song gets the name of one that somebody has deleted in Explorer, and that copy is put aside")
{
    for (const std::string lost : {"tram", "bus"}) { // Also one that is the same.
        CAPTURE(lost);
        Rig rig;
        SpareCopies app = rig.app(older);
        for (const std::string name : {"Songs/Bus.rib", "Songs/Tram.rib", "Songs/Car.rib", "Songs/Bike.rib"})
            CHECK(rig.save(app, older, name, name == "Songs/Bus.rib" ? "bus" : name == "Songs/Tram.rib" ? lost : name));
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        CHECK(rig.rename(app, older, "Songs/Bus.rib", "Songs/Tram.rib", "bus with a roof"));
        CHECK(rig.copies(spare / "missing") == (lost == "tram" ? Names{"tram"} : Names{}));
        CHECK(rig.askedAt(older).empty());
        rig.deleteFolder(older.folder);
        rig.bringAllBack(newer);
        CHECK(rig.songsIn(newer.folder)["Songs/Tram.rib"] == "bus with a roof");
    }
}

TEST_CASE("spare copies: the stick is another one by the time that the copies hear of the rename")
{
    Rig rig;
    rig.disk.driveNumbers["/e"] = "first stick";
    rig.disk.restart();
    SpareCopies app = rig.app(onStick);
    CHECK(rig.save(app, onStick, "Songs/Bus.rib", "bus"));
    const HomeThen then{markOf(rig.disk, onStick.folder), "first stick"};
    const auto last = rig.renameOnDisk(onStick, "Songs/Bus.rib", "Songs/Late bus.rib", "bus with a roof");
    rig.disk.driveNumbers["/e"] = "second stick";
    const auto hear = [&] {
        return app.renamed(onStick.at("Songs/Bus.rib"), onStick.at("Songs/Late bus.rib"), last,
                           checksumOf("bus with a roof"), then);
    };
    const Songs before = rig.songsIn(spare);
    CHECK(!hear());
    CHECK(rig.songsIn(spare) == before);
    rig.disk.driveNumbers["/e"] = "first stick";
    CHECK(hear());
    CHECK(rig.copies() == Names{"bus with a roof"});
}

TEST_CASE("spare copies: the copy of a save is half in its place when the song is renamed")
{
    const std::string from = "Songs/Bus.rib";
    const std::string to = "Songs/Late bus.rib";
    Rig ready;
    for (const std::string name : {"Songs/Car.rib", "Songs/Tram.rib", from.c_str(), to.c_str()})
        CHECK(ready.save(older, name, name));
    for (const std::string& saved : {from, to}) { // The other song goes after that.
        const auto save = [&](Rig& rig, SpareCopies& app, const std::function<void()>& prepare) {
            app.start();
            rig.disk.restart();
            prepare();
            return rig.save(app, older, saved, "a new state");
        };
        Rig whole = ready;
        SpareCopies wholeApp = whole.app(older);
        CHECK(save(whole, wholeApp, [] {}));
        for (int call = 1; call <= whole.disk.calls(); ++call) {
            CAPTURE(saved);
            CAPTURE(whole.disk.call(call));
            Rig rig = ready;
            SpareCopies app = rig.app(older);
            save(rig, app, [&] { rig.disk.failFrom(call, DiskResult::inUse); });
            rig.disk.repair();
            rig.disk.takeAway(older.at(to));
            CHECK(rig.rename(app, older, from, to, "bus with a roof"));
            for (const fs::path& file : rig.disk.filesIn(spare / "kept"))
                CHECK((Rig::isSong(file) || file.filename() == "about-this-folder.txt"));
            CHECK(rig.askedAt(older).empty());
            CHECK(rig.songsIn(spare / "kept" / markOf(rig.disk, older.folder)) == rig.songsIn(older.folder));
        }
    }
}

TEST_CASE("spare copies: the app cannot read its list of home folders when a song is renamed, so no copy changes")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    SpareCopies app = rig.app(older);
    const Songs before = rig.songsIn(spare);
    rig.disk.failEvery("read", "homes", DiskResult::inUse);
    CHECK(!rig.rename(app, older, "Songs/Bus.rib", "Songs/Late bus.rib", "bus with a roof"));
    CHECK(rig.songsIn(spare) == before);
    rig.disk.repair();
    CHECK(app.renamed(older.at("Songs/Bus.rib"), older.at("Songs/Late bus.rib"), checksumOf("bus"),
                      checksumOf("bus with a roof")));
    CHECK(rig.copies() == Names{"bus with a roof"});
}

TEST_CASE("spare copies: a song gets another name, and the app is stopped or a call fails anywhere")
{
    const std::string from = "Songs/Bus.rib";
    const std::string to = "Songs/Late bus.rib";
    Rig ready;
    for (const std::string name : {"Songs/Car.rib", from.c_str(), to.c_str()})
        CHECK(ready.save(older, name, name));
    ready.disk.takeAway(older.at(to)); // Another song had this name.
    const auto last = ready.renameOnDisk(older, from, to, "bus with a roof");
    const Songs songs = ready.songsIn(older.folder);
    const fs::path kept = spare / "kept" / markOf(ready.disk, older.folder);
    ready.disk.restart();
    const auto hear = [&](Rig& rig) {
        SpareCopies app = rig.app(older);
        return app.renamed(older.at(from), older.at(to), last, checksumOf("bus with a roof"));
    };
    const auto then = [&](Rig& rig) {
        const auto hasCopyOf = [&](const std::string& contents) { // Perhaps with an ending more.
            return std::ranges::any_of(rig.disk.filesIn(spare),
                                       [&](const fs::path& file) { return rig.disk.at(file) == contents; });
        };
        CHECK(hasCopyOf("Songs/Car.rib"));
        CHECK(hasCopyOf(to));
        CHECK((hasCopyOf(from) || hasCopyOf("bus with a roof")));
        CHECK(hear(rig)); // The app tries again.
        CHECK(rig.songsIn(kept) == songs);
        CHECK(rig.copies(spare / "missing") == Names{to});
        CHECK(rig.copies(spare / "lost").empty());
        CHECK(rig.songsIn(older.folder) == songs);
    };
    const auto work = [&](Rig& rig) { static_cast<void>(hear(rig)); };
    withTroubleAtEachCall(ready, work, then);
    withOneFailure(ready, work, then);
}

TEST_CASE("spare copies: to save in the folder of another copy of the app does not count as going back to it")
{
    Rig rig;
    for (const char* name : {"bus", "car"})
        REQUIRE(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    // It has come from an even older one.
    REQUIRE(addToFolderNote(rig.disk, older.folder, knownLine({}, {checksumOf("bus")})) == DiskResult::done);
    REQUIRE(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.app(newer).tidy();
    REQUIRE(rig.deleteInApp(newer, "Songs/car.rib"));
    SpareCopies there = rig.app(older);
    there.isOfAnotherCopy = true;
    CHECK(rig.save(there, older, "Songs/bus.rib", "bus with a roof"));
    CHECK(rig.copies(spare / "missing") == Names{"car"});
    SUBCASE("the folder in use is gone, with the old state")
    {
        rig.deleteFolder(newer.folder);
        CHECK(rig.askedAt(moved) == Names{"Songs/bus.rib"});
    }
    SUBCASE("that folder is gone, with a song that was deleted in the one in use")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/bus.rib"});
    }
}

TEST_CASE("spare copies: another song replaces one in the folder of another copy, and an even older one had it, too")
{
    Rig rig;
    const HomeOfSongs oldest{computer / "user" / "Downloads" / "App 0"};
    REQUIRE(rig.save(oldest, "Songs/Bus.rib", "bus"));
    REQUIRE(BringOver(rig.disk, older, user).bringAll(oldest).isComplete);
    rig.app(older).tidy();
    SpareCopies there = rig.app(older);
    there.isOfAnotherCopy = true;
    CHECK(rig.save(there, older, "Songs/Bus.rib", "car"));
    rig.deleteFolder(oldest.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"}); // Nobody has said anything about this one.
}

TEST_CASE("spare copies: the first copy from the folder of another copy of the app, and a call fails")
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(newer, "Songs/Car.rib", "car"));
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.disk.restart();
    };
    const auto openThere = [](Rig& rig, bool isOnlyOurs) {
        auto app = std::make_unique<SpareCopies>(rig.disk, spare, HomeOfSongs{older.folder, isOnlyOurs}, user);
        app->isOfAnotherCopy = true;
        return app;
    };
    for (const bool isOnlyOurs : {false, true}) {
        CAPTURE(isOnlyOurs);
        Rig whole;
        prepare(whole);
        CHECK(openThere(whole, isOnlyOurs)->keep(older.at("Songs/Bus.rib"), {}));
        for (int call = 0; call <= whole.disk.calls(); ++call) {
            CAPTURE(call);
            Rig rig;
            prepare(rig);
            const auto app = openThere(rig, isOnlyOurs);
            if (call > 0)
                rig.disk.failFrom(call, DiskResult::inUse);
            static_cast<void>(app->keep(older.at("Songs/Bus.rib"), {}));
            rig.disk.repair();
            CHECK(app->keep(older.at("Songs/Bus.rib"), {})); // The app tries again.
            const auto row = UsedFolders(rig.disk, spare / "homes").newestFirst();
            REQUIRE(row);
            REQUIRE(row->size() == 2);
            CHECK(row->front().home.folder == newer.folder);
            CHECK(row->back().turn == 1);
            rig.deleteFolder(older.folder);
            CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
        }
    }
}

TEST_CASE("spare copies: a song that somebody has deleted is saved again, and a call fails")
{
    const auto prepare = [](Rig& rig) {
        for (const char* name : {"A", "B"})
            REQUIRE(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
        REQUIRE(rig.deleteInApp(older, "Songs/A.rib"));
        rig.put(older, "Songs/A.rib", "A");
        rig.disk.restart();
    };
    Rig whole;
    prepare(whole);
    CHECK(whole.app(older).keep(older.at("Songs/A.rib"), {}));
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        CAPTURE(whole.disk.call(call));
        Rig rig;
        prepare(rig);
        SpareCopies app = rig.app(older);
        rig.disk.failFrom(call, DiskResult::inUse);
        static_cast<void>(app.keep(older.at("Songs/A.rib"), {}));
        rig.disk.repair();
        CHECK(app.keep(older.at("Songs/A.rib"), {})); // The app tries again.
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer).size() == 2);
    }
}

TEST_CASE("spare copies: as the app makes them, a missing song stays longer than 30 days")
{
    Rig rig;
    const auto app = [&] { // Unlike the rig, the app does not touch the switch for the 30 days.
        SpareCopies copies(rig.disk, spare, older, user);
        copies.today = [&] { return rig.today; };
        return copies;
    };
    for (const char* name : {"Bus", "Car", "Tram"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    app().tidy();
    CHECK(rig.copies(spare / "missing") == Names{"Bus"});
    rig.today += std::chrono::days(40);
    app().tidy();
    CHECK(rig.copies(spare / "missing") == Names{"Bus"});
}

TEST_CASE("spare copies: a song that somebody deleted in Explorer is not offered when an older folder with it goes")
{
    Rig rig;
    for (const HomeOfSongs& home : {older, newer})
        for (const char* name : {"Bus", "Car", "Ship", "Tram"})
            CHECK(rig.save(home, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    CHECK(rig.askedAt(newer).empty());
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
    CHECK(std::ranges::count(rig.copies(), "Bus") > 0);
}

TEST_CASE("spare copies: a song was gone and came back, and nobody is asked about it once it is deleted in the app")
{
    Rig rig;
    for (const char* name : {"Bus", "Car", "Tram"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    SUBCASE("somebody had deleted it in Explorer")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        CHECK(rig.askedAt(older).empty());
        rig.put(older, "Songs/Bus.rib", "Bus");
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        CHECK(rig.askedAt(older).empty());
    }
    SUBCASE("the whole Songs folder was gone")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older).size() == 3);
        rig.put(older, "Songs/Bus.rib", "Bus");
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        Names asked = rig.askedAt(older);
        std::ranges::sort(asked);
        CHECK(asked == Names{"Songs/Car.rib", "Songs/Tram.rib"});
    }
    CHECK(rig.copies() == Names{"Bus", "Car", "Tram"}); // Its copy stays, once.
    CHECK(rig.copies(spare / "missing") == Names{"Bus"});
}

TEST_CASE("spare copies: a missing song without a question stays for 30 days")
{
    Rig rig;
    rig.removesByItself = true;
    for (const char* name : {"A", "B", "C", "D"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    CHECK(rig.save(newer, "Songs/A.rib", "another A"));
    CHECK(rig.save(newer, "Songs/E.rib", "E"));
    CHECK(rig.save(newer, "Songs/F.rib", "F"));
    rig.disk.takeAway(older.at("Songs/A.rib"));
    rig.app(older).tidy();
    rig.disk.takeAway(newer.at("Songs/A.rib")); // On the same day, and it has the same name.
    rig.app(newer).tidy();
    CHECK(rig.songsIn(spare / "missing") ==
          Songs{{"2027-01-05/Songs/A.rib", "A"}, {"2027-01-05 2/Songs/A.rib", "another A"}});
    rig.today += std::chrono::days(3);
    rig.disk.takeAway(older.at("Songs/B.rib"));
    rig.app(older).tidy();
    CHECK(rig.disk.has(spare / "missing" / "2027-01-08" / "Songs" / "B.rib"));

    rig.today += std::chrono::days(26); // 29 since the first ones.
    rig.app(older).tidy();
    CHECK(rig.copies(spare / "missing") == Names{"A", "B", "another A"});
    rig.today += std::chrono::days(1);
    rig.app(newer).tidy();
    CHECK(rig.copies(spare / "missing") == Names{"B"});
    CHECK(rig.disk.filesIn(spare / "missing" / "2027-01-05").empty());
    rig.today += std::chrono::days(3);
    rig.app(newer).tidy();
    CHECK(rig.disk.filesIn(spare / "missing").empty());
    // The clock was wrong when it was noted. Then it stays.
    rig.today += std::chrono::days(400);
    CHECK(rig.save(newer, "Songs/G.rib", "G"));
    CHECK(rig.save(newer, "Songs/H.rib", "H"));
    rig.disk.takeAway(newer.at("Songs/F.rib"));
    rig.app(newer).tidy();
    rig.today -= std::chrono::days(400);
    rig.app(newer).tidy();
    CHECK(rig.copies(spare / "missing") == Names{"F"});
}

TEST_CASE("spare copies: a deleted song counts until somebody goes back to an older folder that has it")
{
    enum class How { inApp, inExplorer, changed, changedWithoutCopy };
    enum class Then { nothing, look, goBack };
    for (const How how : {How::inApp, How::inExplorer, How::changed, How::changedWithoutCopy})
        for (const Then then : {Then::nothing, Then::look, Then::goBack}) {
            CAPTURE(static_cast<int>(how));
            CAPTURE(static_cast<int>(then));
            Rig rig;
            for (const char* name : {"A", "B", "C", "D"})
                CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
            CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
            if (how != How::changedWithoutCopy)
                rig.app(newer).tidy();
            if (how == How::inApp)
                CHECK(rig.deleteInApp(newer, "Songs/A.rib"));
            else if (how == How::inExplorer)
                rig.disk.takeAway(newer.at("Songs/A.rib"));
            else
                CHECK(rig.save(newer, "Songs/A.rib", "A with a roof"));
            rig.app(newer).tidy();
            if (then == Then::look)
                rig.bringAllBack(older);
            if (then == Then::goBack)
                CHECK(rig.save(older, "Songs/New.rib", "new"));
            rig.deleteFolder(newer.folder);
            rig.deleteFolder(older.folder);
            rig.bringAllBack(moved);
            // After Explorer, A is in the question with the rest, because nobody has said that it can go.
            const bool isAskedAbout = how == How::inExplorer || then == Then::goBack;
            CHECK(countOf(rig.songsIn(moved.folder), "A") == (isAskedAbout ? 1 : 0));
            for (const char* name : {"B", "C", "D"})
                CHECK(countOf(rig.songsIn(moved.folder), name) == 1);
        }
}

TEST_CASE("spare copies: somebody deletes songs in an old release, and the newer one keeps them")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.app(newer).tidy();
    rig.bringAllBack(older); // It is only started again.
    CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
    rig.disk.takeAway(older.at("Songs/Tram.rib"));
    CHECK(rig.askedAt(newer).empty());
    rig.deleteFolder(newer.folder);
    Names asked = rig.askedAt(moved);
    std::ranges::sort(asked);
    CHECK(asked == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
}

TEST_CASE("spare copies: one of two equal songs is deleted")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Copy of bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    Names putAside;
    SUBCASE("in the app")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        putAside = {"bus"};
    }
    SUBCASE("in Explorer") { rig.disk.takeAway(older.at("Songs/Bus.rib")); }
    SUBCASE("or changed")
    {
        REQUIRE(addToFolderNote(rig.disk, older.folder, knownLine({}, {checksumOf("bus")})) == DiskResult::done);
        CHECK(rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    }
    CHECK(rig.askedAt(older).empty());
    CHECK(rig.copies(spare / "missing") == putAside);
    rig.deleteFolder(older.folder);
    rig.bringAllBack(newer);
    CHECK(countOf(rig.songsIn(newer.folder), "bus") == 1);
}

TEST_CASE("spare copies: somebody empties the Songs folder")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tram.rib", "tram"));
    CHECK(rig.save(older, "Sounds/Bass.bit", "bass"));
    const Songs all = rig.songsIn(older.folder);
    rig.deleteFolder(older.at("Songs"));
    rig.makeFolder(older.at("Songs"));
    SUBCASE("only that one") { CHECK(rig.askedAt(older) == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib"}); }
    SUBCASE("and the Sounds folder")
    {
        rig.disk.takeAway(older.at("Sounds/Bass.bit"));
        CHECK(rig.askedAt(older).size() == 3);
    }
    SUBCASE("and another copy of the app starts first") { CHECK(rig.askedAt(newer).size() == 2); }
    rig.app(older).tidy(); // After "Later".
    CHECK(rig.bringAllBack(older).empty());
    CHECK(rig.songsIn(older.folder) == all);
}

TEST_CASE("spare copies: somebody gives the Songs folder another name")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.at("Songs"));
    rig.put(older, "Songs of 2026/Bus.rib", "bus");
    rig.put(older, "Songs of 2026/Tram.rib", "tram");
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    SUBCASE("they come back, and the others stay where they are")
    {
        CHECK(rig.bringAllBack(older).empty());
        CHECK(rig.songsIn(older.folder).size() == 4);
        CHECK(rig.askedAt(older).empty());
    }
    SUBCASE("the folder gets its old name again")
    {
        rig.deleteFolder(older.at("Songs of 2026"));
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.put(older, "Songs/Tram.rib", "tram");
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"bus", "tram"});
    }
}

TEST_CASE("spare copies: a drive is out for two months")
{
    Rig rig;
    const Names all{"bus", "car", "tram"};
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    rig.disk.removedDrives.insert(fs::path("/") / "e");
    for (int week = 0; week < 9; ++week) {
        rig.today += std::chrono::days(7);
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies() == all);
    }
    rig.disk.removedDrives.clear();
    CHECK(rig.askedAt(older).empty());
    SUBCASE("everything is there again") {}
    SUBCASE("meanwhile somebody has deleted a folder on it")
    {
        rig.deleteFolder(onStick.folder);
        CHECK(rig.askedAt(older).size() == 2);
    }
    rig.app(older).tidy();
    CHECK(rig.copies() == all);
}

TEST_CASE("spare copies: the Songs folder is deleted while the app runs, and the app makes it again")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car", "Boat"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    SpareCopies app = rig.app(older);
    app.start();
    rig.deleteFolder(older.at("Songs"));
    Names expected{"Songs/Boat.rib", "Songs/Bus.rib", "Songs/Car.rib", "Songs/Tram.rib"};
    Names missing;
    SUBCASE("without a song, such as for a window in which somebody chooses a file")
    {
        rig.makeFolder(older.at("Songs"));
        app.tidy();
    }
    SUBCASE("somebody saves the open song there")
    {
        CHECK(rig.save(app, older, "Songs/Bus.rib", "bus with a roof"));
        std::erase(expected, "Songs/Bus.rib"); // It is there. Its last state is kept for a while.
        missing = {"Bus"};
    }
    SUBCASE("somebody saves a new song there")
    {
        CHECK(rig.save(app, older, "Songs/New.rib", "new"));
    }
    SUBCASE("somebody saves several songs there")
    {
        for (const char* name : {"Bus", "Tram", "Car"})
            CHECK(rig.save(app, older, "Songs/" + std::string(name) + ".rib", name));
        app.tidy();
        expected = {"Songs/Boat.rib"};
    }
    Names asked = rig.askedAt(older);
    std::ranges::sort(asked);
    CHECK(asked == expected);
    CHECK(rig.copies(spare / "missing") == missing);
}

TEST_CASE("spare copies: the whole home folder is deleted while the app runs, and the open song is saved again")
{
    for (const int songs : {1, 2, 5})
        for (const bool isChanged : {false, true}) {
            CAPTURE(songs);
            CAPTURE(isChanged);
            Rig rig;
            for (int number = 0; number < songs; ++number)
                CHECK(rig.save(older, "Songs/" + std::to_string(number) + ".rib", "song " + std::to_string(number)));
            SpareCopies app = rig.app(older);
            app.start();
            rig.deleteFolder(older.folder);
            CHECK(rig.save(app, older, "Songs/0.rib", isChanged ? "changed" : "song 0"));
            const Names asked = rig.askedAt(older);
            CHECK(asked.size() == static_cast<std::size_t>(songs - 1));
            CHECK(std::ranges::find(asked, "Songs/0.rib") == asked.end());
            rig.bringAllBack(older);
            CHECK(rig.songsIn(older.folder).size() == static_cast<std::size_t>(songs));
            // Nobody can tell whether it is still the same song, so its last state stays for a while.
            CHECK(rig.copies(spare / "missing") == (isChanged ? Names{"song 0"} : Names{}));
        }
}

TEST_CASE("spare copies: a song gets the name of one that was deleted a moment ago")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car", "Boat"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    SpareCopies app = rig.app(older);
    app.start();
    SUBCASE("in Explorer")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        SUBCASE("and then in the app") { CHECK(rig.save(app, older, "Songs/Bus.rib", "a new bus")); }
        SUBCASE("in Explorer, too")
        {
            rig.put(older, "Songs/Bus.rib", "a new bus");
            app.tidy();
        }
        CHECK(rig.songsIn(spare / "missing") == Songs{{"2027-01-05/Songs/Bus.rib", "Bus"}});
        CHECK(rig.copies() == Names{"Boat", "Bus", "Car", "Tram", "a new bus"});
        // It is only an old state now, so the app does not ask about two songs with this name.
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer).size() == 4);
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(rig.songsIn(newer.folder).at("Songs/Bus.rib") == "a new bus");
        CHECK(rig.copies(spare / "missing") == Names{"Bus"});
    }
    SUBCASE("in the app")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        CHECK(rig.save(app, older, "Songs/Bus.rib", "a new bus"));
        CHECK(rig.copies(spare / "kept") == Names{"Boat", "Car", "Tram", "a new bus"});
        CHECK(rig.copies(spare / "missing") == Names{"Bus"});
    }
}

TEST_CASE("spare copies: a song is deleted in the app that had the name of a lost one")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car", "Boat"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    SpareCopies app = rig.app(older);
    app.start();
    const fs::path file = older.at("Songs/Bus.rib"); // Somebody has put another one there in Explorer.
    rig.disk.takeAway(file);
    const Checksum newOne = checksumOf("a new bus");
    SUBCASE("while the app runs") { CHECK(app.forget(file, newOne)); }
    SUBCASE("as the first thing after a start") { CHECK(rig.app(older).forget(file, newOne)); }
    SUBCASE("while nobody can read the copy")
    {
        rig.disk.failEvery("read", "Bus", DiskResult::inUse);
        CHECK(app.forget(file, newOne)); // It is only put aside.
        rig.disk.repair();
    }
    CHECK(rig.songsIn(spare / "missing") == Songs{{"2027-01-05/Songs/Bus.rib", "Bus"}});
    CHECK(rig.copies() == Names{"Boat", "Bus", "Car", "Tram"});
}

TEST_CASE("spare copies: the app stops while songs come back, and their folder is deleted again" *
          doctest::test_suite("slow") * doctest::skip())
{
    const Names all{"Bus", "Tram", "Car"};
    Rig ready;
    for (const std::string& name : all)
        CHECK(ready.save(older, "Songs/" + name + ".rib", name));
    ready.deleteFolder(older.at("Songs"));
    ready.disk.restart();
    Rig whole = ready;
    whole.bringAllBack(older);
    for (const auto& [call, moment] : whole.disk.stops()) {
        CAPTURE(call);
        CAPTURE(whole.disk.call(call));
        Rig rig = ready;
        rig.disk.stopAt(call, moment);
        CHECK_THROWS_AS(rig.bringAllBack(older), Stopped);
        rig.disk.restart();
        rig.disk.killApp();
        rig.deleteFolder(older.at("Songs"));
        rig.bringAllBack(older);
        for (const std::string& song : all)
            CHECK(countOf(rig.songsIn(older.folder), song) == 1);
    }
}

TEST_CASE("spare copies: somebody moves a song to a newer folder by hand, and then that folder is gone")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"}) {
        rig.put(moved, "Songs/" + std::string(name) + ".rib", name);
        CHECK(rig.save(moved, "Songs/" + std::string(name) + ".rib", name));
    }
    CHECK(BringOver(rig.disk, older, user).bringAll(moved).isComplete); // So its note has the songs, too.
    rig.app(older).tidy();
    rig.deleteFolder(moved.folder);
    rig.app(older).tidy();
    CHECK(rig.save(newer, "Songs/New.rib", "new"));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.put(newer, "Songs/Bus.rib", "Bus");
    rig.bringAllBack(newer);
    rig.deleteFolder(newer.folder);
    Names asked = rig.askedAt(older);
    std::ranges::sort(asked);
    CHECK(asked == Names{"Songs/Bus.rib", "Songs/New.rib"});
}

TEST_CASE("spare copies: a copy of a whole home folder has spare copies of its own")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.app(older).tidy();
    for (const fs::path& file : rig.disk.filesIn(older.folder)) // In Explorer.
        rig.put(moved, Rig::nameIn(file, older.folder), *rig.disk.at(file));
    CHECK(rig.askedAt(moved).empty());
    rig.app(moved).tidy();
    CHECK(rig.save(moved, "Songs/New.rib", "new"));
    CHECK(rig.save(moved, "Songs/Bus.rib", "bus with a roof")); // The other one has its own state.
    CHECK(rig.askedAt(older).empty());
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus", "bus with a roof", "new", "tram", "tram"});
    SUBCASE("the copy goes")
    {
        rig.deleteFolder(moved.folder);
        Names asked = rig.askedAt(older);
        std::ranges::sort(asked);
        CHECK(asked == Names{"Songs/Bus.rib", "Songs/New.rib"});
    }
    SUBCASE("the first one goes")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib"});
    }
}

TEST_CASE("spare copies: a folder is deleted, comes back and is deleted again without a start in it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    const auto files = rig.disk.files;
    const auto folders = rig.disk.folders;
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).size() == 2);
    for (const auto& [path, file] : files)
        if (Rig::isIn(path, older.folder))
            rig.disk.files[path] = file;
    rig.disk.folders.insert(folders.begin(), folders.end());
    CHECK(rig.askedAt(newer).empty());
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"bus", "tram"});
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).size() == 2);
}

TEST_CASE("spare copies: the app is stopped while it writes a copy, and once that is complete, it stays")
{
    const std::string newest = "bus with a roof";
    for (const bool hasOlderCopy : {true, false}) {
        const auto prepare = [&](Rig& rig) {
            REQUIRE(rig.save(older, "Songs/Tram.rib", "tram"));
            if (hasOlderCopy)
                REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
            rig.put(older, "Songs/Bus.rib", newest);
            rig.disk.restart();
        };
        const auto keep = [&](Rig& rig) {
            const auto last = hasOlderCopy ? std::optional(checksumOf("bus")) : std::nullopt;
            return rig.app(older).keep(older.at("Songs/Bus.rib"), last, checksumOf(newest));
        };
        const auto isComplete = [&](const Rig& rig) {
            const auto files = rig.disk.filesIn(spare);
            return std::ranges::any_of(files, [&](const fs::path& file) {
                return rig.disk.at(file) == newest && file.extension() != ".begun";
            });
        };
        Rig whole;
        prepare(whole);
        CHECK(keep(whole));
        int timesComplete = 0;
        for (int call = 1; call <= whole.disk.calls(); ++call)
            for (const Moment moment : {Moment::before, Moment::during, Moment::after})
                for (const DiskResult nextRename : {DiskResult::done, DiskResult::inUse}) {
                    CAPTURE(hasOlderCopy);
                    CAPTURE(whole.disk.call(call));
                    CAPTURE(static_cast<int>(moment));
                    Rig rig;
                    prepare(rig);
                    rig.disk.stopAt(call, moment);
                    CHECK_THROWS_AS(static_cast<void>(keep(rig)), Stopped);
                    rig.disk.restart();
                    rig.disk.killApp();
                    const bool wasComplete = isComplete(rig);
                    rig.disk.takeAway(older.at("Songs/Bus.rib")); // In Explorer.
                    if (nextRename != DiskResult::done) { // Such as a virus scanner that has it open.
                        rig.disk.failEvery("rename", "Bus.rib", nextRename);
                        rig.app(older).start();
                        rig.disk.repair();
                    }
                    rig.app(older).start();
                    rig.app(older).tidy();
                    const Names copies = rig.copies();
                    const bool isThere = std::ranges::find(copies, newest) != copies.end();
                    timesComplete += wasComplete;
                    CHECK(isThere == wasComplete);
                    CHECK((isThere || !hasOlderCopy || std::ranges::find(copies, "bus") != copies.end()));
                    CHECK(std::ranges::find(copies, "tram") != copies.end());
                }
        CHECK(timesComplete > 6);
    }
}

TEST_CASE("spare copies: the app is stopped while it replaces a copy, and the new one is gone: the last one is back")
{
    Rig rig;
    REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.put(older, "Songs/Bus.rib", "bus with a roof");
    const fs::path copy = spare / "kept" / markOf(rig.disk, older.folder) / "Songs" / "Bus.rib";
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == copy)
            throw Stopped{};
    };
    CHECK_THROWS_AS(static_cast<void>(rig.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus"))), Stopped);
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    REQUIRE(!rig.disk.has(copy));
    for (const fs::path& file : rig.disk.filesIn(spare))
        if (rig.disk.at(file) == "bus with a roof")
            rig.disk.takeAway(file);
    rig.deleteFolder(older.folder);
    SUBCASE("at once") {}
    SUBCASE("only the start after that can give it its name")
    {
        rig.disk.failEvery("rename", "Bus.rib", DiskResult::inUse);
        rig.app(newer).start();
        rig.app(newer).tidy();
        rig.disk.repair();
    }
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
    CHECK(rig.copies() == Names{"bus"});
}

TEST_CASE("spare copies: replacing a copy was stopped, and one look fails at the next start: nothing that is left goes")
{
    Rig ready;
    REQUIRE(ready.save(older, "Songs/Bus.rib", "bus"));
    ready.put(older, "Songs/Bus.rib", "bus with a roof");
    const fs::path copy = spare / "kept" / markOf(ready.disk, older.folder) / "Songs" / "Bus.rib";
    ready.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == copy)
            throw Stopped{};
    };
    CHECK_THROWS_AS(static_cast<void>(ready.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus"))), Stopped);
    ready.disk.beforeCall = {};
    std::string left = "bus with a roof";
    SUBCASE("both states are there") {}
    SUBCASE("only the last one is there")
    {
        for (const fs::path& file : ready.disk.filesIn(spare))
            if (ready.disk.at(file) == left)
                ready.disk.takeAway(file);
        left = "bus";
    }
    ready.deleteFolder(older.folder);
    ready.disk.restart();
    ready.disk.killApp();
    const auto start = [](Rig& rig) {
        rig.app(newer).start();
        rig.app(newer).tidy();
    };
    const auto isStillOffered = [&](Rig& rig) {
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
        CHECK(std::ranges::count(rig.copies(), left) == 1); // The last one can stay a little longer.
    };
    withOneFailure(ready, start, isStillOffered);
    withTroubleAtEachCall(ready, start, isStillOffered);
}

TEST_CASE("spare copies: a damaged song does not replace a good copy")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "a whole bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "a whole tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "a whole car"));
    rig.put(older, "Songs/Bus.rib", "");
    rig.put(older, "Songs/Tram.rib", "a who");
    rig.put(older, "Songs/Car.rib", "a whole car with a roof");
    SpareCopies app = rig.app(older);
    app.isWhole = [](const std::string& name, const std::string& contents) {
        CHECK(name.starts_with("Songs/"));
        return contents.starts_with("a whole ");
    };
    app.tidy();
    const auto kept = [&] { return rig.copies(spare / "kept"); };
    CHECK(kept() == Names{"a whole bus", "a whole car with a roof", "a whole tram"});
    CHECK(rig.copies(spare / "missing") == Names{"a whole car"}); // The app did not make the new state.
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).size() == 3);
    // Without that question, only an empty file is damaged.
    rig.bringAllBack(newer);
    rig.put(newer, "Songs/Bus.rib", "");
    rig.app(newer).tidy();
    CHECK(kept() == Names{"a whole bus", "a whole car with a roof", "a whole tram"});
}

TEST_CASE("spare copies: songs that are only in the cloud are not gone, and nobody fetches them")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    int fetched = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        fetched += kind == "read" && rig.disk.onlyInCloud.contains(path) ? 1 : 0;
    };
    SUBCASE("with another name, as before macOS 14")
    {
        for (const char* name : {"Bus", "Tram"}) {
            rig.disk.takeAway(older.at("Songs/" + std::string(name) + ".rib"));
            rig.put(older, "Songs/." + std::string(name) + ".rib.icloud", "nothing of the song");
        }
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"Bus", "Tram"});
        CHECK(rig.disk.filesIn(spare / "missing").empty());
    }
    SUBCASE("with their own names")
    {
        rig.put(older, "Songs/Bus.rib", "changed on another computer");
        rig.put(older, "Songs/New.rib", "new");
        for (const char* name : {"Bus", "Tram", "New"})
            rig.disk.onlyInCloud.insert(older.at("Songs/" + std::string(name) + ".rib"));
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"Bus", "Tram"});
    }
    SUBCASE("while one is saved and another one is deleted")
    {
        rig.put(older, "Songs/New.rib", "New");
        rig.disk.onlyInCloud.insert(older.at("Songs/New.rib"));
        SpareCopies app = rig.app(older);
        CHECK(rig.save(app, older, "Songs/Car.rib", "Car")); // It has the same size.
        SUBCASE("in the app")
        {
            rig.disk.takeAway(older.at("Songs/Car.rib"));
            CHECK(app.forget(older.at("Songs/Car.rib"), checksumOf("Car")));
            CHECK(rig.copies(spare / "kept") == Names{"Bus", "Tram"});
            CHECK(rig.copies(spare / "missing") == Names{"Car"});
        }
        SUBCASE("in Explorer")
        {
            rig.disk.takeAway(older.at("Songs/Car.rib"));
            rig.app(older).tidy();
            CHECK(rig.copies(spare / "missing") == Names{"Car"});
        }
    }
    SUBCASE("while somebody gives one another name")
    {
        const auto song = rig.disk.files.at(older.at("Songs/Bus.rib"));
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        rig.disk.files.insert({older.at("Songs/Ship.rib"), song});
        rig.disk.onlyInCloud.insert(older.at("Songs/Ship.rib"));
        CHECK(rig.askedAt(older).empty());
        CHECK(rig.songsIn(spare / "kept").size() == 2);
        CHECK(rig.disk.filesIn(spare / "missing").empty());
    }
    CHECK(fetched == 0);
    rig.disk.beforeCall = {};
}

TEST_CASE("spare copies: another song has the name now and is only in the cloud: the copy of the lost one stays")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.at("Songs"));
    CHECK(rig.askedAt(older).size() == 2);
    CHECK(rig.save(older, "Songs/Bus.rib", "new")); // Of the same size.
    rig.disk.onlyInCloud.insert(older.at("Songs/Bus.rib"));
    static_cast<void>(rig.askedAt(older));
    CHECK(std::ranges::count(rig.copies(), "bus") == 1);
    CHECK(std::ranges::count(rig.copies(), "new") == 1);
}

TEST_CASE("spare copies: a file in the cloud that only has the size of a lost song is not that song")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    const auto putInCloud = [&](const HomeOfSongs& home, const std::string& contents) {
        rig.put(home, "Songs/Cloud.rib", contents);
        rig.disk.onlyInCloud.insert(home.at("Songs/Cloud.rib"));
    };
    SUBCASE("a song or a sound joins the lost ones, and the others come back")
    {
        for (const char* name : {"Songs/Car.rib", "Sounds/Car.bit"}) {
            CAPTURE(name);
            Rig next = rig;
            next.deleteFolder(older.folder);
            next.put(newer, "Songs/Cloud.rib", "sky");
            next.disk.onlyInCloud.insert(newer.at("Songs/Cloud.rib"));
            const auto asked = next.start(newer);
            REQUIRE(asked);
            next.put(asked->lost.copies, name, "car");
            CHECK(next.app(newer).bringBack(*asked).isComplete);
            CHECK(next.copies(spare / "lost") == Names{"car"});
            CHECK(next.askedAt(newer) == Names{name});
        }
    }
    SUBCASE("a song cannot come back")
    {
        rig.deleteFolder(older.folder);
        putInCloud(newer, "blue");
        const auto asked = rig.start(newer);
        REQUIRE(asked);
        rig.disk.failEvery("make file", "Tram", DiskResult::full);
        const BroughtBack end = rig.app(newer).bringBack(*asked);
        REQUIRE(end.missing.size() == 1);
        CHECK(Rig::nameIn(end.missing[0].file, asked->lost.copies.folder) == "Songs/Tram.rib");
    }
    SUBCASE("the computer is offline, so nobody can tell")
    {
        rig.deleteFolder(older.folder);
        putInCloud(newer, "sky");
        rig.disk.failEvery("read", "Cloud", DiskResult::failed);
        CHECK(rig.askedAt(newer).size() == 2);
        rig.bringAllBack(newer);
        CHECK(rig.songsIn(newer.folder).size() == 3);
        CHECK(rig.copies(spare / "lost").empty());
    }
    SUBCASE("nobody wants the copies")
    {
        rig.deleteFolder(older.folder);
        putInCloud(newer, "sky");
        const auto asked = rig.start(newer);
        REQUIRE(asked);
        CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
        CHECK(rig.copies().empty());
        CHECK(rig.askedAt(newer).empty());
        // If it is the same song after all, its own copy must not count as deleted.
        GivenUp given(rig.disk, spare / "given-up");
        REQUIRE(given.read());
        CHECK(!given.why(checksumOf("bus"), 1));
        CHECK(given.why(checksumOf("tram"), 1) == GivenUp::Why::deleted);
    }
    SUBCASE("it has the date of another lost song")
    {
        putInCloud(older, "sky");
        rig.disk.files.at(older.at("Songs/Cloud.rib")).changed = rig.disk.files.at(older.at("Songs/Tram.rib")).changed;
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        CHECK(rig.askedAt(older).size() == 2);
    }
}

TEST_CASE("spare copies: when there is no room, those that are still in their folder go first")
{
    Rig rig;
    rig.removesByItself = true;
    rig.limit = 20;
    for (const char* name : {"A", "B", "C"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", std::string("old ") + name)); // 5 characters.
    rig.disk.takeAway(older.at("Songs/A.rib"));
    rig.app(older).tidy();
    REQUIRE(rig.copies(spare / "missing") == Names{"old A"});
    SUBCASE("then the missing ones, those that are missing longest first")
    {
        rig.today += std::chrono::days(2);
        CHECK(rig.save(older, "Songs/D.rib", "old D"));
        rig.disk.takeAway(older.at("Songs/B.rib"));
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"old A", "old B", "old C", "old D"});
        CHECK(rig.save(older, "Songs/E.rib", "old E"));
        CHECK(rig.copies() == Names{"old A", "old B", "old D", "old E"});
        CHECK(rig.save(newer, "Sounds/F.bit", "new F")); // A lost sound counts more than all of them.
        CHECK(rig.copies() == Names{"old A", "old B", "old D", "old E"});
        rig.limit = 25;
        CHECK(rig.save(newer, "Sounds/F.bit", "new F"));
        rig.limit = 20;
        rig.deleteFolder(newer.folder);
        CHECK(rig.askedAt(older) == Names{"Sounds/F.bit"});
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"new F", "old A", "old B", "old E"});
        rig.limit = 11;
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"new F", "old B"});
        rig.limit = 3;
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"new F"}); // The app still has to ask about it.
        CHECK(rig.askedAt(older) == Names{"Sounds/F.bit"});
    }
    SUBCASE("a large one keeps no smaller one away")
    {
        CHECK(rig.save(older, "Songs/Large.rib", "this is 17 long.."));
        CHECK(rig.copies() == Names{"old A", "old B", "old C"});
        rig.disk.restart();
        rig.app(older).tidy();
        for (int number = 1; number <= rig.disk.calls(); ++number)
            CHECK(!rig.disk.call(number).starts_with("make file"));
    }
}

TEST_CASE("spare copies: what was given up cannot be read or noted just now")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
    CHECK(rig.save(older, "Songs/Boat.rib", "Boat"));
    const Names copies{"Boat", "Car", "Tram"};
    CHECK(rig.copies(spare / "missing") == Names{"Bus"});
    SUBCASE("read")
    {
        rig.deleteFolder(older.folder);
        rig.disk.failEvery("read", "given-up", DiskResult::inUse);
        CHECK(rig.askedAt(newer).empty());
        rig.app(newer).tidy();
        CHECK(!rig.save(newer, "Songs/New.rib", "new"));
        CHECK(rig.copies(spare / "kept") == copies);
        rig.disk.repair();
        CHECK(rig.askedAt(newer).size() == 3);
    }
    SUBCASE("noted, for a missing one")
    {
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        rig.disk.failEvery("append", "given-up", DiskResult::full);
        SpareCopies app = rig.app(older);
        app.tidy();
        CHECK(rig.copies(spare / "kept") == copies);
        rig.disk.repair();
        app.tidy();
        CHECK(rig.copies(spare / "missing") == Names{"Bus", "Tram"});
    }
    SUBCASE("noted, for one that somebody deletes in the app")
    {
        rig.disk.failEvery("append", "given-up", DiskResult::full);
        CHECK(!rig.deleteInApp(older, "Songs/Tram.rib"));
        rig.disk.repair();
        CHECK(rig.copies(spare / "kept") == copies);
        CHECK(rig.app(older).forget(older.at("Songs/Tram.rib"), checksumOf("Tram"))); // The app tries again.
        CHECK(rig.copies(spare / "kept") == Names{"Boat", "Car"});
        CHECK(rig.copies(spare / "missing") == Names{"Bus", "Tram"});
    }
}

TEST_CASE("spare copies: the folder comes back while somebody still decides")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    const auto files = rig.disk.files;
    const auto folders = rig.disk.folders;
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).size() == 2);
    rig.app(newer).tidy(); // After "Later".
    for (const auto& [path, file] : files)
        if (Rig::isIn(path, older.folder))
            rig.disk.files[path] = file;
    rig.disk.folders.insert(folders.begin(), folders.end());
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.askedAt(older).empty());
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus", "tram"});
}

TEST_CASE("spare copies: the Songs folder goes while the app runs")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    SpareCopies app = rig.app(older);
    CHECK(!app.nextToBringBack());
    rig.deleteFolder(older.at("Songs"));
    app.tidy();
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: a computer gets only those songs from a stick that were saved on it")
{
    Rig rig;
    rig.put(onStick, "Songs/Tram.rib", "tram");
    SpareCopies app = rig.app(onStick);
    app.isOnRemovableDrive = [](const fs::path& folder) { return Rig::isIn(folder, fs::path("/") / "e"); };
    app.tidy();
    CHECK(rig.copies().empty());
    rig.put(onStick, "Songs/Bus.rib", "bus");
    REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
    CHECK(rig.deleteInApp(onStick, "Songs/Tram.rib")); // It never had a copy.
    CHECK(app.keep(onStick.at("Songs/Bus.rib"), {}));
    app.tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.put(onStick, "Songs/Band/Car.rib", "car");
    CHECK(rig.deleteInApp(onStick, "Songs/Band/Car.rib")); // And neither did its folder.
}

TEST_CASE("spare copies: no folder can be made for the lost ones, and the app does not try forever")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    SUBCASE("a link to nothing has its name") { rig.disk.links[spare / "lost"] = computer / "nothing"; }
    SUBCASE("a file has its name") { rig.disk.put(spare / "lost", "a file"); }
    CHECK(rig.askedAt(newer).empty());
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.disk.links.clear();
    rig.disk.takeAway(spare / "lost");
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: two apps start at the same moment, and one of them saves a song with the name of a lost one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.at("Songs"));
    std::unique_ptr<FolderLock> other;
    REQUIRE(rig.disk.lock(spare / "lock", other) == DiskResult::done);
    SpareCopies app = rig.app(older);
    app.start();
    CHECK(!app.nextToBringBack());
    CHECK(!rig.save(app, older, "Songs/Bus.rib", "a new bus"));
    CHECK(rig.copies() == Names{"bus"});
}

TEST_CASE("spare copies: a call fails while the lost ones get a place of their own" *
          doctest::test_suite("slow") * doctest::skip())
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
        REQUIRE(rig.save(older, "Songs/Band/Tram.rib", "tram"));
        REQUIRE(rig.save(newer, "Songs/Boat.rib", "boat"));
        rig.deleteFolder(older.at("Songs"));
        rig.disk.restart();
    };
    const auto saveNewBus = [](Rig& rig, SpareCopies& app) {
        rig.put(older, "Songs/Bus.rib", "a new bus");
        app.tidy();
        return app.keep(older.at("Songs/Bus.rib"), {});
    };
    const auto checkAll = [](Rig& rig, SpareCopies& app) {
        CHECK(app.keep(older.at("Songs/Bus.rib"), {})); // The app tries again.
        app.tidy();
        CHECK(rig.copies() == Names{"a new bus", "boat", "bus", "tram"});
        Names asked = rig.askedAt(older);
        std::ranges::sort(asked);
        CHECK(asked == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib"});
    };
    Rig whole;
    prepare(whole);
    SpareCopies first = whole.app(older);
    first.start();
    const int atTheStart = whole.disk.calls();
    CHECK(saveNewBus(whole, first));

    // The drive is full from some moment on, and has room again later.
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        CAPTURE(whole.disk.call(call));
        Rig rig;
        prepare(rig);
        SpareCopies app = rig.app(older);
        rig.disk.failFrom(call, DiskResult::full);
        app.start();
        saveNewBus(rig, app);
        rig.disk.repair();
        checkAll(rig, app);
    }
    // Another program has something open, but not any more when the app looks for lost songs.
    for (int call = 1; call <= atTheStart; ++call)
        for (const DiskResult why : {DiskResult::inUse, DiskResult::failed}) {
            CAPTURE(whole.disk.call(call));
            Rig rig;
            prepare(rig);
            SpareCopies app = rig.app(older);
            rig.disk.failFrom(call, why);
            app.start();
            rig.disk.repair();
            CHECK(app.nextToBringBack());
            CHECK(saveNewBus(rig, app));
            checkAll(rig, app);
        }
}

TEST_CASE("spare copies: nobody is asked while only a drive is out")
{
    Rig rig;
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    rig.disk.removedDrives.insert(fs::path("/") / "e");
    CHECK(rig.askedAt(older).empty());
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.disk.removedDrives.clear();
    CHECK(rig.askedAt(older).empty());

    // Another stick with the same letter. The app cannot see that.
    rig.deleteFolder(onStick.folder);
    const auto isStick = [](const fs::path& folder) { return Rig::isIn(folder, fs::path("/") / "e"); };
    {
        SpareCopies app = rig.app(older);
        app.isOnRemovableDrive = isStick;
        CHECK(!app.nextToBringBack());
        app.tidy();
        CHECK(rig.copies() == Names{"bus"});
    }

    // But with the folder still there, it is certain.
    rig.makeFolder(onStick.at("Songs"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(onStick.at("Songs"));
    SpareCopies app = rig.app(older);
    app.isOnRemovableDrive = isStick;
    const auto asked = app.nextToBringBack();
    REQUIRE(asked);
    CHECK(asked->lost.isHomeThere);
}

TEST_CASE("spare copies: the old release is deleted on the stick from which the new one runs")
{
    Rig rig;
    const fs::path stick = fs::path("/") / "e";
    const fs::path otherLetter = fs::path("/") / "f";
    const HomeOfSongs newOnStick{stick / "App 2"};
    const auto isOnStick = [&](const fs::path& folder) {
        return Rig::isIn(folder, stick) || Rig::isIn(folder, otherLetter);
    };
    const auto askedIn = [&](const HomeOfSongs& home) {
        SpareCopies app = rig.app(home);
        app.isOnRemovableDrive = isOnStick;
        return app.nextToBringBack();
    };
    rig.makeFolder(newOnStick.at("Songs"));
    rig.disk.driveNumbers = {{stick, "4711"}, {computer, "1"}};

    SUBCASE("it asks, and the songs that come back have a copy again")
    {
        CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
        rig.deleteFolder(onStick.folder);
        SpareCopies app = rig.app(newOnStick);
        app.isOnRemovableDrive = isOnStick;
        const auto asked = app.nextToBringBack();
        REQUIRE(asked);
        CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Bus.rib"});
        CHECK(!asked->lost.isHomeThere);
        CHECK(app.bringBack(*asked).isComplete);
        app.tidy();
        CHECK(rig.songsIn(newOnStick.folder) == Songs{{"Songs/Bus.rib", "bus"}});
        CHECK(rig.copies() == Names{"bus"});
        rig.deleteFolder(newOnStick.folder);
        const HomeOfSongs newest{stick / "App 3"};
        rig.makeFolder(newest.at("Songs"));
        CHECK(askedIn(newest));
    }
    SUBCASE("it does not ask while it is not certain")
    {
        HomeOfSongs home = newOnStick;
        SUBCASE("the system never says the number")
        {
            rig.disk.driveNumbers.clear();
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.deleteFolder(onStick.folder);
        }
        SUBCASE("the system did not say the number when the song was saved")
        {
            rig.disk.driveNumbers.erase(stick);
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.disk.driveNumbers[stick] = "4711";
            rig.deleteFolder(onStick.folder);
        }
        SUBCASE("the system does not say it now")
        {
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.disk.driveNumbers.erase(stick);
            rig.deleteFolder(onStick.folder);
        }
        SUBCASE("it runs from another stick with the same letter")
        {
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.disk.driveNumbers[stick] = "815";
            rig.deleteFolder(onStick.folder);
        }
        SUBCASE("it runs from the same stick, but another one has the letter that this one had")
        {
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.disk.driveNumbers = {{otherLetter, "4711"}, {stick, "815"}, {computer, "1"}};
            home = {otherLetter / "App 2"};
            rig.makeFolder(home.at("Songs"));
            rig.moveFolder(onStick, {otherLetter / "App"}); // The song is still there.
        }
        SUBCASE("it runs from the computer, which can be the one of somebody else")
        {
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.deleteFolder(onStick.folder);
            home = newer;
        }
        CHECK(!askedIn(home));
        CHECK(rig.copies() == Names{"bus"});
    }
}

TEST_CASE("spare copies: songs that are still in their place are not lost, whatever happens to the note there")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(noteIn(older.folder));
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.askedAt(older).empty());
    SUBCASE("one of them is deleted")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        CHECK(rig.askedAt(newer).empty());
        CHECK(rig.copies() == Names{"Bus", "Car", "Tram"});
    }
    SUBCASE("the folder gets another note, and the copies go with it")
    {
        rig.app(older).tidy();
        CHECK(rig.askedAt(older).empty());
        CHECK(rig.copies() == Names{"Bus", "Car", "Tram"});
        // So nobody is asked about their old states either.
        for (const char* name : {"Bus", "Tram", "Car"}) {
            CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", std::string(name) + " with a roof"));
            CHECK(rig.askedAt(older).empty());
        }
        CHECK(rig.copies() == Names{"Bus with a roof", "Car with a roof", "Tram with a roof"});
    }
    SUBCASE("the note cannot be read")
    {
        rig.app(older).tidy();
        CHECK(rig.askedAt(older).empty()); // Now all copies are at the new note.
        rig.put(older, "Songs/Bus.rib", "Bus with a roof");
        rig.disk.failEvery("read", "about", DiskResult::inUse);
        CHECK(rig.askedAt(newer).empty());
        CHECK(rig.askedAt(older).empty());
        rig.disk.repair();
        CHECK(rig.askedAt(older).empty());
        CHECK(rig.disk.filesIn(spare / "missing").empty());
    }
}

TEST_CASE("spare copies: when there is no room for all, the oldest go first")
{
    Rig rig;
    rig.removesByItself = true;
    rig.limit = 10;
    CHECK(rig.save(older, "Songs/A.rib", "aaaa"));
    CHECK(rig.save(older, "Songs/B.rib", "bbbb"));
    CHECK(rig.save(newer, "Songs/C.rib", "cccc"));
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    CHECK(rig.save(older, "Songs/Big.rib", "more than there is room for"));
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    // A start copies nothing that would have to go again.
    rig.disk.restart();
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    for (int number = 1; number <= rig.disk.calls(); ++number)
        CHECK(!rig.disk.call(number).starts_with("make file"));

    // Those of a folder that is gone stay as long as nobody has answered.
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/B.rib"});
    CHECK(rig.save(newer, "Songs/D.rib", "dddd"));
    CHECK(rig.save(newer, "Songs/E.rib", "eeee"));
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"bbbb", "eeee"});
    CHECK(rig.askedAt(newer) == Names{"Songs/B.rib"});
}

TEST_CASE("spare copies: songs come before sounds when there is no room for all")
{
    Rig rig;
    rig.removesByItself = true;
    rig.limit = 10;
    CHECK(rig.save(older, "Songs/A.rib", "aaaa"));
    CHECK(rig.save(older, "Sounds/B.bit", "bbbb"));
    CHECK(rig.save(older, "Sounds/C.bit", "cccc"));
    CHECK(rig.copies() == Names{"aaaa", "cccc"});
    SUBCASE("also when the sounds are newer")
    {
        CHECK(rig.save(older, "Songs/D.rib", "dddd"));
        CHECK(rig.copies() == Names{"aaaa", "dddd"});
        CHECK(rig.save(older, "Sounds/B.bit", "bbbb"));
        CHECK(rig.copies() == Names{"aaaa", "dddd"});
    }
    SUBCASE("but not when nobody else has the sounds any more")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/C.bit", "Songs/A.rib"});
        CHECK(rig.save(newer, "Songs/D.rib", "dddd"));
        CHECK(rig.copies() == Names{"aaaa", "cccc"});
        CHECK(rig.askedAt(newer) == Names{"Sounds/C.bit", "Songs/A.rib"});
    }
}

TEST_CASE("spare copies: own sounds are kept like songs")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Sounds/Bass.bit", "bass"));
    rig.put(older, "Sounds/Soft/Air.bit", "air"); // Such as one that was brought over.
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"air", "bass", "bus"});

    SUBCASE("they come back with the songs")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit", "Songs/Bus.rib"});
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(rig.songsIn(newer.folder) ==
              Songs{{"Songs/Bus.rib", "bus"}, {"Sounds/Bass.bit", "bass"}, {"Sounds/Soft/Air.bit", "air"}});
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("another sound has the name")
    {
        rig.put(newer, "Sounds/Bass.bit", "another bass");
        rig.deleteFolder(older.folder);
        CHECK(rig.bringAllBack(newer) == std::vector<NewName>{{"Sounds/Bass.bit", "Sounds/Bass 2.bit"}});
        CHECK(rig.songsIn(newer.folder).at("Sounds/Bass.bit") == "another bass");
        CHECK(rig.songsIn(newer.folder).at("Sounds/Bass 2.bit") == "bass");
    }
    SUBCASE("one that was deleted in the app never comes back")
    {
        CHECK(rig.deleteInApp(older, "Sounds/Bass.bit"));
        CHECK(rig.copies(spare / "kept") == Names{"air", "bus"});
        CHECK(rig.copies(spare / "missing") == Names{"bass"});
        rig.app(older).tidy();
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Songs/Bus.rib"});
    }
    SUBCASE("one that was deleted in the app does not come from the lost ones either")
    {
        CHECK(rig.save(newer, "Sounds/Bass.bit", "bass"));
        rig.deleteFolder(older.folder);
        rig.app(newer).start();
        CHECK(rig.deleteInApp(newer, "Sounds/Bass.bit"));
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Songs/Bus.rib"});
    }
    SUBCASE("only the folder Sounds is gone")
    {
        rig.deleteFolder(older.at("Sounds"));
        CHECK(rig.askedAt(older) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit"});
        rig.bringAllBack(older);
        CHECK(rig.songsIn(older.folder).size() == 3);
    }
    SUBCASE("only the folder Songs is gone")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"air", "bass", "bus"});
    }
    SUBCASE("the folder Sounds goes after the folder Songs")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
        rig.app(older).tidy(); // After "Later".
        rig.deleteFolder(older.at("Sounds"));
        CHECK(rig.askedAt(older) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit", "Songs/Bus.rib"});
    }
    SUBCASE("somebody has deleted one of three in Explorer")
    {
        CHECK(rig.save(older, "Sounds/Lead.bit", "lead"));
        rig.disk.takeAway(older.at("Sounds/Bass.bit"));
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "missing") == Names{"bass"});
        CHECK(rig.copies() == Names{"air", "bass", "bus", "lead"});
    }
}

TEST_CASE("spare copies: own presets for effects are kept like songs")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Effects/Delay/Deep.pedal", "deep"));
    rig.put(older, "Effects/Reverb/Soft/Hall.pedal", "hall"); // Such as one that was brought over.
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus", "deep", "hall"});

    SUBCASE("they come back with the songs")
    {
        rig.put(newer, "Effects/Delay/Deep.pedal", "another deep one");
        rig.deleteFolder(older.folder);
        CHECK(rig.bringAllBack(newer) ==
              std::vector<NewName>{{"Effects/Delay/Deep.pedal", "Effects/Delay/Deep 2.pedal"}});
        CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"},
                                                 {"Effects/Delay/Deep.pedal", "another deep one"},
                                                 {"Effects/Delay/Deep 2.pedal", "deep"},
                                                 {"Effects/Reverb/Soft/Hall.pedal", "hall"}});
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("one that was deleted in the app never comes back")
    {
        CHECK(rig.deleteInApp(older, "Effects/Delay/Deep.pedal"));
        CHECK(rig.copies(spare / "missing") == Names{"deep"});
        rig.app(older).tidy();
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Effects/Reverb/Soft/Hall.pedal", "Songs/Bus.rib"});
    }
    SUBCASE("only the folder Effects is gone")
    {
        rig.deleteFolder(older.at("Effects"));
        CHECK(rig.askedAt(older).size() == 2);
        rig.bringAllBack(older);
        CHECK(rig.songsIn(older.folder).size() == 3);
    }
}

TEST_CASE("spare copies: somebody drops them")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    rig.deleteFolder(onStick.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    REQUIRE(asked->lost.home.folder == onStick.folder); // The newest one comes first.
    SUBCASE("and they are gone")
    {
        CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
        CHECK(!rig.app(newer).nextToBringBack()); // The bus is the same one.
        CHECK(rig.copies() == Names{"bus"});      // But nobody has said anything about that of the older folder.
        CHECK(rig.copies(spare / "missing") == Names{"bus"});
        CHECK(rig.songsIn(newer.folder).empty());
    }
    SUBCASE("but one of them stays")
    {
        rig.disk.failEvery("remove", "Tram", DiskResult::inUse);
        CHECK(rig.app(newer).drop(*asked) != DiskResult::done);
        rig.disk.repair();
        SUBCASE("and the next start asks again, as the app has said")
        {
            CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        }
        SUBCASE("and trying again helps")
        {
            CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
            CHECK(rig.askedAt(newer).empty());
            CHECK(rig.copies() == Names{"bus"}); // Of the older folder.
        }
    }
    SUBCASE("but nobody can look at them")
    {
        rig.disk.failEvery("list", "Songs", DiskResult::notAllowed);
        CHECK(rig.app(newer).drop(*asked) != DiskResult::done);
        rig.disk.repair();
        CHECK(rig.copies().size() == 3);
        CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
        CHECK(rig.copies() == Names{"bus"});
    }
    SUBCASE("but another copy of the app is at work")
    {
        rig.disk.refuseLock(spare / "lock", DiskResult::inUse);
        CHECK(rig.app(newer).drop(*asked) == DiskResult::inUse);
        rig.disk.repair();
        CHECK(rig.askedAt(newer).size() == 2);
    }
    SUBCASE("but the app cannot note that")
    {
        rig.disk.failEvery("make file", "about", DiskResult::full);
        CHECK(rig.app(newer).drop(*asked) == DiskResult::full);
        rig.disk.repair();
        CHECK(rig.copies().size() == 3);
        CHECK(rig.askedAt(newer).size() == 2); // Nothing is gone, and so the app asks again.
    }
}

TEST_CASE("spare copies: two open copies of the app ask about the same songs")
{
    for (const HomeOfSongs& other : {newer, moved})
        for (const bool isDeletedThere : {false, true}) {
            CAPTURE(isDeletedThere);
            Rig rig;
            CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
            CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
            rig.deleteFolder(older.folder);
            const auto asked = rig.start(newer);
            REQUIRE(asked);
            if (isDeletedThere)
                CHECK(rig.app(other).drop(*asked) == DiskResult::done);
            else
                CHECK(rig.app(other).bringBack(*asked).isComplete);

            const BroughtBack end = rig.app(newer).bringBack(*asked);
            CHECK(end.anotherWasFirst);
            CHECK(end.missing.empty());
            CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
            CHECK(rig.askedAt(newer).empty());
            CHECK(rig.songsIn(computer / "user").size() == (isDeletedThere ? 0 : 2));
        }
}

TEST_CASE("spare copies: the app is stopped while songs come back, and another copy of the app deletes the rest")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    const auto end = rig.app(newer).bringBack(*asked, [&] { return rig.songsIn(newer.folder).empty(); });
    CHECK(!end.isComplete);
    CHECK(rig.songsIn(newer.folder).size() == 1);
    CHECK(rig.app(moved).drop(*asked) == DiskResult::done);
    // That was not finished, but it keeps nothing else back.
    CHECK(rig.save(onStick, "Songs/Boat.rib", "boat"));
    rig.deleteFolder(onStick.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/Boat.rib"});
    CHECK(rig.bringAllBack(newer).empty());
    CHECK(rig.songsIn(newer.folder).size() == 2);
}

TEST_CASE("spare copies: whatever fails, no question is without songs, and each song that is not back is told" *
          doctest::test_suite("slow") * doctest::skip())
{
    for (const DiskResult reason : {DiskResult::failed, DiskResult::full, DiskResult::notAllowed})
        for (int call = 1;; ++call) {
            CAPTURE(call);
            Rig rig;
            REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
            REQUIRE(rig.save(older, "Songs/Tram.rib", "tram"));
            rig.deleteFolder(older.folder);
            rig.disk.restart();
            rig.disk.failFrom(call, reason);
            const auto asked = rig.start(newer);
            BroughtBack end;
            if (asked) {
                CHECK(!asked->songs.empty());
                end = rig.app(newer).bringBack(*asked);
            }
            const bool isLastCall = rig.disk.calls() < call;
            rig.disk.repair();
            if (asked) {
                CHECK(!end.anotherWasFirst);
                std::set<std::string> told;
                for (const NotBrought& song : end.missing)
                    told.insert(Rig::nameIn(song.file, asked->lost.copies.folder));
                const Songs here = rig.songsIn(newer.folder);
                for (const FileInFolder& song : asked->songs) { // Those that could not go aside yet are not among them.
                    CAPTURE(song.name);
                    if (!here.contains(song.name))
                        CHECK(told.contains(song.name));
                    else if (reason == DiskResult::full) // Otherwise nothing can be read, and the app cannot know.
                        CHECK(!told.contains(song.name));
                }
                for (const std::string& name : told) // Nothing else that is in the app's private folder.
                    CHECK(std::ranges::find(asked->songs, name, &FileInFolder::name) != asked->songs.end());
            }
            rig.bringAllBack(newer);
            CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});
            if (isLastCall)
                break;
        }
}

TEST_CASE("spare copies: somebody closes the app while it makes the first copies")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/First.rib", "first"));
    for (int number = 0; number < 20; ++number)
        rig.put(older, "Songs/" + std::to_string(number) + ".rib", "song " + std::to_string(number));
    rig.app(older).tidy([&] { return rig.copies().size() < 6; });
    CHECK(rig.copies().size() == 6);
    rig.app(older).tidy();
    CHECK(rig.copies().size() == 21);
}

TEST_CASE("spare copies: somebody deletes a song in the app that is only in the cloud")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.app(newer).tidy();
    // The app does not fetch it only to see what is in it.
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    CHECK(rig.app(newer).forget(newer.at("Songs/Bus.rib"), {}));
    rig.disk.repair();
    CHECK(rig.copies(spare / "missing") == Names{"bus"}); // It can be the copy of another song.
    CHECK(rig.copies(spare / "kept") == Names{"bus"});
    // So nobody knows that somebody has deleted the one in the older folder.
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: a song in the cloud is deleted in the app, and its copy is of another song with its name")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    const fs::path file = older.at("Songs/Bus.rib"); // Somebody has deleted it in Explorer and put another one there.
    rig.put(older, "Songs/Bus.rib", "another song");
    rig.disk.onlyInCloud.insert(file);
    rig.app(older).tidy();
    rig.disk.takeAway(file);
    CHECK(rig.app(older).forget(file, {}));
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"Bus", "Car", "Tram"});
    CHECK(rig.copies(spare / "missing") == Names{"Bus"});
    GivenUp given(rig.disk, spare / "given-up");
    REQUIRE(given.read());
    CHECK(!given.why(checksumOf("Bus"), 1));
}

TEST_CASE("spare copies: when not all can come back, the next start goes on without asking")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(onStick, "Songs/Car.rib", "car"));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    const BroughtOver end = rig.app(newer).bringBack(*asked);
    CHECK(!end.isComplete);
    REQUIRE(end.missing.size() == 1);
    CHECK(end.missing[0].why == DiskResult::full);
    CHECK(rig.copies() == Names{"bus", "car", "tram"});
    rig.disk.repair();
    rig.app(newer).tidy();

    rig.deleteFolder(onStick.folder); // A newer one is gone as well. That does not change what comes first.
    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Tram.rib"});
    CHECK(rig.app(newer).bringBack(*asked).isComplete);
    asked = rig.app(newer).nextToBringBack();
    REQUIRE(asked);
    CHECK(!asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Car.rib"});
}

TEST_CASE("spare copies: a song joins the lost ones after somebody has agreed, and stays until it was asked about")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    REQUIRE(!rig.app(newer).bringBack(*asked).isComplete);
    rig.disk.repair();
    rig.put(asked->lost.copies, "Songs/Car.rib", "car"); // It could not be moved there at first.

    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Tram.rib"});
    const BroughtOver end = rig.app(newer).bringBack(*asked);
    CHECK(end.isComplete);
    CHECK(end.othersAreThere);
    CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});

    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(!asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Car.rib"});
    CHECK(!rig.app(newer).bringBack(*asked).othersAreThere);
    CHECK(rig.songsIn(newer.folder).size() == 3);
    CHECK(!rig.start(newer));
}

TEST_CASE("spare copies: a song joins the lost ones while somebody decides, and the answer is not about it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.put(asked->lost.copies, "Songs/Car.rib", "car");
    Songs here;
    SUBCASE("Bring back")
    {
        CHECK(rig.app(newer).bringBack(*asked).othersAreThere);
        here = {{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}};
    }
    SUBCASE("Delete the copies") { CHECK(rig.app(newer).drop(*asked) == DiskResult::done); }
    CHECK(rig.songsIn(newer.folder) == here);
    CHECK(rig.copies(spare / "lost") == Names{"car"});
    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Car.rib"});
}

TEST_CASE("spare copies: a song has just come back and is open in another program, and only the other one is missing")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("make file", "Tram", DiskResult::notAllowed);
    bool isOpen = false;
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
        if (isOpen || !rig.disk.has(newer.at("Songs/Bus.rib")))
            return;
        isOpen = true;
        rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    };
    const BroughtBack end = rig.app(newer).bringBack(*asked);
    rig.disk.beforeCall = {};
    REQUIRE(isOpen);
    REQUIRE(end.missing.size() == 1);
    CHECK(Rig::nameIn(end.missing[0].file, asked->lost.copies.folder) == "Songs/Tram.rib");
}

TEST_CASE("spare copies: a song that came back is changed or deleted a moment later")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    Names expected;
    Names missing{"bus"}; // An old state stays for a while.
    std::function<void()> change = [&] { rig.put(newer, "Songs/Bus.rib", "bus with a roof"); };
    SUBCASE("changed") {}
    SUBCASE("deleted in Explorer")
    {
        change = [&] { rig.disk.takeAway(newer.at("Songs/Bus.rib")); };
        expected = {"Songs/Bus.rib"};
        missing = {};
    }
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "lock" && path == spare / "lock")
            change();
    };
    CHECK(rig.app(newer).bringBack(*asked).isComplete);
    rig.disk.beforeCall = {};
    CHECK(rig.askedAt(newer) == expected);
    CHECK(rig.copies(spare / "missing") == missing);
}

TEST_CASE("spare copies: bringing over was not finished when the old folder went")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    CHECK(!BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.disk.repair();
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(rig.app(newer).bringBack(*asked).isComplete);
    CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});
}

TEST_CASE("spare copies: two copies of the app do not get in each other's way")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    std::unique_ptr<FolderLock> other;
    REQUIRE(rig.disk.lock(spare / "lock", other) == DiskResult::done);
    CHECK(!rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(!rig.deleteInApp(older, "Songs/Bus.rib"));
    CHECK(rig.copies() == Names{"bus"});
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
    other.reset();
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: a mark that somebody has changed does not lead to another folder")
{
    for (const char* each : {"../../../user/Music", "a/b", "..", "a b", ""}) {
        const std::string mark = each;
        CAPTURE(mark);
        Rig rig;
        rig.disk.put(noteIn(older.folder), "\n{\"mark\":\"" + mark + "\"}\n");
        rig.save(older, "Songs/Bus.rib", "bus");
        rig.app(older).tidy();
        CHECK(rig.copies().size() == (mark.empty() ? 1U : 0U)); // An empty one is none, so the app gives it one.
        CHECK(rig.songsIn(computer / "user") == Songs{{"Downloads/App 1/Songs/Bus.rib", "bus"}});
    }
}

TEST_CASE("spare copies: the app is stopped or a call fails while it replaces a copy" *
          doctest::test_suite("slow") * doctest::skip())
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
        rig.put(older, "Songs/Bus.rib", "bus with a roof");
        rig.disk.restart();
    };
    Rig whole;
    prepare(whole);
    CHECK(whole.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus")));
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        CAPTURE(whole.disk.call(call));
        for (const Moment moment : {Moment::before, Moment::during, Moment::after}) {
            Rig rig;
            prepare(rig);
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(rig.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus")), Stopped);
            rig.disk.restart();
            rig.disk.killApp();
            // Even if the folder goes at the same moment, one of the two states is there and whole.
            rig.deleteFolder(older.folder);
            CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
            REQUIRE(rig.copies().size() == 1);
            CHECK((rig.copies()[0] == "bus" || rig.copies()[0] == "bus with a roof"));
        }
        for (const DiskResult why : {DiskResult::full, DiskResult::inUse, DiskResult::failed}) {
            Rig rig;
            prepare(rig);
            rig.disk.failFrom(call, why);
            const bool isKept = rig.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus"));
            rig.disk.repair();
            rig.disk.restart();
            if (isKept)
                CHECK(rig.copies() == Names{"bus with a roof"});
            CHECK(rig.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus"))); // The app tries again.
            CHECK(rig.copies() == Names{"bus with a roof"});
            CHECK(rig.askedAt(older).empty());
        }
    }
}

TEST_CASE("spare copies: the app is stopped while it replaces a copy, and the new one cannot have its name at once")
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
        REQUIRE(rig.save(older, "Songs/Tram.rib", "tram"));
        rig.put(older, "Songs/Bus.rib", "bus with a roof");
        rig.disk.restart();
    };
    const auto keep = [](Rig& rig) {
        return rig.app(older).keep(older.at("Songs/Bus.rib"), checksumOf("bus"), checksumOf("bus with a roof"));
    };
    Rig whole;
    prepare(whole);
    CHECK(keep(whole));
    int timesBetween = 0;
    for (int call = 1; call <= whole.disk.calls(); ++call)
        for (const bool isNameTaken : {false, true}) {
            CAPTURE(whole.disk.call(call));
            CAPTURE(isNameTaken);
            Rig rig;
            prepare(rig);
            const fs::path copy = spare / "kept" / markOf(rig.disk, older.folder) / "Songs" / "Bus.rib";
            rig.disk.restart(); // It counts the calls from here.
            rig.disk.stopAt(call, Moment::before);
            CHECK_THROWS_AS(static_cast<void>(keep(rig)), Stopped);
            rig.disk.restart();
            rig.disk.killApp();
            if (rig.disk.has(copy))
                continue; // Only between the two steps, neither of them has the name.
            ++timesBetween;
            int tries = 0; // The first one does not work, and any other one does.
            rig.disk.failEvery("rename", "Bus.rib", DiskResult::inUse);
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (kind == "rename" && path == copy && ++tries == 2)
                    rig.disk.repair();
            };
            if (isNameTaken) { // In Explorer.
                rig.put(older, "Songs/Bus.rib", "tram");
                rig.disk.takeAway(older.at("Songs/Tram.rib"));
            } else {
                rig.deleteFolder(older.folder);
            }
            rig.app(isNameTaken ? older : newer).start();
            rig.disk.beforeCall = {};
            rig.disk.repair();
            for (int start = 0; start < 2; ++start)
                rig.app(isNameTaken ? older : newer).tidy();
            const Names copies = rig.copies();
            CHECK(std::ranges::find(copies, "bus with a roof") != copies.end());
            CHECK(std::ranges::find(copies, "tram") != copies.end());
        }
    CHECK(timesBetween > 0);
}

TEST_CASE("spare copies: the app is stopped at every step while songs come back" *
          doctest::test_suite("slow") * doctest::skip())
{
    // Once the whole folder is gone, and once only Songs.
    for (const bool isOnlySongs : {false, true}) {
        const HomeOfSongs& here = isOnlySongs ? older : newer;
        const auto prepare = [&](Rig& rig) {
            REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
            REQUIRE(rig.save(older, "Songs/Band/Tram.rib", "tram"));
            REQUIRE(rig.save(newer, "Songs/Bus.rib", "another bus"));
            rig.deleteFolder(isOnlySongs ? older.at("Songs") : older.folder);
            rig.disk.restart();
        };
        const auto comeBack = [&](Rig& rig) {
            rig.bringAllBack(here);
            const Songs now = rig.songsIn(here.folder);
            CHECK(now.size() == (isOnlySongs ? 2 : 3));
            CHECK(countOf(now, "bus") == 1);
            CHECK(countOf(now, "tram") == 1);
            CHECK(rig.songsIn(newer.folder).at("Songs/Bus.rib") == "another bus");
            CHECK(rig.askedAt(here).empty());
        };
        Rig ready;
        prepare(ready);
        Rig whole = ready;
        whole.bringAllBack(here);
        for (const auto& [call, moment] : whole.disk.stops()) {
            CAPTURE(isOnlySongs);
            CAPTURE(call);
            CAPTURE(whole.disk.call(call));
            Rig rig = ready;
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(rig.bringAllBack(here), Stopped);
            rig.disk.restart();
            rig.disk.killApp();
            comeBack(rig);
        }
        comeBack(whole);
    }
}

TEST_CASE("spare copies: somebody closes the app while songs come back")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    for (int most = 0; most < 40; ++most) {
        const auto goOn = [left = most]() mutable { return left-- > 0; };
        rig.app(newer).start();
        if (const auto asked = rig.app(newer).nextToBringBack(goOn))
            static_cast<void>(rig.app(newer).bringBack(*asked, goOn));
        const Songs here = rig.songsIn(newer.folder);
        const Names copies = rig.copies();
        for (const char* song : {"Bus", "Tram", "Car"})
            CHECK(countOf(here, song) + std::ranges::count(copies, std::string(song)) >= 1);
    }
    CHECK(rig.songsIn(newer.folder).size() == 3);
    CHECK(rig.copies() == Names{"Bus", "Car", "Tram"}); // They are those of the new folder now.
    CHECK(rig.disk.filesIn(spare / "lost").empty());
}

TEST_CASE("spare copies: in this release, the app removes no copy by itself")
{
    Rig rig;
    rig.limit = 12;
    for (const char* name : {"A", "B", "C"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    CHECK(rig.save(newer, "Songs/A.rib", "A")); // The same song.
    rig.disk.takeAway(older.at("Songs/A.rib"));
    rig.app(older).tidy();
    REQUIRE(rig.copies(spare / "missing") == Names{"A"});
    SUBCASE("not after a long time") { rig.today += std::chrono::days(400); }
    SUBCASE("not when the clock was wrong") { rig.today -= std::chrono::days(400); }
    SUBCASE("not when there is no room")
    {
        CHECK(rig.save(older, "Songs/D.rib", "D 45678"));
        CHECK(rig.save(older, "Songs/E.rib", "E 45678"));
        CHECK(rig.copies(spare / "kept") == Names{"A", "B", "C", "D 45678"});
    }
    for (const HomeOfSongs& home : {older, newer})
        rig.app(home).tidy();
    CHECK(rig.copies(spare / "missing") == Names{"A"});
    const Names kept = rig.copies(spare / "kept");
    for (const char* name : {"A", "B", "C"})
        CHECK(std::ranges::count(kept, std::string(name)) == 1);
}

TEST_CASE("spare copies: what somebody has saved among the copies of missing songs stays, whatever happens then")
{
    Rig rig;
    for (const char* name : {"A", "B", "C"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/A.rib"));
    rig.app(older).tidy();
    const fs::path copy = spare / "missing" / "2027-01-05" / "Songs" / "A.rib";
    REQUIRE(rig.disk.at(copy) == "A");
    rig.disk.put(copy, "A with a roof");
    CHECK(rig.app(older).keep(copy, checksumOf("A"), checksumOf("A with a roof")));
    rig.today += std::chrono::days(400);
    rig.app(older).tidy();
    CHECK(rig.disk.at(copy) == "A with a roof");

    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
    rig.app(newer).tidy();
    CHECK(rig.disk.at(copy) == "A with a roof"); // The question has not shown it.
    CHECK(rig.copies() == Names{"A with a roof"});
}

TEST_CASE("spare copies: there is no room for more of them, and the app says so once")
{
    Rig rig;
    rig.limit = 10;
    const auto mustTellIn = [&](SpareCopies& app) {
        const bool must = app.mustTellOfNoRoom();
        CHECK(app.mustTellOfNoRoom() == must); // Until somebody has read it.
        if (must)
            app.toldOfNoRoom();
        return must;
    };
    const auto mustTell = [&] {
        SpareCopies app = rig.app(older);
        app.tidy();
        return mustTellIn(app);
    };
    CHECK(rig.save(older, "Songs/A.rib", "aaaa"));
    CHECK(rig.save(older, "Songs/B.rib", "bbbb"));
    CHECK(!mustTell());
    SUBCASE("those that were put aside do not count")
    {
        for (const char* name : {"C", "D", "E", "F", "G", "H"}) {
            rig.deleteFolder(older.at("Songs"));
            rig.app(older).start();
            CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", std::string("new ") + name));
        }
        CHECK(!mustTell());
        CHECK(rig.copies().size() == 8);
    }
    SUBCASE("after a save")
    {
        SpareCopies app = rig.app(older);
        CHECK(rig.save(app, older, "Songs/C.rib", "cccc"));
        CHECK(mustTellIn(app));
        CHECK(!mustTellIn(app));
        CHECK(rig.save(app, older, "Songs/C.rib", "CCCC"));
        CHECK(!mustTellIn(app));
        CHECK(rig.copies() == Names{"aaaa", "bbbb"});
    }
    SUBCASE("after a start")
    {
        rig.put(older, "Songs/C.rib", "cccc");
        CHECK(mustTell());
        CHECK(rig.copies() == Names{"aaaa", "bbbb"});
    }
    SUBCASE("a song has grown, and its last copy stays")
    {
        CHECK(rig.save(older, "Songs/A.rib", "aaaa too"));
        CHECK(mustTell());
        CHECK(rig.copies() == Names{"aaaa", "bbbb"});
        CHECK(rig.save(older, "Songs/A.rib", "a"));
        CHECK(!mustTell());
        // Nobody has said that about this state, because it is not the one before.
        CHECK(rig.copies() == Names{"a", "aaaa", "bbbb"});
    }
    if (rig.disk.has(older.at("Songs/C.rib"))) {
        rig.put(older, "Songs/D.rib", "dd"); // A large one keeps no smaller one away.
        CHECK(!mustTell());
        CHECK(rig.copies(spare / "kept") == Names{"aaaa", "bbbb", "dd"});
        CHECK(rig.deleteInApp(older, "Songs/A.rib")); // Now there is room, and the next time the app says it again.
        CHECK(!mustTell());
        CHECK(rig.copies(spare / "kept").size() == 3);
        rig.put(older, "Songs/E.rib", "eeeee");
        CHECK(mustTell());
        CHECK(!mustTell());
    }
    SUBCASE("another home folder has copies of all its songs, and nobody hears it again")
    {
        CHECK(rig.save(newer, "Songs/E.rib", "e"));
        rig.put(older, "Songs/F.rib", "ffff");
        CHECK(mustTell());
        rig.app(newer).tidy();
        CHECK(!mustTell());
    }
}

TEST_CASE("spare copies: after somebody has made room on a stick, the app says it again when that is full, too")
{
    Rig rig;
    rig.limit = 10;
    rig.isOnRemovableDrive = [](const fs::path& folder) { return Rig::isIn(folder, onStick.folder); };
    const auto saveAndHear = [&](const std::string& name, const std::string& contents) {
        SpareCopies app = rig.app(onStick);
        CHECK(rig.save(app, onStick, name, contents));
        const bool must = app.mustTellOfNoRoom();
        app.toldOfNoRoom();
        return must;
    };
    CHECK(!saveAndHear("Songs/A.rib", "aaaaaa"));
    CHECK(saveAndHear("Songs/B.rib", "bbbbbb"));
    CHECK(!saveAndHear("Songs/B.rib", "BBBBBB"));
    CHECK(!saveAndHear("Songs/C.rib", "c"));
    CHECK(rig.deleteInApp(onStick, "Songs/A.rib"));
    CHECK(!saveAndHear("Songs/B.rib", "bbbbbb"));
    CHECK(rig.copies(spare / "kept") == Names{"bbbbbb", "c"});
    CHECK(saveAndHear("Songs/D.rib", "dddddd"));
    CHECK(!saveAndHear("Songs/D.rib", "DDDDDD"));
}

TEST_CASE("spare copies: a file that is damaged right after a save does not replace the good copy")
{
    Rig rig;
    rig.isWhole = [](const std::string&, const std::string& contents) { return contents.ends_with("."); };
    CHECK(rig.save(older, "Songs/Bus.rib", "bus."));
    const fs::path song = older.at("Songs/Bus.rib");
    SpareCopies app = rig.app(older);
    rig.put(older, "Songs/Bus.rib", "bus wi");
    const auto keep = [&] { return app.keep(song, checksumOf("bus."), checksumOf("bus with a roof.")); };
    CHECK(!keep());
    app.tidy();
    CHECK(rig.copies() == Names{"bus."});
    SUBCASE("then the file is whole")
    {
        rig.put(older, "Songs/Bus.rib", "bus with a roof.");
        CHECK(keep());
        CHECK(rig.copies() == Names{"bus with a roof."});
    }
    SUBCASE("then it is gone")
    {
        rig.disk.takeAway(song);
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
        CHECK(rig.copies() == Names{"bus."});
    }
    SUBCASE("then it is saved again, and that also replaces the damaged file")
    {
        CHECK(rig.save(app, older, "Songs/Bus.rib", "bus with a door."));
        CHECK(rig.copies(spare / "kept") == Names{"bus with a door."});
        CHECK(rig.copies(spare / "missing") == Names{"bus."});
    }
}

TEST_CASE("spare copies: another home folder is in the old place, and a song is damaged there: the good copy stays")
{
    Rig rig;
    rig.isWhole = [](const std::string&, const std::string& contents) { return contents.ends_with("."); };
    CHECK(rig.save(older, "Songs/Bus.rib", "bus."));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram."));
    const std::string last = markOf(rig.disk, older.folder);
    rig.deleteFolder(older.folder);
    rig.put(older, "Songs/Bus.rib", "bus."); // Somebody has unpacked it again, with the same songs.
    rig.put(older, "Songs/Tram.rib", "tram.");
    SpareCopies app = rig.app(older);
    rig.put(older, "Songs/Bus.rib", "bus wi");
    const auto keep = [&] {
        return app.keep(older.at("Songs/Bus.rib"), checksumOf("bus."), checksumOf("bus with a roof."));
    };
    const auto has = [&](const char* contents) {
        const Names all = rig.copies();
        return std::ranges::find(all, contents) != all.end();
    };
    CHECK(!keep()); // The app tries again.
    CHECK(markOf(rig.disk, older.folder) != last);
    CHECK(has("bus."));
    CHECK(!has("bus wi"));
    SUBCASE("then the file is whole")
    {
        rig.put(older, "Songs/Bus.rib", "bus with a roof.");
        CHECK(keep());
        CHECK(has("bus with a roof."));
    }
    SUBCASE("it stays damaged, and then this folder goes, too")
    {
        app.tidy();
        rig.app(older).start();
        rig.app(older).tidy();
        CHECK(has("bus."));
        rig.deleteFolder(older.folder);
        rig.app(newer).start();
    }
    CHECK(has("bus."));
    CHECK(has("tram."));
}

TEST_CASE("spare copies: right after a save, something else is in the file: the copy from before the save stays")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.put(older, "Songs/Bus.rib", "from another computer"); // By a program that copies files between computers.
    SpareCopies app = rig.app(older);
    CHECK(app.keep(older.at("Songs/Bus.rib"), checksumOf("bus"), checksumOf("bus with a roof")));
    CHECK(rig.copies() == Names{"bus", "from another computer"});
}

TEST_CASE("spare copies: what the app has saved is kept, also if it could not open it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.isWhole = [](const std::string&, const std::string&) { return false; };
    CHECK(rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.copies() == Names{"bus with a roof"});
}

TEST_CASE("spare copies: a copy that nobody can read just now is not written over")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    const auto isCopy = [](const fs::path& path) { return Rig::isIn(path, spare) && Rig::isSong(path); };
    SpareCopies app = rig.app(older);
    app.start();
    rig.put(older, "Songs/Bus.rib", "bus with a roof");
    const auto keep = [&] { return app.keep(older.at("Songs/Bus.rib"), {}, checksumOf("bus with a roof")); };
    int seen = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind != "read" || !isCopy(path))
            return;
        ++seen;
        rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    };
    CHECK(!keep());
    CHECK(seen > 0);
    rig.disk.beforeCall = {};
    CHECK(rig.copies() == Names{"bus"});
    rig.disk.repair();
    CHECK(keep());
    CHECK(rig.copies() == Names{"bus", "bus with a roof"});
}

TEST_CASE("spare copies: Delete in one home folder leaves the copies of the others")
{
    Rig rig;
    for (const HomeOfSongs& home : {older, moved, newer}) {
        rig.makeFolder(home.folder);
        CHECK(rig.save(home, "Songs/Bus.rib", "bus"));
        CHECK(rig.save(home, "Songs/Tram.rib", "tram"));
        CHECK(rig.save(home, "Songs/Car.rib", "car"));
    }
    rig.deleteFolder(older.folder);                 // Lost, and the app will ask about them.
    rig.disk.takeAway(moved.at("Songs/Bus.rib")); // Only missing.
    rig.app(newer).start();
    REQUIRE(rig.copies(spare / "lost").size() == 3);
    REQUIRE(rig.copies(spare / "missing") == Names{"bus"});
    CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
    CHECK(countOf(rig.songsIn(spare), "bus") == 3);
    CHECK(rig.askedAt(newer).empty()); // It is not offered, and the two others are here.
    CHECK(rig.copies(spare / "missing") == Names{"bus", "bus", "bus"});
}

TEST_CASE("spare copies: an answer is only about the songs that the question has shown")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    std::erase_if(asked->songs, [](const FileInFolder& song) { return song.name == "Songs/Tram.rib"; });
    CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
    CHECK(rig.copies() == Names{"Tram"});
    CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
}

TEST_CASE("spare copies: nobody can read a copy that somebody wants to delete, and the app says that it is not gone")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("read", "Tram", DiskResult::inUse);
    CHECK(rig.app(newer).drop(*asked) != DiskResult::done);
    CHECK(rig.copies() == Names{"Tram"});
    SUBCASE("trying again helps")
    {
        rig.disk.repair();
        CHECK(rig.app(newer).drop(*asked) == DiskResult::done);
        CHECK(rig.copies().empty());
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("the next start asks again, as the app has said")
    {
        rig.disk.repair();
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("the next start cannot read it either, but a later one can, and asks again")
    {
        CHECK(rig.askedAt(newer).empty());
        rig.app(newer).tidy();
        CHECK(rig.copies() == Names{"Tram"});
        rig.disk.repair();
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
}

TEST_CASE("spare copies: a copy of a lost song that nobody can read does not hold up the question about another folder")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    for (const char* name : {"Bus", "Tram"})
        CHECK(rig.save(newer, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    rig.deleteFolder(newer.folder);
    const auto asked = rig.start(onStick);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs).size() == 2);
    rig.disk.failEvery("read", "Tram", DiskResult::failed);
    CHECK(rig.app(onStick).drop(*asked) != DiskResult::done);
    CHECK(rig.askedAt(onStick) == Names{"Songs/Car.rib"});
    {
        SpareCopies app = rig.app(onStick);
        app.start();
        const auto next = app.nextToBringBack();
        REQUIRE(next);
        CHECK(app.bringBack(*next).isComplete);
        CHECK(!app.nextToBringBack());
        CHECK(app.isDoneWith(asked->lost.mark));
        CHECK(!app.marksOfLost().value().empty());
    }
    rig.disk.repair();
    CHECK(rig.askedAt(onStick) == Names{"Songs/Tram.rib"}); // It could not be deleted, so the app asks again.
}

TEST_CASE("spare copies: while nobody can read what was deleted in the last folder, the app asks about no older one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.put(onStick, "Songs/Bus.rib", "bus");
    rig.deleteFolder(older.folder);
    rig.deleteFolder(newer.folder);
    const auto isNoteOfLost = [](const fs::path& path) {
        return Rig::isIn(path, spare / "lost") && path.filename() == noteIn(path.parent_path()).filename();
    };
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        rig.disk.repair();
        if (kind == "read" && isNoteOfLost(path))
            rig.disk.failEvery("read", textOf(path.filename()), DiskResult::inUse);
    };
    CHECK(rig.askedAt(onStick).empty());
    rig.disk.beforeCall = {};
    rig.disk.repair();
    CHECK(rig.askedAt(onStick) == Names{"Songs/Car.rib"});
}

TEST_CASE("spare copies: a start of an older release is not a save there, also when it copies a song")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(newer, "Songs/Tram.rib", "tram"));
    rig.put(older, "Songs/Car.rib", "car"); // In Explorer.
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus", "car", "tram"});
    const auto used = UsedFolders(rig.disk, spare / "homes").newestFirst().value();
    REQUIRE(used.size() == 2);
    CHECK(used[0].home.folder == newer.folder);
}

TEST_CASE("spare copies: the first thing that somebody does in a home folder is to delete a song in the app")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.put(newer, "Songs/Bus.rib", "bus"); // By hand, and nothing was saved here yet.
    CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
    GivenUp given(rig.disk, spare / "given-up");
    REQUIRE(given.read());
    CHECK(given.why(checksumOf("bus"), 1) == GivenUp::Why::deleted);
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
}

TEST_CASE("spare copies: another drive with the same letter keeps its copies when a song with its name is saved")
{
    for (const bool isStick : {true, false})
        for (const bool isNumberKnown : {true, false}) {
            CAPTURE(isStick);
            CAPTURE(isNumberKnown);
            const fs::path stick = fs::path("/") / "e";
            Rig rig;
            if (isStick)
                rig.isOnRemovableDrive = [&](const fs::path& folder) { return Rig::isIn(folder, stick); };
            if (isNumberKnown)
                rig.disk.driveNumbers[stick] = "first";
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
            rig.deleteFolder(onStick.folder); // Now the other one is in.
            if (isNumberKnown)
                rig.disk.driveNumbers[stick] = "second";
            rig.makeFolder(onStick.at("Songs"));
            rig.put(onStick, "Songs/Bus.rib", "bus");
            CHECK(rig.save(onStick, "Songs/Bus.rib", "bus with a roof"));
            CHECK(rig.copies() == Names{"bus", "bus with a roof"});
            CHECK(rig.copies(spare / "missing").empty()); // The first one can come back at any moment.
        }
}

TEST_CASE("spare copies: a copied home folder has copies of its own, also while the drive of the first one is out")
{
    const HomeOfSongs onDrive{fs::path("/") / "d" / "App"};
    Rig rig;
    rig.disk.driveNumbers = {{computer, "1"}, {fs::path("/") / "d", "2"}};
    rig.makeFolder(onDrive.at("Songs"));
    CHECK(rig.save(onDrive, "Songs/Bus.rib", "bus"));
    for (const fs::path& file : rig.disk.filesIn(onDrive.folder)) // In Explorer.
        rig.put(moved, Rig::nameIn(file, onDrive.folder), *rig.disk.at(file));
    rig.disk.removedDrives.insert(fs::path("/") / "d");
    SUBCASE("a song is changed in the copy") { CHECK(rig.save(moved, "Songs/Bus.rib", "bus with a roof")); }
    SUBCASE("a song is deleted in the copy") { CHECK(rig.deleteInApp(moved, "Songs/Bus.rib")); }
    const Names copies = rig.copies();
    CHECK(std::ranges::find(copies, "bus") != copies.end());
    rig.disk.removedDrives.clear();
    rig.deleteFolder(onDrive.folder);
    rig.app(newer).start();
    CHECK(countOf(rig.songsIn(spare), "bus") == 1);
}

TEST_CASE("spare copies: a copied home folder cannot get its own mark, and what is done there changes no other copy")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    for (const fs::path& file : rig.disk.filesIn(older.folder)) // In Explorer.
        rig.put(moved, Rig::nameIn(file, older.folder), *rig.disk.at(file));
    rig.disk.failEvery("append", "about", DiskResult::inUse);
    SpareCopies app = rig.app(moved);
    app.start();
    app.tidy();
    REQUIRE(markOf(rig.disk, moved.folder) == markOf(rig.disk, older.folder));
    bool isShort = false;
    SUBCASE("only for a moment") { isShort = true; }
    SUBCASE("for longer") {}
    if (isShort)
        rig.disk.repair();
    const auto copiesOfOlder = [&] { return rig.copies(spare / "kept" / markOf(rig.disk, older.folder)); };
    rig.disk.takeAway(moved.at("Songs/Bus.rib"));
    CHECK(app.forget(moved.at("Songs/Bus.rib"), checksumOf("bus")) == isShort);
    CHECK(copiesOfOlder() == Names{"bus", "tram"});
    CHECK(rig.save(app, moved, "Songs/Tram.rib", "tram with a roof") == isShort);
    CHECK(copiesOfOlder() == Names{"bus", "tram"});

    rig.disk.repair();
    CHECK(app.forget(moved.at("Songs/Bus.rib"), checksumOf("bus")));
    CHECK(markOf(rig.disk, moved.folder) != markOf(rig.disk, older.folder));
    CHECK(copiesOfOlder() == Names{"bus", "tram"});
}

TEST_CASE("spare copies: the folder of an open app is exchanged for a copy of another one, which keeps its copies")
{
    for (const bool savesFirst : {false, true}) {
        CAPTURE(savesFirst);
        Rig rig;
        for (const char* name : {"Bus", "Tram", "Car"})
            CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
        CHECK(rig.save(newer, "Songs/Boat.rib", "Boat"));
        const std::string mark = markOf(rig.disk, older.folder);
        SpareCopies app = rig.app(newer);
        app.start();
        app.tidy();
        rig.deleteFolder(newer.folder);
        for (const fs::path& file : rig.disk.filesIn(older.folder)) // In Explorer.
            rig.put(newer, Rig::nameIn(file, older.folder), *rig.disk.at(file));

        if (savesFirst)
            static_cast<void>(rig.save(app, newer, "Songs/Car.rib", "Car with a roof"));
        rig.disk.takeAway(newer.at("Songs/Bus.rib"));
        static_cast<void>(app.forget(newer.at("Songs/Bus.rib"), checksumOf("Bus")));
        if (!savesFirst)
            static_cast<void>(rig.save(app, newer, "Songs/Car.rib", "Car with a roof"));
        app.tidy();
        rig.app(newer).start();
        rig.app(newer).tidy();
        CHECK(rig.copies(spare / "kept" / mark) == Names{"Bus", "Car", "Tram"});
        CHECK(rig.app(older).start());
        CHECK(rig.copies(spare / "kept" / mark) == Names{"Bus", "Car", "Tram"});
        const Names all = rig.copies();
        CHECK(std::ranges::find(all, "Boat") != all.end());
    }
}

TEST_CASE("spare copies: any one call fails while a song is deleted in a copied folder, and the first keeps its copies"
          * doctest::test_suite("slow") * doctest::skip())
{
    const fs::path drive = fs::path("/") / "d";
    const HomeOfSongs onDrive{drive / "App"};
    for (const bool isOut : {false, true})
        for (const bool startsFirst : {true, false}) {
            bool hasFailed = true;
            for (int call = 1; hasFailed; ++call) {
                CAPTURE(isOut);
                CAPTURE(startsFirst);
                CAPTURE(call);
                Rig rig;
                rig.disk.driveNumbers = {{computer, "1"}, {drive, "2"}};
                rig.makeFolder(onDrive.at("Songs"));
                const HomeOfSongs& first = isOut ? onDrive : older;
                for (const char* name : {"Bus", "Tram", "Car"})
                    CHECK(rig.save(first, "Songs/" + std::string(name) + ".rib", name));
                const std::string mark = markOf(rig.disk, first.folder);
                for (const fs::path& file : rig.disk.filesIn(first.folder)) // In Explorer.
                    rig.put(moved, Rig::nameIn(file, first.folder), *rig.disk.at(file));
                if (isOut)
                    rig.disk.removedDrives.insert(drive);

                SpareCopies app = rig.app(moved);
                int calls = 0;
                hasFailed = false;
                rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                    if (++calls == call)
                        rig.disk.failEvery("", "", DiskResult::inUse);
                    else if (calls == call + 1)
                        rig.disk.repair();
                    hasFailed = hasFailed || calls == call;
                };
                if (startsFirst)
                    app.start();
                const fs::path bus = moved.at("Songs/Bus.rib");
                rig.disk.takeAway(bus);
                const bool isDone = app.forget(bus, checksumOf("Bus"));
                rig.disk.beforeCall = {};
                rig.disk.repair();
                CHECK((isDone || app.forget(bus, checksumOf("Bus"))));
                CHECK(rig.copies(spare / "kept" / mark) == Names{"Bus", "Car", "Tram"});
            }
        }
}

TEST_CASE("spare copies: nobody knows the number of a drive that is out, so its copies stay whatever happens here")
{
    const HomeOfSongs onDrive{fs::path("/") / "d" / "App"};
    Rig rig;
    rig.disk.driveNumbers = {{computer, "1"}};
    rig.makeFolder(onDrive.at("Songs"));
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(onDrive, "Songs/" + std::string(name) + ".rib", name));
    for (const fs::path& file : rig.disk.filesIn(onDrive.folder)) // In Explorer.
        rig.put(moved, Rig::nameIn(file, onDrive.folder), *rig.disk.at(file));
    SUBCASE("somebody has copied the folder") {}
    SUBCASE("somebody has moved the folder, which looks the same") { rig.deleteFolder(onDrive.folder); }
    rig.disk.removedDrives.insert(fs::path("/") / "d");
    const std::string mark = markOf(rig.disk, moved.folder);
    CHECK(rig.askedAt(moved).empty());
    CHECK(rig.deleteInApp(moved, "Songs/Bus.rib"));
    CHECK(rig.save(moved, "Songs/Tram.rib", "Tram with a roof"));
    CHECK(rig.askedAt(moved).empty());
    rig.app(moved).tidy();
    CHECK(rig.copies(spare / "kept" / mark) == Names{"Bus", "Car", "Tram"});
    CHECK(rig.copies() == Names{"Bus", "Car", "Car", "Tram", "Tram with a roof"});
}

namespace {

/// A hard disk with a cable, which is no stick for the system. Its home folder was copied to the computer, it is out,
/// and something else is in its place.
struct DiskWithCable {
    explicit DiskWithCable(const char* numberInItsPlace)
    {
        rig.disk.driveNumbers = {{computer, "1"}, {place, "2"}, {away, "2"}};
        rig.makeFolder(first.at("Songs"));
        for (const char* name : {"Bus", "Tram", "Car"})
            CHECK(rig.save(first, "Songs/" + std::string(name) + ".rib", name));
        mark = markOf(rig.disk, first.folder);
        for (const fs::path& file : rig.disk.filesIn(first.folder)) // In Explorer.
            rig.put(moved, Rig::nameIn(file, first.folder), *rig.disk.at(file));
        rig.moveFolder(first, {away / "App"});
        rig.disk.removedDrives.insert(away);
        rig.makeFolder(place);
        rig.disk.driveNumbers[place] = numberInItsPlace;
    }

    Names copiesOfFirst() const { return rig.copies(spare / "kept" / mark); }

    void checkThatNothingIsLostWhenItIsInAgain()
    {
        rig.disk.removedDrives.clear();
        rig.deleteFolder(first.folder);
        rig.moveFolder({away / "App"}, first);
        rig.disk.driveNumbers[place] = "2";
        CHECK(rig.askedAt(first).empty());
        rig.app(first).tidy();
        CHECK(copiesOfFirst() == Names{"Bus", "Car", "Tram"});
        CHECK(rig.songsIn(first.folder).size() == 3);
    }

    const fs::path place = fs::path("/") / "d";
    const fs::path away = fs::path("/") / "f"; ///< Nobody can reach this one while it is out.
    const HomeOfSongs first{place / "App"};
    std::string mark;
    Rig rig;
};

/// Another disk, a folder on the disk of the computer, and one of which the system does not say the number.
constexpr std::array<const char*, 3> numbersInItsPlace{"3", "1", ""};

} // namespace

TEST_CASE("spare copies: another drive is in the place of the first folder, and somebody deletes a song in its copy")
{
    for (const char* number : numbersInItsPlace) {
        CAPTURE(number);
        DiskWithCable disk(number);
        Rig& rig = disk.rig;
        CHECK(rig.askedAt(moved).empty());
        CHECK(disk.copiesOfFirst() == Names{"Bus", "Car", "Tram"});
        rig.app(moved).tidy();
        CHECK(rig.deleteInApp(moved, "Songs/Tram.rib"));
        for (int start = 0; start < 3; ++start) {
            CHECK(rig.askedAt(moved).empty());
            CHECK(disk.copiesOfFirst() == Names{"Bus", "Car"});
            CHECK(rig.copies(spare / "missing") == Names{"Tram", "Tram"}); // One for each folder.
            rig.app(moved).tidy();
        }
        disk.checkThatNothingIsLostWhenItIsInAgain();
    }
}

TEST_CASE("spare copies: another drive is in the place of the first folder, and one of its songs is not here")
{
    for (const char* number : numbersInItsPlace) {
        CAPTURE(number);
        DiskWithCable disk(number);
        Rig& rig = disk.rig;
        rig.disk.takeAway(moved.at("Songs/Bus.rib"));
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib"}); // The first disk can also be broken.
        CHECK(rig.bringAllBack(moved).empty());
        CHECK(rig.songsIn(moved.folder).size() == 3);
        CHECK(rig.askedAt(moved).empty());
        CHECK(disk.copiesOfFirst() == Names{"Car", "Tram"});
        disk.checkThatNothingIsLostWhenItIsInAgain();
    }
}

TEST_CASE("spare copies: another drive with the same songs is in the place of the first folder")
{
    for (const char* number : numbersInItsPlace) {
        CAPTURE(number);
        DiskWithCable disk(number);
        Rig& rig = disk.rig;
        for (const char* name : {"Bus", "Tram", "Car"})
            rig.put(disk.first, "Songs/" + std::string(name) + ".rib", name);
        CHECK(rig.askedAt(disk.first).empty());
        rig.app(disk.first).tidy();
        CHECK(disk.copiesOfFirst() == Names{"Bus", "Car", "Tram"});
        CHECK(rig.deleteInApp(disk.first, "Songs/Tram.rib"));
        CHECK(rig.askedAt(disk.first).empty());
        CHECK(disk.copiesOfFirst() == Names{"Bus", "Car"});
        CHECK(rig.copies(spare / "missing") == Names{"Tram", "Tram"}); // One for each folder.
        disk.checkThatNothingIsLostWhenItIsInAgain();
    }
}

TEST_CASE("spare copies: a home folder goes to another drive and is copied back, and each has copies of its own")
{
    const fs::path drive = fs::path("/") / "d";
    const HomeOfSongs onDrive{drive / "App"};
    for (const bool isKnown : {true, false}) { // The number of the other drive.
        CAPTURE(isKnown);
        Rig rig;
        rig.disk.driveNumbers = {{computer, "1"}};
        if (isKnown)
            rig.disk.driveNumbers[drive] = "2";
        rig.makeFolder(onDrive.at("Songs"));
        CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
        const std::string mark = markOf(rig.disk, older.folder);
        rig.moveFolder(older, onDrive);
        CHECK(rig.askedAt(onDrive).empty());
        CHECK(rig.save(onDrive, "Songs/Tram.rib", "tram"));
        CHECK(rig.save(onDrive, "Songs/Car.rib", "car"));
        for (const fs::path& file : rig.disk.filesIn(onDrive.folder)) // In Explorer.
            rig.put(older, Rig::nameIn(file, onDrive.folder), *rig.disk.at(file));
        rig.disk.removedDrives.insert(drive);

        CHECK(rig.askedAt(older).empty());
        CHECK(rig.deleteInApp(older, "Songs/Tram.rib"));
        CHECK(rig.save(older, "Songs/Car.rib", "car with a roof"));
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "kept" / mark) == Names{"bus", "car", "tram"});
        rig.disk.removedDrives.clear();
        CHECK(rig.askedAt(onDrive).empty());
        CHECK(rig.copies(spare / "kept" / mark) == Names{"bus", "car", "tram"});
    }
}

TEST_CASE("spare copies: a folder has moved without its app, and another one in its old place saves the same song")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.moveFolder(older, moved);
    rig.put(older, "Songs/Bus.rib", "bus"); // Out of a new copy of the app, which has not looked for lost songs yet.
    CHECK(rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.save(older, "Songs/Bus.rib", "bus with two floors")); // Of this one, nobody wants the last state.
    CHECK(rig.copies() == Names{"bus", "bus with two floors", "tram"});
    SUBCASE("the first folder is gone before its app has run again")
    {
        rig.deleteFolder(moved.folder);
        rig.app(newer).start();
        CHECK(rig.copies() == Names{"bus", "bus with two floors", "tram"});
    }
    SUBCASE("its app runs again")
    {
        CHECK(rig.askedAt(moved).empty());
        rig.app(moved).tidy();
        CHECK(rig.copies(spare / "kept" / markOf(rig.disk, moved.folder)) == Names{"bus", "tram"});
    }
}

TEST_CASE("spare copies: a folder that cannot get its own mark yet asks about no songs of the first one")
{
    Rig rig;
    rig.disk.driveNumbers = {{computer, "1"}, {fs::path("/") / "e", "2"}};
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Tram.rib", "tram"));
    rig.put(moved, "about-this-folder.txt", *rig.disk.at(noteIn(onStick.folder))); // Copied without the songs.
    rig.makeFolder(moved.at("Songs"));
    rig.disk.removedDrives.insert(fs::path("/") / "e");
    rig.disk.failEvery("append", "about", DiskResult::inUse);
    CHECK(rig.askedAt(moved).empty());
    rig.disk.repair();
    CHECK(rig.askedAt(moved).empty());
    CHECK(rig.copies(spare / "kept") == Names{"bus", "tram"});
}

TEST_CASE("spare copies: the app says that a song has a copy only when that surely belongs to this folder")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    const auto hasCopy = [&](const HomeOfSongs& home, const char* contents = "bus") {
        return SpareCopies::hasCopyOf(rig.disk, spare, home.folder, home.at("Songs/Bus.rib"), checksumOf(contents));
    };
    CHECK(hasCopy(older));
    CHECK(!hasCopy(older, "bus with a roof"));
    SUBCASE("a copied folder has the mark of the first one until its own first start") { rig.copyFolder(older, moved); }
    SUBCASE("somebody has moved the folder, and no app has been started there yet") { rig.moveFolder(older, moved); }
    CHECK(!hasCopy(moved));
    rig.app(moved).start();
    rig.app(moved).tidy();
    CHECK(hasCopy(moved));
    CHECK(rig.copies(spare / "kept") == Names(rig.disk.has(older.at("Songs/Bus.rib")) ? 2 : 1, "bus"));
}

TEST_CASE("spare copies: the app promises no copy while it cannot read the other folder with the same mark")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.moveFolder(older, moved);
    rig.app(moved).start();
    const auto hasCopy = [&] {
        return SpareCopies::hasCopyOf(rig.disk, spare, moved.folder, moved.at("Songs/Bus.rib"), checksumOf("bus"));
    };
    CHECK(hasCopy());
    rig.copyFolder(moved, older); // Such as from a backup.
    CHECK(!hasCopy());
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) { // Only one of the two cannot be read.
        rig.disk.repair();
        if (Rig::isIn(path, older.folder))
            rig.disk.failEvery("read", "about-this-folder", DiskResult::inUse);
    };
    CHECK(!hasCopy());
}

TEST_CASE("spare copies: a folder that somebody has moved is the only one with its mark, and has the copies for itself")
{
    Rig rig;
    rig.disk.driveNumbers = {{computer, "1"}, {fs::path("/") / "e", "2"}};
    const auto saveBoth = [&](const HomeOfSongs& home) {
        CHECK(rig.save(home, "Songs/Bus.rib", "bus"));
        CHECK(rig.save(home, "Songs/Tram.rib", "tram"));
    };
    SUBCASE("from a stick that is out by now")
    {
        saveBoth(onStick);
        rig.moveFolder(onStick, moved);
        CHECK(rig.askedAt(moved).empty());
        rig.disk.removedDrives.insert(fs::path("/") / "e");
    }
    SUBCASE("on the computer")
    {
        saveBoth(older);
        rig.moveFolder(older, moved);
    }
    SUBCASE("on the computer, and another folder is in its old place")
    {
        saveBoth(older);
        rig.moveFolder(older, moved);
        rig.makeFolder(older.at("Songs"));
        CHECK(rig.save(older, "Songs/Car.rib", "car"));
    }
    CHECK(rig.askedAt(moved).empty());
    CHECK(rig.deleteInApp(moved, "Songs/Bus.rib"));
    CHECK(rig.save(moved, "Songs/Tram.rib", "tram with a roof"));
    const Names copies = rig.copies();
    CHECK(std::ranges::find(copies, "tram") == copies.end()); // The new state has its place.
    CHECK(std::ranges::count(copies, "bus") == 1);
    CHECK(rig.copies(spare / "missing") == Names{"bus"});
}

TEST_CASE("spare copies: a folder is copied on a stick, which has another letter then, and the first keeps its copy")
{
    const fs::path stick = fs::path("/") / "e";
    const fs::path letterNow = fs::path("/") / "f";
    const HomeOfSongs original{stick / "Original"};
    const HomeOfSongs second{letterNow / "Second"};
    for (const bool isNumberKnown : {true, false})
        for (const bool isAnotherInPlace : {true, false})
            for (const bool isDeleted : {true, false}) {
                CAPTURE(isNumberKnown);
                CAPTURE(isAnotherInPlace);
                CAPTURE(isDeleted);
                Rig rig;
                rig.isOnRemovableDrive = [](const fs::path& folder) { return !Rig::isIn(folder, computer); };
                if (isNumberKnown)
                    rig.disk.driveNumbers[stick] = "4711";
                CHECK(rig.save(original, "Songs/Bus.rib", "bus"));
                CHECK(rig.save(original, "Songs/Tram.rib", "tram"));
                rig.copyFolder(original, {stick / "Second"});
                rig.changeLetter(stick, letterNow);
                if (isAnotherInPlace)
                    rig.makeFolder(stick);
                else
                    rig.disk.removedDrives.insert(stick);
                if (isAnotherInPlace && isNumberKnown)
                    rig.disk.driveNumbers[stick] = "815";
                CHECK((isDeleted ? rig.deleteInApp(second, "Songs/Bus.rib")
                                 : rig.save(second, "Songs/Bus.rib", "bus with a roof")));
                const std::string mark = markOf(rig.disk, letterNow / "Original");
                CHECK(markOf(rig.disk, second.folder) != mark);
                CHECK(rig.copies(spare / "kept" / mark) == Names{"bus", "tram"});
            }
}

TEST_CASE("spare copies: a folder is moved on a stick, which has another letter then, and it keeps its copies")
{
    const fs::path stick = fs::path("/") / "e";
    const fs::path letterNow = fs::path("/") / "f";
    const HomeOfSongs original{stick / "Original"};
    const HomeOfSongs second{letterNow / "Second"};
    for (const bool isAnotherInPlace : {true, false}) {
        CAPTURE(isAnotherInPlace);
        Rig rig;
        rig.disk.driveNumbers[stick] = "4711";
        CHECK(rig.save(original, "Songs/Bus.rib", "bus"));
        CHECK(rig.save(original, "Songs/Tram.rib", "tram"));
        CHECK(rig.save(newer, "Songs/Car.rib", "car"));
        const std::string mark = markOf(rig.disk, original.folder);
        rig.moveFolder(original, {stick / "Second"});
        rig.changeLetter(stick, letterNow);
        if (isAnotherInPlace) {
            rig.makeFolder(stick);
            rig.disk.driveNumbers[stick] = "815";
        }
        CHECK(rig.askedAt(second).empty());
        CHECK(markOf(rig.disk, second.folder) == mark);
        const auto used = UsedFolders(rig.disk, spare / "homes").newestFirst().value();
        REQUIRE(used.size() == 2);
        CHECK(used.front().home.folder == newer.folder); // Its turn stays.
        CHECK(used.back().home.folder == second.folder);
        rig.deleteFolder(second.at("Songs"));
        CHECK(rig.askedAt(second).size() == 2);
    }
}

TEST_CASE("spare copies: nobody can say which of two equal sticks is in, and the copy for the other one stays")
{
    const fs::path stick = onStick.folder.parent_path();
    const std::string none;
    const std::string some = "4711";
    for (const auto& [before, now] : {std::pair(none, none), std::pair(none, some), std::pair(some, none)})
        for (const std::string& name : {std::string("Songs/Bus.rib"), std::string("Sounds/Bus.bit")})
            for (const bool isDeleted : {true, false}) {
                CAPTURE(before);
                CAPTURE(now);
                CAPTURE(name);
                CAPTURE(isDeleted);
                Rig rig;
                rig.disk.driveNumbers[stick] = before;
                CHECK(rig.save(onStick, name, "bus"));
                rig.disk.driveNumbers[stick] = now; // The other one has the same files, and nobody notices it.
                CHECK((isDeleted ? rig.deleteInApp(onStick, name) : rig.save(onStick, name, "bus with a roof")));
                CHECK(rig.copies(spare / "missing") == Names{"bus"});
            }
}

TEST_CASE("spare copies: somebody saves 200 times on a drive without a number, and one old state is put aside")
{
    for (const bool isNumberKnown : {false, true}) {
        CAPTURE(isNumberKnown);
        const std::string bus = "Songs/Bus.rib";
        Rig rig;
        if (isNumberKnown)
            rig.disk.driveNumbers[onStick.folder.parent_path()] = "4711";
        int count = 0;
        for (std::size_t evening = 0; evening < 3; ++evening) {
            CAPTURE(evening);
            SpareCopies app = rig.app(onStick);
            app.start();
            for (int save = 0; save < 200; ++save)
                CHECK(rig.save(app, onStick, bus, "state " + std::to_string(++count)));
            CHECK(rig.copies(spare / "kept") == Names{"state " + std::to_string(count)});
            CHECK(rig.copies(spare / "missing").size() == (isNumberKnown ? 0 : evening));
        }
        // The same state is never there twice.
        const std::string last = "state " + std::to_string(count);
        CHECK(rig.save(onStick, bus, "another"));
        CHECK(rig.save(onStick, bus, last));
        const Names missing = rig.copies(spare / "missing");
        CHECK(std::ranges::count(missing, last) == (isNumberKnown ? 0 : 1));
        CHECK(rig.save(onStick, bus, "one more"));
        CHECK(rig.copies(spare / "missing") == missing);
    }
}

TEST_CASE("spare copies: nobody can say whether a newer state is complete, and the copy stays in its place")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.disk.failEvery("look", "Bus.rib.next", DiskResult::inUse);
    CHECK(!rig.deleteInApp(older, "Songs/Bus.rib"));
    CHECK(rig.copies(spare / "kept") == Names{"bus"});
    rig.disk.repair();
    CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), checksumOf("bus")));
    CHECK(rig.copies(spare / "missing") == Names{"bus"});
}

TEST_CASE("spare copies: Delete or Save has to wait, and another stick is in the place by then")
{
    const fs::path stick = onStick.folder.parent_path();
    struct Way {
        bool isDeleted;
        bool hasOther; ///< The other stick, a song with this name.
    };
    for (const std::string& name : {std::string("Songs/Bus.rib"), std::string("Sounds/Bus.bit")})
        for (const bool isNumberKnown : {true, false})
            for (const bool isCopy : {true, false})
                for (const Way way : {Way{true, true}, Way{true, false}, Way{false, true}, Way{false, false}}) {
                    CAPTURE(name);
                    CAPTURE(isNumberKnown);
                    CAPTURE(isCopy);
                    CAPTURE(way.isDeleted);
                    CAPTURE(way.hasOther);
                    Rig rig;
                    if (isNumberKnown)
                        rig.disk.driveNumbers[stick] = "4711";
                    CHECK(rig.save(onStick, name, "bus"));
                    CHECK(rig.save(onStick, "Songs/Tram.rib", "tram"));
                    const FakeDisk copied = rig.disk; // With the mark, and with the song.
                    SpareCopies app = rig.app(onStick);
                    app.start();
                    const fs::path song = onStick.at(name);
                    const HomeThen then = homeNow(rig.disk, onStick.folder, song);
                    way.isDeleted ? rig.disk.takeAway(song) : rig.disk.put(song, "bus with a roof");
                    const auto tryIt = [&] {
                        return way.isDeleted ? app.forget(song, checksumOf("bus"), then)
                                             : app.keep(song, checksumOf("bus"), checksumOf("bus with a roof"), then);
                    };
                    rig.disk.refuseLock(spare / "lock", DiskResult::inUse);
                    CHECK(!tryIt());
                    rig.disk.repair();

                    std::map<fs::path, test::FakeFile> first;
                    for (const fs::path& file : rig.disk.filesIn(stick))
                        first[file] = rig.disk.files.at(file);
                    rig.deleteFolder(onStick.folder);
                    for (const fs::path& file : copied.filesIn(stick))
                        rig.put(onStick, Rig::nameIn(file, onStick.folder), *copied.at(file));
                    if (!way.hasOther)
                        rig.disk.takeAway(song);
                    if (!isCopy) {
                        rig.disk.takeAway(noteIn(onStick.folder));
                        REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
                    }
                    if (isNumberKnown)
                        rig.disk.driveNumbers[stick] = "815";
                    const auto before = rig.disk.files;
                    // Or else nobody can tell them apart. A song that is there was not deleted.
                    if (isNumberKnown || !isCopy || (way.isDeleted && way.hasOther)) {
                        CHECK(!tryIt());
                        CHECK(std::ranges::equal(before, rig.disk.files, {},
                                                 [](const auto& file) { return file.first; },
                                                 [](const auto& file) { return file.first; }));
                        CHECK(*rig.disk.at(noteIn(onStick.folder)) == before.at(noteIn(onStick.folder)).contents);
                        CHECK(rig.copies(spare / "missing").empty());
                    }

                    rig.deleteFolder(onStick.folder); // And the first one is back.
                    for (const auto& [file, contents] : first)
                        rig.put(onStick, Rig::nameIn(file, onStick.folder), contents.contents);
                    if (isNumberKnown)
                        rig.disk.driveNumbers[stick] = "4711";
                    CHECK(tryIt());
                    const Names all = rig.copies();
                    const bool isAside = way.isDeleted || !isNumberKnown; // Or else the new state has its place.
                    CHECK(std::ranges::count(all, "bus") == (isAside ? 1 : 0));
                    CHECK(rig.copies(spare / "missing") == (isAside ? Names{"bus"} : Names{}));
                }
}

TEST_CASE("spare copies: a song or a sound that somebody has deleted in the app is in no later question")
{
    const fs::path stick = onStick.folder.parent_path();
    const fs::path letterNow = fs::path("/") / "f";
    for (const std::string& ending : {std::string(".rib"), std::string(".bit")}) {
        CAPTURE(ending);
        const std::string folder = ending == ".rib" ? "Songs" : "Sounds";
        const auto nameOf = [&](const std::string& name) { return folder + "/" + name + ending; };
        const auto isAsked = [&](const Names& asked, const std::string& name) {
            return std::ranges::count(asked, nameOf(name)) > 0;
        };
        Rig rig;
        rig.disk.driveNumbers[stick] = "4711";
        const auto saveAll = [&](const HomeOfSongs& home) {
            for (const char* name : {"Bus", "Tram", "Car"})
                CHECK(rig.save(home, nameOf(name), name));
        };
        SUBCASE("after a restart, and then its folder is gone")
        {
            saveAll(older);
            CHECK(rig.deleteInApp(older, nameOf("Bus")));
            CHECK(rig.copies(spare / "missing") == Names{"Bus"});
            CHECK(rig.askedAt(older).empty());
            const bool isWhole = ending == ".rib";
            rig.deleteFolder(isWhole ? older.folder : older.at(folder));
            const Names asked = rig.askedAt(isWhole ? newer : older);
            CHECK(asked.size() == 2);
            CHECK(!isAsked(asked, "Bus"));
        }
        SUBCASE("in a copied folder")
        {
            saveAll(older);
            rig.copyFolder(older, moved);
            CHECK(rig.askedAt(moved).empty());
            rig.app(moved).tidy();
            CHECK(rig.deleteInApp(older, nameOf("Bus")));
            // The other one still has it, and nothing happens there.
            CHECK(rig.askedAt(moved).empty());
            CHECK(rig.disk.has(moved.at(nameOf("Bus"))));
            CHECK(rig.copies(spare / "kept" / markOf(rig.disk, moved.folder)) == Names{"Bus", "Car", "Tram"});
            rig.deleteFolder(older.folder);
            const Names asked = rig.askedAt(newer);
            CHECK(asked.size() == 2);
            CHECK(!isAsked(asked, "Bus"));
        }
        SUBCASE("with another drive letter")
        {
            saveAll(onStick);
            CHECK(rig.deleteInApp(onStick, nameOf("Bus")));
            rig.changeLetter(stick, letterNow);
            const HomeOfSongs now{letterNow / "App"};
            CHECK(rig.askedAt(now).empty());
            rig.deleteFolder(now.at(folder));
            const Names asked = rig.askedAt(now);
            CHECK(asked.size() == 2);
            CHECK(!isAsked(asked, "Bus"));
        }
        const Names all = rig.copies();
        CHECK(std::ranges::count(all, "Bus") >= 1); // It is among the missing ones, and nobody loses it.
    }
}

TEST_CASE("spare copies: a start finds room for a new song beside those of missing ones, and for one that has grown")
{
    Rig rig;
    SUBCASE("new")
    {
        rig.limit = 9;
        for (const char* name : {"Bus", "Car", "Van"})
            CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "missing") == Names{"Bus"});
        rig.put(older, "Songs/Jet.rib", "Jet");
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "kept") == Names{"Car", "Jet", "Van"});
    }
    SUBCASE("grown")
    {
        rig.limit = 10;
        CHECK(rig.save(older, "Songs/Bus.rib", "12345678"));
        rig.put(older, "Songs/Bus.rib", "123456789"); // Somebody has put it there in Explorer.
        rig.app(older).tidy();
        CHECK(rig.copies(spare / "kept") == Names{"123456789"});
        CHECK(rig.copies() == Names{"12345678", "123456789"});
    }
}

TEST_CASE("spare copies: those of deleted songs take no room from a song that is still there")
{
    Rig rig;
    rig.limit = 20;
    SpareCopies app = rig.app(older);
    for (int song = 0; song < 10; ++song) {
        const std::string name = "Songs/" + std::to_string(song) + ".rib";
        CHECK(rig.save(app, older, name, "ten bytes" + std::to_string(song)));
        CHECK(rig.deleteInApp(older, name));
    }
    REQUIRE(rig.copies(spare / "missing").size() == 10);
    CHECK(rig.save(app, older, "Songs/Bus.rib", "a bus of 20 bytes..."));
    CHECK(rig.copies(spare / "kept") == Names{"a bus of 20 bytes..."});
    CHECK(!app.mustTellOfNoRoom());
    rig.put(newer, "Songs/Tram.rib", "tram"); // At a start, too.
    rig.limit = 40;
    rig.app(newer).tidy();
    CHECK(rig.copies(spare / "kept") == Names{"a bus of 20 bytes...", "tram"});
}

TEST_CASE("spare copies: a list that cannot be read is not an empty one, and the app can say so")
{
    for (const std::string& part :
         {std::string("given-up"), std::string("homes"), std::string("where"), std::string("lost")})
        for (const bool isOnlyShort : {true, false}) {
            CAPTURE(part);
            CAPTURE(isOnlyShort);
            Rig rig;
            for (const char* name : {"Bus", "Tram", "Car"})
                CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
            CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
            const std::string mark = markOf(rig.disk, older.folder);
            rig.deleteFolder(older.folder);
            CHECK(rig.app(newer).start());
            REQUIRE(rig.copies(spare / "lost") == Names{"Car", "Tram"});
            const auto before = rig.disk.files;

            rig.disk.failEvery(part == "lost" ? "list folders" : "read", part, DiskResult::inUse);
            if (isOnlyShort && part != "lost")
                rig.disk.whileWaiting = [&] { rig.disk.repair(); };
            else {
                SpareCopies app = rig.app(newer);
                CHECK(app.start()); // No other copy of the app is at work.
                const auto list = app.unreadableList();
                REQUIRE(list);
                CHECK(textOf(list->file.filename()) == part);
                CHECK(list->why == DiskResult::inUse);
                CHECK(!app.nextToBringBack());
                CHECK(!app.isDoneWith(mark));
                app.tidy();
                rig.put(newer, "Songs/New.rib", "new");
                CHECK(!app.keep(newer.at("Songs/New.rib"), std::nullopt, checksumOf("new")));
                CHECK(!app.forget(newer.at("Songs/Old.rib"), checksumOf("old")));
                rig.disk.takeAway(newer.at("Songs/New.rib"));
                for (const auto& [file, contents] : before) { // The other lists may get new lines.
                    REQUIRE(rig.disk.has(file));
                    CHECK(rig.disk.at(file)->starts_with(contents.contents));
                }
                rig.disk.repair();
            }
            Names asked = rig.askedAt(newer);
            std::ranges::sort(asked);
            CHECK(asked == Names{"Songs/Car.rib", "Songs/Tram.rib"});
        }
}

TEST_CASE("spare copies: not every copy can be listed when somebody deletes them, and the app asks about the rest")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    REQUIRE(asked->songs.size() == 2);
    rig.disk.failEvery("list", "Band", DiskResult::inUse);
    CHECK(rig.app(newer).drop(*asked) != DiskResult::done);
    rig.disk.repair();
    CHECK(rig.copies() == Names{"tram"});
    CHECK(rig.askedAt(newer) == Names{"Songs/Band/Tram.rib"}); // Such as after Later and a new start.
}

TEST_CASE("spare copies: a moved home folder loses Songs before its app has started again")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Car.rib", "car")); // In an old release, which is gone.
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(newer, "Songs/Tram.rib", "tram"));
    rig.app(newer).tidy();
    rig.deleteFolder(older.folder);
    rig.app(newer).tidy();
    const HomeOfSongs another{computer / "user" / "Another"};
    rig.moveFolder(newer, moved);
    CHECK(rig.save(another, "Songs/Boat.rib", "boat"));
    rig.deleteFolder(moved.at("Songs"));
    Names asked = rig.askedAt(moved);
    std::ranges::sort(asked);
    CHECK(asked == Names{"Songs/Bus.rib", "Songs/Car.rib", "Songs/Tram.rib"});
    rig.bringAllBack(moved);
    CHECK(countOf(rig.songsIn(moved.folder), "car") == 1);
}

namespace {

/// Somebody works with the app in home folders on two drives and on two sticks with the same letter, and with Explorer,
/// in any order. The app stops and calls fail. Songs are only in the cloud, damaged, or changed by other programs.
///
/// This keeps a book of its own: who has said about which song in which home folder that nobody wants its copy. A copy
/// may go only then, or when the same is in another file that can be read.
struct RandomWork {
    using Copies = std::set<std::pair<std::string, std::string>>; ///< The mark of the home folder, and what is in it.
    using Files = std::map<fs::path, test::FakeFile>;

    struct Question {
        SongsToBringBack asked;
        std::set<std::string> shown; ///< What is in those songs.
    };
    struct NotKept {
        std::optional<std::string> replaced;
        std::string saved;
        HomeThen home;
    };
    struct NotForgotten {
        std::optional<std::string> contents;
        HomeThen home;
    };
    /// What one copy of the app knows as long as it is open.
    struct OpenApp {
        SpareCopies copies;
        std::optional<Question> question = {};
        std::map<std::string, NotKept> notKept = {};
        std::map<std::string, NotForgotten> notForgotten = {};
        std::map<std::string, std::string> written = {}; ///< The copies that it has made itself, for each song.
    };

    explicit RandomWork(unsigned seed) : random(seed)
    {
        rig.isOnRemovableDrive = [](const fs::path& folder) { return Rig::isIn(folder, stick); };
        rig.isWhole = [](const std::string&, const std::string& contents) { return contents.ends_with("."); };
        rig.disk.driveNumbers = {{computer, "1"}, {secondDrive, "2"}, {stick, "3"}};
        if (seed % 4 == 0) // The system does not say it for every drive.
            rig.disk.driveNumbers.erase(secondDrive);
        if (seed % 4 == 1)
            rig.disk.driveNumbers.erase(stick);
        rig.limit = any(3) == 0 ? 60 : SpareCopies::usualLimit;
        for (const HomeOfSongs& home : homes)
            rig.makeFolder(home.at("Songs"));
    }

    std::size_t any(std::size_t choices)
    {
        return std::uniform_int_distribution<std::size_t>(0, choices - 1)(random);
    }
    std::string letter() { return std::string(1, static_cast<char>('A' + any(5))); }
    std::string anyName() { return (any(4) == 0 ? "Sounds/" + letter() + ".bit" : "Songs/" + letter() + ".rib"); }
    bool isIn(const HomeOfSongs& home) const
    {
        return std::ranges::none_of(rig.disk.removedDrives,
                                    [&](const fs::path& drive) { return Rig::isIn(home.folder, drive); });
    }
    const HomeOfSongs& anyHome()
    {
        const HomeOfSongs& home = homes[any(homes.size())];
        return isIn(home) ? home : homes.front();
    }
    std::vector<fs::path> songsIn(const fs::path& folder) const
    {
        std::vector<fs::path> all;
        for (const fs::path& file : rig.disk.filesIn(folder))
            if (Rig::isSong(file))
                all.push_back(file);
        return all;
    }
    std::optional<fs::path> anySongIn(const HomeOfSongs& home)
    {
        const auto all = songsIn(home.folder);
        return all.empty() ? std::nullopt : std::optional(all[any(all.size())]);
    }

    // The book.

    static fs::path driveOf(const HomeOfSongs& home)
    {
        return home.folder.root_path() / *home.folder.relative_path().begin();
    }
    bool hasNumber(const HomeOfSongs& home) const { return rig.disk.driveNumbers.contains(driveOf(home)); }
    /// Two sticks have the same path. The book knows which one is in, also when the app cannot know it.
    static std::string keyOf(const HomeOfSongs& home, const std::string& stickThatIsIn)
    {
        return (driveOf(home) == stick ? stickThatIsIn : "") + textOf(home.folder);
    }
    std::string keyOf(const HomeOfSongs& home) const { return keyOf(home, stickInPlace); }
    /// A copied folder has the mark of the first one until the app has started in it. Then it is not its own yet.
    void noteMarkOf(const HomeOfSongs& home)
    {
        const std::string mark = markOf(rig.disk, home.folder);
        const auto list = rig.disk.at(spare / "homes");
        if (mark.empty() || !list || list->find(mark) == std::string::npos)
            return;
        const auto owner = ownerOf.find(mark);
        if (owner == ownerOf.end() || !marksThatAreThere().contains({owner->second, mark}))
            ownerOf[mark] = keyOf(home);
    }
    /// With those on the stick that is out, and on a drive that is out.
    std::set<std::pair<std::string, std::string>> marksThatAreThere()
    {
        std::set<std::pair<std::string, std::string>> all;
        const auto addAll = [&](FakeDisk disk, const std::string& stickThatIsIn) {
            disk.removedDrives.clear();
            for (const HomeOfSongs& home : homes)
                if (const std::string mark = markOf(disk, home.folder); !mark.empty())
                    all.emplace(keyOf(home, stickThatIsIn), mark);
        };
        addAll(rig.disk, stickInPlace);
        FakeDisk other = rig.disk;
        other.files = otherStick.files;
        other.folders.insert(onStick.folder);
        addAll(std::move(other), otherStick.name);
        return all;
    }
    /// It does not count for a folder with another mark that has been in this place before.
    void say(const HomeOfSongs& home, const std::string& contents)
    {
        noteMarkOf(home);
        said.emplace(markOf(rig.disk, home.folder), contents);
    }
    /// The app was stopped when a new copy was complete. The next start removes the one that it has replaced.
    bool isBeingReplaced(const std::string& mark, const std::string& contents) const
    {
        return std::ranges::any_of(rig.disk.filesIn(spare / "kept" / mark), [&](const fs::path& file) {
            const fs::path place = fs::path(file).replace_extension();
            return file.extension() == ".next" &&
                   (rig.disk.at(place) == contents || rig.disk.at(fs::path(place) += ".last") == contents);
        });
    }
    /// What somebody has said about a song does not count any more when it is there again.
    void forgetWhatIsThereAgain()
    {
        for (const HomeOfSongs& home : homes)
            for (const fs::path& song : songsIn(home.folder)) {
                const auto isThereAgain = [&](const auto& each) {
                    const auto owner = ownerOf.find(each.first);
                    return each.second == *rig.disk.at(song) && owner != ownerOf.end() && owner->second == keyOf(home);
                };
                std::erase_if(said, [&](const auto& each) {
                    return isThereAgain(each) && !isBeingReplaced(each.first, each.second);
                });
                std::erase_if(deletedInApp, isThereAgain);
            }
    }
    /// Save takes the place of the state before. On a drive without a number, only the app that has written its copy
    /// can know that it is no copy of a song on another drive.
    bool mayReplace(const HomeOfSongs& home, const std::string& name, const std::string& replaced) const
    {
        const auto app = open.find(textOf(home.folder));
        if (hasNumber(home) || app == open.end())
            return hasNumber(home);
        const auto last = app->second->written.find(name);
        return last != app->second->written.end() && last->second == replaced;
    }
    Copies copies() const
    {
        Copies all;
        for (const fs::path& file : songsIn(spare)) {
            const std::string name = Rig::nameIn(file, spare);
            const auto afterGroup = name.find('/') + 1;
            const std::string place = name.substr(afterGroup, name.find('/', afterGroup) - afterGroup);
            std::string mark = name.starts_with("lost/") ? place.substr(0, place.rfind('-')) : place;
            if (name.starts_with("missing/"))
                for (const auto& line : linesOfNote(rig.disk.at(spare / "missing" / place / "where").value_or("")))
                    for (const auto& [key, value] : line)
                        mark = key == "mark" ? value : mark;
            all.emplace(mark, *rig.disk.at(file));
        }
        return all;
    }
    /// The app can have read the same song only among the copies and in the home folder in which it was at work.
    void checkAfterWorkIn(const HomeOfSongs& home)
    {
        const Copies now = copies();
        std::set<std::string> there;
        for (const auto& [mark, contents] : now)
            there.insert(contents);
        for (const fs::path& song : songsIn(home.folder))
            if (isIn(home) && !rig.disk.onlyInCloud.contains(song))
                there.insert(*rig.disk.at(song));
        for (const auto& [mark, contents] : before) {
            CAPTURE(mark);
            CAPTURE(contents);
            CAPTURE(story);
            REQUIRE((there.contains(contents) || said.contains({mark, contents})));
        }
        before = now;
    }

    // Explorer, other programs, and the drives.

    void put(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        rig.put(home, name, contents);
        rig.disk.onlyInCloud.erase(home.at(name));
    }
    void copyOrMoveSong(const HomeOfSongs& home)
    {
        const auto song = anySongIn(home);
        const HomeOfSongs& to = anyHome();
        const std::string name = "Songs/" + letter() + letter() + ".rib";
        if (!song || rig.disk.onlyInCloud.contains(*song) || song->extension() != ".rib" || rig.disk.has(to.at(name)))
            return;
        put(to, name, *rig.disk.at(*song));
        if (any(2) == 0)
            rig.disk.takeAway(*song);
    }
    void copyOrMoveHome(const HomeOfSongs& from)
    {
        const HomeOfSongs& to = anyHome();
        if (from.folder == to.folder || !rig.disk.filesIn(to.folder).empty() || rig.disk.filesIn(from.folder).empty())
            return;
        story += " to " + textOf(to.folder);
        const std::string last = keyOf(from);
        for (const fs::path& file : rig.disk.filesIn(from.folder)) {
            put(to, Rig::nameIn(file, from.folder), *rig.disk.at(file));
            rig.disk.files.at(to.at(Rig::nameIn(file, from.folder))).changed = rig.disk.files.at(file).changed;
        }
        if (any(2) == 0)
            return;
        story += ", moved";
        rig.deleteFolder(from.folder);
        for (auto& [mark, owner] : ownerOf)
            if (owner == last)
                owner = keyOf(to);
    }
    void exchangeSticks()
    {
        if (!hasNumber(onStick) || any(2) == 0) // Without a number, the app must not be open. The spec says so.
            open.erase(textOf(onStick.folder));
        Files files;
        for (const fs::path& file : rig.disk.filesIn(stick))
            files[file] = rig.disk.files.at(file);
        rig.deleteFolder(onStick.folder);
        rig.makeFolder(onStick.at("Songs"));
        rig.disk.files.insert(otherStick.files.begin(), otherStick.files.end());
        for (const auto& [file, contents] : otherStick.files)
            rig.makeFolder(file.parent_path());
        otherStick.files = std::move(files);
        std::swap(otherStick.name, stickInPlace);
        if (hasNumber(onStick))
            rig.disk.driveNumbers[stick] = stickInPlace;
    }
    void takeOutOrPutIn(const fs::path& drive)
    {
        if (rig.disk.removedDrives.erase(drive) == 0)
            rig.disk.removedDrives.insert(drive);
    }

    // The app.

    /// Sometimes the app is stopped in the middle of it, or a call fails.
    void work(const HomeOfSongs& home, const std::function<void(OpenApp&)>& what)
    {
        const std::string key = textOf(home.folder);
        if (!open.contains(key))
            open.emplace(key, std::unique_ptr<OpenApp>(new OpenApp{rig.app(home)}));
        const auto last = copiesFor(home);
        rig.disk.restart();
        const std::size_t how = any(8);
        if (how == 0)
            rig.disk.stopAt(static_cast<int>(any(150)) + 1, static_cast<Moment>(any(3)));
        if (how == 1)
            rig.disk.failFrom(static_cast<int>(any(150)) + 1, any(2) == 0 ? DiskResult::full : DiskResult::inUse);
        story += how == 0 ? ", stopped" : how == 1 ? ", with failures" : "";
        bool isStopped = false;
        try {
            what(*open.at(key));
        } catch (const Stopped&) {
            isStopped = true;
        }
        rig.disk.repair();
        rig.disk.restart();
        rig.disk.killApp();
        for (const auto& [name, contents] : copiesFor(home))
            if (const auto old = last.find(name); old == last.end() || old->second != contents)
                open.at(key)->written[name] = contents;
        if (isStopped || any(2) == 0)
            open.erase(key);
        noteMarkOf(home);
    }
    void save(const HomeOfSongs& home)
    {
        const std::string name = anyName();
        const auto replaced = rig.disk.at(home.at(name));
        const std::string contents = "song " + std::to_string(++count) + ".";
        const bool isCutShort = any(8) == 0;
        story += " " + name + ": " + contents + (isCutShort ? ", cut short" : "");
        const bool isAgreed = replaced && !isCutShort && mayReplace(home, name, *replaced);
        put(home, name, isCutShort ? contents.substr(0, 4) : contents);
        const HomeThen then = homeNow(rig.disk, home.folder, home.at(name));
        work(home, [&](OpenApp& app) { keep(app, home, name, {replaced, contents, then}); });
        if (isAgreed)
            say(home, *replaced);
    }
    static std::optional<Checksum> checksumOfAny(const std::optional<std::string>& contents)
    {
        return contents ? std::optional(checksumOf(*contents)) : std::nullopt;
    }
    void keep(OpenApp& app, const HomeOfSongs& home, const std::string& name, const NotKept& saved)
    {
        if (!app.copies.keep(home.at(name), checksumOfAny(saved.replaced), checksumOf(saved.saved), saved.home))
            app.notKept.try_emplace(name, saved).first->second.saved = saved.saved;
    }
    std::map<std::string, std::string> copiesFor(const HomeOfSongs& home)
    {
        return rig.songsIn(spare / "kept" / markOf(rig.disk, home.folder));
    }
    void deleteInApp(const HomeOfSongs& home)
    {
        const auto song = anySongIn(home);
        if (!song)
            return;
        const std::string name = Rig::nameIn(*song, home.folder);
        const bool isRead = !rig.disk.onlyInCloud.contains(*song);
        const auto contents = isRead ? rig.disk.at(*song) : std::nullopt;
        story += " " + name + (isRead ? "" : ", in the cloud");
        const HomeThen then = homeNow(rig.disk, home.folder, *song);
        rig.disk.takeAway(*song);
        work(home, [&](OpenApp& app) { forget(app, home, name, {contents, then}); });
    }
    void forget(OpenApp& app, const HomeOfSongs& home, const std::string& name, const NotForgotten& deleted)
    {
        if (!app.copies.forget(home.at(name), checksumOfAny(deleted.contents), deleted.home))
            app.notForgotten[name] = deleted;
        else if (deleted.contents)
            deletedInApp.emplace(markOf(rig.disk, home.folder), *deleted.contents);
    }
    void tryAgain(const HomeOfSongs& home)
    {
        const auto app = open.find(textOf(home.folder));
        if (app == open.end())
            return;
        const auto kept = std::exchange(app->second->notKept, {});
        const auto forgotten = std::exchange(app->second->notForgotten, {});
        for (const auto& [name, saved] : kept) {
            const auto now = rig.disk.at(home.at(name));
            const bool isSameHome = isStillIn(rig.disk, home.folder, home.at(name), saved.home) != IsSame::no;
            if (saved.replaced && now && now->ends_with(".") && isSameHome && mayReplace(home, name, *saved.replaced))
                say(home, *saved.replaced);
        }
        work(home, [&](OpenApp& same) {
            for (const auto& [name, deleted] : forgotten)
                forget(same, home, name, deleted);
            for (const auto& [name, saved] : kept)
                keep(same, home, name, saved);
        });
    }
    void bringOver(const HomeOfSongs& home)
    {
        const HomeOfSongs& from = anyHome();
        if (from.folder == home.folder)
            return;
        story += " from " + textOf(from.folder);
        work(home, [&](OpenApp& app) {
            if (UsedFolders(rig.disk, spare / "homes").isInUse(home))
                static_cast<void>(BringOver(rig.disk, home, user).bringAll(from));
            app.copies.tidy();
        });
    }
    void start(const HomeOfSongs& home)
    {
        open.erase(textOf(home.folder));
        work(home, [&](OpenApp& app) {
            app.copies.start();
            ask(app);
        });
    }
    void ask(OpenApp& app)
    {
        auto asked = app.copies.nextToBringBack();
        while (asked && asked->isAgreed)
            asked = app.copies.bringBack(*asked).isComplete ? app.copies.nextToBringBack() : std::nullopt;
        if (!asked)
            return app.copies.tidy();
        CHECK(!asked->songs.empty());
        std::set<std::string> shown;
        for (const FileInFolder& song : asked->songs)
            if (const auto contents = rig.disk.at(asked->lost.copies.at(song.name))) {
                CAPTURE(story);
                CHECK(!deletedInApp.contains({asked->lost.mark, *contents})); // Nobody wants to be asked about it.
                shown.insert(*contents);
            }
        app.question = Question{std::move(*asked), std::move(shown)};
    }
    void answer(const HomeOfSongs& home)
    {
        const auto isAsked = open.find(textOf(home.folder));
        if (isAsked == open.end() || !isAsked->second->question)
            return;
        const Question question = *std::exchange(isAsked->second->question, std::nullopt);
        const std::size_t choice = any(4);
        story += choice == 0 ? " Later" : choice == 1 ? " Delete" : " Bring back";
        if (choice == 1)
            for (const std::string& contents : question.shown)
                said.emplace(question.asked.lost.mark, contents);
        work(home, [&](OpenApp& app) {
            const bool isDone = choice == 1 ? app.copies.drop(question.asked) == DiskResult::done
                                            : choice > 1 && app.copies.bringBack(question.asked).isComplete;
            isDone ? ask(app) : app.copies.tidy();
        });
    }

    void step()
    {
        std::erase_if(rig.disk.onlyInCloud, [&](const fs::path& song) { return !rig.disk.has(song); });
        forgetWhatIsThereAgain();
        const HomeOfSongs& home = anyHome();
        const std::size_t what = any(24);
        story += "\n" + std::to_string(what) + " in " + textOf(home.folder);
        if (what < 6) {
            save(home);
        } else if (what < 8) {
            if (const auto song = anySongIn(home)) {
                story += " " + textOf(song->filename());
                rig.disk.takeAway(*song);
            }
        } else if (what == 8) {
            rig.deleteFolder(any(2) == 0 ? home.at("Songs") : home.folder);
        } else if (what == 9) {
            copyOrMoveSong(home);
        } else if (what < 12) {
            deleteInApp(home);
        } else if (what == 12) {
            rig.today += std::chrono::days(static_cast<int>(any(800)) - 400); // The clock can be wrong.
        } else if (what == 13) {
            put(home, anyName(), any(3) == 0 ? "cut" : "from elsewhere " + std::to_string(++count) + ".");
        } else if (what == 14) {
            if (const auto song = anySongIn(home); song && Rig::isIn(*song, computer))
                rig.disk.onlyInCloud.insert(*song);
        } else if (what == 15) {
            rig.disk.onlyInCloud.clear();
        } else if (what == 16) {
            copyOrMoveHome(home);
        } else if (what == 17) {
            any(2) == 0 ? exchangeSticks() : takeOutOrPutIn(any(2) == 0 ? stick : secondDrive);
        } else if (what == 18) {
            bringOver(home);
        } else if (what == 19) {
            tryAgain(home);
        } else if (what < 22) {
            answer(home);
        } else {
            start(home);
        }
        checkAfterWorkIn(home);
    }
    /// In the end, everything is there again, and all lost songs come back.
    void finish()
    {
        story += "\nthe end";
        open.clear();
        rig.disk.removedDrives.clear();
        rig.disk.onlyInCloud.clear();
        homes.push_back(HomeOfSongs{computer / "user" / "Last"});
        rig.makeFolder(homes.back().at("Songs"));
        std::swap(homes.front(), homes.back());
        // If another song has the name now, only the app in that folder finds out.
        for (const HomeOfSongs& home : homes) {
            forgetWhatIsThereAgain();
            rig.bringAllBack(home);
            checkAfterWorkIn(home);
        }
        CAPTURE(story);
        CHECK(rig.copies(spare / "lost").empty());
    }

    static inline const fs::path secondDrive = fs::path("/") / "d";
    static inline const fs::path stick = fs::path("/") / "e";

    std::mt19937 random;
    Rig rig;
    std::vector<HomeOfSongs> homes{older, newer, moved, {secondDrive / "App"}, onStick};
    std::string stickInPlace = "3";
    struct {
        std::string name = "4";
        Files files;
    } otherStick; ///< The one that is not in.
    std::map<std::string, std::unique_ptr<OpenApp>> open; ///< By the folder.
    int count = 0;
    std::string story; ///< What has happened, for whoever has to find out why a copy is missing.
    std::map<std::string, std::string> ownerOf; ///< The place of the home folder with each mark.
    Copies said;                                ///< Somebody does not want the copy of this home folder any more.
    Copies deletedInApp;                        ///< Songs that are in no later question about this home folder.
    Copies before;                              ///< Before the last step.
};

void workAtRandom(unsigned firstSeed, unsigned lastSeed)
{
    for (unsigned seed = firstSeed; seed <= lastSeed; ++seed) {
        CAPTURE(seed);
        RandomWork work(seed);
        for (int step = 0; step < 60; ++step)
            work.step();
        work.finish();
    }
}

} // namespace

TEST_CASE("spare copies: random work in five folders, with stops and failures: no copy goes without a reason"
          * doctest::test_suite("slow") * doctest::skip())
{
    workAtRandom(1, 150);
}

TEST_CASE("spare copies: more random work in five folders: no copy goes without a reason" *
          doctest::test_suite("slow") * doctest::skip())
{
    workAtRandom(151, 300);
}
