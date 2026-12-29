#include "songfile/storage/SongsAtStart.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <iterator>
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
using Files = std::map<std::string, std::string>;

// The first folder stands for a drive.
const fs::path computer = fs::path("/") / "c";
const HomeOfSongs documents{computer / "user" / "Documents" / "App", true};
const HomeOfSongs first{computer / "user" / "Downloads" / "App 1"};
const HomeOfSongs second{computer / "user" / "Downloads" / "App 2"};
const HomeOfSongs third{computer / "user" / "Desktop" / "App 3"};
const HomeOfSongs moved{computer / "user" / "Music" / "App"};
const HomeOfSongs onStick{fs::path("/") / "e" / "App"};
const UserFolders user{computer / "user", computer / "user" / "Documents", computer / "private" / "Places"};
const fs::path spareFolder = computer / "private" / "Spare";
const fs::path usedFolders = user.places / "used-folders";

const std::string bus = "Songs/Bus.rib";
const std::string tram = "Songs/Tram.rib";
const std::string car = "Songs/Band/Car.rib";
const std::string bass = "Sounds/Bass.bit";

enum class Answer { yes, no, later };

/// Windows takes "/" as well, so the same path can come in two ways there.
std::string pathInText(fs::path path)
{
    return textOf(path.make_preferred());
}

/// What a person hears of one start.
struct Told {
    Names cameByThemselves;
    Names asked;
    Names askedToBringBack;
    Names mayHaveBeenDeletedIn; ///< The folders that the question names.
    Names missing;
    Names gone;
    std::vector<NewName> newNames;
    bool wasAnotherAtWork = false;

    bool isNothing() const
    {
        return cameByThemselves.empty() && asked.empty() && askedToBringBack.empty() && missing.empty() &&
               gone.empty() && newNames.empty() && !wasAnotherAtWork;
    }
};

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {first, second, third, onStick})
            makeFolder(home.folder); // They are unpacked, and nobody has started them.
        makeFolder(documents.folder.parent_path());
        makeFolder(moved.folder.parent_path());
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
    void put(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        makeFolder(home.at(name).parent_path());
        disk.put(home.at(name), contents);
    }
    /// As the app does it.
    void save(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        const auto last = disk.at(home.at(name));
        put(home, name, contents);
        REQUIRE(UsedFolders(disk, usedFolders).savedIn(home, home.at(name)));
        REQUIRE(SpareCopies(disk, spareFolder, home, user)
                    .keep(home.at(name), last ? std::optional(checksumOf(*last)) : std::nullopt));
    }
    void deleteInApp(const HomeOfSongs& home, const std::string& name)
    {
        const Checksum content = checksumOf(*disk.at(home.at(name)));
        disk.takeAway(home.at(name));
        SpareCopies spare(disk, spareFolder, home, user);
        REQUIRE(SongsAtStart(disk, spare, home, documents, user, usedFolders).forget(home.at(name), content));
    }
    void deleteFolder(const fs::path& folder)
    {
        std::erase_if(disk.files, [&](const auto& file) { return isIn(file.first, folder); });
        std::erase_if(disk.folders, [&](const fs::path& each) { return isIn(each, folder); });
    }
    void moveFolder(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        makeFolder(to.folder);
        for (const fs::path& file : disk.filesIn(from.folder))
            put(to, nameIn(file, from.folder), *disk.at(file));
        deleteFolder(from.folder);
    }

    /// What the app does with it: one thing after the other, until nothing is left or somebody wants to decide later.
    Told start(const HomeOfSongs& home, Answer answer = Answer::yes)
    {
        SpareCopies spare(disk, spareFolder, home, user);
        spare.isOnRemovableDrive = isOnRemovableDrive;
        SongsAtStart start(disk, spare, home, documents, user, usedFolders);
        start.isOnRemovableDrive = isOnRemovableDrive;
        start.mustAsk = home.isOnlyOurs;
        Told told;
        for (bool isDone = false; !isDone;)
            isDone = !takeStep(start, answer, told);
        spare.tidy();
        return told;
    }

    static bool isOnRemovableDrive(const fs::path& folder) { return isIn(folder, onStick.folder.parent_path()); }
    static bool isIn(const fs::path& path, const fs::path& folder)
    {
        return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
    }
    static std::string nameIn(const fs::path& file, const fs::path& folder)
    {
        std::string name = textOf(file.lexically_relative(folder));
        std::ranges::replace(name, '\\', '/');
        return name;
    }
    bool hasSpareCopyOf(const std::string& contents) const
    {
        return std::ranges::any_of(disk.filesIn(spareFolder),
                                   [&](const fs::path& file) { return disk.at(file) == contents; });
    }
    /// Every song, sound and preset in this home folder, with its content.
    Files in(const HomeOfSongs& home) const
    {
        Files files;
        for (const fs::path& file : disk.filesIn(home.folder))
            if (file.extension() == ".rib" || file.extension() == ".bit" || file.extension() == ".pedal")
                files[nameIn(file, home.folder)] = *disk.at(file);
        return files;
    }

    FakeDisk disk;

private:
    static bool takeStep(SongsAtStart& start, Answer answer, Told& told)
    {
        const NextSongs next = start.next();
        for (const auto& [from, files] : next.goneUnread)
            for (const fs::path& file : files)
                told.gone.push_back(nameIn(file, from.folder));
        told.wasAnotherAtWork = next.isAnotherAtWork;
        if (next.isAnotherAtWork || next.unreadableList)
            return false;
        if (next.lost)
            return bringBack(start, *next.lost, answer, told);
        return next.elsewhere && bringOver(start, *next.elsewhere, answer, told);
    }
    static bool bringBack(SongsAtStart& start, const SongsToBringBack& songs, Answer answer, Told& told)
    {
        if (!songs.isAgreed)
            std::ranges::copy(songs.names(), std::back_inserter(told.askedToBringBack));
        if (!songs.isAgreed && answer != Answer::yes)
            return answer == Answer::no && start.drop(songs) == DiskResult::done;
        return hasCome(start.bringBack(songs), told);
    }
    static bool bringOver(SongsAtStart& start, const SongsElsewhere& songs, Answer answer, Told& told)
    {
        const bool isAsked = songs.next == SongsElsewhere::Next::ask;
        if (songs.next == SongsElsewhere::Next::nothing)
            for (const NotBrought& each : songs.notReadable)
                told.missing.push_back(pathInText(each.file));
        std::ranges::copy(songs.files, std::back_inserter(isAsked ? told.asked : told.cameByThemselves));
        for (const fs::path& each : songs.givenUpUnread)
            told.mayHaveBeenDeletedIn.push_back(pathInText(each));
        if (songs.next == SongsElsewhere::Next::bring || (isAsked && answer == Answer::yes))
            return hasCome(start.bring(songs), told);
        return answer == Answer::no && !start.leaveThere(songs).notNoted;
    }
    static bool hasCome(const BroughtOver& end, Told& told)
    {
        std::ranges::copy(end.newNames, std::back_inserter(told.newNames));
        for (const NotBrought& each : end.missing)
            told.missing.push_back(pathInText(each.file));
        told.wasAnotherAtWork = end.anotherIsAtIt;
        return end.isComplete || (end.othersAreThere && !end.stoppedBy);
    }
};

