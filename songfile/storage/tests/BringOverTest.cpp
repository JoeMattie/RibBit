#include "songfile/storage/BringOver.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <map>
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
using Next = SongsElsewhere::Next;
using Names = std::vector<std::string>;

// The first folder stands for a drive.
const HomeOfSongs documents{fs::path("/") / "documents" / "App", true};
const HomeOfSongs older{fs::path("/") / "old" / "App"};
const HomeOfSongs newer{fs::path("/") / "new" / "App"};
const HomeOfSongs newest{fs::path("/") / "newest" / "App"};
const fs::path lockFile = fs::path("/") / "private" / "Places" / "bringing";

std::string nameIn(const fs::path& file, const fs::path& folder)
{
    std::string name = textOf(file.lexically_relative(folder));
    std::ranges::replace(name, '\\', '/');
    return name;
}

const std::vector<Moment> moments{Moment::before, Moment::during, Moment::after};
const std::vector<DiskResult> failures{DiskResult::full, DiskResult::inUse, DiskResult::notAllowed,
                                       DiskResult::unreachable, DiskResult::failed};

/// Some home folders on a disk in memory, and the app that brings songs from one to another.
struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {documents, older, newer, newest})
            makeFolder(home.folder);
        makeFolder(lockFile.parent_path().parent_path());
    }

    void makeFolder(const fs::path& folder)
    {
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        disk.folders.insert(folder.root_path());
    }

    void put(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        makeFolder(home.at(name).parent_path());
        disk.put(home.at(name), contents);
    }
    std::string at(const HomeOfSongs& home, const std::string& name) const
    {
        return disk.at(home.at(name)).value_or("(nothing)");
    }
    int dateOf(const HomeOfSongs& home, const std::string& name) const { return disk.files.at(home.at(name)).changed; }

    /// Everything but the app's own note.
    Names namesIn(const HomeOfSongs& home) const
    {
        Names names;
        for (const fs::path& file : disk.filesIn(home.folder))
            if (file != noteIn(home.folder))
                names.push_back(nameIn(file, home.folder));
        std::ranges::sort(names);
        return names;
    }

    BringOver app(const HomeOfSongs& to) { return BringOver(disk, to, lockFile); }
    SongsElsewhere look(const HomeOfSongs& from, const HomeOfSongs& to, bool isOnStick = false)
    {
        return app(to).lookAt(from, isOnStick);
    }
    BroughtOver bring(const HomeOfSongs& from, const HomeOfSongs& to) { return app(to).bring(from); }

    /// Nothing comes back when the app was stopped.
    std::optional<BroughtOver> bringUntilStopped(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        try {
            return bring(from, to);
        } catch (const Stopped&) {
            return std::nullopt;
        }
    }

    FakeDisk disk;
};

Names missingIn(const BroughtOver& end)
{
    Names names;
    for (const NotBrought& each : end.missing)
        names.push_back(textOf(each.file.filename()));
    return names;
}

/// Songs with everything that can make them difficult: the same name with the same and with other content, a name with
/// a number that is taken, two equal files, subfolders, and a sound.
struct ManySongs : Rig {
    explicit ManySongs(bool toNewCopy)
    {
        put(older, "Songs/Bus.rib", "bus from the old one, long enough to be cut in half");
        put(older, "Songs/Bus 2.rib", "a real second bus");
        put(older, "Songs/Same.rib", "the same in both");
        put(older, "Songs/Twin A.rib", "twins");
        put(older, "Songs/Twin B.rib", "twins");
        put(older, "Songs/Band/2024/Deep.rib", "deep");
        put(older, "Sounds/Bass.bit", "a bass");
        put(older, "Exports/Bus.wav", "an export");
        if (!toNewCopy) {
            put(newer, "Songs/Bus.rib", "bus of the new one");
            put(newer, "Songs/Same.rib", "the same in both");
        }
        originals = disk.files;
        for (const fs::path& path : disk.filesIn(newer.folder))
            there[path] = originals.at(path).contents;
        expected = there;
        expect("Songs/Bus 2.rib", "a real second bus");
        expect(toNewCopy ? "Songs/Bus.rib" : "Songs/Bus 3.rib", at(older, "Songs/Bus.rib"));
        expect("Songs/Same.rib", "the same in both");
        expect("Songs/Twin A.rib", "twins");
        expect("Songs/Twin B.rib", "twins");
        expect("Songs/Band/2024/Deep.rib", "deep");
        expect("Sounds/Bass.bit", "a bass");
    }

    void expect(const std::string& name, const std::string& contents) { expected[newer.at(name)] = contents; }

    /// What must be true at every moment, also right after the app was stopped.
    void checkNothingIsLost() const
    {
        for (const auto& [path, file] : originals) {
            CAPTURE(path);
            REQUIRE(disk.files.contains(path));
            const auto& now = disk.files.at(path);
            CHECK(now.contents == file.contents);
            CHECK(now.identity == file.identity);
            CHECK(now.changed == file.changed);
        }
        // What has the name of a song is a whole one.
        for (const fs::path& path : disk.filesIn(newer.folder)) {
            const std::string ending = textOf(path.extension());
            if (ending != ".rib" && ending != ".bit")
                continue;
            CAPTURE(path);
            const auto isThis = [&](const auto& each) { return each.second.contents == disk.at(path); };
            CHECK(std::ranges::any_of(originals, isThis));
        }
    }

    void checkEverythingIsThere() const
    {
        std::map<fs::path, std::string> now;
        for (const fs::path& path : disk.filesIn(newer.folder))
            if (path != noteIn(newer.folder))
                now[path] = *disk.at(path);
        CHECK(now == expected);
        for (const auto& [path, contents] : now) {
            CAPTURE(path);
            CHECK(std::ranges::any_of(originals, [&](const auto& each) {
                return each.second.contents == contents && each.second.changed == disk.files.at(path).changed;
            }));
        }
        checkNothingIsLost();
    }

