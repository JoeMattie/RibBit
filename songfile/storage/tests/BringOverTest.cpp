#include "songfile/storage/BringOver.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <tuple>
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
// One of these home folders is in Documents, one is in another folder of the user, and two are in neither.
const UserFolders thisUser{fs::path("/") / "old", fs::path("/") / "documents", fs::path("/") / "private" / "Places"};
const std::string documentsInNote = "{Documents}/App";
const std::string olderInNote = "{User}/App";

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
        makeFolder(user.places.parent_path());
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

    BringOver app(const HomeOfSongs& to) { return BringOver(disk, to, user); }
    SongsElsewhere look(const HomeOfSongs& from, const HomeOfSongs& to, bool isOnStick = false)
    {
        return app(to).lookAt(from, isOnStick);
    }
    BroughtOver bring(const HomeOfSongs& from, const HomeOfSongs& to) { return app(to).bringAll(from); }
    /// Somebody says No to everything that the app has just found.
    LeftThere leaveThere(const HomeOfSongs& from, const HomeOfSongs& to) { return app(to).leaveThere(look(from, to)); }

    /// Nothing comes back when the app was stopped.
    std::optional<BroughtOver> bringUntilStopped(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        return untilStopped([&] { return bring(from, to); });
    }
    template <typename Bring>
    static std::optional<BroughtOver> untilStopped(const Bring& bring)
    {
        try {
            return bring();
        } catch (const Stopped&) {
            return std::nullopt;
        }
    }

    FakeDisk disk;
    UserFolders user = thisUser;
};

bool isIn(const fs::path& path, const fs::path& folder)
{
    return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

Names sorted(Names names)
{
    std::ranges::sort(names);
    return names;
}

Names missingIn(const BroughtOver& end)
{
    Names names;
    for (const NotBrought& each : end.missing)
        names.push_back(textOf(each.file.filename()));
    return names;
}

/// Songs with everything that can make them difficult: the same name with the same and with other content, a name with
/// a number that is taken, two equal files, subfolders, a folder outside Songs, a sound and a preset.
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
        put(older, "Effects/Delay/Soft.pedal", "a preset");
        put(older, "Exports/Bus.wav", "an export");
        put(older, "Band/Tour.rib", "saved outside Songs");
        disk.put(noteIn(older.folder), savedInLine("Band"));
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
        expect("Effects/Delay/Soft.pedal", "a preset");
        expect("Band/Tour.rib", "saved outside Songs");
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
            if (ending != ".rib" && ending != ".bit" && ending != ".pedal")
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
            const auto isThis = [&](const auto& each) {
                return each.second.contents == contents &&
                       (!keepsDates || each.second.changed == disk.files.at(path).changed);
            };
            CHECK(std::ranges::any_of(originals, isThis));
        }
        checkNothingIsLost();
    }

    /// The app can say of each song that has not come where it is. Only if it could not even look, it just says why.
    void checkMissingAreTold(const BroughtOver& end) const
    {
        bool hasLooked = false;
        for (int number = 1; number <= disk.calls(); ++number)
            hasLooked = hasLooked || disk.call(number).starts_with("list");
        if (!hasLooked) {
            CHECK(end.stoppedBy);
            return;
        }
        std::map<std::string, int> notHere; // How many have this content, because two songs can be equal.
        for (const auto& [path, contents] : expected)
            ++notHere[contents];
        for (const fs::path& path : disk.filesIn(newer.folder))
            if (path.extension() != ".bringing")
                --notHere[*disk.at(path)];
        for (const NotBrought& missing : end.missing) {
            CAPTURE(missing.file);
            const auto isInIt = [&](const auto& original) { return isIn(original.first, missing.file); };
            CHECK(std::ranges::any_of(originals, isInIt));
            for (const auto& original : originals)
                if (isInIt(original))
                    --notHere[original.second.contents];
        }
        for (const auto& [contents, count] : notHere) {
            CAPTURE(contents);
            CHECK(count <= 0);
        }
        CHECK(end.isComplete == (end.missing.empty() && !end.stoppedBy)); // It may be that only the note is missing.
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
            const SongsElsewhere found = look(older, newer);
            if (const auto list = folderNoteFromText(*note).unfinished; !list)
                CHECK(found.next != Next::bring);
            else if (!list->contents.empty())
                CHECK(found.next == Next::bring);
            else // Nobody could read a song there. It asks once more, but not when another computer has brought all.
                CHECK(found.next == (found.files.empty() ? Next::remember : Next::ask));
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
        const Names forNewest = look(newer, newest).files;
        CHECK(std::ranges::count(forNewest, "Band/Tour.rib") == 1);
    }

    bool keepsDates = true; ///< False when the drive refuses to set one.
    std::map<fs::path, test::FakeFile> originals;
    std::map<fs::path, std::string> there;
    std::map<fs::path, std::string> expected;
};

} // namespace

TEST_CASE("bringing over: unreadable templates are not identical empty files")
{
    Rig rig;
    rig.put(older, "Songs/_template.rib", "");
    rig.put(newer, "Songs/_template.rib", "");
    rig.disk.failEvery("read", "_template.rib", DiskResult::inUse);
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable.front().why == DiskResult::inUse);
    rig.disk.repair();
    rig.put(older, "Songs/_template.rib", "old");
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/_template.rib").empty());
    CHECK(rig.at(newer, "Songs/_template2.rib") == "old");
}

TEST_CASE("bringing over: a new copy gets every song, sound and preset, with subfolders and dates")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Band/2024/Tour.rib", "tour");
    rig.put(older, "Songs/Notes.txt", "not ours");
    rig.put(older, "Songs/Bus abcdefgh.saving", "half a bus");
    rig.put(older, "Sounds/Bass.bit", "bass");
    rig.put(older, "Effects/Delay/Deep.pedal", "deep");
    rig.put(older, "Effects/Delay/My own/Soft.pedal", "soft");
    rig.put(older, "Effects/Delay/Manual.pdf", "not ours");
    rig.put(older, "Exports/Bus.wav", "wav");
    rig.put(older, "Exports/Bus.rib", "a copy for a friend");
    const auto before = rig.disk.files;
    const Names all{"Effects/Delay/Deep.pedal", "Effects/Delay/My own/Soft.pedal", "Songs/Band/2024/Tour.rib",
                    "Songs/Bus.rib", "Sounds/Bass.bit"};

    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::bring);
    CHECK(found.files == all);
    CHECK(rig.disk.files.size() == before.size()); // Looking changes nothing.
    CHECK(rig.namesIn(newer).empty());

    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.files == 5);
    CHECK(end.newNames.empty());
    CHECK(end.missing.empty());
    CHECK(rig.namesIn(newer) == all);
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
        CHECK(rig.look(newer, newer).isSettled);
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
        rig.put(newer, "Songs/Tram.rib", "tram");
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
        CHECK(!rig.look(older, newer).isSettled);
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

TEST_CASE("bringing over: an empty Songs folder counts like none")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.makeFolder(newer.at("Songs"));
    REQUIRE(rig.look(older, newer).next == Next::bring);
    SUBCASE("files that the system makes do not count")
    {
        for (const std::string name : {".DS_Store", "desktop.ini", "Desktop.ini", "Thumbs.db"})
            rig.put(newer, "Songs/" + name, "from the system");
        CHECK(rig.look(older, newer).next == Next::bring);
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.at(newer, "Songs/desktop.ini") == "from the system");
        CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
    }
    SUBCASE("on a stick, the app asks all the same")
    {
        CHECK(rig.look(older, newer, true).next == Next::ask);
    }
    SUBCASE("any other file counts")
    {
        for (const std::string name : {"Notes.txt", "Tram.rib", "Bus abcdefgh.saving", "My desktop.ini"}) {
            CAPTURE(name);
            rig.put(newer, "Songs/" + name, "of somebody");
            CHECK(rig.look(older, newer).next == Next::ask);
            rig.disk.takeAway(newer.at("Songs/" + name));
        }
        rig.put(newer, "Songs/.Tram.rib.icloud", "where it is");
        CHECK(rig.look(older, newer).next == Next::remember); // Nobody can say whether it is the same song.
    }
    SUBCASE("any folder counts")
    {
        rig.makeFolder(newer.at("Songs/Band"));
        CHECK(rig.look(older, newer).next == Next::ask);
    }
    SUBCASE("it cannot be read")
    {
        rig.put(older, "Sounds/Horn.bit", "horn");
        for (const std::string kind : {"list", "list folders"}) {
            CAPTURE(kind);
            rig.disk.failEvery(kind, "Songs", DiskResult::notAllowed);
            CHECK(rig.look(older, newer).next == Next::remember); // Everything could be in there already.
            CHECK(!rig.look(older, newer).notReadable.empty());
            rig.disk.repair();
        }
    }
    SUBCASE("it cannot be read any more after the songs were found")
    {
        for (const std::string failing : {"list", "list folders", "list links"}) {
            CAPTURE(failing);
            rig.disk.beforeCall = [&, isFound = false](const std::string& kind, const fs::path& path) mutable {
                rig.disk.repair();
                isFound = isFound || (kind == "read" && path == older.at("Songs/Bus.rib"));
                if (isFound && path == newer.at("Songs"))
                    rig.disk.failEvery(failing, "Songs", DiskResult::notAllowed);
            };
            CHECK(rig.look(older, newer).next == Next::ask);
        }
        rig.disk.beforeCall = {};
    }
    SUBCASE("a file has its name")
    {
        rig.disk.folders.erase(newer.at("Songs"));
        rig.disk.put(newer.at("Songs"), "a file");
        CHECK(rig.look(older, newer).next == Next::ask);
    }
    SUBCASE("somebody has deleted the songs that came")
    {
        REQUIRE(rig.bring(older, newer).isComplete);
        rig.disk.takeAway(newer.at("Songs/Bus.rib"));
        rig.put(older, "Songs/Tram.rib", "tram");
        CHECK(rig.look(older, newer).next == Next::ask);
    }
    SUBCASE("somebody has said No")
    {
        rig.leaveThere(older, newer);
        rig.put(older, "Songs/Tram.rib", "tram");
        CHECK(rig.look(older, newer).next == Next::ask);
    }
    SUBCASE("somebody has said No before any song could come")
    {
        rig.put(documents, "Songs/Tram.rib", "tram");
        rig.disk.failEvery("make file", "Bus", DiskResult::inUse);
        REQUIRE(rig.bring(older, newer).files == 0);
        rig.disk.repair();
        rig.disk.removedDrives = {fs::path("/") / "old"};
        rig.leaveThere(older, newer);
        CHECK(rig.look(documents, newer).next == Next::ask);
        CHECK(rig.look(documents, newer).files == Names{"Songs/Tram.rib"});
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

TEST_CASE("bringing over: a name without room for a number is cut, between two letters")
{
    Rig rig;
    const std::string start(248, 'a');
    const Names old{"Songs/" + start + "éb.rib", "Songs/" + start + "éc.rib"}; // No drive takes a longer name.
    for (const std::string& name : old) {
        rig.put(older, name, "old " + name);
        rig.put(newer, name, "new " + name);
    }
    const std::vector<NewName> names{{old[0], "Songs/" + start + " 2.rib"}, {old[1], "Songs/" + start + " 3.rib"}};
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.newNames == names);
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
    CHECK(rig.leaveThere(older, newer).files ==
          std::vector<fs::path>{older.at("Songs/Bus.rib"), older.at("Songs/Car.rib")});
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.namesIn(newer) == Names{"Songs/Tram.rib"});
    CHECK(rig.namesIn(older) == Names{"Songs/Bus.rib", "Songs/Car.rib"});
    CHECK(rig.leaveThere(older, newer).files.empty());
    rig.put(older, "Songs/Bus.rib", "bus with a new roof");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: the app is stopped at every single step")
{
    for (const bool toNewCopy : {true, false}) {
        CAPTURE(toNewCopy);
        ManySongs whole(toNewCopy);
        CHECK(whole.bring(older, newer).isComplete);
        whole.checkEverythingIsThere();
        for (const auto& [step, moment] : whole.disk.stops()) {
            CAPTURE(whole.disk.call(step));
            CAPTURE(static_cast<int>(moment));
            ManySongs rig(toNewCopy);
            rig.disk.stopAt(step, moment);
            CHECK(!rig.bringUntilStopped(older, newer));
            rig.checkNothingIsLost();
            rig.startAgainAndCheck();
        }
        MESSAGE("stopped at ", whole.disk.stops().size(), " moments");
        CHECK(whole.disk.stops().size() > 50);
    }
}

TEST_CASE("bringing over: the next start is stopped as well, at every pair of steps")
{
    Rig songs;
    songs.put(older, "Songs/Bus.rib", "old bus");
    songs.put(older, "Songs/Car.rib", "car");
    songs.put(newer, "Songs/Bus.rib", "new bus");
    Rig whole = songs;
    CHECK(whole.bring(older, newer).isComplete);
    std::size_t pairs = 0;
    for (const auto& [first, moment] : whole.disk.stops()) {
        Rig stopped = songs;
        stopped.disk.stopAt(first, moment);
        CHECK(!stopped.bringUntilStopped(older, newer));
        stopped.disk.restart();
        Rig next = stopped;
        CHECK(next.bring(older, newer).isComplete);
        for (const auto& [second, nextMoment] : next.disk.stops()) {
            CAPTURE(whole.disk.call(first));
            CAPTURE(next.disk.call(second));
            Rig rig = stopped;
            rig.disk.stopAt(second, nextMoment);
            CHECK(!rig.bringUntilStopped(older, newer));
            rig.disk.restart();
            CHECK(rig.bring(older, newer).isComplete);
            CHECK(rig.namesIn(newer) == Names{"Songs/Bus 2.rib", "Songs/Bus.rib", "Songs/Car.rib"});
            CHECK(rig.at(newer, "Songs/Bus.rib") == "new bus");
            CHECK(rig.at(newer, "Songs/Bus 2.rib") == "old bus");
            CHECK(rig.at(newer, "Songs/Car.rib") == "car");
            CHECK(rig.namesIn(older) == Names{"Songs/Bus.rib", "Songs/Car.rib"});
            ++pairs;
        }
    }
    MESSAGE(pairs, " pairs");
    CHECK(pairs > 200);
}

TEST_CASE("bringing over: the drive is full or fails from any single step on" * doctest::test_suite("slow") *
          doctest::skip())
{
    for (const bool toNewCopy : {true, false}) {
        for (const DiskResult failure : failures) {
            int steps = 0;
            for (bool hasFailed = true; hasFailed; ++steps) {
                const int step = steps + 1;
                CAPTURE(toNewCopy);
                CAPTURE(step);
                CAPTURE(static_cast<int>(failure));
                ManySongs rig(toNewCopy);
                rig.disk.failFrom(step, failure);
                const BroughtOver end = rig.bring(older, newer);
                hasFailed = rig.disk.calls() >= step;
                rig.keepsDates = !hasFailed || !rig.disk.call(step).starts_with("set date");
                rig.checkNothingIsLost();
                rig.checkMissingAreTold(end);
                rig.startAgainAndCheck();
            }
            CHECK(steps > 100);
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
    CHECK(end.missing.size() == rig.expected.size() - 2);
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
        CHECK(missingIn(end) == Names{"Closed", "Only online.rib"});
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == rig.namesIn(older));

    // Without anything else to bring, nobody is asked about a file that nobody can read.
    rig.put(older, "Songs/Only online.rib", "online");
    rig.disk.failEvery("read", "Only online", DiskResult::failed);
    CHECK(rig.look(older, newer).next == Next::remember);
    rig.app(newer).remember(older);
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
        CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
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
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    SUBCASE("before it is read again")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "append" && path == noteIn(newer.folder)) // The app has seen the old one.
                rig.disk.files[older.at("Songs/Tram.rib")].contents = "tram with a new bell";
        };
        CHECK(rig.bring(older, newer).isComplete);
        rig.disk.beforeCall = {};
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.look(older, newer).files == Names{"Songs/Tram.rib"});
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.at(newer, "Songs/Tram.rib") == "tram with a new bell");
    }
    SUBCASE("after it has come")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == newer.at("Songs/Tram.rib"))
                rig.disk.files[older.at("Songs/Bus.rib")].contents = "bus with a new roof";
        };
        CHECK(rig.bring(older, newer).isComplete);
        rig.disk.beforeCall = {};
        CHECK(rig.look(older, newer).next == Next::ask);
        const BroughtOver end = rig.bring(older, newer);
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
        CHECK(rig.bring(older, newer).isComplete);
        rig.disk.beforeCall = {};
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.look(older, newer).isSettled);
    }
}

TEST_CASE("bringing over: the only song changes just before it is copied, so the app asks")
{
    Rig rig;
    HomeOfSongs from = older;
    SUBCASE("in Documents") { from = documents; }
    SUBCASE("somewhere else") {}
    SUBCASE("in a folder with a mark") { REQUIRE(!giveMark(rig.disk, older.folder).empty()); }
    rig.put(from, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "append" && path == noteIn(newer.folder))
            rig.disk.files[from.at("Songs/Bus.rib")].contents = "bus with a new roof";
    };
    CHECK(rig.bring(from, newer).isComplete);
    rig.disk.beforeCall = {};
    CHECK(rig.namesIn(newer).empty());
    CHECK(rig.look(from, newer).next == Next::ask);
    CHECK(rig.look(from, newer).files == Names{"Songs/Bus.rib"});
    CHECK(rig.bring(from, newer).isComplete);
    CHECK(rig.look(from, newer).isSettled);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus with a new roof");
}