Names contentsOf(const Files& files)
{
    Names contents;
    for (const auto& [name, content] : files)
        contents.push_back(content);
    std::ranges::sort(contents);
    return contents;
}

} // namespace

TEST_CASE("at the start: the first copy of the app with its own folder gets everything from Documents")
{
    Rig rig;
    const Files before{{bus, "bus"}, {car, "car"}, {bass, "bass"}};
    for (const auto& [name, contents] : before)
        rig.put(documents, name, contents); // By a release that notes nothing.
    rig.put(documents, "Exports/Bus.wav", "wave");
    const Told told = rig.start(first);
    CHECK(told.cameByThemselves.size() == 3);
    CHECK(told.asked.empty());
    CHECK(told.missing.empty());
    CHECK(rig.in(first) == before);
    CHECK(rig.in(documents) == before);
    CHECK(!rig.disk.has(first.at("Exports/Bus.wav")));
    CHECK(rig.start(first).isNothing());
}

TEST_CASE("at the start: nothing is asked and nothing changes where there are no songs")
{
    Rig rig;
    const auto files = rig.disk.files.size();
    CHECK(rig.start(first).isNothing());
    CHECK(rig.in(first).empty());
    for (const HomeOfSongs& home : {documents, first})
        CHECK(rig.disk.filesIn(home.folder).empty());
    CHECK(rig.disk.files.size() <= files + 2); // Only in the private folder.
}

TEST_CASE("at the start: three releases in a row, with changes in the old and the new ones")
{
    Rig rig;
    rig.put(documents, bus, "bus");
    rig.put(documents, tram, "tram");
    rig.put(documents, bass, "bass");
    CHECK(rig.start(first).cameByThemselves.size() == 3);
    rig.save(first, bus, "bus with a roof");
    rig.save(first, car, "car");
    rig.deleteInApp(first, tram);
    rig.deleteInApp(first, bass);

    SUBCASE("nobody goes back")
    {
        const Told told = rig.start(second);
        CHECK(told.cameByThemselves.size() == 2);
        CHECK(told.asked.empty()); // The first one knows what is in Documents.
        CHECK(rig.in(second) == Files{{bus, "bus with a roof"}, {car, "car"}});
        rig.deleteInApp(second, car);
        CHECK(rig.start(third).cameByThemselves == Names{bus});
        CHECK(rig.in(third) == Files{{bus, "bus with a roof"}});
    }
    SUBCASE("somebody saves in the old one again")
    {
        CHECK(rig.start(second).cameByThemselves.size() == 2);
        rig.save(second, bus, "bus with two floors");
        rig.save(first, bus, "bus with a bar");
        Told told = rig.start(second);
        CHECK(told.asked == Names{bus});
        REQUIRE(told.newNames.size() == 1);
        CHECK(told.newNames[0].got == "Songs/Bus 2.rib");
        CHECK(rig.in(second) ==
              Files{{bus, "bus with two floors"}, {"Songs/Bus 2.rib", "bus with a bar"}, {car, "car"}});
        told = rig.start(third);
        CHECK(told.asked.empty());
        CHECK(rig.in(third) == rig.in(second));
    }
    SUBCASE("somebody only looks into the old one")
    {
        CHECK(rig.start(second).cameByThemselves.size() == 2);
        rig.deleteInApp(second, car);
        rig.save(second, bus, "bus with two floors");
        rig.start(first, Answer::later);
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves == Names{bus});
        CHECK(told.asked.empty());
        CHECK(rig.in(third) == Files{{bus, "bus with two floors"}});
    }
    SUBCASE("a song is saved in Documents by a release that notes nothing")
    {
        CHECK(rig.start(second).cameByThemselves.size() == 2);
        rig.put(documents, "Songs/New.rib", "new");
        CHECK(rig.start(second).asked == Names{"Songs/New.rib"});
        CHECK(rig.start(third).cameByThemselves.size() == 3);
        CHECK(rig.in(third) == rig.in(second));
    }
}

TEST_CASE("at the start: the app cannot put the copies of the last folder aside, and an older folder has to wait")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(first, tram, "tram");
    REQUIRE(rig.start(second).cameByThemselves.size() == 2);
    rig.deleteInApp(second, bus);
    rig.save(second, car, "car");
    rig.deleteFolder(second.folder);
    SpareCopies spare(rig.disk, spareFolder, third, user);
    SongsAtStart start(rig.disk, spare, third, documents, user, usedFolders);
    SUBCASE("a file cannot be written") { rig.disk.failEvery("make file", "where", DiskResult::inUse); }
    SUBCASE("a copy cannot be moved") { rig.disk.failEvery("rename", ".rib", DiskResult::inUse); }
    SUBCASE("the copies cannot be listed") { rig.disk.failEvery("list", "Band", DiskResult::inUse); }
    const NextSongs early = start.next();
    CHECK(early.isAnotherAtWork);
    CHECK(!early.lost);
    CHECK(!early.elsewhere);

    // Half a minute later, it still does not work. Then the question says what the app does not know.
    const NextSongs still = start.next();
    CHECK(!still.isAnotherAtWork);
    REQUIRE(still.elsewhere);
    CHECK(still.elsewhere->next == SongsElsewhere::Next::ask);
    CHECK(still.elsewhere->givenUpUnread == std::vector<fs::path>{second.folder});

    rig.disk.repair();
    const NextSongs next = start.next();
    REQUIRE(next.lost);
    CHECK(next.lost->names().size() == 2);
}