    /// The app can say where each song is that has not come. If it could not even look, it says why.
    void checkMissingAreTold(const BroughtOver& end) const
    {
        for (const auto& [path, contents] : expected) {
            const bool isHere = disk.at(path) == contents;
            if (isHere || (end.stoppedBy && end.missing.empty()))
                continue;
            CAPTURE(path);
            CHECK(!end.isComplete);
            CHECK(std::ranges::any_of(end.missing, [&](const NotBrought& missing) {
                const auto original = originals.find(missing.file);
                return original == originals.end() || original->second.contents == contents;
            }));
        }
    }

    /// The next start, and one more that has nothing left to do.
    void startAgainAndCheck()
    {
        disk.repair();
        disk.restart();
        // Once a file is here, the next start goes on without asking.
        const bool isBegun = namesIn(newer).size() > there.size();
        if (isBegun) {
            const auto note = disk.at(noteIn(newer.folder));
            REQUIRE(note.has_value());
            const bool isOver = !folderNoteFromText(*note).unfinished;
            CHECK(look(older, newer).next == (isOver ? Next::nothing : Next::bring));
        }
        const BroughtOver end = bring(older, newer);
        CHECK(end.isComplete);
        CHECK(end.missing.empty());
        CHECK(!end.stoppedBy);
        checkEverythingIsThere();

        const auto note = disk.at(noteIn(newer.folder));
        REQUIRE(note.has_value());
        CHECK(!folderNoteFromText(*note).unfinished);
        CHECK(look(older, newer).next == Next::nothing);
        CHECK(bring(older, newer).files == 0);
        CHECK(disk.at(noteIn(newer.folder)) == note);
        checkEverythingIsThere();
    }

    std::map<fs::path, test::FakeFile> originals;
    std::map<fs::path, std::string> there;
    std::map<fs::path, std::string> expected;
};

} // namespace

TEST_CASE("bringing over: a new copy gets every song and sound, with subfolders and dates")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Band/2024/Tour.rib", "tour");
    rig.put(older, "Songs/Notes.txt", "not ours");
    rig.put(older, "Songs/Bus abcdefgh.saving", "half a bus");
    rig.put(older, "Sounds/Bass.bit", "bass");
    rig.put(older, "Exports/Bus.wav", "wav");
    rig.put(older, "Exports/Bus.rib", "a copy for a friend");
    const auto before = rig.disk.files;

    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::bring);
    CHECK(found.files == Names{"Songs/Band/2024/Tour.rib", "Songs/Bus.rib", "Sounds/Bass.bit"});
    CHECK(rig.disk.files.size() == before.size()); // Looking changes nothing.
    CHECK(rig.namesIn(newer).empty());

    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.files == 3);
    CHECK(end.newNames.empty());
    CHECK(end.missing.empty());
    CHECK(rig.namesIn(newer) == Names{"Songs/Band/2024/Tour.rib", "Songs/Bus.rib", "Sounds/Bass.bit"});
    for (const std::string& name : rig.namesIn(newer)) {
        CAPTURE(name);
        CHECK(rig.at(newer, name) == rig.at(older, name));
        CHECK(rig.dateOf(newer, name) == rig.dateOf(older, name));
    }
    for (const auto& [path, file] : before) {
        CAPTURE(path);
        CHECK(rig.disk.at(path) == file.contents);
        CHECK(rig.disk.files.at(path).changed == file.changed);
    }
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: when the app asks, and when it does not")
{
    Rig rig;
    SUBCASE("there is nothing to bring")
    {
        rig.put(older, "Exports/Bus.wav", "wav");
        CHECK(rig.look(older, newer).next == Next::nothing);
        CHECK(rig.look(newer, newer).next == Next::nothing);
        CHECK(rig.bring(newer, newer).isComplete);
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(!rig.disk.has(noteIn(newer.folder)));
    }
    SUBCASE("the other folder is not there")
    {
        const HomeOfSongs nowhere{fs::path("/") / "old" / "Nothing"};
        CHECK(rig.look(nowhere, newer).next == Next::nothing);
        CHECK(rig.look(nowhere, newer).notReadable.empty());
    }
    SUBCASE("a new copy of the app on this computer")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        CHECK(rig.look(older, newer).next == Next::bring);
    }
    SUBCASE("a new copy on a stick")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        CHECK(rig.look(older, newer, true).next == Next::ask);
    }
    SUBCASE("a copy that has a Songs folder")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.makeFolder(newer.at("Songs"));
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
    }
    SUBCASE("the folder in Documents has not been made yet")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.disk.folders.erase(documents.folder);
        CHECK(rig.look(older, documents).next == Next::bring);
        CHECK(rig.bring(older, documents).isComplete);
        CHECK(rig.at(documents, "Songs/Bus.rib") == "bus");
    }
    SUBCASE("the note cannot be read, so nobody knows what was deleted on purpose")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        REQUIRE(rig.bring(older, newer).isComplete);
        rig.disk.takeAway(newer.at("Songs/Bus.rib"));
        rig.disk.failEvery("read", "about-this-folder", DiskResult::inUse);
        const SongsElsewhere found = rig.look(older, newer);
        CHECK(found.next == Next::nothing);
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == noteIn(newer.folder));
        CHECK(rig.bring(older, newer).stoppedBy == DiskResult::inUse);
        CHECK(rig.namesIn(newer).empty());
    }
}

TEST_CASE("bringing over: nothing is replaced, and nothing comes twice")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "old bus");
    rig.put(older, "Songs/Bus 2.rib", "real bus 2");
    rig.put(older, "Songs/Same.rib", "same");
    rig.put(older, "Songs/Moved.rib", "moved");
    rig.put(newer, "Songs/Bus.rib", "new bus");
    rig.put(newer, "Songs/Same.rib", "same");
    rig.put(newer, "Songs/Band/Moved away.rib", "moved");
    const int date = rig.dateOf(newer, "Songs/Bus.rib");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus 2.rib", "Songs/Bus.rib"});

    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.files == 2);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 3.rib"}});
    CHECK(rig.namesIn(newer) == Names{"Songs/Band/Moved away.rib", "Songs/Bus 2.rib", "Songs/Bus 3.rib",
                                      "Songs/Bus.rib", "Songs/Same.rib"});
    CHECK(rig.at(newer, "Songs/Bus.rib") == "new bus");
    CHECK(rig.dateOf(newer, "Songs/Bus.rib") == date);
    CHECK(rig.at(newer, "Songs/Bus 2.rib") == "real bus 2");
    CHECK(rig.at(newer, "Songs/Bus 3.rib") == "old bus");
    CHECK(rig.dateOf(newer, "Songs/Bus 3.rib") == rig.dateOf(older, "Songs/Bus.rib"));
    CHECK(rig.bring(older, newer).files == 0);
}