TEST_CASE("bringing over: another stick takes the place of the old one at any moment")
{
    using Stick = std::map<std::string, std::string>;
    const Stick theirs{{"Songs/Bus.rib", "another bus"}, {"Songs/Tram.rib", "another tram"}};
    int told = 0;
    bool wasExchanged = true;
    for (int step = 1; wasExchanged; ++step) {
        CAPTURE(step);
        Rig rig;
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.put(older, "Songs/Tram.rib", "tram");
        REQUIRE(!giveMark(rig.disk, older.folder).empty());
        const auto ours = rig.disk.files;
        int calls = 0;
        wasExchanged = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wasExchanged || ++calls != step)
                return;
            wasExchanged = true;
            for (const auto& [name, text] : theirs)
                rig.disk.put(older.at(name), text);
            rig.disk.put(noteIn(older.folder), "{\"mark\":\"of the other stick\"}\n");
        };
        const BroughtOver end = rig.bring(older, newer);
        rig.disk.beforeCall = {};
        std::set<bool> areTheirs;
        for (const std::string& name : rig.namesIn(newer))
            areTheirs.insert(rig.at(newer, name).starts_with("another"));
        CHECK(areTheirs.size() <= 1); // Never some from one stick and some from the other.
        CHECK(end.isComplete == (rig.namesIn(newer).size() == 2));
        CHECK(end.isComplete == end.missing.empty());
        told += !end.isComplete;

        for (const auto& [path, file] : ours)
            rig.disk.files[path] = file;
        CHECK(rig.bring(older, newer).isComplete);
        Names here;
        for (const std::string& name : rig.namesIn(newer))
            here.push_back(rig.at(newer, name));
        CHECK(std::ranges::count(here, "bus") == 1);
        CHECK(std::ranges::count(here, "tram") == 1);
    }
    CHECK(told > 10);
}

TEST_CASE("bringing over: the drive goes out at any moment, and a song was saved there after the question")
{
    int completeWithoutLook = 0;
    for (const bool hasMark : {false, true}) {
        bool wentOut = true;
        for (int step = 1; wentOut; ++step) {
            CAPTURE(hasMark);
            CAPTURE(step);
            Rig rig;
            if (hasMark)
                REQUIRE(!giveMark(rig.disk, older.folder).empty());
            rig.put(older, "Songs/Bus.rib", "bus");
            rig.put(newer, "Songs/Own.rib", "own"); // So the app has to ask.
            const SongsElsewhere found = rig.look(older, newer);
            REQUIRE(found.next == Next::ask);
            REQUIRE(found.files == Names{"Songs/Bus.rib"});
            rig.put(older, "Songs/Tram.rib", "tram");
            int calls = 0;
            wentOut = false;
            rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                if (++calls != step)
                    return;
                wentOut = true;
                rig.disk.removedDrives = {fs::path("/") / "old"};
            };
            const BroughtOver end = rig.app(newer).bring(found);
            rig.disk.beforeCall = {};
            rig.disk.removedDrives.clear();
            CHECK(end.isComplete == end.missing.empty());
            completeWithoutLook += end.isComplete && !end.othersAreThere;

            // Everything on the list can be here, but the app never takes that for all that is there.
            SongsElsewhere next = rig.look(older, newer);
            if (next.next == Next::bring) { // The answer was noted.
                CHECK(!end.isComplete);
                CHECK(next.files == Names{"Songs/Bus.rib"});
                CHECK(rig.app(newer).bring(next).isComplete);
                next = rig.look(older, newer);
            }
            const bool hasCome = rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Own.rib"};
            CHECK((hasCome || !end.isComplete));
            CHECK((hasCome || rig.namesIn(newer) == Names{"Songs/Own.rib"}));
            CHECK(next.next == Next::ask);
            CHECK(next.files == (hasCome ? Names{"Songs/Tram.rib"} : Names{"Songs/Bus.rib", "Songs/Tram.rib"}));
        }
    }
    CHECK(completeWithoutLook > 0);
}

TEST_CASE("bringing over: a song gets another name while another one fails")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    DiskResult why = DiskResult::inUse;
    bool isTramGoneLater = false;
    Names missing{"Tram.rib"};
    SUBCASE("it comes with its new name") {}
    SUBCASE("the drive is full, so it is told with its new name")
    {
        why = DiskResult::full;
        missing = {"My bus.rib", "Tram.rib"};
    }
    SUBCASE("in the end nothing is left to come")
    {
        REQUIRE(!giveMark(rig.disk, older.folder).empty()); // It is known to be the same one although it is empty.
        why = DiskResult::full;
        isTramGoneLater = true;
        missing.clear();
    }
    rig.disk.beforeCall = [&, isRenamed = false](const std::string& kind, const fs::path& path) mutable {
        const bool isNote = path == noteIn(newer.folder);
        if (kind == "append" && isNote && !isRenamed) { // The list is made, but not written yet.
            isRenamed = true;
            rig.disk.takeAway(older.at("Songs/Bus.rib"));
            rig.put(older, "Songs/My bus.rib", "bus");
            rig.disk.failEvery("make file", why == DiskResult::full ? ".bringing" : "Tram", why);
        } else if (kind == "make file" && isRenamed && isTramGoneLater && rig.disk.has(noteIn(newer.folder))) {
            rig.disk.takeAway(older.at("Songs/My bus.rib"));
            rig.disk.takeAway(older.at("Songs/Tram.rib"));
        }
    };
    const BroughtOver end = rig.bring(older, newer);
    rig.disk.beforeCall = {};
    CHECK(missingIn(end) == missing);
    CHECK(end.isComplete == missing.empty());
    CHECK(end.stoppedBy.has_value() == (why == DiskResult::full && !missing.empty()));
    CHECK(rig.namesIn(newer) == (why == DiskResult::full ? Names{} : Names{"Songs/My bus.rib"}));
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

TEST_CASE("bringing over: a folder takes the name at the last moment")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename")
            rig.makeFolder(newer.at("Songs/Bus.rib"));
    };
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
    CHECK(rig.at(newer, "Songs/Bus 2.rib") == "bus");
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
        const UserFolders other{{}, {}, thisUser.places.parent_path() / "of the other"};
        rig.user = {{}, {}, thisUser.places}; // The old folder is in the network and belongs to nobody.
        int calls = 0;
        wereTwo = false;
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (wereTwo || ++calls != step)
                return;
            wereTwo = true;
            static_cast<void>(BringOver(rig.disk, newer, other).bringAll(older));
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
    SUBCASE("at once") {}
    SUBCASE("after something else has come from the oldest one")
    {
        rig.put(documents, "Songs/Tram.rib", "tram");
        REQUIRE(rig.bring(documents, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
    rig.put(older, "Songs/Bus.rib", "bus 1");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: a folder that has been moved still knows everything")
{
    ManySongs rig(true);
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
        if (rig.disk.at(newer.at("Songs/Bus.rib")))
            rig.disk.stopAt(rig.disk.calls() + 1, Moment::before);
    };
    REQUIRE(!rig.bringUntilStopped(older, newer));
    rig.disk.beforeCall = {};
    rig.disk.restart();
    REQUIRE(rig.namesIn(newer).size() < rig.expected.size());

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
    CHECK(rig.namesIn(newest).size() == rig.expected.size());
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

TEST_CASE("bringing over: a stick without a mark is not taken for the one with a mark")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus 1");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.put(older, "Songs/Bus.rib", "bus 2");
    rig.put(older, "Songs/Tram.rib", "tram");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    const auto putAnotherIn = [&] {
        for (const fs::path& file : rig.disk.filesIn(older.folder))
            rig.disk.takeAway(file);
    };
    SUBCASE("before everything has come")
    {
        rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
        rig.disk.repair();
        putAnotherIn();
        rig.put(older, "Songs/Bus.rib", "bus 2"); // One equal song is not enough.
        rig.put(older, "Songs/Ship.rib", "a ship of somebody else");
        CHECK(rig.look(older, newer).files.empty());
        const BroughtOver end = rig.bring(older, newer);
        CHECK(end.stoppedBy == DiskResult::unreachable);
        CHECK(missingIn(end) == Names{"Tram.rib"});
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    }
    SUBCASE("afterwards, so what the first one had given up counts")
    {
        REQUIRE(rig.bring(older, newer).isComplete);
        putAnotherIn();
        rig.put(older, "Songs/Bus.rib", "bus 1");
        CHECK(rig.look(older, newer).files.empty());
    }
}

TEST_CASE("bringing over: a folder behind a link to a drive that is out")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.removedDrives = {fs::path("/") / "network"};
    SUBCASE("in the old folder, it is told and comes later")
    {
        rig.disk.links[older.at("Songs/Shared")] = fs::path("/") / "network" / "Songs";
        CHECK(missingIn(rig.bring(older, newer)) == Names{"Shared"});
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
        rig.disk.links.clear();
        rig.put(older, "Songs/Shared/Tram.rib", "tram");
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Shared/Tram.rib"});
    }
    SUBCASE("in the new one, the song could be there already")
    {
        rig.makeFolder(newer.at("Songs"));
        rig.disk.links[newer.at("Songs/Shared")] = fs::path("/") / "network" / "Songs";
        const SongsElsewhere found = rig.look(older, newer);
        CHECK(found.files.empty());
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].because == newer.at("Songs/Shared"));
    }
    SUBCASE("it leads to a single song, in a folder where only songs count")
    {
        rig.makeFolder(older.at("Band"));
        REQUIRE(noteSavedIn(rig.disk, older.folder, "Band"));
        rig.disk.links[older.at("Band/Tour.rib")] = fs::path("/") / "network" / "Tour.rib";
        rig.disk.links[older.at("Band/Films")] = fs::path("/") / "network" / "Films";
        const BroughtOver end = rig.bring(older, newer);
        REQUIRE(end.missing.size() == 1);
        CHECK(end.missing[0].file == older.at("Band/Tour.rib"));
        CHECK(end.missing[0].why == DiskResult::unreachable);
    }
    SUBCASE("it has the name of a song but leads to a folder, and its drive is back right after that was listed")
    {
        const fs::path link = older.at("Band/Tour.rib");
        rig.makeFolder(link);
        rig.disk.put(link / "Diary.rib", "of somebody else");
        REQUIRE(noteSavedIn(rig.disk, older.folder, "Band"));
        rig.disk.links[link] = fs::path("/") / "network" / "Tour.rib";
        rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
            if (path == link)
                rig.disk.removedDrives.clear();
        };
        CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
        rig.disk.beforeCall = {};
        CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
    }
    SUBCASE("its drive is there, but nobody may open the folder")
    {
        rig.put(older, "Songs/Closed/Tram.rib", "tram");
        rig.disk.links[older.at("Songs/Closed")] = documents.at("Closed");
        rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
        const BroughtOver end = rig.bring(older, newer);
        REQUIRE(end.missing.size() == 1);
        CHECK(end.missing[0].file == older.at("Songs/Closed"));
        CHECK(end.missing[0].why == DiskResult::notAllowed);
    }
    SUBCASE("it leads into a folder that nobody may open, so the system cannot tell what it is")
    {
        rig.disk.unreadableEverywhere("Closed", FakeDisk::Unreadable::kind);
        rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
        rig.disk.failEvery("read", "Closed", DiskResult::notAllowed);
        SUBCASE("in the old folder, it is told and comes later")
        {
            rig.put(older, "Songs/Closed/Tram.rib", "tram");
            const BroughtOver end = rig.bring(older, newer);
            REQUIRE(end.missing.size() == 1);
            CHECK(end.missing[0].file == older.at("Songs/Closed"));
            CHECK(!rig.look(older, newer).isSettled);
            rig.disk.repair();
            CHECK(rig.bring(older, newer).isComplete);
            CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Closed/Tram.rib"});
        }
        SUBCASE("in the new one, the song could be there already")
        {
            rig.put(newer, "Songs/Closed/Bus.rib", "bus");
            const SongsElsewhere found = rig.look(older, newer);
            CHECK(found.files.empty());
            REQUIRE(found.notReadable.size() == 1);
            CHECK(found.notReadable[0].because == newer.at("Songs/Closed"));
            CHECK(rig.bring(older, newer).files == 0);
        }
        SUBCASE("with the name of a song, it is told as one")
        {
            rig.put(older, "Songs/Closed.rib", "closed");
            rig.makeFolder(older.at("Songs/Closed.rib")); // It is in both lists.
            const BroughtOver end = rig.bring(older, newer);
            REQUIRE(end.missing.size() == 1);
            CHECK(end.missing[0].file == older.at("Songs/Closed.rib"));
        }
    }
    SUBCASE("a link to something deleted hides nothing")
    {
        for (const HomeOfSongs& home : {older, newer})
            rig.disk.links[home.at("Songs/Shared")] = documents.at("Deleted");
        rig.makeFolder(newer.at("Songs"));
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    }
}

TEST_CASE("bringing over: a link in the new folder has the name of a song")
{
    const fs::path link = newer.at("Songs/Bus.rib");
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.makeFolder(newer.at("Songs"));
    SUBCASE("it leads to something deleted, so the song takes the next name")
    {
        rig.disk.links[link] = documents.at("Deleted.rib");
        const BroughtOver end = rig.bring(older, newer);
        CHECK(end.isComplete);
        CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
        CHECK(rig.at(newer, "Songs/Bus 2.rib") == "bus");
        CHECK(rig.look(older, newer).isSettled);
    }
    SUBCASE("its drive is out, so the song could be there already")
    {
        rig.disk.links[link] = fs::path("/") / "network" / "Bus.rib";
        const auto takeOut = [&] { rig.disk.removedDrives = {fs::path("/") / "network"}; };
        SUBCASE("from the beginning")
        {
            takeOut();
        }
        SUBCASE("only when the song comes")
        {
            rig.disk.put(link, "bus of somebody else");
            rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
                if (kind == "append" && path == noteIn(newer.folder)) // It has looked at everything here before.
                    takeOut();
            };
        }
        const BroughtOver end = rig.bring(older, newer);
        rig.disk.beforeCall = {};
        REQUIRE(end.missing.size() == 1);
        CHECK(end.missing[0].file == older.at("Songs/Bus.rib"));
        CHECK(end.missing[0].why == DiskResult::unreachable);
        CHECK(end.missing[0].because == link);
        CHECK(rig.namesIn(newer).size() <= 1);
    }
    CHECK(rig.disk.links.contains(link));
}

TEST_CASE("bringing over: the drive behind a link is out for a moment, at any single step"
          * doctest::test_suite("slow") * doctest::skip())
{
    const fs::path network = fs::path("/") / "network";
    HomeOfSongs home = older;
    std::string link;
    SUBCASE("the old folder itself") {}
    SUBCASE("Songs in the old folder") { link = "Songs"; }
    SUBCASE("a folder in there") { link = "Songs/Band"; }
    SUBCASE("a single song in there") { link = "Songs/Bus.rib"; }
    SUBCASE("the new folder itself") { home = newer; }
    SUBCASE("Songs in the new folder")
    {
        home = newer;
        link = "Songs";
    }
    SUBCASE("a single song in there, which has another name in the old one")
    {
        home = newer;
        link = "Songs/The same bus.rib";
    }
    CAPTURE(home.at(link));
    static const std::string tram = "Songs/Band/Tram.rib";
    for (const int length : {1, 2, 3, 4})
        for (int step = 1, calls = step; calls >= step; ++step) {
            CAPTURE(length);
            CAPTURE(step);
            Rig rig;
            rig.put(older, "Songs/Bus.rib", "bus");
            rig.put(older, tram, "tram");
            rig.put(newer, "Songs/The same bus.rib", "bus");
            rig.makeFolder(network / "Linked");
            rig.disk.links[home.at(link)] = network / "Linked";
            const auto isOutFor = [&](const auto& work) {
                rig.disk.beforeCall = [&, call = 0](const std::string&, const fs::path&) mutable {
                    ++call;
                    rig.disk.removedDrives.clear();
                    if (call >= step && call < step + length)
                        rig.disk.removedDrives = {network};
                };
                rig.disk.restart();
                work();
                calls = std::max(calls, rig.disk.calls());
                rig.disk.beforeCall = {};
                rig.disk.removedDrives.clear();
            };
            calls = 0;
            isOutFor([&] {
                const SongsElsewhere found = rig.look(older, newer);
                const bool isTramFound = std::ranges::count(found.files, tram) == 1;
                CHECK((isTramFound || !found.notReadable.empty()));
                CHECK(std::ranges::count(found.files, "Songs/Bus.rib") == 0);
                CHECK(!found.isSettled);
            });
            isOutFor([&] {
                const BroughtOver end = rig.bring(older, newer);
                const auto isTram = [](const NotBrought& each) { return isIn(older.at(tram), each.file); };
                const bool hasCome = rig.at(newer, tram) == "tram";
                CHECK((hasCome || end.stoppedBy || std::ranges::any_of(end.missing, isTram)));
                CHECK((hasCome || !end.isComplete));
            });
            CHECK(rig.bring(older, newer).isComplete);
            CHECK(rig.look(older, newer).isSettled);
            CHECK(rig.namesIn(newer) == Names{tram, "Songs/The same bus.rib"});
        }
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
        CHECK(rig.leaveThere(documents, to).files.empty());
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
        CHECK(rig.leaveThere(documents, otherDrive).files.empty());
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
        CHECK(rig.look(inside, documents).files.empty());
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
    CHECK(rig.leaveThere(older, older).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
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
        BringOver app(rig.disk, newer, thisUser, [&] { return ++asked <= last; });
        const BroughtOver end = app.bringAll(older);
        CHECK(end.missing.empty());
        if (end.isComplete)
            break;
        rig.checkNothingIsLost();
        rig.startAgainAndCheck();
    }
    CHECK(asked > 20);
    ManySongs rig(true);
    BringOver app(rig.disk, newer, thisUser, [] { return false; });
    CHECK(app.lookAt(older, false).next == Next::nothing);
    CHECK(app.leaveThere(rig.look(older, newer)).files.empty());
    CHECK(!rig.disk.has(noteIn(newer.folder)));
}