namespace {

/// One step of a start fails, or all of them from there on. Each step gets its turn.
void checkThatNoDeletedSongComes(bool isLastGone, bool isOnlyOneCall)
{
    Rig ready;
    ready.save(first, bus, "bus");
    ready.save(first, tram, "tram");
    REQUIRE(ready.start(second).cameByThemselves.size() == 2);
    ready.save(second, car, "car");
    ready.deleteInApp(second, bus);
    if (isLastGone)
        ready.deleteFolder(second.folder);
    ready.disk.restart();
    Rig whole = ready;
    whole.start(third);
    REQUIRE(whole.in(third) == Files{{car, "car"}, {tram, "tram"}});
    for (const DiskResult result : {DiskResult::inUse, DiskResult::unreachable})
        for (int call = 1; call <= whole.disk.calls(); ++call) {
            CAPTURE(call);
            CAPTURE(static_cast<int>(result));
            Rig rig = ready;
            isOnlyOneCall ? rig.disk.failOnly(call, result) : rig.disk.failFrom(call, result);
            const Told told = rig.start(third);
            CAPTURE(rig.disk.call(std::min(call, rig.disk.calls())));
            CHECK(std::ranges::find(told.asked, bus) == told.asked.end());
            CHECK(std::ranges::find(told.askedToBringBack, bus) == told.askedToBringBack.end());
            CHECK(!rig.in(third).contains(bus));
            rig.disk.repair();
            rig.start(third);
            rig.start(third);
            CHECK(rig.in(third) == whole.in(third));
        }
}

} // namespace

// These are two runs, because each of them takes long.
TEST_CASE("at the start: trouble while the last folder is there brings no deleted song from an older one" *
          doctest::test_suite("slow") * doctest::skip())
{
    SUBCASE("with one call") { checkThatNoDeletedSongComes(false, true); }
    SUBCASE("until the app closes") { checkThatNoDeletedSongComes(false, false); }
}

TEST_CASE("at the start: trouble after the last folder is gone brings no deleted song from an older one" *
          doctest::test_suite("slow") * doctest::skip())
{
    SUBCASE("with one call") { checkThatNoDeletedSongComes(true, true); }
    SUBCASE("until the app closes") { checkThatNoDeletedSongComes(true, false); }
}

TEST_CASE("at the start: the note of the last folder cannot be read for a moment, and there are no spare copies")
{
    Rig ready;
    SUBCASE("the drive has a number") {}
    SUBCASE("only the mark says that a folder is there") { ready.disk.driveNumbers.clear(); }
    ready.save(first, bus, "bus");
    ready.save(first, tram, "tram");
    REQUIRE(ready.start(second).cameByThemselves.size() == 2);
    ready.save(second, car, "car");
    ready.deleteInApp(second, bus);
    ready.deleteFolder(spareFolder); // The releases before this one made none.
    ready.disk.restart();
    Rig whole = ready;
    whole.start(third);
    int tries = 0;
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        if (whole.disk.call(call) != "read about-this-folder.txt")
            continue;
        ++tries;
        CAPTURE(call);
        Rig rig = ready;
        rig.disk.failOnly(call, DiskResult::inUse);
        const Told told = rig.start(third);
        CHECK(std::ranges::find(told.asked, bus) == told.asked.end());
        CHECK(!rig.in(third).contains(bus));
        rig.start(third);
        CHECK(rig.in(third) == Files{{car, "car"}, {tram, "tram"}});
    }
    CHECK(tries > 0);
}

TEST_CASE("at the start: a copy of the app in which nothing was saved also knows what was deleted in it")
{
    Rig rig;
    rig.put(documents, bus, "bus");
    rig.put(documents, tram, "tram");
    REQUIRE(UsedFolders(rig.disk, usedFolders).savedIn(documents, documents.at(bus))); // It was started inside a zip.
    CHECK(rig.start(first).cameByThemselves.size() == 2);
    rig.deleteInApp(first, tram);
    CHECK(rig.start(second).cameByThemselves == Names{bus});
    CHECK(rig.in(second) == Files{{bus, "bus"}});
}

TEST_CASE("at the start: to delete a song that is somewhere else does not make the folder one that was used")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.put(second, bus, "bus");
    rig.put(second, tram, "tram");
    CHECK(rig.start(second).isNothing());
    rig.put(moved, tram, "tram");
    SpareCopies spare(rig.disk, spareFolder, second, user);
    SongsAtStart atStart(rig.disk, spare, second, documents, user, usedFolders);
    REQUIRE(atStart.forget(moved.at(tram), checksumOf("tram")));
    const Told told = rig.start(third, Answer::later);
    CHECK(told.cameByThemselves.empty());
    CHECK(told.asked == Names{bus, tram});
}

TEST_CASE("at the start: three releases in a row, and nobody saves anything in the second one")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(first, tram, "tram");
    rig.put(second, bus, "bus"); // Copied by hand.
    rig.put(second, tram, "tram");
    const std::string own = "Songs/Own.rib";
    rig.put(second, own, "own");

    SUBCASE("a song is deleted there in the app")
    {
        CHECK(rig.start(second).isNothing());
        rig.deleteInApp(second, tram);
        CHECK(rig.start(third).cameByThemselves.size() == 2);
        CHECK(rig.in(third) == Files{{bus, "bus"}, {own, "own"}});
    }
    SUBCASE("a song is deleted there in Explorer")
    {
        CHECK(rig.start(second).isNothing());
        rig.disk.takeAway(second.at(tram));
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty()); // Nobody has worked there.
        CHECK(told.asked == Names{bus, own});
        CHECK(rig.in(third) == Files{{bus, "bus"}, {own, "own"}});
    }
    SUBCASE("a song is deleted there in Explorer, and then its drive is out")
    {
        rig.moveFolder(second, onStick);
        CHECK(rig.start(onStick).isNothing());
        rig.disk.takeAway(onStick.at(tram));
        rig.disk.removedDrives = {onStick.folder.parent_path()};
        const Told told = rig.start(third, Answer::later);
        CHECK(told.missing.empty());
        CHECK(told.asked == Names{bus, tram});
        CHECK(told.mayHaveBeenDeletedIn == Names{pathInText(onStick.folder)});
        CHECK(rig.in(third).empty());
    }
    SUBCASE("songs are refused there")
    {
        rig.disk.takeAway(second.at(tram));
        CHECK(rig.start(second, Answer::no).asked == Names{tram});
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{bus, own});
        CHECK(rig.in(third) == Files{{bus, "bus"}, {own, "own"}});
    }
    SUBCASE("somebody wants to decide later there")
    {
        rig.disk.takeAway(second.at(tram));
        CHECK(rig.start(second, Answer::later).asked == Names{tram});
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{bus, own, tram});
        CHECK(rig.in(third) == Files{{bus, "bus"}, {own, "own"}, {tram, "tram"}});
    }
    SUBCASE("somebody saves in the first one again")
    {
        CHECK(rig.start(second).isNothing());
        rig.save(first, car, "car");
        CHECK(rig.start(second, Answer::later).asked == Names{car});
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves == Names{car, bus, tram});
        CHECK(told.asked == Names{own});
    }
}