TEST_CASE("bringing over: the names of songs that have a number already")
{
    Rig rig;
    const std::vector<NewName> names{{"Songs/2.rib", "Songs/2 2.rib"},
                                     {"Songs/Bus 2.rib", "Songs/Bus 3.rib"},
                                     {"Songs/Bus 9.rib", "Songs/Bus 10.rib"},
                                     {"Songs/Tour 2024.rib", "Songs/Tour 2024 2.rib"},
                                     {"Songs/v1.2 5/Bus.rib", "Songs/v1.2 5/Bus 2.rib"}};
    for (const NewName& name : names) {
        rig.put(older, name.wanted, "old " + name.wanted);
        rig.put(newer, name.wanted, "new " + name.wanted);
    }
    CHECK(rig.bring(older, newer).newNames == names);
    for (const NewName& name : names)
        CHECK(rig.at(newer, name.got) == "old " + name.wanted);
}

TEST_CASE("bringing over: a song that has to get another name does not take that of one that can keep its own")
{
    Rig rig;
    rig.put(older, "Songs/Bus 2.rib", "old bus 2");
    rig.put(older, "Songs/Bus 3.rib", "old bus 3");
    rig.put(newer, "Songs/Bus 2.rib", "new bus 2");
    CHECK(rig.bring(older, newer).newNames == std::vector<NewName>{{"Songs/Bus 2.rib", "Songs/Bus 4.rib"}});
    CHECK(rig.at(newer, "Songs/Bus 3.rib") == "old bus 3");
    CHECK(rig.at(newer, "Songs/Bus 4.rib") == "old bus 2");
}

TEST_CASE("bringing over: names that differ only in capitals")
{
    Rig rig;
    rig.disk.drivesThatIgnoreCase = {fs::path("/") / "new"};
    rig.put(older, "Songs/BUS.rib", "old bus");
    rig.put(older, "Songs/SAME.RIB", "same");
    rig.put(older, "Songs/BAND/Tour.rib", "tour");
    rig.put(older, "Songs/Twin.rib", "first twin"); // The drive of the old copy keeps these two apart.
    rig.put(older, "Songs/twin.rib", "second twin");
    rig.put(newer, "Songs/Bus.rib", "new bus");
    rig.put(newer, "Songs/same.rib", "same");
    rig.put(newer, "Songs/Band/Other.rib", "other");
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.newNames ==
          std::vector<NewName>{{"Songs/BUS.rib", "Songs/BUS 2.rib"}, {"Songs/twin.rib", "Songs/twin 2.rib"}});
    CHECK(rig.namesIn(newer) == Names{"Songs/BUS 2.rib", "Songs/Band/Other.rib", "Songs/Band/Tour.rib", "Songs/Bus.rib",
                                      "Songs/Twin.rib", "Songs/same.rib", "Songs/twin 2.rib"});
    CHECK(rig.at(newer, "Songs/Bus.rib") == "new bus");
    CHECK(rig.at(newer, "Songs/BUS 2.rib") == "old bus");
    CHECK(rig.at(newer, "Songs/Twin.rib") == "first twin");
    CHECK(rig.at(newer, "Songs/twin 2.rib") == "second twin");
    CHECK(rig.bring(older, newer).files == 0);
}

TEST_CASE("bringing over: a song that was deleted here does not come back, but a changed one comes")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Car.rib", "car");
    rig.put(older, "Songs/Tram.rib", "tram");
    REQUIRE(rig.bring(older, newer).isComplete);
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    rig.disk.takeAway(newer.at("Songs/Car.rib"));
    CHECK(rig.look(older, newer).next == Next::nothing);

    rig.put(older, "Songs/Bus.rib", "bus with a new roof");
    rig.disk.files[older.at("Songs/Car renamed.rib")] = rig.disk.files[older.at("Songs/Car.rib")];
    rig.disk.takeAway(older.at("Songs/Car.rib"));
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.bring(older, newer).files == 1);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});

    // Even without a Songs folder, the note still knows.
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    rig.disk.takeAway(newer.at("Songs/Tram.rib"));
    rig.disk.folders.erase(newer.at("Songs"));
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: the answer No is kept, and the songs stay where they are")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Car.rib", "car");
    rig.put(newer, "Songs/Tram.rib", "tram");
    REQUIRE(rig.look(older, newer).next == Next::ask);
    CHECK(rig.app(newer).leaveThere(older) ==
          std::vector<fs::path>{older.at("Songs/Bus.rib"), older.at("Songs/Car.rib")});
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.namesIn(newer) == Names{"Songs/Tram.rib"});
    CHECK(rig.namesIn(older) == Names{"Songs/Bus.rib", "Songs/Car.rib"});
    CHECK(rig.app(newer).leaveThere(older).empty());
    rig.put(older, "Songs/Bus.rib", "bus with a new roof");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: the app is stopped at every single step")
{
    for (const bool toNewCopy : {true, false}) {
        CAPTURE(toNewCopy);
        int steps = 0;
        for (const Moment moment : moments) {
            for (int step = 1;; ++step) {
                CAPTURE(step);
                CAPTURE(static_cast<int>(moment));
                ManySongs rig(toNewCopy);
                rig.disk.stopAt(step, moment);
                const bool isDone = rig.bringUntilStopped(older, newer).has_value();
                rig.checkNothingIsLost();
                rig.startAgainAndCheck();
                if (isDone)
                    break;
                steps = std::max(steps, step);
            }
        }
        MESSAGE("stopped at ", steps, " steps, before, during and after each");
        CHECK(steps > 100);
    }
}