namespace {

/// What step 6 does at each start: it looks, and it brings songs over unless nothing is to be done or somebody has to
/// be asked.
void startTheApp(Rig& rig, const HomeOfSongs& from, const HomeOfSongs& to)
{
    const SongsElsewhere found = rig.look(from, to);
    if (found.next == Next::bring)
        static_cast<void>(rig.app(to).bring(found));
    else if (found.next == Next::remember)
        rig.app(to).remember(from);
}

/// The same with all folders where something was saved, the last one first. Nobody answers the question.
void startTheApp(Rig& rig, const std::vector<HomeOfSongs>& folders, const HomeOfSongs& to)
{
    for (const HomeOfSongs& from : folders) {
        if (rig.look(from, to).next == Next::ask)
            rig.app(to).remember(from);
        else
            startTheApp(rig, from, to);
        if (!rig.look(from, to).isSettled)
            return;
    }
}

void removeHome(Rig& rig, const HomeOfSongs& home)
{
    for (const fs::path& file : rig.disk.filesIn(home.folder))
        rig.disk.takeAway(file);
    std::erase_if(rig.disk.folders, [&](const fs::path& folder) { return isIn(folder, home.folder); });
}

} // namespace

TEST_CASE("bringing over: another stick takes the place of one without a mark, and the app asks about its songs")
{
    const std::map<std::string, std::string> theirs{
        {"Songs/Bus.rib", "another bus"}, {"Songs/Ship.rib", "a ship"}, {"Songs/Tram.rib", "tram"}};
    int asked = 0;
    for (const bool hasMark : {false, true})
        for (const bool hasEqualSong : {false, true}) {
            bool wasExchanged = true;
            for (int step = 1; wasExchanged; ++step) {
                CAPTURE(hasMark);
                CAPTURE(hasEqualSong);
                CAPTURE(step);
                Rig rig;
                for (const char* name : {"Bus", "Car", "Tram"})
                    rig.put(older, "Songs/" + std::string(name) + ".rib", withSmallLetters(name));
                const auto all = rig.disk.files;
                int calls = 0;
                wasExchanged = false;
                rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                    const bool isListed = rig.disk.has(noteIn(newer.folder)); // Somebody has agreed to these.
                    if (wasExchanged || !isListed || ++calls != step)
                        return;
                    wasExchanged = true;
                    for (const auto& [path, file] : all)
                        rig.disk.takeAway(path);
                    for (const auto& [name, text] : theirs)
                        if (hasEqualSong || name != "Songs/Tram.rib")
                            rig.disk.put(older.at(name), text);
                    if (hasMark)
                        rig.disk.put(noteIn(older.folder), "{\"mark\":\"of the other stick\"}\n");
                };
                const BroughtOver end = rig.bring(older, newer);
                if (hasMark && wasExchanged && rig.namesIn(newer).size() < 3) // Or else nobody hears it.
                    CHECK(!end.isComplete);
                startTheApp(rig, older, newer); // Nobody answers.
                rig.disk.beforeCall = {};
                Names here;
                for (const std::string& name : rig.namesIn(newer))
                    here.push_back(rig.at(newer, name));
                CHECK(std::ranges::count(here, "another bus") + std::ranges::count(here, "a ship") == 0);
                if (!wasExchanged)
                    continue;
                const SongsElsewhere found = rig.look(older, newer);
                CHECK((found.next != Next::bring || found.files.empty()));
                asked += found.next == Next::ask;

                // Nothing is lost when the first one is back.
                for (const auto& [name, text] : theirs)
                    rig.disk.takeAway(older.at(name));
                rig.disk.takeAway(noteIn(older.folder));
                rig.disk.files.insert(all.begin(), all.end());
                for (int start = 0; start < 3; ++start) {
                    if (rig.look(older, newer).next == Next::nothing) // The app says that the other stick is not there.
                        rig.leaveThere(older, newer);
                    rig.bring(older, newer);
                }
                here.clear();
                for (const std::string& name : rig.namesIn(newer))
                    here.push_back(rig.at(newer, name));
                std::ranges::sort(here);
                CHECK(here == Names{"bus", "car", "tram"});
                CHECK(rig.look(older, newer).isSettled);
            }
        }
    CHECK(asked > 10);
}

TEST_CASE("bringing over: new songs in a folder without a mark wait for an answer, also while others cannot be read")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(older, "Songs/Closed/Car.rib", "car");
    rig.disk.failEvery("read", "Tram", DiskResult::inUse);
    rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
    REQUIRE(!rig.bring(older, newer).isComplete);
    REQUIRE(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    rig.put(older, "Songs/Ship.rib", "ship");
    CHECK(rig.look(older, newer).next == Next::bring);
    CHECK(rig.look(older, newer).files.empty());
    CHECK(!rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.look(older, newer).files == Names{"Songs/Ship.rib"});
    CHECK(rig.look(older, newer).notReadable.size() == 2);
    SUBCASE("yes")
    {
        CHECK(!rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Ship.rib"});
        rig.disk.repair(); // They were on the list, so nobody is asked again.
        CHECK(rig.look(older, newer).next == Next::bring);
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == rig.namesIn(older));
    }
    SUBCASE("no")
    {
        CHECK(!rig.leaveThere(older, newer).notNoted);
        CHECK(rig.look(older, newer).isSettled);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    }
}

TEST_CASE("bringing over: a question about new songs still knows the others that could not come")
{
    Rig rig;
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(older, "Songs/Band/Car.rib", "car");
    rig.disk.failEvery("read", "Tram", DiskResult::inUse);
    rig.disk.failEvery("read", "Car", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    rig.disk.failEvery("read", "Tram", DiskResult::inUse);
    rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
    rig.put(older, "Songs/Ship.rib", "ship");
    REQUIRE(!rig.bring(older, newer).isComplete);
    REQUIRE(rig.look(older, newer).next == Next::ask);
    rig.disk.removedDrives.insert(older.folder.parent_path());
    CHECK(sorted(missingIn(rig.bring(older, newer))) == Names{"Band", "Car.rib", "Ship.rib", "Tram.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: only what the question showed comes with the Yes")
{
    Rig rig;
    HomeOfSongs from = older;
    bool isNewCopy = false;
    SUBCASE("from Documents") { from = documents; }
    SUBCASE("from a folder without a mark") {}
    SUBCASE("from a folder with a mark") { REQUIRE(!giveMark(rig.disk, older.folder).empty()); }
    SUBCASE("nobody was asked, because it is a new copy") { isNewCopy = true; }
    if (!isNewCopy)
        rig.put(newer, "Songs/Here.rib", "here");
    rig.put(from, "Songs/Bus.rib", "bus");
    rig.put(from, "Songs/Car.rib", "car");
    rig.put(from, "Songs/Closed.rib", "closed");
    rig.put(from, "Songs/Old band/Lorry.rib", "lorry");
    rig.disk.failEvery("read", "Closed", DiskResult::inUse);
    rig.disk.failEvery("list", "Old band", DiskResult::notAllowed);
    const SongsElsewhere found = rig.look(from, newer);
    REQUIRE(found.next == (isNewCopy ? Next::bring : Next::ask));
    REQUIRE(found.files == Names{"Songs/Bus.rib", "Songs/Car.rib"});
    REQUIRE(found.notReadable.size() == 2);

    // Somebody goes on working in the other copy of the app while the question is open.
    rig.put(from, "Songs/Car.rib", "car with a new horn");
    rig.put(from, "Songs/Ship.rib", "ship");
    rig.put(from, "Songs/New closed.rib", "new and closed");
    rig.put(from, "Songs/New band/Tram.rib", "tram");
    rig.disk.repair();
    rig.disk.failEvery("read", "New closed", DiskResult::inUse);
    rig.disk.failEvery("list", "New band", DiskResult::notAllowed);
    const BroughtOver end = rig.app(newer).bring(found);
    const Names agreed{"Songs/Bus.rib", "Songs/Closed.rib", "Songs/Old band/Lorry.rib"}; // The app told the last two.
    Names here = rig.namesIn(newer);
    std::erase(here, "Songs/Here.rib");
    CHECK(here == agreed);
    CHECK(end.files == 3);
    CHECK(!end.isComplete);
    CHECK(end.othersAreThere);
    CHECK(missingIn(end) == Names{"New band", "New closed.rib"});

    SongsElsewhere next = rig.look(from, newer);
    CHECK(next.next == Next::ask);
    CHECK(next.files == Names{"Songs/Car.rib", "Songs/Ship.rib"});
    CHECK(next.notReadable.size() == 2);
    rig.disk.repair(); // They can be read before anybody has answered.
    next = rig.look(from, newer);
    CHECK(next.next == Next::ask);
    CHECK(sorted(next.files) ==
          Names{"Songs/Car.rib", "Songs/New band/Tram.rib", "Songs/New closed.rib", "Songs/Ship.rib"});
    CHECK(rig.app(newer).bring(next).isComplete);
    CHECK(rig.look(from, newer).isSettled);
    CHECK(rig.namesIn(newer).size() == rig.namesIn(from).size() + (isNewCopy ? 0 : 1));
}

TEST_CASE("bringing over: a song that the question showed is in use when somebody says Yes, and comes later")
{
    Rig rig;
    rig.put(newer, "Songs/Here.rib", "here");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Band/Tram.rib", "tram");
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.next == Next::ask);
    SUBCASE("the song itself") { rig.disk.failEvery("read", "Tram", DiskResult::inUse); }
    SUBCASE("its folder") { rig.disk.failEvery("list", "Band", DiskResult::notAllowed); }
    CHECK(rig.app(newer).bring(found).missing.size() == 1);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Here.rib"});
    rig.disk.repair();
    const SongsElsewhere next = rig.look(older, newer);
    CHECK(next.next == Next::bring);
    CHECK(next.files == Names{"Songs/Band/Tram.rib"});
    CHECK(rig.app(newer).bring(next).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib", "Songs/Here.rib"});
}

TEST_CASE("bringing over: another folder is in the place when somebody says Yes")
{
    Rig rig;
    rig.put(newer, "Songs/Here.rib", "here");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Closed/Car.rib", "car");
    rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
    std::string itsMark;
    SUBCASE("neither has a mark") {}
    SUBCASE("only the first one has a mark")
    {
        REQUIRE(!giveMark(rig.disk, older.folder).empty());
    }
    SUBCASE("only the other one has a mark, and one song is in both")
    {
        itsMark = "of the other stick";
    }
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.next == Next::ask);
    rig.disk.repair();
    removeHome(rig, older);
    rig.put(older, "Songs/Closed/Ship.rib", "a ship of somebody else");
    if (!itsMark.empty()) {
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.disk.put(noteIn(older.folder), "{\"mark\":\"" + itsMark + "\"}\n");
    }
    static_cast<void>(rig.app(newer).bring(found));
    CHECK(rig.namesIn(newer) == Names{"Songs/Here.rib"});
    const SongsElsewhere now = rig.look(older, newer);
    CHECK(now.next == Next::ask);
    CHECK(now.files.size() == (itsMark.empty() ? 1 : 2));
}

TEST_CASE("bringing over: what nobody could read at a later start does not come without a question")
{
    Rig rig;
    HomeOfSongs from = older;
    SUBCASE("from Documents") { from = documents; }
    SUBCASE("from a folder without a mark") {}
    SUBCASE("from a folder with a mark") { REQUIRE(!giveMark(rig.disk, older.folder).empty()); }
    rig.put(from, "Songs/Bus.rib", "bus");
    rig.put(from, "Songs/Band/Tram.rib", "tram");
    rig.disk.failEvery("make file", ".bringing", DiskResult::inUse);
    REQUIRE(sorted(missingIn(rig.bring(from, newer))) == Names{"Bus.rib", "Tram.rib"});
    rig.disk.repair();

    rig.put(from, "Songs/Ship.rib", "ship");
    rig.put(from, "Songs/New band/Car.rib", "car");
    rig.put(from, "Songs/Band/Bike.rib", "bike"); // The app has seen this folder without it.
    rig.disk.failEvery("read", "Ship", DiskResult::inUse);
    for (const char* folder : {"New band", "Band"})
        rig.disk.failEvery("list", folder, DiskResult::notAllowed);
    const BroughtOver end = rig.bring(from, newer);
    CHECK(!end.isComplete);
    CHECK(sorted(missingIn(end)) == Names{"Band", "New band", "Ship.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});

    rig.disk.repair();
    const SongsElsewhere found = rig.look(from, newer);
    CHECK(found.next == Next::bring);
    CHECK(found.files == Names{"Songs/Band/Tram.rib"}); // It is still on the list.
    CHECK(rig.bring(from, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib"});
    CHECK(rig.look(from, newer).next == Next::ask);
    CHECK(sorted(rig.look(from, newer).files) ==
          Names{"Songs/Band/Bike.rib", "Songs/New band/Car.rib", "Songs/Ship.rib"});
}

TEST_CASE("bringing over: a song whose content on the list is damaged waits for a question")
{
    Rig rig;
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.put(older, "Songs/Band/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();

    const std::string content = checksumOf("tram").toText();
    std::string note = rig.disk.at(noteIn(newer.folder)).value_or("");
    REQUIRE(note.find(content) != std::string::npos);
    note.replace(note.find(content), 1, "#");
    rig.disk.put(noteIn(newer.folder), note);
    bool isClosed = false;
    SUBCASE("at once") {}
    SUBCASE("after a start at which its folder is closed") { isClosed = true; }
    if (isClosed) {
        rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
        const BroughtOver end = rig.bring(older, newer);
        CHECK(!end.isComplete);
        CHECK(missingIn(end) == Names{"Band"});
        rig.disk.repair();
    }
    CHECK(rig.bring(older, newer).othersAreThere);
    CHECK(rig.namesIn(newer).empty());
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::ask);
    CHECK(found.files == Names{"Songs/Band/Tram.rib"});
    CHECK(rig.app(newer).bring(found).isComplete);
    CHECK(rig.at(newer, "Songs/Band/Tram.rib") == "tram");
}

TEST_CASE("bringing over: a song outside Songs stays on the list while only the note there knows its folder")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Band/Tram.rib", "tram");
    rig.disk.put(noteIn(older.folder), savedInLine("Band"));
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();
    rig.disk.failEvery("read", "about", DiskResult::inUse);
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
        if (isIn(path, newer.folder)) // Only the note there is in use.
            rig.disk.repair();
        else
            rig.disk.failEvery("read", "about", DiskResult::inUse);
    };
    CHECK(!rig.bring(older, newer).isComplete);
    rig.disk.beforeCall = {};
    rig.disk.repair();
    rig.put(older, "Band/Ship.rib", "ship");
    CHECK(rig.look(older, newer).next == Next::bring);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Band/Tram.rib", "Songs/Bus.rib"});
    CHECK(rig.look(older, newer).files == Names{"Band/Ship.rib"});
    CHECK(rig.look(older, newer).next == Next::ask);
}

namespace {

/// Songs come from one of these.
struct OldFolder {
    const char* name;
    HomeOfSongs home;
    bool hasMark = false;

    void make(Rig& rig) const
    {
        if (hasMark)
            REQUIRE(!giveMark(rig.disk, home.folder).empty());
    }
    fs::path drive() const { return fs::path("/") / *std::next(home.folder.begin()); }
};
const std::vector<OldFolder> oldFolders{
    {"Documents", documents}, {"without a mark", older}, {"a release", older, true}};

} // namespace

TEST_CASE("bringing over: a song from the list changes, and the app stops or the drive is full at any moment")
{
    HomeOfSongs from = older;
    SUBCASE("in a release") {}
    SUBCASE("in Documents, which have no mark") { from = documents; }
    const auto check = [&](const auto& makeTrouble) {
        Rig rig;
        if (!from.isOnlyOurs)
            REQUIRE(!giveMark(rig.disk, from.folder).empty());
        rig.put(from, "Songs/Bus.rib", "bus");
        rig.disk.failEvery("make file", ".bringing", DiskResult::inUse);
        REQUIRE(missingIn(rig.bring(from, newer)) == Names{"Bus.rib"}); // No song is here yet.
        rig.disk.repair();
        rig.put(from, "Songs/Bus.rib", "bus with a new roof");
        const SongsElsewhere found = rig.look(from, newer);
        rig.disk.restart();
        makeTrouble(rig.disk);
        const bool isDone = Rig::untilStopped([&] { return rig.app(newer).bring(found); }).has_value();
        const int calls = rig.disk.calls();
        rig.disk.repair();
        rig.disk.restart();
        for (int start = 0; start < 3; ++start)
            startTheApp(rig, from, newer);
        CHECK(rig.namesIn(newer).empty());
        CHECK(rig.look(from, newer).next == Next::ask);
        CHECK(rig.look(from, newer).files == Names{"Songs/Bus.rib"});
        CHECK(rig.look(from, newer).notReadable.empty());
        return std::pair(isDone, calls);
    };
    int calls = 0;
    for (const Moment moment : moments) {
        bool isDone = false;
        for (int step = 1; !isDone; ++step) {
            CAPTURE(step);
            CAPTURE(static_cast<int>(moment));
            std::tie(isDone, calls) = check([&](test::FakeDisk& disk) { disk.stopAt(step, moment); });
        }
    }
    for (int step = 1; step <= calls; ++step) {
        CAPTURE(step);
        check([&](test::FakeDisk& disk) { disk.failFrom(step, DiskResult::full); });
    }
    CHECK(calls > 10);
}

TEST_CASE("bringing over: the only song from the list is deleted in Documents, and older folders have their turn")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("make file", ".bringing", DiskResult::inUse);
    REQUIRE(!rig.bring(documents, newer).isComplete);
    rig.disk.repair();
    rig.disk.takeAway(documents.at("Songs/Bus.rib"));
    startTheApp(rig, documents, newer);
    CHECK(rig.look(documents, newer).isSettled);
    CHECK(rig.namesIn(newer).empty());
}

TEST_CASE("bringing over: No while something is closed, Yes when it is open, and then it is closed again")
{
    for (const OldFolder& folder : oldFolders)
        for (const bool isFolder : {false, true})
            for (const bool saysNo : {false, true}) {
                if (!folder.hasMark && !folder.home.isOnlyOurs)
                    continue; // Without its only song, nobody can tell whether it is still the same folder.
                CAPTURE(folder.name);
                CAPTURE(isFolder);
                CAPTURE(saysNo);
                Rig rig;
                folder.make(rig);
                const HomeOfSongs& from = folder.home;
                const std::string song = isFolder ? "Songs/Band/Bus.rib" : "Songs/Bus.rib";
                const fs::path closed = from.at(isFolder ? "Songs/Band" : song);
                const auto close = [&] {
                    rig.disk.failEvery(isFolder ? "list" : "read", isFolder ? "Band" : "Bus", DiskResult::notAllowed);
                };
                rig.put(newer, "Songs/Here.rib", "here");
                rig.put(from, song, "bus");
                close();
                CHECK(rig.leaveThere(from, newer).files == std::vector{closed});
                CHECK(rig.look(from, newer).isSettled); // Older folders have their turn.
                rig.disk.repair();
                REQUIRE(rig.look(from, newer).files == Names{song});
                rig.disk.failEvery("make file", ".bringing", DiskResult::inUse);
                REQUIRE(!rig.app(newer).bring(rig.look(from, newer)).isComplete);
                rig.disk.repair();

                close();
                startTheApp(rig, from, newer);
                const SongsElsewhere found = rig.look(from, newer);
                REQUIRE(found.notReadable.size() == 1); // The song waits, so the app says why.
                CHECK(found.notReadable[0].file == closed);
                CHECK(!found.isSettled);
                if (saysNo) {
                    CHECK(rig.app(newer).leaveThere(found).files == std::vector{closed});
                    CHECK(rig.look(from, newer).isSettled);
                    CHECK(rig.look(from, newer).notReadable.empty());
                }
                rig.disk.repair();
                CHECK(rig.look(from, newer).next == (saysNo ? Next::ask : Next::bring));
                CHECK(rig.look(from, newer).files == Names{song});
                startTheApp(rig, from, newer);
                CHECK(rig.namesIn(newer).size() == (saysNo ? 1 : 2));
            }
}

TEST_CASE("bringing over: No is only about the songs that the question showed, and not about later ones")
{
    for (const OldFolder& folder : oldFolders)
        for (const bool isOut : {false, true}) {
            CAPTURE(folder.name);
            CAPTURE(isOut); // The drive of the old folder, when somebody says No.
            Rig rig;
            folder.make(rig);
            const HomeOfSongs& from = folder.home;
            rig.put(newer, "Songs/Here.rib", "here");
            rig.put(from, "Songs/Bus.rib", "bus");
            rig.put(from, "Songs/Car.rib", "car");
            const SongsElsewhere shown = rig.look(from, newer);
            REQUIRE(shown.next == Next::ask);
            REQUIRE(shown.files.size() == 2);

            // Somebody goes on working in the other copy of the app while the question is open.
            rig.put(from, "Songs/Car.rib", "car with a new horn");
            rig.put(from, "Songs/Ship.rib", "ship");
            rig.put(from, "Songs/Band/Tram.rib", "tram");
            rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
            if (isOut)
                rig.disk.removedDrives = {folder.drive()};
            const LeftThere left = rig.app(newer).leaveThere(shown);
            CHECK(!left.notNoted);
            CHECK(left.files == std::vector{isOut ? from.folder : from.at("Songs/Bus.rib")});
            rig.disk.removedDrives.clear();
            SongsElsewhere next = rig.look(from, newer);
            CHECK(next.next == Next::ask);
            CHECK(sorted(next.files) == Names{"Songs/Car.rib", "Songs/Ship.rib"});
            CHECK(next.notReadable.size() == 1); // Nobody was told that yet.
            rig.put(from, "Songs/Car.rib", "car"); // Somebody goes back to the old state, and that one was shown.
            next = rig.look(from, newer);
            CHECK(next.files == Names{"Songs/Ship.rib"});
            CHECK(rig.app(newer).leaveThere(next).files.size() == 2);
            CHECK(rig.look(from, newer).isSettled);
        }
}

TEST_CASE("bringing over: a song with a Yes waits in a closed folder while somebody says No to another one")
{
    enum class Folder { isInTheQuestion, isNot, isAway };
    for (const OldFolder& folder : oldFolders)
        for (const Folder closed : {Folder::isInTheQuestion, Folder::isNot, Folder::isAway}) {
            CAPTURE(folder.name);
            CAPTURE(static_cast<int>(closed));
            Rig rig;
            folder.make(rig);
            const HomeOfSongs& from = folder.home;
            rig.put(newer, "Songs/Here.rib", "here");
            rig.put(from, "Songs/Bus.rib", "bus");
            rig.put(from, "Songs/Band/Tram.rib", "tram");
            SongsElsewhere shown = rig.look(from, newer);
            REQUIRE(shown.files.size() == 2);
            rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
            REQUIRE(!rig.app(newer).bring(shown).isComplete);
            REQUIRE(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Here.rib"});
            rig.put(from, "Songs/Ship.rib", "ship");
            startTheApp(rig, from, newer);
            shown = rig.look(from, newer);
            REQUIRE(shown.next == Next::ask);
            REQUIRE(shown.files == Names{"Songs/Ship.rib"});
            REQUIRE(shown.notReadable.size() == 1);
            if (closed == Folder::isNot) {
                shown.notReadable.clear();
                CHECK(rig.app(newer).leaveThere(shown).files == std::vector{from.at("Songs/Ship.rib")});
                shown = rig.look(from, newer);
                CHECK(shown.files.empty());
                CHECK(shown.notReadable.size() == 1); // So the app tells it now.
            }
            if (closed == Folder::isAway)
                rig.disk.removedDrives = {folder.drive()};
            CHECK(!rig.app(newer).leaveThere(shown).notNoted);
            rig.disk.removedDrives.clear();
            CHECK(rig.look(from, newer).isSettled);
            rig.disk.repair();
            CHECK(rig.look(from, newer).next == Next::ask);
            CHECK(rig.look(from, newer).files == Names{"Songs/Band/Tram.rib"});
        }
}

TEST_CASE("bringing over: another stick is in the place when somebody says No")
{
    Rig rig;
    rig.put(newer, "Songs/Here.rib", "here");
    rig.put(older, "Songs/Bus.rib", "bus");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    const SongsElsewhere shown = rig.look(older, newer);
    REQUIRE(shown.files == Names{"Songs/Bus.rib"});
    const auto first = rig.disk.files;
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.disk.put(noteIn(older.folder), "{\"mark\":\"of the other stick\"}\n");
    rig.put(older, "Songs/Tram.rib", "tram");
    CHECK(!rig.app(newer).leaveThere(shown).notNoted);
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.look(older, newer).files == Names{"Songs/Tram.rib"});

    // The first one is back.
    const std::string note = rig.disk.at(noteIn(newer.folder)).value_or("");
    rig.disk.files = first;
    rig.disk.put(noteIn(newer.folder), note);
    CHECK(rig.look(older, newer).isSettled);
}

TEST_CASE("bringing over: a second copy of the app begins with another folder while the question is open")
{
    Rig rig;
    rig.put(newer, "Songs/Here.rib", "here");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(newest, "Songs/Tram.rib", "tram");
    const SongsElsewhere shown = rig.look(older, newer);
    REQUIRE(shown.next == Next::ask);
    rig.disk.failEvery("make file", ".bringing", DiskResult::inUse);
    REQUIRE(!rig.bring(newest, newer).isComplete);
    rig.disk.repair();
    CHECK(rig.app(newer).leaveThere(shown).files.empty());
    CHECK(rig.look(older, newer).next == Next::bring); // It goes on with the Yes to the other folder.
    CHECK(rig.app(newer).bring(rig.look(older, newer)).isComplete);
    CHECK(rig.at(newer, "Songs/Tram.rib") == "tram");
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"}); // And then it asks once more.
}

TEST_CASE("bringing over: a new song in a folder without a mark is told while one from the list finds no place")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.put(older, "Songs/Ship.rib", "ship");
    CHECK(missingIn(rig.bring(older, newer)) == Names{"Tram.rib", "Ship.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    CHECK(rig.look(older, newer).files == Names{"Songs/Ship.rib"});
    CHECK(rig.look(older, newer).next == Next::ask);
}

TEST_CASE("bringing over: the note of the old folder can be read again a moment later, and the folder is the same one")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    bool isLater = false;
    int laterReads = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        const bool isNote = kind == "read" && path == noteIn(older.folder);
        isLater = isLater || (kind == "list" && isIn(path, older.folder));
        laterReads += isNote && isLater;
        if (isNote && !isLater)
            rig.disk.failEvery("read", "about", DiskResult::inUse);
        else
            rig.disk.repair();
    };
    const SongsElsewhere found = rig.look(older, newer);
    rig.disk.beforeCall = {};
    CAPTURE(laterReads);
    CHECK(found.files == Names{"Songs/Bus.rib"});
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].why != DiskResult::unreachable);
}