TEST_CASE("at the start: to begin with the app from inside its zip does not lead to a question")
{
    Rig rig;
    rig.put(documents, bus, "bus");
    CHECK(rig.start(documents).isNothing());
    CHECK(rig.start(first).cameByThemselves == Names{bus});
}

TEST_CASE("at the start: after a No, no later release brings anything without asking")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.put(second, tram, "tram"); // So it has to ask.
    CHECK(rig.start(second, Answer::no).asked == Names{bus});
    CHECK(rig.in(second) == Files{{tram, "tram"}});
    CHECK(rig.start(second).isNothing()); // It does not ask twice.

    SUBCASE("somebody goes on there")
    {
        rig.save(second, car, "car");
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{car, tram});
        CHECK(rig.in(third) == Files{{car, "car"}, {tram, "tram"}});
    }
    SUBCASE("somebody goes back to the old one, so that nobody can tell whether the No still counts")
    {
        rig.save(first, car, "car");
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{car, bus, tram});
        CHECK(rig.in(third) == Files{{bus, "bus"}, {car, "car"}, {tram, "tram"}});
    }
    SUBCASE("somebody goes back to the old one, and the folder with the No is gone")
    {
        rig.save(first, car, "car");
        rig.deleteFolder(second.folder);
        rig.deleteFolder(spareFolder);
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{car, bus});
    }
}

TEST_CASE("at the start: whoever wants to decide later is not asked about an older folder before that")
{
    Rig rig;
    rig.put(documents, bus, "bus");
    rig.put(documents, tram, "tram");
    rig.start(first);
    rig.deleteInApp(first, tram);
    rig.save(first, car, "car");
    rig.put(second, "Songs/Own.rib", "own");
    for (int start = 0; start < 2; ++start) {
        const Told told = rig.start(second, Answer::later);
        CHECK(told.asked.size() == 2);
        CHECK(std::ranges::find(told.asked, tram) == told.asked.end());
        CHECK(rig.in(second).size() == 1);
    }
    CHECK(rig.start(second).asked.size() == 2);
    CHECK(rig.in(second) == Files{{bus, "bus"}, {car, "car"}, {"Songs/Own.rib", "own"}});
}

TEST_CASE("at the start: nothing comes to a stick or into Documents without asking")
{
    Rig rig;
    rig.save(first, bus, "bus");
    CHECK(rig.start(onStick, Answer::later).asked == Names{bus});
    CHECK(rig.start(documents, Answer::later).asked == Names{bus});
    CHECK(rig.in(onStick).empty());
    CHECK(rig.in(documents).empty());
    CHECK(rig.start(onStick).asked == Names{bus});
    CHECK(rig.in(onStick) == Files{{bus, "bus"}});
}

TEST_CASE("at the start: the drive with the last folder is out")
{
    Rig rig;
    rig.put(documents, bus, "bus");
    rig.put(documents, tram, "tram");
    rig.start(onStick); // Asks and brings them.
    rig.deleteInApp(onStick, tram);
    rig.save(onStick, car, "car");
    rig.disk.removedDrives = {onStick.folder.parent_path()};

    SUBCASE("the app says so each time, and brings nothing from an older one")
    {
        for (int start = 0; start < 2; ++start) {
            const Told told = rig.start(first, Answer::later);
            CHECK(told.missing == Names{pathInText(onStick.folder)});
            CHECK(rig.in(first).empty());
        }
        rig.disk.removedDrives.clear();
        CHECK(rig.start(first).cameByThemselves.size() == 2);
        CHECK(rig.in(first) == Files{{bus, "bus"}, {car, "car"}});
    }
    SUBCASE("somebody gives it up, and the app asks before anything comes from an older one")
    {
        Told told = rig.start(first, Answer::no);
        CHECK(told.cameByThemselves.empty());
        CHECK(told.asked == Names{bus, tram});
        CHECK(told.mayHaveBeenDeletedIn == Names{pathInText(onStick.folder)});
        CHECK(rig.in(first).empty());
        rig.disk.removedDrives.clear();
        told = rig.start(first);
        CHECK(std::ranges::find(told.asked, car) != told.asked.end());
        CHECK(rig.in(first).at(car) == "car");
    }
}

TEST_CASE("at the start: a No about a folder whose drive is out counts for that folder, and not for its path")
{
    Rig rig;
    const auto drive = onStick.folder.parent_path();
    rig.disk.driveNumbers[drive] = "4711";
    rig.save(onStick, bus, "bus");
    rig.disk.removedDrives = {drive};
    REQUIRE(rig.start(first, Answer::no).missing == Names{pathInText(onStick.folder)});
    REQUIRE(rig.start(first).isNothing());
    rig.disk.removedDrives.clear();

    SUBCASE("the stick gets another letter, and the app is started there")
    {
        const HomeOfSongs otherLetter{fs::path("/") / "f" / "App"};
        rig.moveFolder(onStick, otherLetter);
        rig.disk.driveNumbers = {{otherLetter.folder.parent_path(), "4711"}};
        rig.start(otherLetter, Answer::later);
        rig.disk.removedDrives = {drive, otherLetter.folder.parent_path()};
        REQUIRE(UsedFolders(rig.disk, usedFolders).newestFirst().value().back().home.folder == otherLetter.folder);
        CHECK(rig.start(first).isNothing());
        CHECK(rig.start(second, Answer::later).missing.empty());
    }
    SUBCASE("another stick had the letter for a while, and songs were saved on it")
    {
        rig.deleteFolder(onStick.folder);
        rig.disk.driveNumbers[drive] = "815";
        rig.makeFolder(onStick.folder);
        rig.save(onStick, tram, "tram");
        rig.disk.removedDrives = {drive};
        CHECK(rig.start(first).missing == Names{pathInText(onStick.folder)});
    }
}