TEST_CASE("bringing over: the next start is stopped as well, at every pair of steps")
{
    const auto songs = [] {
        Rig rig;
        rig.put(older, "Songs/Bus.rib", "old bus");
        rig.put(older, "Songs/Car.rib", "car");
        rig.put(newer, "Songs/Bus.rib", "new bus");
        return rig;
    };
    int pairs = 0;
    for (int first = 1;; ++first) {
        bool isDone = false;
        for (int second = 1;; ++second) {
            CAPTURE(first);
            CAPTURE(second);
            Rig rig = songs();
            rig.disk.stopAt(first, Moment::during);
            isDone = rig.bringUntilStopped(older, newer).has_value();
            rig.disk.restart();
            rig.disk.stopAt(second, first % 2 == 0 ? Moment::during : Moment::after);
            const bool isSecondDone = rig.bringUntilStopped(older, newer).has_value();
            rig.disk.restart();
            CHECK(rig.bring(older, newer).isComplete);
            CHECK(rig.namesIn(newer) == Names{"Songs/Bus 2.rib", "Songs/Bus.rib", "Songs/Car.rib"});
            CHECK(rig.at(newer, "Songs/Bus.rib") == "new bus");
            CHECK(rig.at(newer, "Songs/Bus 2.rib") == "old bus");
            CHECK(rig.at(newer, "Songs/Car.rib") == "car");
            CHECK(rig.namesIn(older) == Names{"Songs/Bus.rib", "Songs/Car.rib"});
            ++pairs;
            if (isSecondDone)
                break;
        }
        if (isDone)
            break;
    }
    MESSAGE(pairs, " pairs");
    CHECK(pairs > 1'000);
}

TEST_CASE("bringing over: the drive is full or fails from any single step on")
{
    for (const bool toNewCopy : {true, false}) {
        for (const DiskResult failure : failures) {
            int steps = 0;
            for (int step = 1; step == 1 || step <= steps; ++step) {
                CAPTURE(toNewCopy);
                CAPTURE(step);
                CAPTURE(static_cast<int>(failure));
                ManySongs rig(toNewCopy);
                rig.disk.failFrom(step, failure);
                const BroughtOver end = rig.bring(older, newer);
                steps = rig.disk.calls();
                rig.checkNothingIsLost();
                rig.checkMissingAreTold(end);
                rig.startAgainAndCheck();
            }
        }
    }
}

TEST_CASE("bringing over: a drive with room for only some of the songs")
{
    ManySongs rig(true);
    // The third file that is written is the first one without room.
    rig.disk.beforeCall = [&, files = 0](const std::string& kind, const fs::path& path) mutable {
        if (kind == "make file" && path.extension() == ".bringing" && ++files == 3)
            rig.disk.failEvery("write", ".bringing", DiskResult::full);
    };
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.stoppedBy == DiskResult::full);
    CHECK(end.files == 2);
    CHECK(end.missing.size() == 5);
    CHECK(rig.namesIn(newer).size() == 2);
    for (const NotBrought& missing : end.missing)
        CHECK(rig.disk.has(missing.file));
    rig.disk.beforeCall = {};
    rig.startAgainAndCheck();
}

TEST_CASE("bringing over: files and folders that cannot be read come at a later start")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Only online.rib", "online");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(older, "Songs/Closed/Car.rib", "car");
    rig.disk.failEvery("read", "Only online", DiskResult::failed);
    rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
    CHECK(rig.look(older, newer).notReadable.size() == 2);
    for (int start = 1; start <= 3; ++start) {
        CAPTURE(start);
        const SongsElsewhere found = rig.look(older, newer);
        CHECK(found.next == Next::bring);
        const BroughtOver end = rig.bring(older, newer);
        CHECK(!end.isComplete);
        CHECK(end.files == (start == 1 ? 2 : 0));
        CHECK(missingIn(end) == Names{"Only online.rib", "Closed"});
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == rig.namesIn(older));

    // Without anything else to bring, nobody is asked about a file that nobody can read.
    rig.put(older, "Songs/Only online.rib", "online");
    rig.disk.failEvery("read", "Only online", DiskResult::failed);
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.look(older, newer).notReadable.size() == 1);
}

TEST_CASE("bringing over: the old folder is gone before everything has come")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();
    SUBCASE("its drive is not there")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
        CHECK(rig.look(older, newer).next == Next::bring);
        const BroughtOver end = rig.bring(older, newer);
        CHECK(end.stoppedBy == DiskResult::unreachable);
        REQUIRE(end.missing.size() == 1);
        CHECK(end.missing[0].file == older.at("Songs/Tram.rib"));
        CHECK(!end.isComplete);
        rig.disk.removedDrives.clear();
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.at(newer, "Songs/Tram.rib") == "tram");
    }
    SUBCASE("somebody has deleted it, and gives up")
    {
        rig.disk.files.erase(older.at("Songs/Bus.rib"));
        rig.disk.files.erase(older.at("Songs/Tram.rib"));
        rig.disk.folders.erase(older.at("Songs"));
        rig.disk.folders.erase(older.folder);
        CHECK(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
        CHECK(rig.app(newer).leaveThere(older) == std::vector<fs::path>{older.at("Songs/Tram.rib")});
        CHECK(rig.look(older, newer).next == Next::nothing);
    }
    SUBCASE("only the song is gone")
    {
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        const BroughtOver end = rig.bring(older, newer);
        CHECK(end.isComplete);
        CHECK(end.missing.empty());
    }
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: an earlier start goes on with its own folder, whatever was used since")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(documents, "Songs/Car.rib", "car");
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    const SongsElsewhere found = rig.look(documents, newer);
    CHECK(found.next == Next::bring);
    CHECK(found.from.folder == older.folder);
    CHECK(found.files == Names{"Songs/Tram.rib"});
    const BroughtOver end = rig.bring(documents, newer);
    CHECK(end.from == older.folder);
    CHECK(end.isComplete);
    CHECK(rig.namesIn(newer) == rig.namesIn(older));
    CHECK(rig.look(documents, newer).next == Next::ask);
}