TEST_CASE("bringing over: a No about a folder counts while its drive is out, also with a fingerprint in its path")
{
    Rig rig;
    // The name of the user is in the middle, so this part of the path is a fingerprint in the note.
    const HomeOfSongs onStick{fs::path("/") / "stick" / "Music of old" / "App"};
    const std::set<fs::path> drive{fs::path("/") / "stick"};
    rig.put(onStick, "Songs/Bus.rib", "bus");
    rig.put(onStick, "Songs/Tram.rib", "tram");
    fs::path missing = onStick.folder;
    SUBCASE("nothing has come from there") {}
    SUBCASE("a list is noted")
    {
        rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        REQUIRE(!rig.bring(onStick, newer).isComplete);
        rig.disk.repair();
        missing = onStick.at("Songs/Tram.rib");
    }
    rig.disk.removedDrives = drive;
    const SongsElsewhere found = rig.look(onStick, newer);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == missing); // And not a path that nobody can read.
    CHECK(rig.leaveThere(onStick, newer).files == std::vector<fs::path>{missing});
    const std::string note = rig.disk.at(noteIn(newer.folder)).value_or("");
    CHECK(note.find("{User}") == std::string::npos);
    CHECK(note.find("Music of old") == std::string::npos);
    CHECK(rig.look(onStick, newer).isSettled);
    CHECK(rig.look(onStick, newer).notReadable.empty());
}

TEST_CASE("bringing over: a song that was deleted in the last release does not come from an older one")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(documents, "Songs/Tram.rib", "tram");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.put(older, "Songs/Ship.rib", "ship");
    const std::vector<HomeOfSongs> used{older, documents};
    SUBCASE("the last one is away at first")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
        startTheApp(rig, used, newer);
        CHECK(rig.namesIn(newer).empty());
        rig.disk.removedDrives.clear();
        startTheApp(rig, used, newer);
        CHECK(rig.namesIn(newer) == Names{"Songs/Ship.rib", "Songs/Tram.rib"});
        CHECK(rig.look(documents, newer).isSettled);
    }
    SUBCASE("the note of the new one cannot be written at first")
    {
        rig.disk.failEvery("make file", "about", DiskResult::full);
        startTheApp(rig, used, newer);
        CHECK(rig.namesIn(newer).empty());
        rig.disk.repair();
        startTheApp(rig, used, newer);
        CHECK(rig.namesIn(newer) == Names{"Songs/Ship.rib", "Songs/Tram.rib"});
        CHECK(rig.look(documents, newer).isSettled);
    }
    SUBCASE("the app asks about the last one, nobody answers, and then it is deleted")
    {
        rig.put(newer, "Songs/Car.rib", "car");
        startTheApp(rig, used, newer);
        CHECK(rig.namesIn(newer) == Names{"Songs/Car.rib"});
        removeHome(rig, older);
        startTheApp(rig, used, newer);
        const SongsElsewhere found = rig.look(documents, newer);
        CHECK(found.from.folder == older.folder);
        CHECK(found.next == Next::nothing);
        REQUIRE(found.notReadable.size() == 2); // Neither of them is left out without a word.
        CHECK(found.notReadable[0].file == older.at("Songs/Ship.rib"));
        CHECK(found.notReadable[1].file == older.at("Songs/Tram.rib"));
        CHECK(rig.leaveThere(older, newer).files.size() == 2);
        // The older one still has the same tram.
        CHECK(rig.look(documents, newer).next == Next::ask);
        CHECK(rig.look(documents, newer).files == Names{"Songs/Tram.rib"});
    }
}

TEST_CASE("bringing over: a song that could not come from the last release is still offered from an older one")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(documents, "Songs/Tram.rib", "tram");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();
    removeHome(rig, older);
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
    CHECK(rig.look(documents, newer).files == Names{"Songs/Tram.rib"});
    CHECK(rig.look(documents, newer).next == Next::ask);
}

TEST_CASE("bringing over: the next release takes over the answer No")
{
    for (const bool hasMark : {false, true}) {
        CAPTURE(hasMark);
        Rig rig;
        rig.put(documents, "Songs/Bus.rib", "bus");
        rig.put(documents, "Songs/Tram.rib", "tram");
        if (hasMark)
            REQUIRE(!giveMark(rig.disk, documents.folder).empty());
        rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        REQUIRE(!rig.bring(documents, older).isComplete);
        rig.disk.repair();
        rig.disk.removedDrives = {fs::path("/") / "documents"};
        REQUIRE(!rig.leaveThere(documents, older).notNoted);
        rig.disk.removedDrives.clear();

        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.bring(newer, newest).isComplete);
        rig.put(documents, "Songs/Ship.rib", "ship");
        for (const HomeOfSongs& home : {newer, newest}) {
            CAPTURE(home.folder);
            CHECK(rig.namesIn(home) == Names{"Songs/Bus.rib"});
            CHECK(rig.look(documents, home).files == Names{"Songs/Ship.rib"});
            const std::string note = rig.at(home, "about-this-folder.txt");
            startTheApp(rig, older, home);
            CHECK(rig.at(home, "about-this-folder.txt") == note); // It takes this over only once.
        }
    }
}

TEST_CASE("bringing over: a No about the songs of a folder does not count for whoever goes on working there")
{
    for (const bool haveMarks : {false, true}) {
        for (const bool isAwayThen : {false, true}) {
            CAPTURE(haveMarks);
            CAPTURE(isAwayThen);
            Rig rig;
            rig.put(older, "Songs/Bus.rib", "bus");
            rig.put(newer, "Songs/Tram.rib", "tram");
            rig.put(newest, "Songs/Ship.rib", "ship");
            if (haveMarks)
                for (const HomeOfSongs& home : {older, newer, newest})
                    REQUIRE(!giveMark(rig.disk, home.folder).empty());
            if (isAwayThen) {
                rig.app(newer).remember(older);
                rig.disk.removedDrives = {fs::path("/") / "old"};
            }
            rig.leaveThere(older, newer);
            rig.disk.removedDrives.clear();
            CHECK(rig.bring(newer, older).isComplete); // Somebody has gone back.
            rig.disk.failEvery("read", "Bus", DiskResult::inUse); // So it cannot be on the first list.
            rig.app(newest).remember(older);
            rig.disk.repair();
            const SongsElsewhere found = rig.look(older, newest);
            CHECK(found.next == Next::ask);
            CHECK(found.files == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        }
    }
}

TEST_CASE("bringing over: after a No in an earlier release, nothing comes into a new copy without a question")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    SUBCASE("the folder was there")
    {
        CHECK(!rig.leaveThere(documents, older).notNoted);
        rig.put(documents, "Songs/Tram.rib", "tram");
    }
    SUBCASE("it was away")
    {
        rig.disk.removedDrives = {fs::path("/") / "documents"};
        CHECK(rig.leaveThere(documents, older).files == std::vector<fs::path>{documents.folder});
        startTheApp(rig, older, newer);
        CHECK(rig.look(documents, newer).notReadable.empty()); // Nobody is told again that it is away.
        rig.disk.removedDrives.clear();
    }
    startTheApp(rig, older, newer);
    CHECK(rig.look(documents, newer).next == Next::ask);
    startTheApp(rig, newer, newest);
    CHECK(rig.look(documents, newest).next == Next::ask);
    CHECK(rig.namesIn(newest).empty());
}