TEST_CASE("at the start: the stick has another letter now, and the last copy of the app was never started there")
{
    const fs::path drive = onStick.folder.parent_path();
    const fs::path now = fs::path("/") / "f";
    const HomeOfSongs old{now / "App"};
    const HomeOfSongs next{now / "App 2"};
    Rig rig;
    rig.disk.driveNumbers[drive] = "4711";
    rig.save(onStick, bus, "bus");
    rig.save(onStick, tram, "tram");
    rig.deleteInApp(onStick, tram);
    rig.moveFolder(onStick, old);
    rig.makeFolder(next.folder);
    rig.disk.removedDrives = {drive};
    rig.disk.driveNumbers = {{computer, "computer"}, {now, "4711"}};

    SUBCASE("a new copy on the same stick")
    {
        const Told told = rig.start(next);
        CHECK(told.missing.empty());
        CHECK(told.cameByThemselves == Names{bus});
        CHECK(rig.in(next) == Files{{bus, "bus"}});
        CHECK(rig.in(old) == Files{{bus, "bus"}});
        CHECK(rig.start(next).isNothing());
    }
    SUBCASE("another folder is in its place there")
    {
        rig.disk.files.erase(noteIn(old.folder));
        REQUIRE(!giveMark(rig.disk, old.folder).empty());
        CHECK(rig.start(next, Answer::later).missing == Names{pathInText(onStick.folder)});
    }
    SUBCASE("it is another stick with the same folder")
    {
        rig.disk.driveNumbers[now] = "815";
        CHECK(rig.start(next, Answer::later).missing == Names{pathInText(onStick.folder)});
    }
    SUBCASE("a new copy on the computer cannot know the letter")
    {
        CHECK(rig.start(first, Answer::later).missing == Names{pathInText(onStick.folder)});
    }
}

TEST_CASE("at the start: another stick has the letter now")
{
    Rig rig;
    rig.put(documents, tram, "tram");
    rig.start(onStick);
    rig.deleteInApp(onStick, tram);
    rig.save(onStick, bus, "bus");
    rig.deleteFolder(onStick.folder);
    rig.put(onStick, "Songs/Stranger.rib", "stranger");
    REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
    const Told told = rig.start(first);
    CHECK(told.cameByThemselves.empty());
    CHECK(told.asked == Names{tram});
    CHECK(told.mayHaveBeenDeletedIn == Names{pathInText(onStick.folder)});
    CHECK(!rig.in(first).contains("Songs/Stranger.rib"));
}

TEST_CASE("at the start: the last folder is gone")
{
    Rig rig;
    for (const auto& [name, contents] : Files{{bus, "bus"}, {tram, "tram"}, {bass, "bass"}})
        rig.put(documents, name, contents);
    rig.start(first);
    rig.deleteInApp(first, tram);
    rig.save(first, car, "car");

    SUBCASE("its spare copies come back, and what was deleted there stays away")
    {
        rig.deleteFolder(first.folder);
        const Told told = rig.start(second);
        CHECK(told.askedToBringBack.size() == 3);
        CHECK(told.asked.empty());
        CHECK(told.cameByThemselves.empty());
        CHECK(rig.in(second) == Files{{bus, "bus"}, {car, "car"}, {bass, "bass"}});
        CHECK(rig.start(second).isNothing());
        CHECK(rig.start(third).cameByThemselves.size() == 3);
        CHECK(rig.in(third) == rig.in(second));
    }
    SUBCASE("a new copy of the app is in its place")
    {
        rig.deleteFolder(first.folder);
        rig.makeFolder(first.folder);
        CHECK(rig.start(first).askedToBringBack.size() == 3);
        CHECK(rig.in(first) == Files{{bus, "bus"}, {car, "car"}, {bass, "bass"}});
        CHECK(rig.start(first).isNothing());
    }
    SUBCASE("somebody decides later, and hears nothing of the older songs")
    {
        rig.deleteFolder(first.folder);
        for (int start = 0; start < 2; ++start) {
            const Told told = rig.start(second, Answer::later);
            CHECK(told.askedToBringBack.size() == 3);
            CHECK(told.asked.empty());
            CHECK(rig.in(second).empty());
        }
    }
    SUBCASE("somebody deletes the copies, and the app always asks from then on")
    {
        rig.deleteFolder(first.folder);
        CHECK(rig.start(second, Answer::no).askedToBringBack.size() == 3);
        CHECK(rig.in(second).empty());
        rig.put(documents, "Songs/New.rib", "new");
        CHECK(rig.start(second).asked == Names{"Songs/New.rib"});
    }
    SUBCASE("there are no spare copies, so nobody knows any more what was deleted there")
    {
        rig.deleteFolder(first.folder);
        rig.deleteFolder(spareFolder);
        for (const HomeOfSongs& home : {second, first}) { // Also when the new copy is in its place.
            rig.makeFolder(home.folder);
            const Told told = rig.start(home, Answer::later);
            CHECK(told.cameByThemselves.empty());
            CHECK(told.asked.size() == 3);
            CHECK(told.mayHaveBeenDeletedIn == Names{pathInText(first.folder)});
        }
    }
    SUBCASE("only its Songs folder is gone, and the app asks about that first")
    {
        rig.start(second);
        rig.save(second, bus, "bus with a roof");
        rig.deleteFolder(first.at("Songs"));
        CHECK(rig.start(first, Answer::later).askedToBringBack == Names{car}); // Somebody has changed the other one.
        const Told told = rig.start(first);
        CHECK(told.askedToBringBack == Names{car});
        CHECK(told.asked == Names{bus});
        CHECK(rig.in(first) == Files{{bus, "bus with a roof"}, {car, "car"}, {bass, "bass"}});
        CHECK(rig.hasSpareCopyOf("bus")); // The app removes no copy by itself.
    }
}

TEST_CASE("at the start: somebody has moved the last folder")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(second, tram, "tram"); // Used after the other one.
    rig.moveFolder(first, moved);
    SUBCASE("and has started the app there")
    {
        CHECK(rig.start(moved, Answer::later).askedToBringBack.empty());
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves == Names{tram}); // To look into the other one does not make it the last one.
        CHECK(told.asked == Names{bus});
        CHECK(told.askedToBringBack.empty());
        CHECK(rig.in(third) == Files{{bus, "bus"}, {tram, "tram"}});
    }
    SUBCASE("and nobody has started the app there, so there are only the spare copies")
    {
        const Told told = rig.start(third);
        CHECK(told.cameByThemselves == Names{tram});
        CHECK(told.askedToBringBack == Names{bus});
        CHECK(rig.in(third) == Files{{bus, "bus"}, {tram, "tram"}});
    }
}