TEST_CASE("bringing over: a song changes while it is brought")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    SUBCASE("before it is read again")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
            if (kind == "append" || kind == "rename")
                rig.disk.files[older.at("Songs/Tram.rib")].contents = "tram with a new bell";
        };
        CHECK(rig.bring(older, newer).isComplete);
        rig.disk.beforeCall = {};
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.at(newer, "Songs/Tram.rib") == "tram with a new bell");
    }
    SUBCASE("after it has come")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == newer.at("Songs/Tram.rib"))
                rig.disk.files[older.at("Songs/Bus.rib")].contents = "bus with a new roof";
        };
        const BroughtOver end = rig.bring(older, newer);
        rig.disk.beforeCall = {};
        CHECK(end.isComplete);
        CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
        CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
        CHECK(rig.at(newer, "Songs/Bus 2.rib") == "bus with a new roof");
    }
    SUBCASE("all the time")
    {
        int version = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
            if (kind == "rename")
                rig.disk.files[older.at("Songs/Bus.rib")].contents = "bus " + std::to_string(++version);
        };
        CHECK(!rig.bring(older, newer).isComplete);
        rig.disk.beforeCall = {};
        CHECK(rig.look(older, newer).next == Next::bring);
        CHECK(rig.bring(older, newer).isComplete);
    }
}

TEST_CASE("bringing over: another program takes the name at the last moment")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == newer.at("Songs/Bus.rib") && !rig.disk.has(path))
            rig.disk.put(path, "not from us");
    };
    const BroughtOver end = rig.bring(older, newer);
    rig.disk.beforeCall = {};
    CHECK(end.isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "not from us");
    CHECK(rig.at(newer, "Songs/Bus 2.rib") == "bus");
    CHECK(rig.namesIn(newer).size() == 2);
}

TEST_CASE("bringing over: a half file of a stopped copy goes, and one that somebody else made stays")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "a bus with many seats");
    rig.put(newer, "Songs/Bus abcdefgh.bringing", "a bus with ma");
    rig.put(newer, "Songs/Bus ijklmnop.bringing", "");
    rig.put(newer, "Songs/Bus qrstuvwx.bringing", "a bus with my own work");
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus qrstuvwx.bringing", "Songs/Bus.rib"});
}

TEST_CASE("bringing over: only one copy of the app on this computer copies")
{
    ManySongs rig(true);
    int calls = 0;
    bool isOther = false;
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
        if (isOther || ++calls <= 2) // The first two get the lock.
            return;
        isOther = true;
        for (const HomeOfSongs& home : {newer, newest}) {
            const BroughtOver end = rig.bring(older, home);
            CHECK(end.anotherIsAtIt);
            CHECK(end.files == 0);
            CHECK(!end.isComplete);
        }
        isOther = false;
    };
    CHECK(rig.bring(older, newer).isComplete);
    rig.disk.beforeCall = {};
    CHECK(calls > 100);
    CHECK(rig.namesIn(newest).empty());
    rig.startAgainAndCheck();
    CHECK(!rig.bring(older, newest).anotherIsAtIt);
}

TEST_CASE("bringing over: two computers copy into the same folder, where no lock helps")
{
    bool wereTwo = true;
    for (int step = 1; wereTwo; ++step) {
        CAPTURE(step);
        ManySongs rig(false);
        int calls = 0;
        wereTwo = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            static_cast<void>(BringOver(rig.disk, newer, lockFile.parent_path() / "of the other").bring(older));
        };
        static_cast<void>(rig.bring(older, newer));
        rig.disk.beforeCall = {};
        rig.checkNothingIsLost();
        rig.startAgainAndCheck();
    }
}

TEST_CASE("bringing over: three releases in a row, with changes in the old and in the new one")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus 1");
    rig.put(documents, "Songs/Car.rib", "car 1");
    rig.put(documents, "Songs/Tram.rib", "tram 1");
    rig.put(documents, "Songs/Plane.rib", "plane 1");
    rig.put(documents, "Sounds/Horn.bit", "horn 1");
    REQUIRE(rig.bring(documents, older).isComplete);

    // Both go on being used after the second release has everything.
    rig.put(older, "Songs/Bus.rib", "bus 2");
    rig.put(older, "Songs/Ship.rib", "ship 2");
    rig.disk.takeAway(older.at("Songs/Plane.rib"));
    REQUIRE(rig.bring(older, newer).isComplete);
    rig.put(older, "Songs/Tram.rib", "tram 2, later");
    rig.put(newer, "Songs/Car.rib", "car 3");
    rig.disk.takeAway(newer.at("Songs/Ship.rib"));
    rig.put(documents, "Songs/Bus.rib", "bus 1, later");
    rig.put(documents, "Sounds/Whistle.bit", "whistle 1");

    // The newest one was used last, but both others have something that it never had.
    REQUIRE(rig.look(newer, newest).next == Next::bring);
    REQUIRE(rig.bring(newer, newest).isComplete);
    CHECK(rig.namesIn(newest) == rig.namesIn(newer));
    CHECK(rig.look(older, newest).files == Names{"Songs/Tram.rib"});
    CHECK(rig.look(older, newest).next == Next::ask);
    CHECK(rig.bring(older, newest).newNames == std::vector<NewName>{{"Songs/Tram.rib", "Songs/Tram 2.rib"}});
    CHECK(rig.look(documents, newest).files == Names{"Songs/Bus.rib", "Sounds/Whistle.bit"});
    CHECK(rig.bring(documents, newest).newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});

    CHECK(rig.namesIn(newest) == Names{"Songs/Bus 2.rib", "Songs/Bus.rib", "Songs/Car.rib", "Songs/Tram 2.rib",
                                       "Songs/Tram.rib", "Sounds/Horn.bit", "Sounds/Whistle.bit"});
    CHECK(rig.at(newest, "Songs/Bus.rib") == "bus 2");
    CHECK(rig.at(newest, "Songs/Bus 2.rib") == "bus 1, later");
    CHECK(rig.at(newest, "Songs/Car.rib") == "car 3");
    CHECK(rig.at(newest, "Songs/Tram.rib") == "tram 1");
    CHECK(rig.at(newest, "Songs/Tram 2.rib") == "tram 2, later");
    for (const HomeOfSongs& home : {documents, older, newer})
        CHECK(rig.look(home, newest).next == Next::nothing);
}