TEST_CASE("bringing over: a No in the last release also counts for the songs that were saved there")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    CHECK(!rig.leaveThere(documents, older).notNoted);
    rig.put(older, "Songs/Tram.rib", "tram");
    CHECK(rig.look(older, newer).next == Next::ask);
    rig.disk.failEvery("read", "about", DiskResult::inUse);
    CHECK(rig.look(older, newer).files.empty());
    rig.disk.repair();
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
        rig.disk.repair();
        if (path == noteIn(older.folder)) // So nobody knows whether somebody has said No there.
            rig.disk.failEvery("read", "about", DiskResult::inUse);
    };
    CHECK(rig.look(older, newer).next == Next::ask);
    rig.disk.beforeCall = {};
}

TEST_CASE("bringing over: a No about a folder that nobody could look into, and a song that was deleted in there")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    std::vector<fs::path> unread{older.folder};
    const auto sayNo = [&] { CHECK(!rig.leaveThere(older, newer).notNoted); };
    SUBCASE("its drive is out")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
        sayNo();
        rig.disk.removedDrives.clear();
    }
    SUBCASE("its note cannot be read")
    {
        rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
            rig.disk.repair();
            if (path == noteIn(older.folder))
                rig.disk.failEvery("read", "about", DiskResult::notAllowed);
        };
        sayNo();
        rig.disk.beforeCall = {};
        rig.disk.repair();
    }
    SUBCASE("everything can be read")
    {
        sayNo();
        CHECK(rig.look(documents, newer).files.empty());
        unread.clear();
    }
    rig.put(documents, "Songs/Tram.rib", "tram");
    for (const HomeOfSongs& home : {newer, newest}) {
        CAPTURE(home.folder);
        const SongsElsewhere found = rig.look(documents, home);
        CHECK(found.next == Next::ask);
        CHECK(found.files.size() == (unread.empty() ? 1U : 2U));
        CHECK(found.givenUpUnread == unread); // So the question can say that deleted songs may be among them.
        rig.app(newest).remember(newer);
    }
}

TEST_CASE("bringing over: a No about a folder without a mark does not count for one with a mark in its place")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Bus.rib")});
    CHECK(rig.look(older, newer).isSettled);
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    CHECK(!rig.look(older, newer).isSettled);
    CHECK(rig.look(older, newer).notReadable.size() == 1);
}

TEST_CASE("bringing over: No also counts for a song from the list that is not in that folder any more")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.app(newer).remember(older);
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    CHECK(!rig.leaveThere(older, newer).notNoted);
    CHECK(rig.look(documents, newer).files.empty());
}

TEST_CASE("bringing over: a No that the app could not note is told")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    SUBCASE("somebody closes the app")
    {
        const SongsElsewhere found = rig.look(older, newer);
        CHECK(BringOver(rig.disk, newer, thisUser, [] { return false; }).leaveThere(found).notNoted);
    }
    SUBCASE("nobody can tell whether it is the same folder")
    {
        rig.disk.failComparisons();
        CHECK(rig.leaveThere(older, newer).notNoted);
        rig.disk.repair();
    }
    CHECK(rig.look(older, newer).files.size() == 1);
}

TEST_CASE("bringing over: the app stops after it has noted the list, and then the old folder gets a mark")
{
    int stops = 0;
    bool isStopped = true;
    for (int step = 1; isStopped; ++step) {
        CAPTURE(step);
        Rig rig;
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.disk.stopAt(step, Moment::after);
        isStopped = !rig.bringUntilStopped(older, newer);
        rig.disk.restart();
        const auto note = folderNoteFromText(rig.disk.at(noteIn(newer.folder)).value_or(""));
        if (!note.unfinished || rig.disk.folders.contains(newer.at("Songs")))
            continue;
        ++stops;
        CHECK(rig.look(older, newer).next == Next::bring);
        REQUIRE(!giveMark(rig.disk, older.folder).empty());
        CHECK(rig.look(older, newer).next == Next::ask);
        rig.app(newer).remember(older); // Nobody answers.
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.bring(older, newer).isComplete);
    }
    CHECK(stops > 0);
}

TEST_CASE("bringing over: somebody agrees, and the app is stopped before everything has come")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(newer, "Songs/Ship.rib", "ship");
    rig.app(newer).remember(older);
    REQUIRE(rig.look(older, newer).next == Next::ask);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename")
            rig.disk.stopAt(rig.disk.calls() + 1, Moment::before);
    };
    CHECK(!rig.bringUntilStopped(older, newer));
    rig.disk.beforeCall = {};
    rig.disk.restart();
    CHECK(rig.look(older, newer).next == Next::bring); // Nobody has to say it twice.
}

TEST_CASE("bringing over: a folder that has got a mark since it was noted is found again in another place")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.app(newer).remember(older);
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.app(newer).remember(older);
    for (const fs::path& file : rig.disk.filesIn(older.folder)) {
        rig.makeFolder(newest.at("Songs"));
        rig.disk.put(newest.at(nameIn(file, older.folder)), *rig.disk.at(file));
        rig.disk.takeAway(file);
    }
    CHECK(rig.look(newest, newer).from.folder == newest.folder);
    CHECK(rig.look(newest, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: the answer No comes in the middle, and the drive is full")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    DiskResult why = DiskResult::full;
    SUBCASE("the note cannot be written")
    {
        rig.disk.failEvery("append", "about", why);
    }
    SUBCASE("the note cannot be read")
    {
        why = DiskResult::inUse;
        rig.disk.failEvery("read", "about", why);
    }
    CHECK(rig.leaveThere(older, newer).notNoted == why);
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring); // The app has said that this can happen.
    CHECK(!rig.leaveThere(older, newer).notNoted);
    CHECK(rig.look(older, newer).isSettled);
}

TEST_CASE("bringing over: the answer No in a copy that has no song yet, and the app cannot note it")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    SUBCASE("the drive is full")
    {
        rig.disk.failEvery("append", "about", DiskResult::full);
    }
    SUBCASE("nobody can make the home folder")
    {
        rig.disk.folders.erase(newer.folder);
        rig.disk.failEvery("make folder", "App", DiskResult::notAllowed);
    }
    CHECK(rig.leaveThere(older, newer).notNoted);
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring); // So the app has to try again before it closes.
    CHECK(!rig.leaveThere(older, newer).notNoted);
    startTheApp(rig, older, newer);
    CHECK(rig.look(older, newer).isSettled);
    CHECK(rig.namesIn(newer).empty());
}

TEST_CASE("bringing over: a song that could never be read and is gone is told once")
{
    Rig rig;
    REQUIRE(!giveMark(rig.disk, older.folder).empty()); // So the app is sure that it is still the same folder.
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
    Next next = Next::remember;
    SUBCASE("it is the only one") {}
    SUBCASE("another one has come")
    {
        rig.put(older, "Songs/Tram.rib", "tram");
        next = Next::bring;
    }
    startTheApp(rig, older, newer);
    rig.disk.repair();
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == next);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.at("Songs/Bus.rib"));
    CHECK(found.notReadable[0].why == DiskResult::missing);
    CHECK(!found.isSettled);
    startTheApp(rig, older, newer);
    CHECK(rig.look(older, newer).notReadable.empty());
    CHECK(rig.look(older, newer).isSettled);
}

TEST_CASE("bringing over: the app says when it cannot tell this account from others just now")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    rig.disk.failEvery("read", "account", DiskResult::inUse);
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::nothing);
    CHECK(!found.isSettled);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == thisUser.places / "account");
    CHECK(found.notReadable[0].why == DiskResult::inUse);
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring);
}

TEST_CASE("bringing over: a folder that could not be noted at once is noted with the next list")
{
    Rig rig;
    rig.put(documents, "Band/Tour.rib", "tour");
    rig.put(documents, "Songs/Zoo.rib", "zoo");
    int reads = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && textOf(path.filename()).starts_with("Tour"))
            rig.disk.failEvery("append", "about", DiskResult::inUse);
        if (kind == "read" && path == documents.at("Songs/Zoo.rib") && ++reads == 2) {
            // The song gets another name just before it is copied. So the next line that the app writes is a new list.
            rig.disk.takeAway(path);
            rig.put(documents, "Songs/Ark.rib", "zoo");
            rig.disk.repair();
        }
        if (kind == "append" && reads == 2)
            rig.disk.stopAt(rig.disk.calls() + 1, Moment::after);
    };
    CHECK(!rig.bringUntilStopped(documents, newer));
    rig.disk.beforeCall = {};
    rig.disk.restart();
    CHECK(rig.at(newer, "Band/Tour.rib") == "tour");
    CHECK(folderNoteFromText(rig.at(newer, "about-this-folder.txt")).otherFolders.contains("Band"));
}

TEST_CASE("bringing over: a file here with the same name cannot be read any more when the song comes")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    bool isListNoted = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        isListNoted = isListNoted || (kind == "append" && path == noteIn(newer.folder));
        if (isListNoted && kind == "read" && path == newer.at("Songs/Bus.rib"))
            rig.disk.failEvery("read", "Bus.rib", DiskResult::notAllowed);
    };
    SUBCASE("its size tells that it is another one")
    {
        rig.put(newer, "Songs/Bus.rib", "another bus");
        const BroughtOver end = rig.bring(older, newer);
        CHECK(end.isComplete);
        CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
    }
    SUBCASE("it can be the same one, and the app names it")
    {
        rig.put(newer, "Songs/Bus.rib", "BUS");
        const BroughtOver end = rig.bring(older, newer);
        CHECK(!end.isComplete);
        REQUIRE(end.missing.size() == 1);
        CHECK(end.missing[0].file == older.at("Songs/Bus.rib"));
        CHECK(end.missing[0].because == newer.at("Songs/Bus.rib"));
    }
    SUBCASE("it is not the reason why another song cannot come")
    {
        rig.put(newer, "Songs/Bus.rib", "BUS");
        rig.put(older, "Songs/Tram.rib", "tram");
        rig.disk.failEvery("make file", "Tram", DiskResult::notAllowed);
        const BroughtOver end = rig.bring(older, newer);
        CHECK(missingIn(end) == Names{"Bus.rib", "Tram.rib"});
        CHECK(end.missing.back().because.empty());
    }
}

TEST_CASE("bringing over: a song that could never be read is not forgotten when its folder goes")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Only online.rib", "online");
    rig.put(older, "Songs/Closed/Car.rib", "car");
    rig.disk.failEvery("read", "Only online", DiskResult::failed);
    rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
    REQUIRE(rig.bring(older, newer).files == 1);
    rig.disk.repair();
    SUBCASE("its drive is out")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
    }
    SUBCASE("another folder is there")
    {
        for (const fs::path& file : rig.disk.filesIn(older.folder))
            rig.disk.takeAway(file);
        rig.put(older, "Songs/Ship.rib", "a ship of somebody else");
    }
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    CHECK(missingIn(end) == Names{"Closed", "Only online.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    CHECK(rig.leaveThere(older, newer).files ==
          std::vector<fs::path>{older.at("Songs/Closed"), older.at("Songs/Only online.rib")});
}

TEST_CASE("bringing over: the only song cannot be read, and then its folder goes")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
    REQUIRE(rig.look(older, newer).notReadable.size() == 1);
    startTheApp(rig, older, newer);
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.look(older, newer).notReadable.size() == 1);
    rig.disk.repair();
    SUBCASE("its drive is out")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
    }
    SUBCASE("somebody has deleted it")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        rig.disk.folders.erase(older.at("Songs"));
        rig.disk.folders.erase(older.folder);
    }
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::nothing);
    CHECK(found.files.empty());
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.at("Songs/Bus.rib"));
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Bus.rib")});
    CHECK(rig.look(older, newer).notReadable.empty());
}

TEST_CASE("bringing over: the only song cannot be read and is deleted, in a folder without a mark")
{
    for (const bool isAgreed : {false, true})
        for (const bool hasNewSong : {false, true}) { // Perhaps it is the folder of somebody else now.
            CAPTURE(isAgreed);
            CAPTURE(hasNewSong);
            Rig rig;
            rig.put(older, "Songs/Bus.rib", "bus");
            rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
            if (isAgreed)
                CHECK(!rig.bring(older, newer).isComplete);
            else
                rig.app(newer).remember(older);
            rig.disk.repair();
            rig.disk.takeAway(older.at("Songs/Bus.rib"));
            if (hasNewSong)
                rig.put(older, "Songs/Ship.rib", "ship");
            const SongsElsewhere found = rig.look(older, newer);
            CHECK(found.next == (hasNewSong ? Next::ask : Next::remember));
            REQUIRE(found.notReadable.size() == 1); // It is told once.
            CHECK(found.notReadable[0].file == older.at("Songs/Bus.rib"));
            CHECK(found.notReadable[0].why == DiskResult::missing);
            rig.app(newer).remember(older);
            CHECK(rig.look(older, newer).notReadable.empty());
            CHECK(rig.look(older, newer).next == (hasNewSong ? Next::ask : Next::nothing));
        }
}

TEST_CASE("bringing over: on another account, a folder with the same path is another one")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(documents, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(documents, newer)) == Names{"Tram.rib"});
    rig.disk.repair();

    // The new folder is on a stick, and the user of the other computer has some of the songs in Documents, too.
    rig.user.places = thisUser.places.parent_path() / "of the other";
    rig.put(documents, "Songs/Diary.rib", "nobody else may hear this");
    const fs::path tram = pathOf(documentsInNote) / "Songs" / "Tram.rib";
    SongsElsewhere found = rig.look(documents, newer);
    CHECK(found.files.empty());
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == tram);
    const BroughtOver end = rig.bring(documents, newer);
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    REQUIRE(end.missing.size() == 1);
    CHECK(end.missing[0].file == tram);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    SUBCASE("on the first one, the app goes on")
    {
        rig.user = thisUser;
        rig.disk.takeAway(documents.at("Songs/Diary.rib"));
        CHECK(rig.bring(documents, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
    SUBCASE("somebody says No there, and then the app asks about the folder of this account")
    {
        CHECK(rig.leaveThere(documents, newer).files == std::vector<fs::path>{tram});
        found = rig.look(documents, newer);
        CHECK(found.next == Next::ask);
        CHECK(found.files == Names{"Songs/Diary.rib", "Songs/Tram.rib"});
        // The No still counts on the first account.
        rig.user = thisUser;
        CHECK(rig.look(documents, newer).files == Names{"Songs/Diary.rib"});
    }
}

TEST_CASE("bringing over: No for a folder that is away does not count on another account")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.disk.removedDrives = {fs::path("/") / "documents"};
    REQUIRE(rig.leaveThere(documents, newer).files == std::vector<fs::path>{documents.folder});
    CHECK(rig.look(documents, newer).notReadable.empty());
    rig.user.places = thisUser.places.parent_path() / "of the other";
    CHECK(rig.look(documents, newer).notReadable.size() == 1);
}

TEST_CASE("bringing over: nothing begins before the app can tell this account from others")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("append", "account", DiskResult::full);
    const BroughtOver end = rig.bring(documents, newer);
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::full);
    CHECK(rig.leaveThere(documents, newer).files == std::vector<fs::path>{documents.at("Songs/Bus.rib")});
    CHECK(rig.disk.filesIn(newer.folder).empty());
    CHECK(rig.look(documents, newer).next == Next::bring);
    rig.disk.repair();
    CHECK(rig.bring(documents, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: a song that can be read again does not come before somebody was asked")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    SUBCASE("a new copy, but it has a list already") {}
    SUBCASE("not a new copy")
    {
        rig.put(newer, "Songs/Tram.rib", "tram");
    }
    rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    REQUIRE(rig.look(older, newer).next == Next::remember);
    rig.disk.repair(); // The other program lets go of it right after the look.
    rig.app(newer).remember(older);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "(nothing)");
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: a song that can be read again is not told as gone")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    startTheApp(rig, older, newer);
    REQUIRE(rig.look(older, newer).notReadable.size() == 1);
    rig.disk.repair();
    CHECK(rig.look(older, newer).notReadable.empty());
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: a deleted song stays away while another one from its release cannot be read")
{
    for (const bool isFolderClosed : {false, true}) {
        for (const bool canBeReadLater : {false, true}) {
            CAPTURE(isFolderClosed);
            CAPTURE(canBeReadLater);
            Rig rig;
            rig.put(documents, "Songs/Bus.rib", "bus");
            rig.put(documents, "Songs/Tram.rib", "a tram");
            REQUIRE(rig.bring(documents, older).isComplete);
            rig.disk.takeAway(older.at("Songs/Bus.rib"));
            rig.disk.takeAway(older.at("Songs/Tram.rib"));
            rig.put(older, "Songs/Closed/Old tram.rib", "a tram");
            if (isFolderClosed)
                rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
            else
                rig.disk.failEvery("read", "Old tram", DiskResult::notAllowed);
            const fs::path notReadable = older.at(isFolderClosed ? "Songs/Closed" : "Songs/Closed/Old tram.rib");

            startTheApp(rig, older, newer);
            startTheApp(rig, documents, newer);
            CHECK(rig.namesIn(newer).empty());
            SongsElsewhere found = rig.look(documents, newer);
            CHECK(found.from.folder == older.folder); // First things first.
            CHECK(found.next == Next::nothing);
            REQUIRE(found.notReadable.size() == 1);
            CHECK(found.notReadable[0].file == notReadable);

            if (canBeReadLater) {
                rig.disk.repair();
                CHECK(rig.look(documents, newer).next == Next::ask); // Before, nobody could tell which songs come.
                CHECK(rig.bring(documents, newer).isComplete);
                CHECK(rig.namesIn(newer) == Names{"Songs/Closed/Old tram.rib"});
                CHECK(rig.look(documents, newer).files.empty());
                continue;
            }
            rig.disk.removedDrives = {fs::path("/") / "old"};
            startTheApp(rig, documents, newer);
            CHECK(rig.look(documents, newer).from.folder == older.folder);
            CHECK(rig.leaveThere(documents, newer).files == std::vector<fs::path>{notReadable});
            // Nobody can say whether that release still had one that has this size, or any one if its folder is closed.
            // So the app does not keep quiet about them.
            found = rig.look(documents, newer);
            CHECK(found.next == Next::ask);
            const Names uncertain{"Songs/Bus.rib", "Songs/Tram.rib"};
            CHECK(found.files == Names(uncertain.begin() + (isFolderClosed ? 0 : 1), uncertain.end()));
        }
    }
}

TEST_CASE("bringing over: after No, nobody is told again that a folder is away")
{
    for (const bool hasMark : {false, true}) {
        for (const bool hasList : {false, true}) {
            CAPTURE(hasMark);
            CAPTURE(hasList);
            Rig rig;
            rig.put(older, "Songs/Bus.rib", "bus");
            if (hasMark)
                REQUIRE(!giveMark(rig.disk, older.folder).empty());
            if (hasList) {
                rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
                startTheApp(rig, older, newer);
                rig.disk.repair();
            }
            rig.disk.removedDrives = {fs::path("/") / "old"};
            const fs::path away = hasList ? older.at("Songs/Bus.rib") : older.folder;
            REQUIRE(rig.look(older, newer).notReadable.size() == 1);
            CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{away});
            CHECK(rig.look(older, newer).notReadable.empty());
            CHECK(rig.look(older, newer).next == Next::nothing);
            // Another one that is away is told. This one asks again when it is back with a song that can be read.
            rig.disk.removedDrives.insert(fs::path("/") / "newest");
            CHECK(rig.look(newest, newer).notReadable.size() == 1);
            rig.disk.removedDrives.clear();
            CHECK(rig.look(older, newer).next == Next::ask);
        }
    }
}