namespace {

/// The second one is in a folder of its own.
void checkRulesFor(const std::string& name, const std::string& inSubfolder)
{
    Rig rig;
    rig.put(documents, name, "from Documents");
    rig.start(first);
    rig.save(first, name, "one");
    rig.save(first, inSubfolder, "two");
    const Files both{{name, "one"}, {inSubfolder, "two"}};
    const std::string fileName = textOf(fs::path(inSubfolder).filename());

    SUBCASE("the same content comes once, whatever its name is")
    {
        const std::string other = name.substr(0, name.find('/')) + "/Other" + name.substr(name.rfind('.'));
        rig.put(second, other, "one");
        const Told told = rig.start(second);
        CHECK((told.asked.empty() ? told.cameByThemselves : told.asked) == Names{inSubfolder});
        CHECK(rig.in(second) == Files{{other, "one"}, {inSubfolder, "two"}});
    }
    SUBCASE("what cannot be read is told, and comes later")
    {
        rig.disk.failEvery("read", fileName, DiskResult::notAllowed);
        CHECK(rig.start(second).missing.size() == 1);
        CHECK(rig.in(second) == Files{{name, "one"}});
        rig.disk.repair();
        CHECK(rig.start(second).missing.empty());
        CHECK(rig.in(second) == both);
    }
    SUBCASE("the folder has moved, and nothing comes twice")
    {
        rig.start(second);
        rig.deleteInApp(second, name);
        rig.moveFolder(first, moved);
        CHECK(rig.start(moved).isNothing());
        rig.save(moved, name, "one with more");
        CHECK(rig.start(second).asked == Names{name});
        CHECK(rig.in(second) == Files{{name, "one with more"}, {inSubfolder, "two"}});
    }
    SUBCASE("another stick with the same letter")
    {
        rig.start(onStick);
        rig.save(onStick, name, "from the stick");
        rig.deleteFolder(onStick.folder);
        rig.put(onStick, name, "from a stranger");
        REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
        CHECK(rig.start(second).cameByThemselves.empty());
        CHECK(rig.in(second) == both); // From the first one, after a question.
    }
    SUBCASE("three releases, with a change and a deletion in the second one")
    {
        rig.start(second);
        rig.save(second, name, "one with more");
        rig.deleteInApp(second, inSubfolder);
        CHECK(rig.start(third).asked.empty());
        CHECK(rig.in(third) == Files{{name, "one with more"}});
    }
    CHECK(rig.in(documents) == Files{{name, "from Documents"}});
}

} // namespace

TEST_CASE("at the start: own sounds and presets follow the same rules as songs")
{
    SUBCASE("songs")
    {
        checkRulesFor(bus, car);
    }
    SUBCASE("own sounds")
    {
        checkRulesFor(bass, "Sounds/Soft/Air.bit");
    }
    SUBCASE("presets for effects")
    {
        checkRulesFor("Effects/Delay/Deep.pedal", "Effects/Delay/Soft/Air.pedal");
    }
}

TEST_CASE("at the start: a folder in use that has lost its note is asked about")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.disk.files.erase(noteIn(first.folder));
    const Told told = rig.start(second);
    CHECK(told.cameByThemselves.empty());
    CHECK(told.askedToBringBack.empty());
    CHECK(told.asked == Names{bus});
    CHECK(rig.in(second) == Files{{bus, "bus"}});
}

TEST_CASE("at the start: an earlier start has not finished")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(first, tram, "tram");
    rig.put(documents, car, "car");
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    CHECK(rig.start(second).missing.size() == 1);
    rig.disk.repair();
    CHECK(rig.in(second) == Files{{bus, "bus"}});

    SUBCASE("the next one goes on") {}
    SUBCASE("something was saved in another folder meanwhile")
    {
        rig.save(third, "Songs/New.rib", "new");
    }
    SUBCASE("somebody has moved that folder and started the app there")
    {
        rig.moveFolder(first, moved);
        CHECK(rig.start(moved, Answer::later).cameByThemselves.empty());
    }
    SUBCASE("that folder is gone, and its spare copies come without another question")
    {
        rig.deleteFolder(first.folder);
        const Told told = rig.start(second, Answer::later);
        CHECK(told.askedToBringBack.empty());
    }
    const Told told = rig.start(second);
    CHECK(told.askedToBringBack.empty());
    CHECK(told.asked.back() == car);
    CHECK(rig.in(second).at(tram) == "tram");
    CHECK(rig.in(second).at(car) == "car");
    CHECK(rig.start(second).isNothing());
}

TEST_CASE("at the start: a spare copy that nobody can read does not hold up the songs of an older folder")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(second, tram, "tram");
    rig.deleteFolder(second.folder);
    rig.disk.failEvery("read", "Tram", DiskResult::failed);
    CHECK(rig.start(third).askedToBringBack.empty());
    CHECK(rig.in(third) == Files{{bus, "bus"}});
    rig.disk.repair();
    CHECK(rig.start(third).askedToBringBack == Names{tram});
    CHECK(rig.in(third) == Files{{bus, "bus"}, {tram, "tram"}});
}

TEST_CASE("at the start: a spare copy cannot be read, and what was deleted there does not come from an older folder")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(first, tram, "tram");
    CHECK(rig.start(second).cameByThemselves.size() == 2);
    rig.save(second, car, "car");
    rig.deleteInApp(second, bus);
    rig.deleteFolder(second.folder);
    rig.disk.failEvery("read", "Car", DiskResult::failed);
    const Told told = rig.start(third);
    CHECK(std::ranges::count(told.cameByThemselves, bus) == 0);
    CHECK(!rig.in(third).contains(bus));
    rig.disk.repair();
    rig.start(third);
    CHECK(!rig.in(third).contains(bus));
    CHECK(rig.in(third) == Files{{tram, "tram"}, {car, "car"}});
}

TEST_CASE("at the start: a file that nobody could ever read is gone")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.save(first, tram, "tram");
    rig.disk.failEvery("read", "Tram", DiskResult::notAllowed);
    CHECK(rig.start(second).missing.size() == 1);
    CHECK(rig.in(second) == Files{{bus, "bus"}});
    rig.disk.repair();
    rig.disk.takeAway(first.at(tram));
    CHECK(rig.start(second).gone == Names{tram});
    CHECK(rig.start(second).isNothing()); // It says so once.
}

TEST_CASE("at the start: the list of used folders cannot be read, and that is not the same as no folder")
{
    for (const DiskResult why : {DiskResult::inUse, DiskResult::notAllowed, DiskResult::failed}) {
        CAPTURE(static_cast<int>(why));
        Rig rig;
        rig.save(first, bus, "bus");
        const std::string list = *rig.disk.at(usedFolders);
        rig.disk.failEvery("read", "used-folders", why);
        SpareCopies spare(rig.disk, spareFolder, second, user);
        SongsAtStart start(rig.disk, spare, second, documents, user, usedFolders);
        for (int tries = 0; tries < 2; ++tries) { // Somebody chooses Try again.
            const NextSongs next = start.next();
            REQUIRE(next.unreadableList);
            CHECK(next.unreadableList->file == usedFolders);
            CHECK(next.unreadableList->why == why);
            CHECK(!next.lost);
            CHECK(!next.elsewhere);
        }
        // Nobody writes a new list over it.
        CHECK(!UsedFolders(rig.disk, usedFolders).savedIn(second, second.at(bus)));
        CHECK(!UsedFolders(rig.disk, usedFolders).isInUse(second));
        CHECK(!UsedFolders(rig.disk, usedFolders).saidNo(second));
        CHECK(!UsedFolders(rig.disk, usedFolders).isHere(second));
        CHECK(*rig.disk.at(usedFolders) == list);
        rig.disk.repair();
        CHECK(start.next().elsewhere); // Try again helps now, or the next start does it.
        CHECK(rig.start(second).cameByThemselves == Names{bus});
    }
}