TEST_CASE("bringing over: an older state that somebody went back to counts for the folder it came from")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus 1");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.put(older, "Songs/Bus.rib", "bus 2");
    REQUIRE(rig.bring(older, newer).isComplete);
    CHECK(rig.look(documents, newer).next == Next::nothing);
    rig.put(older, "Songs/Bus.rib", "bus 1");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: a folder that has been moved still knows everything")
{
    ManySongs rig(true);
    rig.disk.stopAt(60, Moment::after);
    REQUIRE(!rig.bringUntilStopped(older, newer));
    rig.disk.restart();
    const std::size_t before = rig.namesIn(newer).size();
    REQUIRE(before > 0);

    // A stick with another letter.
    for (const fs::path& path : rig.disk.filesIn(newer.folder)) {
        const fs::path moved = newest.at(nameIn(path, newer.folder));
        rig.makeFolder(moved.parent_path());
        auto file = rig.disk.files.extract(path);
        file.key() = moved;
        rig.disk.files.insert(std::move(file));
    }
    CHECK(rig.look(older, newest).next == Next::bring);
    CHECK(rig.bring(older, newest).isComplete);
    CHECK(rig.namesIn(newest).size() == 7);
    CHECK(rig.at(newest, "Songs/Bus.rib") == rig.at(older, "Songs/Bus.rib"));
    rig.disk.takeAway(newest.at("Songs/Bus.rib"));
    CHECK(rig.look(older, newest).next == Next::nothing);
}

TEST_CASE("bringing over: another stick with the same letter is not taken for the one that was begun with")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    const auto filesBefore = rig.disk.files;
    const auto firstStick = rig.disk.filesIn(older.folder);

    const auto pullOut = [&] {
        for (const fs::path& file : rig.disk.filesIn(older.folder))
            rig.disk.takeAway(file);
    };
    pullOut();
    rig.put(older, "Songs/Tram.rib", "a tram of somebody else");
    const bool hasMark = !giveMark(rig.disk, older.folder).empty();
    REQUIRE(hasMark);
    CHECK(rig.look(older, newer).files.empty());
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    CHECK(missingIn(end) == Names{"Tram.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});

    pullOut();
    for (const fs::path& file : firstStick)
        rig.disk.files[file] = filesBefore.at(file);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Tram.rib") == "tram");
}

TEST_CASE("bringing over: a program that lies among the files of other people")
{
    // The program was unpacked onto the desktop or into the root of a stick.
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Sounds/Horn.bit", "horn");
    rig.put(older, "Scene.rib", "a scene for a film");
    rig.put(older, "Films/Scene.rib", "a scene for a film");
    rig.put(older, "Chips/Program.bit", "a program for a chip");
    rig.put(older, "Band/Tour.rib", "saved with Save as");
    rig.put(older, "Band/Films/Scene.rib", "a scene for a film");
    for (int number = 0; number < 100; ++number)
        rig.put(older, "Photos " + std::to_string(number) + "/2024/Photo.jpg", "photo");
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Band")) == DiskResult::done);
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Deleted since")) == DiskResult::done);
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Deleted since/2024")) == DiskResult::done);

    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        CAPTURE(kind);
        CAPTURE(path);
        const std::string text = path.generic_string();
        CHECK(text.find("Photo") == std::string::npos);
        CHECK(text.find("Films") == std::string::npos);
        CHECK(text.find("Chips") == std::string::npos);
        CHECK(!(kind.starts_with("list") && path == older.folder));
    };
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.files == Names{"Band/Tour.rib", "Songs/Bus.rib", "Sounds/Horn.bit"});
    CHECK(found.notReadable.empty());
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(rig.disk.calls() < 200);
    CHECK(rig.namesIn(newer) == found.files);

    // From there it also comes into the release after that.
    CHECK(rig.bring(newer, newest).isComplete);
    CHECK(rig.namesIn(newest) == found.files);
}

TEST_CASE("bringing over: songs saved right beside the program, or among the exports")
{
    Rig rig;
    rig.put(older, "Tour.rib", "beside the program");
    rig.put(older, "Exports/Bus.rib", "saved here with Save as");
    CHECK(rig.look(older, newer).next == Next::nothing);
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("")) == DiskResult::done);
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Exports")) == DiskResult::done);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Exports/Bus.rib", "Tour.rib"});
}

TEST_CASE("bringing over: everything in Documents counts, except exports")
{
    Rig rig;
    rig.put(documents, "Tour.rib", "tour");
    rig.put(documents, "Band/2024/Bus.rib", "bus");
    rig.put(documents, "Songs/Exports/Car.rib", "car");
    rig.put(documents, "exports/Bus.rib", "a copy for a friend");
    const Names songs{"Band/2024/Bus.rib", "Songs/Exports/Car.rib", "Tour.rib"};
    CHECK(rig.look(documents, newer).files == songs);
    rig.disk.failEvery("rename", "Tour", DiskResult::inUse);
    CHECK(missingIn(rig.bring(documents, newer)) == Names{"Tour.rib"});
    rig.disk.repair();
    // The next start still knows what kind of folder that is.
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == songs);
    CHECK(rig.bring(newer, newest).isComplete);
    CHECK(rig.namesIn(newest) == songs);
}