TEST_CASE("bringing over: what a release knew counts also when none of its songs has to come")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus");
    rig.put(documents, "Songs/Tram.rib", "tram");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    SUBCASE("the newest one has everything already")
    {
        rig.put(newer, "Songs/Tram.rib", "tram");
        startTheApp(rig, older, newer);
    }
    SUBCASE("there is nothing left in it")
    {
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        startTheApp(rig, older, newer);
        CHECK(rig.namesIn(newer).empty());
    }
    SUBCASE("there is nothing left in it, and the newest one has no folder yet")
    {
        rig.disk.takeAway(older.at("Songs/Tram.rib"));
        rig.disk.folders.erase(newer.folder);
        startTheApp(rig, older, newer);
    }
    SUBCASE("somebody does not want the rest")
    {
        rig.put(newer, "Songs/Car.rib", "car");
        REQUIRE(rig.look(older, newer).next == Next::ask);
        CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
    }
    SUBCASE("one of its songs cannot be read")
    {
        rig.disk.failEvery("read", "Tram", DiskResult::notAllowed);
        startTheApp(rig, older, newer);
        rig.disk.repair();
        REQUIRE(rig.bring(older, newer).isComplete);
    }
    for (const fs::path& file : rig.disk.filesIn(older.folder))
        rig.disk.takeAway(file);
    CHECK(rig.look(documents, newer).files.empty());
    CHECK(rig.look(documents, newer).next != Next::ask);
    startTheApp(rig, documents, newer);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "(nothing)");
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: a song that somebody copied here by hand and then deleted does not come back")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(newer, "Songs/Bus.rib", "bus");
    startTheApp(rig, older, newer);
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    CHECK(rig.look(older, newer).files.empty());
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: a noted folder that cannot be opened is told, and one that is gone is not")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Band/2024/Tour.rib", "tour");
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Band/2024")) == DiskResult::done);
    SUBCASE("nobody may look into the folder around it")
    {
        rig.disk.failEvery("look", "2024", DiskResult::notAllowed);
        rig.disk.failEvery("list", "2024", DiskResult::notAllowed);
        const SongsElsewhere found = rig.look(older, newer);
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == older.at("Band/2024"));
        const BroughtOver end = rig.bring(older, newer);
        CHECK(!end.isComplete);
        CHECK(missingIn(end) == Names{"2024"});
        rig.disk.repair();
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.at(newer, "Band/2024/Tour.rib") == "tour");
    }
    SUBCASE("somebody has deleted it, with the folder around it")
    {
        rig.disk.takeAway(older.at("Band/2024/Tour.rib"));
        rig.disk.folders.erase(older.at("Band/2024"));
        rig.disk.folders.erase(older.at("Band"));
        CHECK(rig.look(older, newer).notReadable.empty());
        CHECK(rig.bring(older, newer).isComplete);
    }
    SUBCASE("a file has the name now")
    {
        rig.disk.takeAway(older.at("Band/2024/Tour.rib"));
        rig.disk.folders.erase(older.at("Band/2024"));
        rig.disk.folders.erase(older.at("Band"));
        rig.disk.put(older.at("Band"), "a file");
        CHECK(rig.look(older, newer).notReadable.empty());
        CHECK(rig.bring(older, newer).isComplete);
    }
}

TEST_CASE("bringing over: the drive of the old folder is out before anything has begun")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.removedDrives = {fs::path("/") / "old"};
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.next == Next::nothing);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.folder);
}

TEST_CASE("bringing over: the old folder goes while the app looks through it")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Sounds/Horn.bit", "horn");
    rig.put(newer, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind != "list" || path != older.at("Sounds"))
            return;
        for (const fs::path& file : rig.disk.filesIn(older.folder))
            rig.disk.takeAway(file);
        for (const fs::path& folder : {older.at("Songs"), older.at("Sounds"), older.folder})
            rig.disk.folders.erase(folder);
    };
    const BroughtOver end = rig.bring(older, newer);
    rig.disk.beforeCall = {};
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    CHECK(missingIn(end) == Names{"App"});
}

TEST_CASE("bringing over: a line that could not be added comes along with the next one")
{
    Rig rig;
    rig.put(older, "Band/Tour.rib", "tour");
    Names all{"Band/Tour.rib"};
    SUBCASE("it is the only song") {}
    SUBCASE("another one comes after it")
    {
        rig.put(older, "Songs/Bus.rib", "bus");
        all.push_back("Songs/Bus.rib");
    }
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Band")) == DiskResult::done);
    rig.disk.beforeCall = [&, lines = 0](const std::string& kind, const fs::path& path) mutable {
        if (kind == "append" && path == noteIn(newer.folder) && ++lines == 3) // The list takes the first two.
            rig.disk.failEvery("append", "about", DiskResult::inUse);
        else
            rig.disk.repair();
    };
    CHECK(rig.bring(older, newer).isComplete);
    rig.disk.beforeCall = {};
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.look(newer, newest).files == all);
    CHECK(rig.bring(newer, newest).isComplete);
    CHECK(rig.at(newest, "Band/Tour.rib") == "tour");
}

TEST_CASE("bringing over: the note is in use at any one moment, and what somebody deletes later stays away")
{
    int inTheMiddle = 0;
    for (const bool toNewCopy : {true, false}) {
        bool wasInUse = true;
        for (int line = 1; wasInUse; ++line) {
            CAPTURE(toNewCopy);
            CAPTURE(line);
            ManySongs rig(toNewCopy);
            wasInUse = false;
            rig.disk.beforeCall = [&, lines = 0](const std::string& kind, const fs::path& path) mutable {
                rig.disk.repair();
                if (kind != "append" || path != noteIn(newer.folder) || ++lines != line)
                    return;
                wasInUse = true;
                rig.disk.failEvery("append", "about", DiskResult::inUse);
            };
            const BroughtOver end = rig.bring(older, newer);
            rig.disk.beforeCall = {};
            rig.checkMissingAreTold(end);
            CHECK((!end.isComplete || !end.stoppedBy));
            if (end.isComplete)
                inTheMiddle += wasInUse;
            else
                rig.startAgainAndCheck();
            rig.disk.repair();
            for (const auto& [path, contents] : rig.expected)
                rig.disk.takeAway(path);
            CHECK(rig.look(older, newer).files.empty());
            CHECK(rig.look(older, newer).next == Next::nothing);
        }
    }
    CHECK(inTheMiddle > 10);
}

TEST_CASE("bringing over: it is not complete before the note says so")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename") // The song has its name now, and nothing can be noted from here on.
            rig.disk.failEvery("append", "about", DiskResult::notAllowed);
    };
    const BroughtOver end = rig.bring(older, newer);
    rig.disk.beforeCall = {};
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
    CHECK(end.files == 1);
    CHECK(end.missing.empty());
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::notAllowed);
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: the note is in use when somebody says No, so the app asks once more")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(newer, "Songs/Tram.rib", "tram");
    REQUIRE(addToFolderNote(rig.disk, newer.folder, savedInLine("Band")) == DiskResult::done);
    rig.disk.failEvery("append", "about", DiskResult::inUse);
    const LeftThere left = rig.leaveThere(older, newer);
    CHECK(left.files == std::vector<fs::path>{older.at("Songs/Bus.rib")});
    CHECK(left.notNoted == DiskResult::inUse);
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(!rig.leaveThere(older, newer).notNoted);
    CHECK(rig.look(older, newer).next == Next::nothing);
}

TEST_CASE("bringing over: a song that cannot be read here could be the same one")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Long.rib", "a long song");
    rig.put(newer, "Songs/My bus.rib", "bus");
    rig.disk.failEvery("read", "My bus", DiskResult::notAllowed);
    const SongsElsewhere found = rig.look(older, newer);
    CHECK(found.files == Names{"Songs/Long.rib"}); // It has another size.
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.at("Songs/Bus.rib"));
    BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{"Bus.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Long.rib", "Songs/My bus.rib"});
    rig.disk.repair();
    SUBCASE("it is the same one")
    {
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Long.rib", "Songs/My bus.rib"});
    }
    SUBCASE("it is another one")
    {
        rig.put(newer, "Songs/My bus.rib", "BUS");
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Long.rib", "Songs/My bus.rib"});
    }
    SUBCASE("a whole folder here is closed")
    {
        rig.put(newer, "Songs/Closed/Car.rib", "car");
        rig.put(older, "Songs/Car.rib", "car");
        rig.disk.failEvery("list", "Closed", DiskResult::notAllowed);
        end = rig.bring(older, newer);
        CHECK(missingIn(end) == Names{"Car.rib"});
        rig.disk.repair();
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.at(newer, "Songs/Car.rib") == "(nothing)");
    }
}

TEST_CASE("bringing over: after a Yes, a folder here cannot be read for a moment, and nobody is asked twice")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(newer, "Songs/Band/Car.rib", "car");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.next == Next::ask);
    rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
    const BroughtOver end = rig.app(newer).bring(found);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{"Bus.rib"});
    rig.disk.repair();
    CHECK(rig.look(older, newer).next == Next::bring);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: the answer No is kept although there is no folder here yet")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.folders.erase(newer.folder);
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Bus.rib")});
    CHECK(rig.look(older, newer).next == Next::nothing);
    // Whoever has said No once is asked about others, too.
    rig.put(older, "Songs/Tram.rib", "tram");
    CHECK(rig.look(older, newer).files == Names{"Songs/Tram.rib"});
    CHECK(rig.look(older, newer).next == Next::ask);
}

TEST_CASE("bringing over: the answer No is kept, also when the old folder was away then")
{
    for (const bool hasMark : {true, false}) {
        CAPTURE(hasMark);
        Rig rig;
        rig.put(older, "Songs/Bus.rib", "bus");
        rig.put(older, "Songs/Tram.rib", "tram");
        rig.put(documents, "Songs/My tram.rib", "tram");
        if (hasMark)
            REQUIRE(!giveMark(rig.disk, older.folder).empty());
        std::vector<fs::path> left{older.at("Songs/Tram.rib")};
        SUBCASE("one song had come")
        {
            rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        }
        SUBCASE("nothing had come, so there is no Songs folder yet")
        {
            rig.disk.failEvery("make folder", "Songs", DiskResult::inUse);
            left.insert(left.begin(), older.at("Songs/Bus.rib"));
        }
        REQUIRE(!rig.bring(older, newer).isComplete);
        rig.disk.repair();
        const Names here = rig.namesIn(newer);
        rig.disk.removedDrives = {fs::path("/") / "old"};
        CHECK(rig.leaveThere(older, newer).files == left);
        rig.disk.removedDrives.clear();

        CHECK(rig.look(older, newer).next == Next::nothing);
        CHECK(rig.look(older, newer).files.empty());
        startTheApp(rig, older, newer);
        CHECK(rig.namesIn(newer) == here);
        // Somebody who only gave up a stick may still want the same song from another folder.
        CHECK(rig.look(documents, newer).files == Names{"Songs/My tram.rib"});
        CHECK(rig.look(documents, newer).next == Next::ask);
        rig.put(older, "Songs/Ship.rib", "ship");
        CHECK(rig.look(older, newer).files == Names{"Songs/Ship.rib"});
        CHECK(rig.look(older, newer).next == Next::ask);
    }
}

TEST_CASE("bringing over: the answer No is kept for what nobody could read, until it can be read")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    fs::path left = older.at("Songs/Bus.rib");
    SUBCASE("a song")
    {
        rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
    }
    SUBCASE("the whole folder, because its drive is out")
    {
        rig.disk.removedDrives = {fs::path("/") / "old"};
        left = older.folder;
    }
    startTheApp(rig, older, newer);
    REQUIRE(rig.look(older, newer).notReadable.size() == 1);
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{left});
    CHECK(rig.look(older, newer).next == Next::nothing);
    CHECK(rig.look(older, newer).notReadable.empty());
    rig.disk.repair();
    rig.disk.removedDrives.clear();
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.look(older, newer).files == Names{"Songs/Bus.rib"});
}

TEST_CASE("bringing over: one song that finds no place does not keep the others back")
{
    Rig rig;
    rig.put(older, "Songs/Band/2024/Tour.rib", "tour");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make folder", "2024", DiskResult::notAllowed);
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(!end.stoppedBy);
    CHECK(end.files == 2);
    CHECK(missingIn(end) == Names{"Tour.rib"});
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
    CHECK(rig.at(newer, "Songs/Tram.rib") == "tram");
}

TEST_CASE("bringing over: something here has the name of a folder, so its songs come into one with the next name")
{
    Rig rig;
    rig.put(older, "Songs/Band/2024/Tour.rib", "tour");
    rig.put(older, "Songs/Band/Car.rib", "car");
    rig.put(older, "Songs/Band 2/Car.rib", "another car");
    rig.put(older, "Work/Bus.rib", "bus");
    REQUIRE(noteSavedIn(rig.disk, older.folder, "Work"));
    SUBCASE("a file")
    {
        for (const std::string name : {"Songs/Band", "Work"})
            rig.put(newer, name, "a file");
    }
    SUBCASE("a link to something deleted")
    {
        rig.makeFolder(newer.at("Songs"));
        for (const std::string name : {"Songs/Band", "Work"})
            rig.disk.links[newer.at(name)] = documents.at("Deleted");
    }
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.isComplete);
    CHECK(end.missing.empty());
    CHECK(end.newNames.size() == 3);
    CHECK(rig.at(newer, "Songs/Band 2/2024/Tour.rib") == "tour");
    CHECK(rig.at(newer, "Songs/Band 2/Car.rib") == "another car"); // It can keep its own name.
    CHECK(rig.at(newer, "Songs/Band 2/Car 2.rib") == "car");
    CHECK(rig.at(newer, "Work 2/Bus.rib") == "bus");
    CHECK(rig.look(older, newer).isSettled);
    CHECK(rig.look(newer, newest).files.size() == 4); // The next release knows the new folders.
}

TEST_CASE("bringing over: a file has the name of the Songs folder, and nobody would see what is in Songs 2")
{
    Rig rig;
    rig.put(older, "Songs/Band/Bus.rib", "bus");
    rig.put(newer, "Songs", "a file");
    const BroughtOver end = rig.bring(older, newer);
    CHECK(missingIn(end) == Names{"Bus.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs"});
    rig.disk.takeAway(newer.at("Songs"));
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Band/Bus.rib") == "bus");
}

TEST_CASE("bringing over: a song that nobody could read is deleted while its folder is closed for one start")
{
    Rig rig;
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.put(older, "Songs/Band/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("read", "Bus", DiskResult::notAllowed);
    CHECK(missingIn(rig.bring(older, newer)) == Names{"Bus.rib"});
    rig.disk.repair();
    rig.disk.takeAway(older.at("Songs/Band/Bus.rib"));
    rig.disk.failEvery("list", "Band", DiskResult::notAllowed);
    CHECK(missingIn(rig.bring(older, newer)) == Names{"Band"});
    rig.disk.repair();
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.at("Songs/Band/Bus.rib"));
    CHECK(found.notReadable[0].why == DiskResult::missing);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.look(older, newer).notReadable.empty());
}