TEST_CASE("at the start: a list about the spare copies cannot be read, and the app says so and brings nothing")
{
    for (const std::string& list : {std::string("given-up"), std::string("homes")}) {
        CAPTURE(list);
        Rig rig;
        rig.save(first, bus, "bus");
        rig.save(first, tram, "tram");
        rig.deleteInApp(first, tram);
        REQUIRE(rig.disk.has(spareFolder / list));
        rig.disk.failEvery("read", list, DiskResult::inUse);
        SpareCopies spare(rig.disk, spareFolder, second, user);
        const NextSongs next = SongsAtStart(rig.disk, spare, second, documents, user, usedFolders).next();
        REQUIRE(next.unreadableList);
        CHECK(next.unreadableList->file == spareFolder / list);
        CHECK(!next.lost);
        CHECK(!next.elsewhere);
        CHECK(rig.in(second).empty());
        rig.disk.repair();
        CHECK(rig.start(second).cameByThemselves == Names{bus});
    }
}

TEST_CASE("at the start: another program has the list of used folders only for a moment, and nobody is told")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.disk.failEvery("read", "used-folders", DiskResult::inUse);
    bool hasWaited = false;
    rig.disk.whileWaiting = [&] {
        hasWaited = true;
        rig.disk.repair();
    };
    CHECK(rig.start(second).cameByThemselves == Names{bus});
    CHECK(hasWaited);
}

/// On Windows, the answer is the same for a folder that is not there and for a drive that is out.
TEST_CASE("at the start: no folder for lost songs is none, and one that cannot be reached is not none")
{
    Rig rig;
    rig.save(first, bus, "bus");
    REQUIRE(!rig.disk.folders.contains(spareFolder / "lost"));
    SUBCASE("there is none")
    {
        const Told told = rig.start(second);
        CHECK(told.cameByThemselves == Names{bus});
        CHECK(told.missing.empty());
    }
    SUBCASE("nobody can say whether there is one, but only when the app looks for the lost songs")
    {
        SpareCopies spare(rig.disk, spareFolder, second, user);
        SongsAtStart start(rig.disk, spare, second, documents, user, usedFolders);
        int looks = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "list folders" && path == spareFolder / "lost" && ++looks == 2)
                rig.disk.failEvery("look", "lost", DiskResult::unreachable);
        };
        const NextSongs next = start.next();
        rig.disk.beforeCall = {};
        REQUIRE(looks > 1);
        CHECK(next.unreadableList);
        CHECK(!next.elsewhere);
    }
}

TEST_CASE("at the start: the folder with the list of used folders cannot be reached")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        rig.disk.repair();
        if ((kind == "read" || kind == "look") && path == usedFolders)
            rig.disk.failEvery("", "used-folders", DiskResult::unreachable);
    };
    SpareCopies spare(rig.disk, spareFolder, second, user);
    SongsAtStart start(rig.disk, spare, second, documents, user, usedFolders);
    CHECK(start.next().unreadableList);
    rig.disk.beforeCall = {};
}

TEST_CASE("at the start: what was to come back is not needed any more, and the other folders keep their turn")
{
    Rig rig;
    rig.put(documents, tram, "tram"); // In the oldest release.
    CHECK(rig.start(first).cameByThemselves == Names{tram});
    rig.deleteInApp(first, tram);
    rig.save(first, car, "car");
    rig.save(moved, bus, "bus");
    rig.deleteFolder(moved.folder);
    rig.disk.failEvery("make file", "Bus", DiskResult::full);
    CHECK(rig.start(third).askedToBringBack == Names{bus}); // Somebody says yes, and it cannot come yet.
    rig.disk.repair();
    REQUIRE(folderNoteFromText(rig.disk.at(noteIn(third.folder)).value_or("")).unfinished);
    rig.deleteFolder(spareFolder / "lost"); // Another open copy of the app has the answer Delete the copies.
    const Told told = rig.start(third);
    CHECK(std::ranges::count(told.asked, tram) == 0);
    CHECK(std::ranges::count(told.cameByThemselves, tram) == 0);
    CHECK(!rig.in(third).contains(tram));
    CHECK(rig.in(third).contains(car));
}

TEST_CASE("at the start: another copy of the app is at work")
{
    Rig rig;
    rig.save(first, bus, "bus");
    rig.start(first);
    for (const fs::path& lock : {spareFolder / "lock", user.places / "bringing"}) {
        CAPTURE(textOf(lock.filename()));
        std::unique_ptr<FolderLock> other;
        REQUIRE(rig.disk.lock(lock, other) == DiskResult::done);
        CHECK(rig.start(second).wasAnotherAtWork);
        CHECK(rig.in(second).empty());
    }
    CHECK(rig.start(second).cameByThemselves == Names{bus});
}

TEST_CASE("at the start: the app cannot note the answer No")
{
    for (const std::string file : {"about", "used"}) { // Here, or for the next copy of the app.
        CAPTURE(file);
        Rig rig;
        rig.save(first, bus, "bus");
        rig.put(second, tram, "tram");
        SpareCopies spare(rig.disk, spareFolder, second, user);
        SongsAtStart start(rig.disk, spare, second, documents, user, usedFolders);
        const auto isAsked = [&] {
            const NextSongs next = start.next();
            return next.elsewhere && next.elsewhere->next == SongsElsewhere::Next::ask;
        };
        REQUIRE(isAsked());
        const SongsElsewhere shown = start.next().elsewhere.value();
        for (const char* kind : {"make file", "append"})
            rig.disk.failEvery(kind, file, DiskResult::full);
        CHECK(start.leaveThere(shown).notNoted);
        rig.disk.repair();
        CHECK(isAsked());
        CHECK(!start.leaveThere(shown).notNoted);
        CHECK(!isAsked());
        CHECK(rig.start(third).asked == Names{tram});
    }
}