TEST_CASE("bringing over: a home folder inside the other one")
{
    Rig rig;
    const HomeOfSongs outer{fs::path("/") / "documents" / "App", true};
    const HomeOfSongs inner{outer.at("Songs/App 2")};
    rig.makeFolder(inner.folder);
    SUBCASE("the new one is in the old one")
    {
        rig.put(outer, "Songs/Bus.rib", "bus");
        rig.put(outer, "Songs/Band/Tram.rib", "tram");
        CHECK(rig.bring(outer, inner).isComplete);
        CHECK(rig.namesIn(inner) == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib"});
        CHECK(rig.look(outer, inner).next == Next::nothing);
    }
    SUBCASE("the old one is in the new one")
    {
        rig.put(inner, "Songs/Bus.rib", "bus");
        CHECK(rig.look(inner, outer).next == Next::ask);
        CHECK(rig.bring(inner, outer).isComplete);
        CHECK(rig.at(outer, "Songs/Bus.rib") == "bus");
        CHECK(rig.look(inner, outer).next == Next::nothing);
    }
}

TEST_CASE("bringing over: the app was unpacked into the folder with the songs")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(documents, "Songs/Twin.rib", "bus");
    rig.put(documents, "Band/Tram.rib", "tram");
    rig.put(documents, "Sounds/Horn.bit", "horn");
    const Names names = rig.namesIn(documents);
    const auto checkNothingChanges = [&](const HomeOfSongs& to) {
        CHECK(rig.look(documents, to).next == Next::nothing);
        const BroughtOver end = rig.bring(documents, to);
        CHECK(end.isComplete);
        CHECK(end.files == 0);
        CHECK(rig.app(to).leaveThere(documents).empty());
        CHECK(rig.namesIn(documents) == names);
        CHECK(!rig.disk.has(noteIn(documents.folder)));
    };
    const HomeOfSongs shortName{fs::path("/") / "docume~1" / "App"};
    rig.makeFolder(shortName.folder);
    rig.disk.links[shortName.folder] = documents.folder;

    SUBCASE("with the same name")
    {
        checkNothingChanges({documents.folder});
    }
    SUBCASE("with a short name")
    {
        checkNothingChanges(shortName);
    }
    SUBCASE("the drive cannot compare them, but both names lead to the same place")
    {
        rig.disk.failComparisons();
        checkNothingChanges(shortName);
    }
    SUBCASE("nothing shows whether it is the same folder, so nothing is copied, and the app does not keep quiet")
    {
        const HomeOfSongs otherDrive{fs::path("/") / "z" / "App"};
        rig.makeFolder(otherDrive.folder);
        rig.disk.failComparisons();
        const SongsElsewhere found = rig.look(documents, otherDrive);
        CHECK(found.next == Next::nothing);
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == documents.folder);
        const BroughtOver end = rig.bring(documents, otherDrive);
        CHECK(!end.isComplete);
        CHECK(end.stoppedBy == DiskResult::failed);
        CHECK(missingIn(end) == Names{"App"});
        CHECK(rig.app(otherDrive).leaveThere(documents).empty());
        CHECK(rig.disk.filesIn(otherDrive.folder).empty());

        // The next start tries again.
        rig.disk.repair();
        CHECK(rig.look(documents, otherDrive).next == Next::bring);
        CHECK(rig.bring(documents, otherDrive).isComplete);
        CHECK(rig.namesIn(otherDrive) == names);
    }
    SUBCASE("a folder that is not there yet is not the same one")
    {
        const HomeOfSongs notYet{fs::path("/") / "new" / "Not yet"};
        rig.disk.failComparisons();
        CHECK(rig.bring(documents, notYet).isComplete);
        CHECK(rig.namesIn(notYet) == names);
    }
    SUBCASE("it is in a folder of its own there, as Extract All makes it")
    {
        const HomeOfSongs inside{documents.at("App")};
        rig.makeFolder(inside.folder);
        CHECK(rig.look(documents, inside).next == Next::bring);
        CHECK(rig.bring(documents, inside).isComplete);
        CHECK(rig.namesIn(inside) == names);
        CHECK(rig.look(documents, inside).next == Next::nothing);
        CHECK(rig.bring(documents, inside).files == 0);
        // And the other way round: the songs in the inner folder count for that one only.
        CHECK(rig.look(inside, documents).next == Next::nothing);
    }
}

TEST_CASE("bringing over: the new folder takes the place of the old one before everything has come")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    for (const fs::path& file : rig.disk.filesIn(older.folder))
        rig.disk.takeAway(file);
    for (const fs::path& file : rig.disk.filesIn(newer.folder))
        rig.put(older, nameIn(file, newer.folder), *rig.disk.at(file));

    // Nobody can bring the other song any more, but the app does not keep quiet about it.
    const BroughtOver end = rig.bring(older, older);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{"Tram.rib"});
    CHECK(rig.app(older).leaveThere(older) == std::vector<fs::path>{older.at("Songs/Tram.rib")});
    CHECK(rig.namesIn(older) == Names{"Songs/Bus.rib"});
    rig.put(documents, "Songs/Ship.rib", "ship");
    CHECK(rig.look(documents, older).next == Next::ask); // Songs from elsewhere can come again.
}

TEST_CASE("bringing over: closing the app stops the work, and the next start goes on")
{
    int asked = 0;
    for (int last = 0;; ++last) {
        CAPTURE(last);
        ManySongs rig(true);
        asked = 0;
        BringOver app(rig.disk, newer, lockFile, [&] { return ++asked <= last; });
        const BroughtOver end = app.bring(older);
        CHECK(end.missing.empty());
        if (end.isComplete)
            break;
        rig.checkNothingIsLost();
        rig.startAgainAndCheck();
    }
    CHECK(asked > 20);
    ManySongs rig(true);
    BringOver app(rig.disk, newer, lockFile, [] { return false; });
    CHECK(app.lookAt(older, false).next == Next::nothing);
    CHECK(app.leaveThere(older).empty());
    CHECK(!rig.disk.has(noteIn(newer.folder)));
}

TEST_CASE("the note of a home folder: two copies of the app begin it, and no line is lost")
{
    bool wereTwo = true;
    for (int step = 1; wereTwo; ++step) {
        CAPTURE(step);
        Rig rig;
        int calls = 0;
        wereTwo = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            CHECK(addToFolderNote(rig.disk, newer.folder, savedInLine("Band")) == DiskResult::done);
        };
        CHECK(addToFolderNote(rig.disk, newer.folder, savedInLine("Films")) == DiskResult::done);
        rig.disk.beforeCall = {};
        const auto text = rig.disk.at(noteIn(newer.folder));
        REQUIRE(text.has_value());
        const auto folders = folderNoteFromText(*text).otherFolders;
        CHECK(folders.contains("Films"));
        CHECK(folders.contains("Band") == wereTwo);
    }
}