TEST_CASE("bringing over: the folder of an earlier start has another path now")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.put(older, "Songs/Late.rib", "late");
    rig.put(newer, "Songs/Bus.rib", "bus of the new one");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();
    const auto moveTo = [&](const HomeOfSongs& home) {
        for (const fs::path& file : rig.disk.filesIn(older.folder)) {
            rig.put(home, nameIn(file, older.folder), *rig.disk.at(file));
            rig.disk.takeAway(file);
        }
    };
    moveTo(newest);
    SUBCASE("nothing is in its old place") {}
    SUBCASE("another folder is in its old place")
    {
        rig.put(older, "Songs/Ship.rib", "a ship of somebody else");
        REQUIRE(!giveMark(rig.disk, older.folder).empty());
    }
    CHECK(rig.look(newest, newer).files == Names{"Songs/Tram.rib"});
    CHECK(rig.look(newest, newer).from.folder == newest.folder);
    const BroughtOver end = rig.bring(newest, newer);
    CHECK(end.isComplete);
    CHECK(end.from == newest.folder);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
    CHECK(rig.namesIn(newer) ==
          Names{"Songs/Bus 2.rib", "Songs/Bus.rib", "Songs/Late.rib", "Songs/Tram.rib"});
    CHECK(rig.look(newest, newer).next == Next::nothing);
}

TEST_CASE("bringing over: a folder without a mark has another path now, so the app tells and then asks")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.repair();
    for (const fs::path& file : rig.disk.filesIn(older.folder)) {
        rig.put(newest, nameIn(file, older.folder), *rig.disk.at(file));
        rig.disk.takeAway(file);
    }
    const BroughtOver end = rig.bring(newest, newer);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    REQUIRE(end.missing.size() == 1);
    CHECK(end.missing[0].file == older.at("Songs/Tram.rib"));
    CHECK(rig.leaveThere(newest, newer).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
    CHECK(rig.look(newest, newer).next == Next::ask);
    CHECK(rig.look(newest, newer).files == Names{"Songs/Tram.rib"});
    CHECK(rig.bring(newest, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
}

TEST_CASE("bringing over: another folder in the place of one without a mark does not come without a question")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    for (const fs::path& file : rig.disk.filesIn(older.folder))
        rig.disk.takeAway(file);
    rig.put(older, "Songs/Tram.rib", "a tram of somebody else");
    rig.put(older, "Songs/Ship.rib", "a ship of somebody else");
    CHECK(rig.look(older, newer).files.empty());
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(end.stoppedBy == DiskResult::unreachable);
    CHECK(missingIn(end) == Names{"Tram.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    CHECK(rig.leaveThere(older, newer).files == std::vector<fs::path>{older.at("Songs/Tram.rib")});
    CHECK(rig.look(older, newer).next == Next::ask);
}

TEST_CASE("bringing over: the app asks once more when a folder that had no mark has one now")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(!rig.bring(older, newer).isComplete);
    rig.disk.repair();
    REQUIRE(rig.look(older, newer).next == Next::bring);
    // Another copy of the app with one equal song is in its place, or somebody has started the app in there.
    rig.put(older, "Songs/Ship.rib", "a ship of somebody else");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.look(older, newer).files == Names{"Songs/Ship.rib", "Songs/Tram.rib"});
    SUBCASE("yes")
    {
        CHECK(rig.bring(older, newer).isComplete);
        CHECK(rig.namesIn(newer).size() == 3);
    }
    SUBCASE("yes, and then something fails")
    {
        rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        CHECK(!rig.bring(older, newer).isComplete);
        rig.disk.repair();
        CHECK(rig.look(older, newer).next == Next::bring); // Nobody has to say it twice.
    }
    SUBCASE("nobody answers")
    {
        rig.app(newer).remember(older);
        CHECK(rig.look(older, newer).next == Next::ask);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    }
    SUBCASE("no")
    {
        CHECK(!rig.leaveThere(older, newer).notNoted);
        CHECK(rig.look(older, newer).isSettled);
        CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});
    }
}

TEST_CASE("bringing over: what a moved release knew counts for it, and not for another one in its old place")
{
    Rig rig;
    rig.put(documents, "Songs/Bus.rib", "bus 1");
    REQUIRE(rig.bring(documents, older).isComplete);
    rig.put(older, "Songs/Bus.rib", "bus 2");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    REQUIRE(rig.bring(older, newer).isComplete);
    for (const fs::path& file : rig.disk.filesIn(older.folder)) {
        rig.put(newest, nameIn(file, older.folder), *rig.disk.at(file));
        rig.disk.takeAway(file);
    }
    // Somebody goes back to the older state in the moved one.
    rig.put(newest, "Songs/Bus.rib", "bus 1");
    CHECK(rig.look(newest, newer).files == Names{"Songs/Bus.rib"});
    // Another folder there has the state that was given up.
    rig.put(older, "Songs/Bus.rib", "bus 1");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    CHECK(rig.look(older, newer).files.empty());
}

TEST_CASE("bringing over: a song that is in both folders and then deleted here stays away while another cannot be read")
{
    Rig rig;
    for (const HomeOfSongs& home : {older, newer})
        rig.put(home, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("read", "Tram", DiskResult::notAllowed);
    CHECK(missingIn(rig.bring(older, newer)) == Names{"Tram.rib"});
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    CHECK(rig.bring(older, newer).files == 0);
    CHECK(rig.namesIn(newer).empty());
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Tram.rib"});
}

TEST_CASE("bringing over: two equal songs stay two when their name is taken")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "twins");
    rig.put(older, "Songs/Bus 2.rib", "twins");
    rig.put(newer, "Songs/Bus.rib", "another bus");
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.files == 2);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 3.rib"}});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus 2.rib", "Songs/Bus 3.rib", "Songs/Bus.rib"});
}

TEST_CASE("bringing over: two equal songs stay two, also when one cannot be read at first")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Twin A.rib", "twins");
    rig.put(older, "Songs/Band/Twin B.rib", "twins");
    SUBCASE("the file")
    {
        rig.disk.failEvery("read", "Twin A", DiskResult::inUse);
    }
    SUBCASE("its folder")
    {
        rig.disk.failEvery("list", "Band", DiskResult::inUse);
    }
    REQUIRE(rig.bring(older, newer).files == 2);
    rig.disk.repair();
    CHECK(rig.bring(older, newer).files == 1);
    CHECK(rig.namesIn(newer) == rig.namesIn(older));
}

TEST_CASE("bringing over: a song that has come and was deleted does not come back when it cannot be read for a while")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    REQUIRE(rig.bring(older, newer).files == 1);
    rig.disk.failEvery("read", "Bus", DiskResult::inUse);
    REQUIRE(missingIn(rig.bring(older, newer)) == Names{"Bus.rib", "Tram.rib"});
    rig.disk.repair();
    rig.disk.takeAway(newer.at("Songs/Bus.rib"));
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Songs/Tram.rib"});
}

TEST_CASE("bringing over: a real second bus keeps its name, also when it comes later")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "old bus");
    rig.put(older, "Songs/BUS 2.rib", "a real second bus");
    rig.put(newer, "Songs/Bus.rib", "new bus");
    SUBCASE("it cannot be read")
    {
        rig.disk.failEvery("read", "BUS 2", DiskResult::inUse);
    }
    SUBCASE("it cannot be written")
    {
        rig.disk.failEvery("make file", "BUS 2", DiskResult::inUse);
    }
    CHECK(rig.bring(older, newer).newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 3.rib"}});
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/BUS 2.rib") == "a real second bus");
    CHECK(rig.at(newer, "Songs/Bus 3.rib") == "old bus");
}

TEST_CASE("bringing over: a song that gets another name all the time is told")
{
    Rig rig;
    fs::path now = older.at("Songs/Bus.rib");
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&, reads = 0](const std::string& kind, const fs::path& path) mutable {
        if (kind != "read" || path != now || ++reads % 2 != 0) // The first of two is the look. The second one copies.
            return;
        const fs::path next = older.at("Songs/Bus " + std::to_string(reads) + ".rib");
        rig.disk.put(next, "bus");
        rig.disk.takeAway(now);
        now = next;
    };
    const BroughtOver end = rig.bring(older, newer);
    rig.disk.beforeCall = {};
    CHECK(!end.isComplete);
    CHECK(end.missing.size() == 1);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer).size() == 1);
}

TEST_CASE("bringing over: a drive that could replace a file when it renames one gets nothing")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    Names here;
    SUBCASE("at the first start") {}
    SUBCASE("when the folder is on another drive at the next start")
    {
        rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
        REQUIRE(!rig.bring(older, newer).isComplete);
        rig.disk.repair();
        here = {"Songs/Bus.rib"};
    }
    rig.disk.drivesThatCannotRename = {newer.folder};
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.stoppedBy == DiskResult::failed);
    CHECK(end.missing.size() == 2 - here.size());
    CHECK(rig.namesIn(newer) == here);
}

TEST_CASE("bringing over: a drive that keeps something else than what was written")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "read back")
            rig.disk.files.at(path).contents = "but";
    };
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{"Bus.rib"});
    CHECK(rig.namesIn(newer).empty());

    rig.disk.beforeCall = {};
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: the app also tells the new names from a start that did not finish")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "old bus");
    rig.put(older, "Songs/Tram.rib", "old tram");
    rig.put(newer, "Songs/Bus.rib", "new bus");
    rig.put(newer, "Songs/Tram.rib", "new tram");
    const NewName bus{"Songs/Bus.rib", "Songs/Bus 2.rib"};
    const NewName tram{"Songs/Tram.rib", "Songs/Tram 2.rib"};
    rig.disk.failEvery("make file", "Tram", DiskResult::inUse);
    CHECK(rig.bring(older, newer).newNames == std::vector<NewName>{bus});
    rig.disk.repair();
    CHECK(rig.bring(older, newer).newNames == std::vector<NewName>{bus, tram});
}

TEST_CASE("bringing over: the note of the old folder cannot be read, and only it knows of a third folder")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Band/Tour.rib", "tour");
    rig.disk.put(noteIn(older.folder), savedInLine("Band"));
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
        rig.disk.repair();
        if (path == noteIn(older.folder))
            rig.disk.failEvery("read", "about-this-folder", DiskResult::failed);
    };
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.folder);
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{textOf(older.folder.filename())});
    CHECK(rig.namesIn(newer) == Names{"Songs/Bus.rib"});

    rig.disk.beforeCall = {};
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.namesIn(newer) == Names{"Band/Tour.rib", "Songs/Bus.rib"});
}

TEST_CASE("bringing over: a song that changes before it is copied is asked about, and has its new date")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "make folder" && path == newer.folder && rig.at(older, "Songs/Bus.rib") == "bus")
            rig.put(older, "Songs/Bus.rib", "bus with a new roof");
    };
    CHECK(rig.bring(older, newer).isComplete);
    rig.disk.beforeCall = {};
    CHECK(rig.namesIn(newer).empty());
    CHECK(rig.look(older, newer).next == Next::ask);
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus with a new roof");
    CHECK(rig.dateOf(newer, "Songs/Bus.rib") == rig.dateOf(older, "Songs/Bus.rib"));
}

TEST_CASE("bringing over: a song that is only in iCloud is told with its own name")
{
    Rig rig;
    rig.put(older, "Songs/.Bus.rib.icloud", "where it is");
    rig.put(older, "Songs/.Notes.txt.icloud", "where it is");
    rig.put(older, "Songs/Tram.rib", "tram");
    const BroughtOver end = rig.bring(older, newer);
    CHECK(!end.isComplete);
    CHECK(missingIn(end) == Names{"Bus.rib"});
    CHECK(rig.namesIn(newer) == Names{"Songs/Tram.rib"});
    CHECK(rig.look(older, newer).notReadable.size() == 1);
    rig.disk.takeAway(older.at("Songs/.Bus.rib.icloud"));
    rig.put(older, "Songs/Bus.rib", "bus");
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Bus.rib") == "bus");
}

TEST_CASE("bringing over: a song that is only in iCloud is not gone when its folder cannot be listed")
{
    Rig rig;
    rig.put(older, "Songs/Band/2024/.Bus.rib.icloud", "where it is");
    REQUIRE(!giveMark(rig.disk, older.folder).empty());
    rig.bring(older, newer);
    std::string closed;
    SUBCASE("its own folder") { closed = "Songs/Band/2024"; }
    SUBCASE("one further up") { closed = "Songs"; }
    rig.disk.failEvery("list", textOf(older.at(closed).filename()), DiskResult::notAllowed);
    const SongsElsewhere found = rig.look(older, newer);
    REQUIRE(found.notReadable.size() == 1);
    CHECK(found.notReadable[0].file == older.at(closed));
    CHECK(found.notReadable[0].why == DiskResult::notAllowed);
}

TEST_CASE("bringing over: the note of the old folder is no song, also when it could not be read and is gone")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    REQUIRE(noteSavedIn(rig.disk, older.folder, "Band"));
    rig.disk.beforeCall = [&](const std::string&, const fs::path& path) {
        rig.disk.repair(); // Only the note there cannot be read.
        if (path == noteIn(older.folder))
            rig.disk.failEvery("read", textOf(noteIn({})), DiskResult::notAllowed);
    };
    CHECK(missingIn(rig.bring(older, newer)) == Names{"App"});
    rig.disk.beforeCall = {};
    rig.disk.repair();
    rig.disk.takeAway(noteIn(older.folder));
    CHECK(rig.look(older, newer).notReadable.empty());
}