namespace {

/// Two older releases, one of which is gone, and Documents. Everything has a name that the new copy has as well.
void prepareAll(Rig& rig)
{
    rig.put(documents, bus, "bus from Documents");
    rig.put(documents, bass, "bass from Documents");
    rig.save(first, bus, "bus from the first");
    rig.save(first, car, "car from the first");
    rig.save(first, bass, "bass from the first");
    rig.save(second, bus, "bus from the second");
    rig.save(second, bass, "bass from the second");
    rig.deleteFolder(first.folder);
    rig.put(third, bus, "own bus");
    rig.put(third, bass, "own bass");
    rig.disk.restart();
}

const Names all{"bass from Documents", "bass from the first", "bass from the second", "bus from Documents",
                "bus from the first",  "bus from the second", "car from the first",   "own bass",
                "own bus"};

/// The steps that change something. Between two of them the drive stays the same.
std::set<int> changesOf(const FakeDisk& disk)
{
    std::set<int> steps;
    for (const auto& [step, moment] : disk.stops())
        steps.insert(step);
    return steps;
}

/// Whatever has happened: nothing was replaced or lost, and the next start brings the rest.
void checkAll(Rig& rig)
{
    CHECK(rig.in(third).at(bus) == "own bus");
    CHECK(rig.in(third).at(bass) == "own bass");
    CHECK(rig.in(documents) == Files{{bus, "bus from Documents"}, {bass, "bass from Documents"}});
    CHECK(rig.in(second) == Files{{bus, "bus from the second"}, {bass, "bass from the second"}});
    for (const auto& [name, contents] : rig.in(third)) // No half file has the name of a song or a sound.
        CHECK(std::ranges::find(all, contents) != all.end());
    CHECK(rig.start(third).missing.empty());
    CHECK(contentsOf(rig.in(third)) == all);
    CHECK(rig.start(third).isNothing());
}

} // namespace

TEST_CASE("at the start: the app is stopped at every step" * doctest::test_suite("slow") * doctest::skip())
{
    Rig ready;
    prepareAll(ready);
    Rig whole = ready;
    whole.start(third);
    for (const auto& [step, moment] : whole.disk.stops()) {
        CAPTURE(step);
        Rig rig = ready;
        rig.disk.stopAt(step, moment);
        CHECK_THROWS_AS(rig.start(third), Stopped);
        rig.disk.restart();
        rig.disk.killApp();
        checkAll(rig);
    }
    checkAll(whole);
}

TEST_CASE("at the start: the drive is full from any step on" * doctest::test_suite("slow") * doctest::skip())
{
    Rig ready;
    prepareAll(ready);
    Rig whole = ready;
    whole.start(third);
    for (const int step : changesOf(whole.disk)) {
        CAPTURE(step);
        Rig rig = ready;
        rig.disk.failFrom(step, DiskResult::full);
        rig.start(third);
        rig.disk.repair();
        checkAll(rig);
    }
}

TEST_CASE("at the start: the drive is gone from any step on" * doctest::test_suite("slow") * doctest::skip())
{
    Rig ready;
    prepareAll(ready);
    Rig whole = ready;
    whole.start(third);
    const int steps = whole.disk.calls();
    const std::set<int> changes = changesOf(whole.disk);
    for (int step = 1; step <= steps; ++step) {
        CAPTURE(step);
        Rig rig = ready;
        rig.disk.failFrom(step, DiskResult::unreachable);
        rig.start(third);
        rig.disk.repair();
        if (step == 1 || changes.contains(step - 1))
            checkAll(rig); // Between two changes the drive goes with the same on it.
    }
}

namespace {

void workWithFourCopies(unsigned firstSeed, unsigned lastSeed)
{
    const std::vector<HomeOfSongs> homes{first, second, third, documents};
    const Names names{bus, tram, car, bass};
    for (unsigned seed = firstSeed; seed <= lastSeed; ++seed) {
        CAPTURE(seed);
        std::mt19937 random(seed);
        const auto pick = [&](const auto& from) -> const auto& { return from[random() % from.size()]; };
        Rig rig;
        std::set<std::string> givenUp; // Somebody has deleted them or saved over them, in any of the copies.
        std::map<fs::path, std::set<std::string>> deletedIn;
        fs::path lastWorkedIn;
        for (int turn = 0; turn < 12; ++turn) {
            CAPTURE(turn);
            const HomeOfSongs& home = pick(homes);
            const fs::path file = home.at(pick(names));
            std::map<fs::path, std::string> before;
            for (const HomeOfSongs& each : homes)
                for (const auto& [name, contents] : rig.in(each))
                    before[each.at(name)] = contents;
            const Names wereHere = contentsOf(rig.in(home));
            const Told told = rig.start(home); // Nobody can do anything before that.
            CHECK(told.missing.empty());
            CHECK(rig.start(home).isNothing());
            const Names here = contentsOf(rig.in(home));
            for (const auto& [old, contents] : before) {
                CHECK(rig.disk.at(old) == contents);
                CHECK((givenUp.contains(contents) || std::ranges::find(here, contents) != here.end()));
            }
            for (const std::string& contents : deletedIn[home.folder])
                CHECK(std::ranges::find(here, contents) == here.end());
            for (const std::string& contents : deletedIn[lastWorkedIn]) // From whatever folder.
                CHECK(std::ranges::count(here, contents) <= std::ranges::count(wereHere, contents));

            const std::optional<std::string> old = rig.disk.at(file);
            if (old)
                givenUp.insert(*old);
            const std::string name = Rig::nameIn(file, home.folder);
            const std::optional<std::string> elsewhere = rig.disk.at(pick(homes).at(name));
            if (elsewhere && random() % 4 == 0) { // By hand. Then somebody only plays them.
                rig.put(home, name, *elsewhere);
                for (auto& [folder, contents] : deletedIn)
                    contents.erase(*elsewhere);
                rig.start(home, Answer::later);
                continue;
            }
            if (old && random() % 3 == 0) {
                deletedIn[home.folder].insert(*old);
                rig.deleteInApp(home, name);
            } else {
                rig.save(home, name, "saved in turn " + std::to_string(turn));
            }
            lastWorkedIn = home.folder;
        }
    }
}

} // namespace

TEST_CASE("at the start: whatever people do with four copies of the app, no song is lost and none comes back" *
          doctest::test_suite("slow") * doctest::skip())
{
    workWithFourCopies(1, 150);
}

TEST_CASE("at the start: more of whatever people do with four copies: no song is lost and none comes back" *
          doctest::test_suite("slow") * doctest::skip())
{
    workWithFourCopies(151, 300);
}