TEST_CASE("the note of a home folder: lines that are cut short or changed by hand do no harm")
{
    const std::string text = toBringLine(older, "abc", {"Songs/A.rib", "Songs/B.rib"}) +
                             broughtLine({"Songs/A.rib", "Songs/A 2.rib"}, checksumOf("a")) +
                             savedInLine("Band/2024") + savedInLine("Songs/Band") + savedInLine("../../Secret") +
                             savedInLine("/etc") + savedInLine("C:\\Windows") + "\nHello\n{\"brought\":5}\n{}\n";
    const FolderNote note = folderNoteFromText(text);
    REQUIRE(note.unfinished);
    CHECK(note.unfinished->from.folder == older.folder);
    CHECK(!note.unfinished->from.isOnlyOurs);
    CHECK(note.unfinished->mark == "abc");
    CHECK(note.mark.empty());
    CHECK(note.unfinished->files == std::set<std::string>{"Songs/B.rib"});
    CHECK(note.unfinished->newNames == std::vector<NewName>{{"Songs/A.rib", "Songs/A 2.rib"}});
    CHECK(note.known == std::set{checksumOf("a")});
    CHECK(note.otherFolders == std::set<std::string>{"Band/2024"});

    CHECK(!folderNoteFromText(text + finishedLine(older.folder, {checksumOf("b")})).unfinished);
    const std::string begun = toBringLine(documents, "", {"Songs/A.rib"});
    const FolderNote begunNote = folderNoteFromText(begun);
    REQUIRE(begunNote.unfinished);
    CHECK(begunNote.unfinished->from.isOnlyOurs);
    for (std::size_t length = 0; length < begun.size(); ++length)
        CHECK(!folderNoteFromText(begun.substr(0, length)).unfinished);
}

namespace {

/// Four home folders that people work in, in any order, while songs are brought from any of them to any other. The app
/// is stopped and the disk fails at random.
class RandomWork {
public:
    explicit RandomWork(unsigned seed) : random(seed) {}

    void doSomething()
    {
        const std::size_t home = below(homes.size());
        const std::size_t what = below(10);
        if (what < 4)
            save(home);
        else if (what < 5)
            deleteOne(home);
        else
            bring((home + 1 + below(homes.size() - 1)) % homes.size(), home);
    }

    int completed = 0;

private:
    using Files = std::map<std::string, std::string>;

    std::size_t below(std::size_t end) { return random() % end; }

    Files filesIn(std::size_t home) const
    {
        Files files;
        for (const std::string& name : rig.namesIn(homes[home]))
            if (!name.ends_with(".bringing"))
                files[name] = rig.at(homes[home], name);
        return files;
    }

    void save(std::size_t home)
    {
        const std::vector<std::string> names{"Songs/A.rib", "Songs/A 2.rib", "Songs/B.rib", "Songs/Band/A.rib",
                                             "Sounds/A.bit"};
        // Now and then it is the same as another one.
        const std::string text = "version " + std::to_string(below(4) == 0 ? below(20) : ++versions);
        rig.put(homes[home], names[below(names.size())], text);
        had[home].insert(text);
    }

    void deleteOne(std::size_t home)
    {
        const Files files = filesIn(home);
        if (!files.empty())
            rig.disk.takeAway(homes[home].at(std::next(files.begin(), static_cast<long>(below(files.size())))->first));
    }

    void bring(std::size_t from, std::size_t to)
    {
        const std::vector<Files> before{filesIn(0), filesIn(1), filesIn(2), filesIn(3)};
        const auto step = static_cast<int>(1 + below(250));
        rig.disk.restart();
        const std::size_t trouble = below(4);
        if (trouble == 0)
            rig.disk.stopAt(step, moments[below(moments.size())]);
        else if (trouble == 1)
            rig.disk.failFrom(step, failures[below(failures.size())]);
        const auto end = rig.bringUntilStopped(homes[from], homes[to]);
        rig.disk.repair();
        rig.disk.restart();

        for (std::size_t home = 0; home < homes.size(); ++home)
            if (home != to)
                CHECK(filesIn(home) == before[home]);
        const Files now = filesIn(to);
        for (const auto& [name, text] : before[to])
            CHECK(now.at(name) == text);
        for (const auto& [name, text] : now)
            had[to].insert(text);
        if (!end || !end->isComplete)
            return;
        ++completed;
        const auto source = std::ranges::find_if(homes, [&](const auto& home) { return home.folder == end->from; });
        checkComplete(static_cast<std::size_t>(source - homes.begin()), to, now);
        if (trouble > 1)
            CHECK(rig.look(*source, homes[to]).next == Next::nothing);
    }

    /// Whatever is in the source has been here, or the source of an earlier release had it and gave it up.
    void checkComplete(std::size_t from, std::size_t to, const Files& now)
    {
        for (const auto& [name, text] : filesIn(from)) {
            CAPTURE(name);
            CAPTURE(text);
            const bool isHere = std::ranges::any_of(now, [&](const auto& file) { return file.second == text; });
            const bool wasThrough = std::ranges::any_of(through[to], [&](const auto& other) {
                return other.first != from && other.second.contains(text);
            });
            CHECK((isHere || had[to].contains(text) || wasThrough));
        }
        std::set<std::string> known = had[from];
        for (const auto& [home, texts] : through[from])
            known.insert(texts.begin(), texts.end());
        through[to][from].merge(known);
    }

    Rig rig;
    std::mt19937 random;
    const std::vector<HomeOfSongs> homes{documents, older, newer, newest};
    std::map<std::size_t, std::set<std::string>> had; ///< Every song that was ever in a folder.
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> through;
    std::size_t versions = 100;
};

} // namespace

TEST_CASE("bringing over: random work in four folders, with stops and failures")
{
    int completed = 0;
    constexpr unsigned runs = 300;
    for (unsigned seed = 1; seed <= runs; ++seed) {
        CAPTURE(seed);
        RandomWork work(seed);
        for (int action = 0; action < 40; ++action) {
            CAPTURE(action);
            work.doSomething();
        }
        completed += work.completed;
    }
    MESSAGE(runs, " runs, in which everything came ", completed, " times");
    CHECK(completed > 2'000);
}