TEST_CASE("bringing over: a noted folder whose name has the sign that separates folders on Windows")
{
    Rig rig;
    const fs::path folder = older.folder / "Band\\2024";
    rig.makeFolder(folder);
    rig.disk.put(folder / "Tour.rib", "tour");
    REQUIRE(addToFolderNote(rig.disk, older.folder, savedInLine("Band\\2024")) == DiskResult::done);
    const BroughtOver end = rig.bring(older, newer);
    CHECK(end.files == 1);
    CHECK(rig.disk.at(newer.folder / "Band\\2024" / "Tour.rib") == "tour");
    CHECK(rig.bring(newer, newest).files == 1);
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

TEST_CASE("the note of a home folder: it begins with words for people, and its name is safe before anything is in it")
{
    Rig rig;
    CHECK(addToFolderNote(rig.disk, newer.folder, savedInLine("Band")) == DiskResult::done);
    std::vector<std::string> calls;
    for (int number = 1; number <= rig.disk.calls(); ++number)
        calls.push_back(rig.disk.call(number));
    const std::string name = " " + textOf(noteIn({}));
    CHECK(calls == std::vector<std::string>{"append" + name, "make file" + name, "flush" + name, "append" + name});

    CHECK(addToFolderNote(rig.disk, newer.folder, savedInLine("Films")) == DiskResult::done);
    const std::string text = rig.at(newer, textOf(noteIn({})));
    const std::size_t lines = text.find(savedInLine("Band") + savedInLine("Films"));
    REQUIRE(lines != std::string::npos);
    CHECK(text.substr(0, lines).starts_with("This file belongs to the songs in this folder."));
}

TEST_CASE("the note of a home folder: lines that are cut short or changed by hand do no harm")
{
    FolderNote::Unfinished list;
    list.from = {olderInNote, "me"};
    list.mark = "abc";
    list.files = {{"Songs/A.rib", checksumOf("a")}, {"Songs/B.rib", checksumOf("b")}};
    list.notReadable = {"Songs/Closed"};
    const std::string text = toBringLine(list) +
                             broughtLine({"Songs/A.rib", "Songs/A 2.rib"}, checksumOf("a")) +
                             savedInLine("Band/2024") + savedInLine("Songs/Band") + savedInLine("../../Secret") +
                             savedInLine("/etc") + savedInLine("C:\\Windows") + "\nHello\n{\"brought\":5}\n{}\n";
    const FolderNote note = folderNoteFromText(text);
    REQUIRE(note.unfinished);
    CHECK(note.unfinished->from == list.from);
    CHECK(!note.unfinished->isOnlyOurs);
    CHECK(note.unfinished->mark == "abc");
    CHECK(note.mark.empty());
    CHECK(note.unfinished->files == std::map<std::string, Checksum>{{"Songs/B.rib", checksumOf("b")}});
    CHECK(note.unfinished->notReadable == list.notReadable);
    CHECK(note.unfinished->contents == std::set{checksumOf("a"), checksumOf("b")});
    CHECK(note.unfinished->names == std::vector<NewName>{{"Songs/A.rib", "Songs/A 2.rib"}});
    CHECK(note.known == std::set{checksumOf("a")});
    std::set<std::string> folders{"Band/2024"};
    if constexpr (fs::path::preferred_separator == '/')
        folders.insert("C:\\Windows"); // On a Mac this is a name like any other.
    CHECK(note.otherFolders == folders);

    CHECK(!note.unfinished->isAgreed);

    const FolderNote more = folderNoteFromText(text + knownLine(list.from, {checksumOf("b")}));
    CHECK(more.unfinished); // It goes on.
    CHECK(more.known == std::set{checksumOf("a"), checksumOf("b")});
    CHECK(more.refused.empty());

    FolderNote::Unfinished answered = list;
    answered.isAgreed = true;
    answered.files = {{"Songs/C.rib", checksumOf("c")}};
    const std::string yes = text + toBringLine(answered);
    const FolderNote afterYes = folderNoteFromText(yes);
    REQUIRE(afterYes.unfinished);
    CHECK(afterYes.unfinished->contents == std::set{checksumOf("c")}); // The answer was not about the others.
    CHECK(afterYes.unfinished->names == note.unfinished->names);
    answered.isAgreed = false;
    answered.files = {{"Songs/D.rib", checksumOf("d")}};
    const FolderNote next = folderNoteFromText(yes + toBringLine(answered)); // This also ends the one before.
    REQUIRE(next.unfinished);
    CHECK(next.unfinished->contents == std::set{checksumOf("d")});
    CHECK(next.unfinished->names.empty());
    CHECK(!folderNoteFromText(text + finishedLine(list.from)).unfinished);
    const FolderNote no =
        folderNoteFromText(text + refusedLine({list.from, "abc", {checksumOf("b")}, {"", "Songs/Closed"}}));
    CHECK(!no.unfinished);
    CHECK(no.known == note.known);
    REQUIRE(no.refused.size() == 1);
    CHECK(no.refused[0].home == list.from);
    CHECK(no.refused[0].mark == "abc");
    CHECK(no.refused[0].contents == std::set{checksumOf("b")});
    CHECK(no.refused[0].notReadable == std::set<std::string>{"", "Songs/Closed"});
    CHECK(no.refusedThrough.empty());
    const FolderNote through =
        folderNoteFromText(text + refusedThroughLine({list.from, "abc", {checksumOf("b")}, {"Songs/Closed"}}));
    CHECK(through.unfinished); // It goes on.
    CHECK(through.refused.empty());
    REQUIRE(through.refusedThrough.size() == 1);
    CHECK(through.refusedThrough[0].home == list.from);
    CHECK(through.refusedThrough[0].mark == "abc");
    CHECK(through.refusedThrough[0].contents == std::set{checksumOf("b")});
    CHECK(through.refusedThrough[0].notReadable == std::set<std::string>{"Songs/Closed"});

    list.isAgreed = true;
    list.isOnlyOurs = true;
    list.from = {textOf(newest.folder), ""};
    const std::string begun = toBringLine(list);
    const FolderNote begunNote = folderNoteFromText(begun);
    REQUIRE(begunNote.unfinished);
    CHECK(begunNote.unfinished->from == list.from);
    CHECK(begunNote.unfinished->isOnlyOurs);
    CHECK(begunNote.unfinished->isAgreed);
    for (std::size_t length = 0; length < begun.size(); ++length)
        CHECK(!folderNoteFromText(begun.substr(0, length)).unfinished);
}

namespace {

/// Four home folders that people work in, in any order, while songs are brought from any of them to any other. The app
/// is stopped and the disk fails at random.
class RandomWork {
public:
    RandomWork(unsigned seed, bool alsoDuringQuestions) : random(seed), isBusy(alsoDuringQuestions)
    {
        if (seed % 2 == 0)
            for (const HomeOfSongs& home : homes)
                REQUIRE(!giveMark(rig.disk, home.folder).empty());
    }

    void doSomething()
    {
        const std::size_t home = below(homes.size());
        const std::size_t what = below(12);
        const std::size_t other = (home + 1 + below(homes.size() - 1)) % homes.size();
        if (what < 4)
            save(home);
        else if (what < 5)
            deleteOne(home);
        else if (what < 10)
            bring(other, home);
        else if (what < 11)
            sayNo(other, home);
        else
            remember(other, home);
    }

    /// Somebody may give any of these folders away.
    void checkNotesArePrivate() const
    {
        for (const HomeOfSongs& home : homes) {
            const std::string note = rig.disk.at(noteIn(home.folder)).value_or("");
            for (const fs::path& folder : {thisUser.user, thisUser.documents})
                for (const std::string& path : {textOf(folder), textOf(fs::path(folder).make_preferred())})
                    CHECK(note.find(path) == std::string::npos);
        }
    }

    int completed = 0;
    std::string story; ///< What was done, for whoever looks into a failure. The folders have the numbers from 0 to 3.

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
        const std::string& name = names[below(names.size())];
        rig.put(homes[home], name, text);
        everyText.insert(text);
        story += "\nsave " + name + " in " + std::to_string(home) + ": " + text;
    }

    void deleteOne(std::size_t home)
    {
        const Files files = filesIn(home);
        if (files.empty())
            return;
        const std::string name = std::next(files.begin(), static_cast<long>(below(files.size())))->first;
        rig.disk.takeAway(homes[home].at(name));
        story += "\ndelete " + name + " in " + std::to_string(home);
    }

    void tell(const std::string& what, std::size_t from, std::size_t to, const std::string& how)
    {
        story += "\n" + what + " from " + std::to_string(from) + " to " + std::to_string(to) + how;
    }

    std::optional<FolderNote::Unfinished> listOf(std::size_t home) const
    {
        return folderNoteFromText(rig.disk.at(noteIn(homes[home].folder)).value_or("")).unfinished;
    }

    /// An earlier start goes on first, whatever somebody wants now.
    std::size_t sourceFor(std::size_t to, std::size_t wanted) const
    {
        const auto list = listOf(to);
        return list ? static_cast<std::size_t>(std::ranges::find(homesInNote, list->from.name) - homesInNote.begin())
                    : wanted;
    }

    /// Without a mark and without anything from the list, the app takes it for another folder, except in Documents.
    static bool isAnother(const std::optional<FolderNote::Unfinished>& list, const Files& there)
    {
        if (!list || !list->mark.empty() || list->isOnlyOurs)
            return false;
        const auto wasListed = [&](const auto& file) { return list->contents.contains(checksumOf(file.second)); };
        return !list->contents.empty() && std::ranges::none_of(there, wasListed);
    }

    static bool wasUnread(const FolderNote::Unfinished& list, const std::string& name)
    {
        return std::ranges::any_of(list.notReadable, [&](const std::string& each) {
            return each.empty() || each == name || name.starts_with(each + "/");
        });
    }

    /// Something is there that nobody was asked about.
    bool waitsForAnswer(std::size_t from, std::size_t to, const std::set<Checksum>& agreed)
    {
        const SongsElsewhere found = rig.look(homes[from], homes[to]);
        for (const auto& [name, content] : found.asked.files)
            CHECK(!agreed.contains(content));
        return found.next == Next::ask;
    }

    /// Now and then the drive is out just then. In that case the app only knows what is on its list. It can also go out
    /// or come back while the question is open, and somebody can save another song there.
    void sayNo(std::size_t from, std::size_t to)
    {
        from = sourceFor(to, from);
        const auto list = listOf(to);
        const std::set<fs::path> drive{fs::path("/") / *std::next(homes[from].folder.begin())};
        bool isOut = below(2) == 0;
        tell("No", from, to, isOut ? " while its drive is out" : "");
        rig.disk.removedDrives = isOut ? drive : std::set<fs::path>{};
        const SongsElsewhere found = rig.look(homes[from], homes[to]);
        if (isBusy && below(3) == 0)
            save(from);
        if (isBusy && below(4) == 0) {
            isOut = !isOut;
            story += isOut ? "\nthe drive goes out before the No" : "\nthe drive is back before the No";
        }
        rig.disk.removedDrives = isOut ? drive : std::set<fs::path>{};
        static_cast<void>(rig.app(homes[to]).leaveThere(found));
        rig.disk.removedDrives.clear();
        CHECK(!listOf(to));

        const Files there = filesIn(from);
        const bool isAway = isOut || isAnother(list, there) || markOf(rig.disk, homes[from].folder) != found.asked.mark;
        const std::set<Checksum> shown = found.contents();
        std::set<std::string> answered;
        for (const std::string& text : everyText) {
            const Checksum content = checksumOf(text);
            // Also what somebody has deleted there since it was on the list. Then the question did not show it.
            const bool isGone = list && list->contents.contains(content) && !found.asked.contents.contains(content) &&
                                std::ranges::none_of(there, [&](const auto& file) { return file.second == text; });
            if (shown.contains(content) || isGone)
                answered.insert(text);
        }
        refused[to][from].insert(answered.begin(), answered.end());
        if (!isAway) { // Then it is known here as if it had come, and so is what somebody did not want before.
            had[to].insert(answered.begin(), answered.end());
            for (const auto& [name, text] : there)
                if (refused[to][from].contains(text) || mayBeRefused[to][from].contains(text))
                    had[to].insert(text);
            takeOver(from, to);
        }
        for (const std::string& file : rig.look(homes[from], homes[to]).files)
            CHECK(!refused[to][from].contains(rig.at(homes[from], file)));
    }

    void remember(std::size_t from, std::size_t to)
    {
        const std::vector<Files> before{filesIn(0), filesIn(1), filesIn(2), filesIn(3)};
        from = sourceFor(to, from);
        tell("remember", from, to, "");
        rig.app(homes[to]).remember(homes[from]);
        CHECK(before == std::vector<Files>{filesIn(0), filesIn(1), filesIn(2), filesIn(3)});
        takeOver(from, to);
        for (const auto& [name, text] : before[from])
            for (const auto& [itsName, here] : before[to])
                if (here == text)
                    had[to].insert(text);
    }

    /// The app has looked into that folder. So it may know what that one had, and what that one knew.
    void takeOver(std::size_t from, std::size_t to)
    {
        std::set<std::string> known = had[from];
        for (const auto& [home, texts] : through[from])
            known.insert(texts.begin(), texts.end());
        through[to][from].merge(known);
        for (const auto* const answers : {&refused[from], &mayBeRefused[from]})
            for (const auto& [home, texts] : *answers)
                if (home != from) // That folder can have heard of a No about its own songs.
                    mayBeRefused[to][home].insert(texts.begin(), texts.end());
    }

    void bring(std::size_t from, std::size_t to)
    {
        const auto list = listOf(to);
        from = sourceFor(to, from);
        const SongsElsewhere found = rig.look(homes[from], homes[to]);
        std::set<Checksum> agreed = found.asked.contents;
        if (list && list->isAgreed)
            agreed.insert(list->contents.begin(), list->contents.end());
        if (below(4) == 0) // Somebody goes on working there while the question is open.
            save(from);
        const std::vector<Files> before{filesIn(0), filesIn(1), filesIn(2), filesIn(3)};
        for (const auto& [name, text] : before[from])
            if (list && list->isAgreed && wasUnread(*list, name))
                agreed.insert(checksumOf(text)); // Whatever it was.
        const auto step = static_cast<int>(1 + below(250));
        rig.disk.restart();
        const std::size_t trouble = below(4);
        if (trouble == 0)
            rig.disk.stopAt(step, moments[below(moments.size())]);
        else if (trouble == 1)
            rig.disk.failFrom(step, failures[below(failures.size())]);
        const auto end = Rig::untilStopped([&] { return rig.app(homes[to]).bring(found); });
        rig.disk.repair();
        rig.disk.restart();
        tell("bring", from, to,
             (!end ? ", stopped" : end->isComplete ? ", complete" : ", not complete") +
                 (trouble > 1 ? std::string() : " at call " + std::to_string(step)));

        for (std::size_t home = 0; home < homes.size(); ++home)
            if (home != to)
                CHECK(filesIn(home) == before[home]);
        const Files now = filesIn(to);
        for (const auto& [name, text] : before[to])
            CHECK(now.at(name) == text);
        for (const auto& [name, text] : now)
            if (!before[to].contains(name)) {
                CHECK(agreed.contains(checksumOf(text)));
                checkIsNew(text, from, to, list);
            }
        for (const Files& files : {before[to], now})
            for (const auto& [name, text] : files)
                had[to].insert(text);
        if (!end || !end->isComplete)
            takeOver(from, to);
        if (!end)
            return;
        CHECK(end->from == homes[from].folder);
        if (end->isComplete && isAnother(list, before[from])) {
            // All from the list are here, and the app cannot tell whether what is there now is the same folder.
            CHECK((trouble < 2 || !listOf(to)));
        } else if (end->isComplete && waitsForAnswer(from, to, agreed)) {
            takeOver(from, to);
        } else if (end->isComplete) {
            ++completed;
            checkComplete(from, to, now);
            if (trouble > 1)
                settle(from, to);
        } else if (trouble > 1) {
            // Somebody has taken everything out of a folder without a mark, and nobody can tell whether it is the same.
            CHECK(end->stoppedBy == DiskResult::unreachable);
            CHECK(!end->missing.empty());
            const auto given = listOf(to);
            CHECK(!rig.leaveThere(homes[from], homes[to]).files.empty());
            CHECK(!listOf(to));
            for (const std::string& text : everyText) // That was a No to all of them.
                if (given && given->contents.contains(checksumOf(text)))
                    refused[to][from].insert(text);
        }
    }

    /// What somebody has deleted here, or in a release that had it before, must not come back.
    void checkIsNew(const std::string& text, std::size_t from, std::size_t to,
                    const std::optional<FolderNote::Unfinished>& list)
    {
        CAPTURE(text);
        // One that is on the list may not have come yet, or the app was stopped before it noted that.
        const auto isThis = [&](const auto& file) { return file.second == checksumOf(text); };
        if (list && std::ranges::any_of(list->files, isThis))
            return;
        CHECK(!settled[to].contains(text));
        CHECK(!refused[to][from].contains(text));
        CHECK(!settledRefused[to][from].contains(text));
        for (const auto& [home, texts] : settledThrough[to])
            CHECK((home == from || !texts.contains(text)));
    }

    /// From now on, the app knows all songs that are there, and what the other folder knew before.
    void settle(std::size_t from, std::size_t to)
    {
        CHECK(rig.look(homes[from], homes[to]).next == Next::nothing);
        for (const auto& [name, text] : filesIn(from))
            for (const auto& [itsName, here] : filesIn(to))
                if (here == text)
                    settled[to].insert(text);
        std::set<std::string> before = settled[from];
        for (const auto& [home, texts] : settledThrough[from])
            before.insert(texts.begin(), texts.end());
        for (const auto& [name, text] : filesIn(from))
            before.erase(text); // That one has not given it up.
        settledThrough[to][from].merge(before);
        for (const auto* const answers : {&refused[from], &settledRefused[from]})
            for (const auto& [home, texts] : *answers)
                if (home != from)
                    settledRefused[to][home].insert(texts.begin(), texts.end());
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
            CHECK((isHere || had[to].contains(text) || wasThrough || refused[to][from].contains(text) ||
                   mayBeRefused[to][from].contains(text)));
        }
        takeOver(from, to);
    }

    Rig rig;
    std::mt19937 random;
    const std::vector<HomeOfSongs> homes{documents, older, newer, newest};
    const Names homesInNote{documentsInNote, olderInNote, textOf(fs::path(newer.folder).make_preferred()),
                            textOf(fs::path(newest.folder).make_preferred())};
    std::set<std::string> everyText; ///< Of all songs that were ever saved.
    std::map<std::size_t, std::set<std::string>> had; ///< Every song that the app ever saw in a folder.
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> through;
    std::map<std::size_t, std::set<std::string>> settled; ///< What the note of a folder must have.
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> refused; ///< By folder, and from which one.
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> settledThrough;
    /// Refused in another folder. The note of a folder must have the first ones, and it can have the others.
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> settledRefused;
    std::map<std::size_t, std::map<std::size_t, std::set<std::string>>> mayBeRefused;
    std::size_t versions = 100;
    const bool isBusy; ///< Somebody goes on working while the app asks.
};

} // namespace

TEST_CASE("bringing over: random work in four folders, with stops and failures" * doctest::test_suite("slow") *
          doctest::skip())
{
    int completed = 0;
    std::vector<unsigned> seeds(300);
    std::iota(seeds.begin(), seeds.end(), 1u);
    seeds.insert(seeds.end(), {191'417, 191'753, 191'808}); // In these, the drive went out at a bad moment.
    for (const unsigned seed : seeds) {
        CAPTURE(seed);
        RandomWork work(seed, seed < 1'000);
        CAPTURE(work.story);
        for (int action = 0; action < 40; ++action) {
            CAPTURE(action);
            work.doSomething();
        }
        work.checkNotesArePrivate();
        completed += work.completed;
    }
    MESSAGE(seeds.size(), " runs, in which everything came ", completed, " times");
    CHECK(completed > 2'000);
}

TEST_CASE("bringing over: a song that comes late does not take the name of one that can keep it")
{
    Rig rig;
    rig.put(older, "Songs/Band/Car.rib", "car");
    rig.put(older, "Songs/Band 2/car.rib", "another car");
    rig.put(newer, "Songs/Band", "a file"); // So the folder Band is called Band 2 here.
    rig.disk.failEvery("read", "car.rib", DiskResult::inUse); // Only this one: the other has a capital letter.
    static_cast<void>(rig.bring(older, newer));
    rig.disk.repair();
    CHECK(rig.bring(older, newer).isComplete);
    CHECK(rig.at(newer, "Songs/Band 2/car.rib") == "another car");
    CHECK(rig.at(newer, "Songs/Band 2/Car 2.rib") == "car");
}

TEST_CASE("bringing over: a song that finds no place may stay where it is, and nobody asks about it again")
{
    Rig rig;
    rig.put(older, "Songs/Bus.rib", "bus");
    rig.put(older, "Songs/Tram.rib", "tram");
    SongsElsewhere shown = rig.look(older, newer);
    rig.disk.failEvery("make file", "Tram", DiskResult::notAllowed);
    const BroughtOver end = rig.bring(older, newer);
    REQUIRE(end.missing.size() == 1);
    rig.disk.repair();
    shown.files.clear(); // As the app does it.
    shown.notReadable = end.missing;
    CHECK(rig.app(newer).leaveThere(shown).files.size() == 1);
    const SongsElsewhere next = rig.look(older, newer);
    CHECK(next.files.empty());
    CHECK(next.next != Next::ask);
}
