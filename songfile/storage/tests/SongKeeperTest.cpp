#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FolderReader.h"
#include "songfile/storage/LeftCopies.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::TestApp;

namespace {

namespace fs = std::filesystem;
using Kind = KeeperTrouble::Kind;
using Lane = TestApp::Lane;
using Names = std::vector<std::string>;

const fs::path desktop = fs::path("/") / "desktop";
const fs::path stick = fs::path("/") / "stick";
const fs::path song = desktop / "Song.rib";
const fs::path onStick = stick / "Song.rib";

struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"), desktop, stick, fs::path("/") / "private"};
        app.emplace(disk);
        app->open("New song");
    }
    /// The app still uses the disk while it closes, when the test's own variables are gone.
    ~Rig() { disk.beforeCall = {}; }

    SongKeeper& keeper() { return *app->keeper; }
    bool dot() { return keeper().hasUnsavedChanges(); }
    Names offered() const { return TestApp::offeredAfterKilling(disk); }
    /// The recovery copies that are on the disk.
    std::vector<fs::path> copies() const
    {
        auto files = disk.filesIn(TestApp::privateFolder);
        std::erase_if(files, [](const fs::path& file) { return file.extension() != ".song"; });
        return files;
    }
    /// The places that the person has heard of, because there may be unsaved work that the app cannot read.
    std::vector<fs::path> toldNotReadable() const
    {
        std::vector<fs::path> places;
        for (const KeeperTrouble& trouble : app->troubles)
            if (trouble.kind == Kind::workNotReadable && !trouble.error.message.empty())
                places.insert(places.end(), trouble.save.leftThere.begin(), trouble.save.leftThere.end());
        return places;
    }
    /// Everything goes on, but the drive for the song takes this long.
    void workWithoutSaves(int seconds)
    {
        for (int second = 0; second < seconds; ++second) {
            app->now += std::chrono::seconds(1);
            keeper().tick();
            while (app->step(Lane::copies) || app->step(Lane::screen)) {
            }
        }
    }
    /// As soon as the song's file holds this song, nobody can read it.
    void blockOnceItHolds(const std::string& name)
    {
        disk.beforeCall = [this, name, isBlocked = false](const std::string& kind, const fs::path& path) mutable {
            if (isBlocked || kind != "look" || path != song || songIn(disk, song) != name)
                return;
            isBlocked = true;
            disk.failEvery("read", "Song.rib", DiskResult::inUse);
        };
    }
    /// The app is gone from one moment to the next, and starts again.
    void killAndStart(const SoundRules& rules = test::synthRules())
    {
        for (const auto& path : disk.filesIn(TestApp::privateFolder))
            before[path] = disk.files[path];
        const auto folders = disk.folders;
        app.reset();
        for (const auto& [path, file] : before)
            disk.files[path] = file;
        disk.folders = folders;
        before.clear();
        app.emplace(disk, fs::path{}, UserFolders{}, rules);
    }

    FakeDisk disk;
    std::optional<TestApp> app;
    std::map<fs::path, test::FakeFile> before;
};

/// The dot shows, and song A is in the file.
struct SavedRig : Rig {
    SavedRig()
    {
        app->change("A");
        REQUIRE(app->save(song).saved);
    }
};

/// The app was killed with a copy of B that it could not delete, and a newer one of C.
struct TwoCopies : SavedRig {
    TwoCopies()
    {
        app->change("B");
        app->wait(8);
        disk.failEvery("remove", "copy-", DiskResult::inUse);
        app->change("C");
        app->wait(8);
        killAndStart();
        disk.repair();
        const auto both = copies();
        REQUIRE(both.size() == 2);
        newer = songIn(disk, both[0]) == "C" ? both[0] : both[1];
        REQUIRE(songIn(disk, newer) == "C");
    }

    fs::path newer;
};

} // namespace

TEST_CASE("unsaved dot: it appears after a change, and goes after a save and when undo reaches the saved song")
{
    Rig rig;
    CHECK(!rig.dot());
    CHECK(rig.keeper().file().empty());
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    rig.app->change("A");
    CHECK(rig.dot());
    CHECK(rig.app->save(song).saved);
    CHECK(!rig.dot());
    CHECK(rig.keeper().file() == song);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(songIn(rig.disk, song) == "A");

    rig.app->change("B");
    rig.app->wait(8);
    CHECK(rig.dot());
    rig.app->change("A");
    CHECK(rig.dot()); // Until the recovery copy is gone.
    rig.app->finishAll();
    CHECK(!rig.dot());
    CHECK(rig.offered().empty());
}

TEST_CASE("recovery copies are at most 10 seconds behind while a person works without a break")
{
    Rig rig;
    for (int second = 0; second < 60; ++second) {
        rig.app->change(std::to_string(second));
        rig.app->wait(1);
        if (second < 10)
            continue;
        const Names offered = rig.offered();
        REQUIRE(offered.size() == 1);
        CHECK(std::stoi(offered[0]) >= second - 10);
    }
    const auto files = rig.disk.filesIn(TestApp::privateFolder);
    CHECK(std::ranges::count_if(files, [](const fs::path& file) { return file.extension() == ".song"; }) == 1);
}

TEST_CASE("every file has the names that kept sounds have at that moment, and those are no change of the song")
{
    std::string name = "Snare";
    Rig rig;
    rig.keeper().asWritten = [&name](const SongState& now) {
        Song written = *now;
        const Instrument& first = written.instruments.at(0);
        written.origins = std::vector{SoundOrigin{first.sound, first.origin, SoundOrigin::Place::own, name}};
        return std::make_shared<const Song>(std::move(written));
    };
    const auto nameIn = [&rig](const fs::path& file) {
        const auto opened = songFromText(rig.disk.at(file).value_or(""), test::synthRules());
        REQUIRE(opened);
        const Song& found = opened.value().song;
        return found.originOf(found.instruments.at(0)).name;
    };
    rig.app->change("A");
    rig.app->wait(8);
    REQUIRE(rig.copies().size() == 1);
    CHECK(nameIn(rig.copies().front()) == "Snare");

    name = "Crack";
    CHECK(rig.app->save(song).saved);
    CHECK(nameIn(song) == "Crack");
    CHECK(!rig.dot());
    name = "Boom";
    rig.app->wait(60);
    CHECK(!rig.dot());
    const fs::path exported = desktop / "Copy.rib";
    CHECK(rig.app->saveCopy(exported).saved);
    CHECK(nameIn(exported) == "Boom");
    CHECK(nameIn(song) == "Crack");
}

TEST_CASE("no copy is written while nothing changes")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    const int before = rig.disk.calls();
    rig.app->wait(60);
    CHECK(rig.disk.calls() == before);
}

TEST_CASE("late save: the file holds what was on the screen when Save was chosen")
{
    SavedRig rig;
    rig.app->change("B");
    bool answered = false;
    rig.keeper().save(song, {}, [&](const SaveEnd& end) { answered = end.saved; });
    CHECK(rig.keeper().isSaving());
    rig.app->change("C");
    rig.workWithoutSaves(10);
    CHECK(rig.offered() == Names{"C"});
    CHECK(!answered);
    rig.app->finishAll();
    CHECK(answered);
    CHECK(songIn(rig.disk, song) == "B");
    CHECK(rig.dot());
    CHECK(rig.offered() == Names{"C"});

    CHECK(rig.app->save(song).saved);
    CHECK(songIn(rig.disk, song) == "C");
    CHECK(!rig.dot());
    CHECK(rig.offered().empty());
}

TEST_CASE("undo to an older copy during a slow save")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    rig.app->change("C");
    rig.keeper().save(song, {}, [](const SaveEnd&) {});
    rig.app->change("B");
    rig.workWithoutSaves(10);
    rig.app->finishAll();
    // The save has dropped the first copy of B, but by then there is another one.
    CHECK(songIn(rig.disk, song) == "C");
    CHECK(rig.offered() == Names{"B"});
}

TEST_CASE("undo during a save")
{
    SavedRig rig;
    rig.app->change("B");
    rig.keeper().save(song, {}, [](const SaveEnd&) {});
    rig.app->change("A");
    CHECK(rig.dot());
    rig.app->finishAll();
    CHECK(songIn(rig.disk, song) == "B");
    CHECK(rig.dot());
    rig.app->wait(8);
    CHECK(rig.offered() == Names{"A"});
}

TEST_CASE("two saves in a row, the second before the first one has ended")
{
    SavedRig rig;
    std::vector<bool> saved;
    rig.app->change("B");
    rig.keeper().save(song, {}, [&](const SaveEnd& end) { saved.push_back(end.saved); });
    rig.app->change("C");
    rig.keeper().save(song, {}, [&](const SaveEnd& end) { saved.push_back(end.saved); });
    rig.app->finishAll();
    CHECK(saved == std::vector{true, true});
    CHECK(songIn(rig.disk, song) == "C");
    CHECK(!rig.dot());
}

TEST_CASE("Don't save, and deleting fails")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    REQUIRE(rig.offered() == Names{"B"});
    rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
    CHECK(!rig.app->dropCopies());
    CHECK(rig.dot());
    CHECK(rig.offered() == Names{"B"});

    rig.disk.repair();
    CHECK(rig.app->dropCopies());
    rig.app->open("Another song");
    CHECK(!rig.dot());
    CHECK(rig.offered().empty());
}

TEST_CASE("Don't save, and then the song stays open after all: it has a copy again, without an edit")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    CHECK(rig.app->dropCopies());
    rig.app->wait(8);
    CHECK(rig.offered().empty());
    rig.keeper().songChanged(rig.keeper().songToExport().song);
    rig.app->wait(8);
    CHECK(rig.dot());
    CHECK(rig.offered() == Names{"B"});
}

TEST_CASE("Close anyway: the next song has no dot, and the copy goes as soon as that works")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
    CHECK(!rig.app->dropCopies());
    rig.app->open("Another song");
    CHECK(!rig.dot());
    rig.app->wait(20);
    CHECK(rig.offered() == Names{"B"});

    // The dot of the new song does not wait for the old copy.
    rig.app->change("C");
    rig.app->change("Another song");
    rig.app->finishAll();
    CHECK(!rig.dot());

    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.offered().empty());
}

TEST_CASE("undo or Save, and deleting fails: the dot stays until the copies are gone")
{
    for (const bool saves : {false, true}) {
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
        if (saves) {
            const SaveEnd end = rig.app->save(song);
            CHECK(end.saved);
            CHECK(!end.finished);
        } else {
            rig.app->change("A");
            rig.app->finishAll();
        }
        CHECK(rig.dot());
        rig.app->wait(15);
        CHECK(rig.dot());
        rig.disk.repair();
        rig.app->wait(11);
        CHECK(!rig.dot());
        CHECK(rig.offered().empty());
        CHECK(songIn(rig.disk, song) == (saves ? "B" : "A"));
    }
}

TEST_CASE("saved, but not finished: undo to the song from before keeps the dot")
{
    SavedRig rig;
    rig.app->change("B");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    const SaveEnd end = rig.app->save(song);
    CHECK(end.saved);
    CHECK(!end.finished);
    REQUIRE(rig.app->troubles.size() == 1);
    CHECK(rig.app->troubles[0].kind == Kind::saveNotFinished);
    CHECK(rig.app->troubles[0].save.leftThere.size() == 1);
    CHECK(rig.dot());

    rig.app->change("A");
    CHECK(rig.dot());
    rig.app->wait(30);
    CHECK(rig.app->troubles.size() == 1); // It is told once.
    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.dot());
    CHECK(rig.disk.filesIn(desktop).size() == 1);
    rig.app->change("B");
    rig.app->finishAll();
    CHECK(!rig.dot());
}

TEST_CASE("saved, but not finished, and then somebody removes the song: its recovery copy stays, and the old file, too")
{
    for (const bool hasCopy : {true, false})
        for (const bool givesUp : {true, false}) {
            CAPTURE(hasCopy);
            CAPTURE(givesUp);
            SavedRig rig;
            rig.app->change("B");
            rig.app->wait(hasCopy ? 8 : 0);
            rig.disk.failEvery("remove", " backup", DiskResult::inUse);
            REQUIRE(!rig.app->save(song).finished);
            rig.disk.takeAway(song);
            if (givesUp) // Or else the app tries again by itself.
                rig.keeper().giveUp(rig.app->troubles.at(0).number);
            rig.app->finishAll();
            rig.disk.repair();
            rig.app->wait(30);
            CHECK(rig.dot());
            const auto files = rig.disk.filesIn(desktop);
            REQUIRE(files.size() == 1);
            CHECK(songIn(rig.disk, files[0]) == "A");
            CHECK(rig.offered() == Names{"B"});

            CHECK(rig.app->save(song).saved);
            CHECK(!rig.dot());
            CHECK(songIn(rig.disk, song) == "B");
            CHECK(rig.offered().empty());
        }
}

TEST_CASE("the saved song is on the screen again, but not in its file any more: the dot stays, and there is a copy")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    REQUIRE(rig.offered() == Names{"B"});
    SUBCASE("somebody has removed the file") { rig.disk.takeAway(song); }
    SUBCASE("something else has changed it")
    {
        rig.disk.put(song, songToText(*songNamed("Theirs"), test::synthRules()).value());
    }
    rig.app->change("A");
    rig.app->wait(8);
    CHECK(rig.dot());
    CHECK(rig.offered() == Names{"A"});
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
    CHECK(!rig.dot());
    CHECK(rig.offered().empty());
}

TEST_CASE("the saved song is on the screen again, and nobody can read its file: the dot goes when somebody can")
{
    Rig rig;
    rig.app->change("A");
    REQUIRE(rig.app->save(onStick).saved);
    rig.app->change("B");
    rig.app->wait(8);
    SUBCASE("the stick is out") { rig.disk.removedDrives.insert(stick); }
    SUBCASE("another program has the file") { rig.disk.failEvery("read", "Song.rib", DiskResult::inUse); }
    rig.app->change("A");
    rig.app->wait(30);
    CHECK(rig.dot());
    REQUIRE(rig.copies().size() == 1);
    CHECK(songIn(rig.disk, rig.copies()[0]) == "A");
    rig.disk.removedDrives.clear();
    rig.disk.repair();
    rig.app->wait(11);
    CHECK(!rig.dot());
    CHECK(rig.offered().empty());
}

TEST_CASE("the app cannot list its notes once: a save that is not finished is not forgotten")
{
    SavedRig rig;
    rig.app->change("B");
    rig.blockOnceItHolds("B");
    CHECK(!rig.app->save(song).finished);
    rig.app->change("A");
    rig.disk.failEvery("list", "saves", DiskResult::notAllowed);
    rig.app->wait(11);
    CHECK(rig.dot()); // The file holds B.

    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.dot());
    CHECK(rig.app->save(song).saved);
    CHECK(!rig.dot());
    CHECK(songIn(rig.disk, song) == "A");
    CHECK(rig.disk.filesIn(desktop).size() == 1);
}

TEST_CASE("one listing fails while the app starts: the song from before is offered, now or next time, and goes on")
{
    for (int failing = 1; failing <= 20; ++failing) {
        CAPTURE(failing);
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        rig.killAndStart();
        int lists = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
            if (!kind.starts_with("list"))
                return;
            rig.disk.repair();
            if (++lists == failing)
                rig.disk.failEvery(kind, "", DiskResult::notAllowed);
        };
        auto copies = rig.app->leftCopies();
        rig.disk.beforeCall = {};
        rig.disk.repair();
        if (copies.empty()) {
            rig.killAndStart();
            copies = rig.app->leftCopies();
        }
        REQUIRE(copies.size() == 1);
        rig.app->recover(copies[0]);
        rig.app->change("C");
        rig.app->wait(8);
        CHECK(rig.offered() == Names{"C"});
    }
}

TEST_CASE("the newest copy cannot be read once at a start: it is offered then or next time, and never deleted")
{
    for (int failing = 1; failing <= 6; ++failing) {
        CAPTURE(failing);
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        std::optional<std::string> copyOfB;
        for (const fs::path& path : rig.disk.filesIn(TestApp::privateFolder))
            if (path.extension() == ".song")
                copyOfB = rig.disk.at(path);
        REQUIRE(copyOfB);
        rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
        rig.app->change("C");
        rig.app->wait(8);
        rig.disk.put(song, *copyOfB);
        rig.killAndStart();
        rig.disk.repair();

        int reads = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            const std::string name = textOf(path.filename());
            if (kind != "read" || !name.starts_with("copy-") || !name.ends_with(".song"))
                return;
            rig.disk.repair();
            if (++reads == failing)
                rig.disk.failEvery("read", name, DiskResult::inUse);
        };
        auto copies = rig.app->leftCopies();
        rig.disk.beforeCall = {};
        rig.disk.repair();
        if (copies.empty()) {
            rig.killAndStart();
            copies = rig.app->leftCopies();
        }
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == "C");
        CHECK(rig.offered() == Names{"C"});
    }
}

TEST_CASE("the newest copy can never be read: the person hears where it is, gets the older one, and nothing deletes it")
{
    for (const bool recovers : {true, false}) {
        CAPTURE(recovers);
        TwoCopies rig;
        rig.disk.failEvery("read", textOf(rig.newer.filename()), DiskResult::notAllowed);
        const auto copies = rig.app->leftCopies();
        CHECK(rig.toldNotReadable() == std::vector{rig.newer});
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == "B");
        CHECK(copies[0].original == song);

        if (recovers) {
            rig.app->recover(copies[0]);
            CHECK(rig.dot());
            CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
            rig.app->change("D");
            rig.app->wait(8);
            auto offered = rig.offered(); // By then the disk is all right again.
            std::ranges::sort(offered);
            CHECK(offered == Names{"C", "D"});
            CHECK(rig.app->save(song, rig.app->agree(song)).saved);
            CHECK(!rig.dot());
        } else {
            CHECK(rig.app->deleteCopy(copies[0]));
        }
        CHECK(songIn(rig.disk, rig.newer) == "C");
        CHECK(rig.offered() == Names{"C"});
    }
}

TEST_CASE("the only copy can never be read: the person hears where it is at every start, and can still try or delete it")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    const auto copy = rig.copies();
    REQUIRE(copy.size() == 1);
    for (int start = 1; start <= 2; ++start) {
        rig.killAndStart();
        rig.disk.failEvery("read", textOf(copy[0].filename()), DiskResult::notAllowed);
        const auto copies = rig.app->leftCopies();
        CHECK(rig.toldNotReadable() == copy);
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == "B");
        rig.app->wait(30);
        CHECK(rig.app->troubles.size() == 1);
    }
    rig.disk.repair();
    CHECK(rig.offered() == Names{"B"});
}

TEST_CASE("the note of a save can never be read: the person hears where it is, and still gets the newest copy")
{
    Rig rig;
    rig.app->change("A");
    rig.app->wait(8);
    bool gone = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!gone && kind == "look" && path == onStick && rig.disk.has(onStick)) {
            gone = true;
            rig.disk.removedDrives.insert(stick);
        }
    };
    CHECK(!rig.app->save(onStick).finished);
    rig.disk.beforeCall = {};
    rig.app->change("B");
    rig.app->wait(8);
    rig.killAndStart();
    rig.disk.failEvery("read", ".note", DiskResult::notAllowed);

    const auto copies = rig.app->leftCopies();
    const auto told = rig.toldNotReadable();
    REQUIRE(told.size() == 1);
    CHECK(told[0].parent_path() == TestApp::privateFolder);
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "B");
    CHECK(copies[0].original.empty()); // Nobody knows whether it is the file on the stick by now.

    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    rig.app->change("C");
    rig.app->wait(8);
    CHECK(rig.offered() == Names{"C"});

    // The drive and the note are back. The save ends, and does not touch the work since then.
    rig.disk.repair();
    rig.disk.removedDrives.clear();
    rig.killAndStart();
    const auto next = rig.app->leftCopies();
    rig.app->wait(11);
    REQUIRE(next.size() == 1);
    CHECK(next[0].title == "C");
    CHECK(rig.toldNotReadable().empty());
    CHECK(songIn(rig.disk, onStick) == "A");
}

TEST_CASE("the folder of an earlier run, or the one with all of them, can never be listed: the person hears where it is")
{
    for (const char* const kind : {"list", "list folders"}) {
        CAPTURE(kind);
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        const auto copy = rig.copies();
        REQUIRE(copy.size() == 1);
        const fs::path run = copy[0].parent_path();
        const fs::path unreadable = std::string(kind) == "list" ? run : TestApp::privateFolder;
        rig.killAndStart();
        rig.disk.failEvery(kind, textOf(unreadable.filename()), DiskResult::notAllowed);
        CHECK(rig.app->leftCopies().empty());
        CHECK(rig.toldNotReadable() == std::vector{unreadable});
        rig.disk.repair();
        CHECK(rig.offered() == Names{"B"});
    }
}

TEST_CASE("a newer copy whose list entry cannot be read is kept when an older copy is recovered and copied again")
{
    for (const bool everyList : {false, true})
        for (int missed = 1; missed <= (everyList ? 1 : 8); ++missed) {
            CAPTURE(everyList);
            CAPTURE(missed);
            TwoCopies rig;
            const fs::path runFolder = rig.newer.parent_path();
            rig.disk.failEvery("read", textOf(rig.newer.filename()), DiskResult::notAllowed);
            int lists = 0;
            if (everyList)
                rig.disk.unreadableEverywhere(textOf(rig.newer.filename()), FakeDisk::Unreadable::time);
            else {
                rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
                    if (kind != "list" || folder != runFolder)
                        return;
                    if (++lists == missed)
                        rig.disk.unreadableOnce(textOf(rig.newer.filename()), FakeDisk::Unreadable::time);
                };
            }
            const auto copies = rig.app->leftCopies();
            rig.disk.beforeCall = {};
            REQUIRE(copies.size() == 1);
            CHECK(copies[0].title == "B");
            CHECK(rig.toldNotReadable() == std::vector{rig.newer});
            rig.app->recover(copies[0]);
            rig.app->change("D");
            rig.app->wait(8);
            CHECK(rig.disk.has(rig.newer));
            CHECK(songIn(rig.disk, rig.newer) == "C");
        }
}

TEST_CASE("a folder whose kind cannot be read in the list of folders is still looked at")
{
    for (const bool everyList : {false, true}) {
        CAPTURE(everyList);
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        const auto onDisk = rig.copies();
        REQUIRE(onDisk.size() == 1);
        const fs::path runFolder = onDisk[0].parent_path();
        rig.killAndStart();
        if (everyList)
            rig.disk.unreadableEverywhere(textOf(runFolder.filename()), FakeDisk::Unreadable::kind);
        else
            rig.disk.unreadableOnce(textOf(runFolder.filename()), FakeDisk::Unreadable::kind);
        const auto copies = rig.app->leftCopies();
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == "B");
    }
}

TEST_CASE("a folder whose lock is refused is told at each start, and its song is still there")
{
    for (const DiskResult refused : {DiskResult::notAllowed, DiskResult::inUse}) {
        CAPTURE(refused);
        SavedRig rig;
        rig.app->change("B");
        rig.app->wait(8);
        const auto onDisk = rig.copies();
        REQUIRE(onDisk.size() == 1);
        const fs::path runFolder = onDisk[0].parent_path();
        for (int start = 1; start <= 2; ++start) {
            CAPTURE(start);
            rig.killAndStart();
            rig.disk.refuseLock(runFolder / "in-use", refused);
            const auto copies = rig.app->leftCopies();
            CHECK(copies.empty());
            if (refused == DiskResult::inUse)
                CHECK(rig.toldNotReadable().empty());
            else
                CHECK(rig.toldNotReadable() == std::vector{runFolder});
            CHECK(rig.disk.has(onDisk[0]));
            CHECK(songIn(rig.disk, onDisk[0]) == "B");
        }
        rig.disk.repair();
        rig.killAndStart();
        const auto copies = rig.app->leftCopies();
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == "B");
    }
}

TEST_CASE("a folder whose lock is refused is told while anything but the lock is in it")
{
    for (const char* left : {"", "copy-1.song", "copy-1.json"}) {
        CAPTURE(left);
        Rig rig;
        const fs::path runFolder = TestApp::privateFolder / "app-1-2";
        for (const fs::path& made : {TestApp::privateFolder, runFolder, runFolder / "saves"})
            rig.disk.folders.insert(made);
        rig.disk.put(runFolder / "in-use", "");
        if (*left)
            rig.disk.put(runFolder / left, "something");
        rig.disk.refuseLock(runFolder / "in-use", DiskResult::notAllowed);
        CHECK(rig.app->leftCopies().empty());
        CHECK(rig.toldNotReadable() == (*left ? std::vector{runFolder} : std::vector<fs::path>{}));
    }
}

TEST_CASE("a save stopped between its renames with a refused lock is told, and the song gets its name back when the lock works")
{
    SavedRig rig;
    rig.app->change("B");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && textOf(path.filename()).ends_with("Song.rib"))
            throw test::Stopped{};
    };
    CHECK_THROWS_AS(rig.app->save(song), test::Stopped);
    rig.disk.beforeCall = {};
    REQUIRE(!rig.disk.has(song));
    fs::path runFolder;
    for (const fs::path& path : rig.disk.filesIn(TestApp::privateFolder))
        if (path.extension() == ".note")
            runFolder = path.parent_path().parent_path();
    REQUIRE(!runFolder.empty());
    rig.killAndStart();
    rig.disk.refuseLock(runFolder / "in-use", DiskResult::notAllowed);
    const auto copies = rig.app->leftCopies();
    CHECK(copies.empty());
    CHECK(rig.toldNotReadable() == std::vector{runFolder});
    CHECK(!rig.disk.has(song));
    rig.disk.repair();
    static_cast<void>(rig.app->leftCopies());
    CHECK(songIn(rig.disk, song) == "A");
}

TEST_CASE("the last list fails after the first one worked: the person is told, everything is still there, and the next start offers the song")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    const auto onDisk = rig.copies();
    REQUIRE(onDisk.size() == 1);
    const fs::path copy = onDisk[0];
    const fs::path runFolder = copy.parent_path();
    fs::path facts = copy;
    facts.replace_extension(".json");
    rig.killAndStart();
    int lists = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
        if (kind != "list" || folder != runFolder)
            return;
        rig.disk.repair();
        if (++lists == 5)
            rig.disk.failEvery("list", textOf(folder.filename()), DiskResult::notAllowed);
    };
    const auto copies = rig.app->leftCopies();
    rig.disk.beforeCall = {};
    rig.disk.repair();
    CHECK(copies.empty());
    CHECK(rig.toldNotReadable() == std::vector{runFolder});
    CHECK(rig.disk.has(copy));
    CHECK(rig.disk.has(facts));
    rig.killAndStart();
    const auto next = rig.app->leftCopies();
    REQUIRE(next.size() == 1);
    CHECK(next[0].title == "B");
    CHECK(next[0].original == song);
}

TEST_CASE("a save is given up before anybody knows how it ended: no song counts as saved")
{
    SavedRig rig;
    rig.app->change("B");
    rig.blockOnceItHolds("B");
    CHECK(!rig.app->save(song).finished);
    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    CHECK(rig.dot());
    rig.app->change("A");
    rig.app->finishAll();
    CHECK(rig.dot()); // The file holds B.
}

TEST_CASE("a crash between two renames, after an earlier crash: the song from before that save comes back")
{
    // In which order the next start finds the folders of the two runs is up to chance.
    for (int run = 1; run <= 10; ++run) {
        CAPTURE(run);
        SavedRig rig;
        rig.app->change("B");
        rig.blockOnceItHolds("B");
        CHECK(!rig.app->save(song).finished);
        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        rig.disk.repair();
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == song)
                throw test::Stopped{};
        };
        rig.app->change("C");
        CHECK_THROWS_AS(rig.app->save(song, rig.app->agree(song)), test::Stopped);
        rig.disk.beforeCall = {};
        REQUIRE(!rig.disk.has(song));

        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        rig.app->wait(21);
        CHECK(songIn(rig.disk, song) == "B");
    }
}

TEST_CASE("a crash between two renames, after an earlier crash, when the notes cannot be listed: the song from before comes back")
{
    for (int run = 1; run <= 10; ++run) {
        CAPTURE(run);
        SavedRig rig;
        rig.disk.failEvery("list", "saves", DiskResult::inUse);
        rig.app->change("B");
        rig.blockOnceItHolds("B");
        CHECK(!rig.app->save(song).finished);
        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        rig.disk.repair();
        rig.disk.failEvery("list", "saves", DiskResult::inUse);
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == song)
                throw test::Stopped{};
        };
        rig.app->change("C");
        CHECK_THROWS_AS(rig.app->save(song, rig.app->agree(song)), test::Stopped);
        rig.disk.beforeCall = {};
        REQUIRE(!rig.disk.has(song));

        rig.disk.repair();
        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        rig.app->wait(21);
        CHECK(songIn(rig.disk, song) == "B");
    }
}

TEST_CASE("a crash between two renames, and another before the next save puts anything aside: the song comes back at once")
{
    for (int run = 1; run <= 10; ++run) {
        CAPTURE(run);
        SavedRig rig;
        const auto killAt = [&rig](const std::string& kindToStop, const std::string& ending) {
            rig.disk.beforeCall = [kindToStop, ending](const std::string& kind, const fs::path& path) {
                if (kind == kindToStop && textOf(path.filename()).ends_with(ending))
                    throw test::Stopped{};
            };
        };
        rig.app->change("B");
        killAt("rename", "Song.rib");
        CHECK_THROWS_AS(rig.app->save(song), test::Stopped);
        rig.killAndStart();
        rig.disk.failEvery("list", "saves", DiskResult::inUse);
        static_cast<void>(rig.app->leftCopies());
        rig.disk.repair();
        rig.app->change("C");
        killAt("read back", ".saving");
        CHECK_THROWS_AS(rig.app->save(song), test::Stopped);
        rig.disk.beforeCall = {};
        REQUIRE(!rig.disk.has(song));

        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        CHECK(songIn(rig.disk, song) == "A");
    }
}

TEST_CASE("the app cannot list the notes of any run: saving works all the same")
{
    SavedRig rig;
    rig.killAndStart();
    rig.app->openFile(song);
    rig.app->change("B");
    rig.disk.failEvery("list", "saves", DiskResult::notAllowed);
    CHECK(rig.app->save(song).saved);
    CHECK(!rig.dot());
    rig.disk.repair();
    rig.app->change("C");
    CHECK(rig.app->save(song).saved);
    CHECK(songIn(rig.disk, song) == "C");
    CHECK(rig.disk.filesIn(desktop).size() == 1);
}

TEST_CASE("a recovery copy that is made during Save as belongs to the new file once that is saved")
{
    for (const char* const onScreen : {"C", "A"}) {
        CAPTURE(onScreen);
        SavedRig rig;
        rig.app->change("B");
        rig.keeper().save(onStick, {}, [](const SaveEnd& end) { CHECK(end.saved); });
        rig.app->change(onScreen);
        rig.workWithoutSaves(8);
        rig.app->finishAll();
        CHECK(rig.keeper().file() == onStick);
        CHECK(rig.dot());

        rig.killAndStart();
        const auto copies = rig.app->leftCopies();
        REQUIRE(copies.size() == 1);
        CHECK(copies[0].title == onScreen);
        CHECK(copies[0].original == onStick);
    }
}

TEST_CASE("Save as worked, and its record cannot be written at the next start: the copy belongs to the new file all the same")
{
    for (const char* const onScreen : {"C", "A"})
        for (const bool driveGone : {false, true}) {
            CAPTURE(onScreen);
            CAPTURE(driveGone);
            SavedRig rig;
            rig.app->change("B");
            rig.keeper().save(onStick, {}, [](const SaveEnd&) {});
            rig.app->change(onScreen);
            rig.workWithoutSaves(8);
            bool stopped = false;
            rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                if (!stopped && rig.disk.has(onStick)) {
                    stopped = true;
                    throw test::Stopped{};
                }
            };
            CHECK_THROWS_AS(rig.app->step(Lane::saves), test::Stopped);
            rig.disk.beforeCall = {};
            rig.killAndStart();
            if (driveGone)
                rig.disk.removedDrives.insert(stick);
            else
                rig.disk.failEvery("make file", "saved-", DiskResult::full);
            const auto copies = rig.app->leftCopies();
            rig.disk.repair();
            REQUIRE(copies.size() == 1);
            CHECK(copies[0].title == onScreen);
            CHECK(copies[0].original == (driveGone ? fs::path{} : onStick));
        }
}

TEST_CASE("stick gone, then Save as")
{
    Rig rig;
    rig.app->change("A");
    // The stick goes right after the new file has its name.
    bool gone = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!gone && kind == "look" && path == onStick && rig.disk.has(onStick)) {
            gone = true;
            rig.disk.removedDrives.insert(stick);
        }
    };
    const SaveEnd end = rig.app->save(onStick);
    CHECK(!end.saved);
    CHECK(!end.finished);
    CHECK(rig.dot());

    CHECK(rig.app->save(song).saved);
    CHECK(!rig.dot());
    CHECK(rig.keeper().file() == song);
    rig.app->change("B");
    rig.disk.removedDrives.clear();
    rig.app->wait(11);
    CHECK(rig.dot());
    CHECK(rig.keeper().file() == song);
    CHECK(songIn(rig.disk, onStick) == "A");
    CHECK(rig.offered() == Names{"B"});
    rig.app->change("A");
    rig.app->finishAll();
    CHECK(!rig.dot());

    // Save goes on with the file on the desktop, which nothing else has changed.
    rig.app->change("C");
    CHECK(rig.app->save(rig.keeper().file()).saved);
    CHECK(songIn(rig.disk, song) == "C");
}

TEST_CASE("a save on a stick is stopped between its renames: both files can be opened, only the old song shows, and it "
          "gets its name back")
{
    Rig rig;
    rig.disk.drivesThatRenameInSteps = {stick};
    rig.app->change("A");
    REQUIRE(rig.app->save(onStick).saved);
    rig.app->change("B");
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == onStick)
            throw test::Stopped{};
    };
    CHECK_THROWS_AS(rig.app->save(onStick), test::Stopped);
    rig.disk.beforeCall = {};
    rig.killAndStart();

    std::map<std::string, fs::path> beside;
    for (const fs::path& file : rig.disk.filesIn(stick)) {
        CHECK(file.extension() == ".rib");
        beside[songIn(rig.disk, file).value()] = file;
    }
    REQUIRE(beside.size() == 2);
    REQUIRE(!rig.disk.has(onStick));
    const auto isNoSong = [&](const fs::path& file) {
        return belongsToSave(rig.disk, TestApp::privateFolder, file);
    };
    const auto shown = readFolder(rig.disk, stick, {}, isNoSong).songs;
    REQUIRE(shown.size() == 1);
    CHECK(shown[0].file == beside["A"]);

    static_cast<void>(rig.app->leftCopies());
    rig.app->wait(11);
    CHECK(rig.disk.filesIn(stick) == std::vector{onStick});
    CHECK(songIn(rig.disk, onStick) == "A");
}

TEST_CASE("the only whole file of a save that still waits stays when the person saves a new song under the same name")
{
    for (const bool startsAgain : {false, true}) {
        CAPTURE(startsAgain);
        SavedRig rig;
        rig.app->change("B");
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind != "rename" || path != song)
                return;
            for (const fs::path& file : rig.disk.filesIn(desktop)) // As on a stick that is pulled out just then.
                if (file.extension() != ".saving")
                    rig.disk.takeAway(file);
            rig.disk.failEvery("rename", "Song.rib", DiskResult::notAllowed);
        };
        CHECK(!rig.app->save(song).finished);
        rig.disk.beforeCall = {};
        if (startsAgain) {
            rig.killAndStart();
            static_cast<void>(rig.app->leftCopies());
        }
        REQUIRE(rig.app->troubles.size() == 1);
        CHECK(rig.app->troubles[0].kind == Kind::saveNotFinished); // The person keeps trying.
        const std::vector<fs::path> files = rig.disk.filesIn(desktop);
        REQUIRE(files.size() == 1);
        REQUIRE(songIn(rig.disk, files[0]) == "B");

        rig.disk.repair();
        rig.app->open("New song");
        rig.app->change("C");
        const SaveEnd end = rig.app->save(song);
        if (!startsAgain) { // The same run looks at its own saves first, so the file has its name back before.
            CHECK(end.trouble == SaveTrouble::nameIsTaken);
            CHECK(songIn(rig.disk, song) == "B");
            CHECK(rig.disk.filesIn(desktop) == std::vector{song});
            continue;
        }
        REQUIRE(end.saved);
        rig.app->wait(25);
        CHECK(songIn(rig.disk, song) == "C");
        CHECK(songIn(rig.disk, files[0]) == "B");
        REQUIRE(rig.app->troubles.size() == 2);
        CHECK(rig.app->troubles[1].kind == Kind::filesLeft);
        CHECK(rig.app->troubles[1].save.leftThere == files);
        CHECK(!rig.dot());
    }
}

TEST_CASE("a drive goes out between the two renames, and its empty folder is still there: RibBit goes on trying, and "
          "the old song gets its name back")
{
    for (const bool renamesInSteps : {false, true}) {
        CAPTURE(renamesInSteps);
        Rig rig;
        rig.disk.driveNumbers = {{stick, "4711"}};
        if (renamesInSteps)
            rig.disk.drivesThatRenameInSteps = {stick};
        rig.app->change("A");
        REQUIRE(rig.app->save(onStick).saved);
        rig.app->change("B");
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == onStick)
                rig.disk.takeOutOf(stick);
        };
        const SaveEnd end = rig.app->save(onStick);
        rig.disk.beforeCall = {};
        CHECK(!end.saved);
        CHECK(!end.finished);
        CHECK(end.error.message.find("taken out") != std::string::npos);
        rig.app->wait(25);
        REQUIRE(rig.app->troubles.size() == 1);
        CHECK(rig.app->troubles[0].kind == KeeperTrouble::Kind::saveNotFinished);
        CHECK(rig.dot());

        rig.disk.putBackIn(stick);
        REQUIRE(!rig.disk.has(onStick));
        rig.app->wait(11);
        CHECK(rig.disk.filesIn(stick) == std::vector{onStick});
        CHECK(songIn(rig.disk, onStick) == "A");
        CHECK(rig.dot());
        CHECK(rig.app->save(onStick).saved);
        CHECK(songIn(rig.disk, onStick) == "B");
        CHECK(!rig.dot());
    }
}

TEST_CASE("a save that turns out well later makes its file the song's own")
{
    Rig rig;
    rig.app->change("A");
    bool gone = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!gone && kind == "look" && path == onStick && rig.disk.has(onStick)) {
            gone = true;
            rig.disk.removedDrives.insert(stick);
        }
    };
    CHECK(!rig.app->save(onStick).finished);
    CHECK(rig.keeper().file().empty());
    rig.disk.removedDrives.clear();
    rig.app->wait(11);
    CHECK(!rig.dot());
    CHECK(rig.keeper().file() == onStick);
    rig.app->change("B");
    CHECK(rig.app->save(onStick).saved);
    CHECK(songIn(rig.disk, onStick) == "B");
}

TEST_CASE("recover, then the drive is back")
{
    Rig rig;
    rig.app->change("A");
    rig.app->wait(8);
    bool gone = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!gone && kind == "look" && path == onStick && rig.disk.has(onStick)) {
            gone = true;
            rig.disk.removedDrives.insert(stick);
        }
    };
    CHECK(!rig.app->save(onStick).finished);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    REQUIRE(rig.app->troubles.size() == 1);
    CHECK(rig.app->troubles[0].kind == Kind::saveNotFinished);
    rig.app->recover(copies[0]);
    CHECK(rig.dot());
    rig.app->change("B");
    rig.app->wait(8);
    CHECK(rig.offered() == Names{"B"});

    rig.disk.removedDrives.clear();
    rig.app->wait(11);
    CHECK(songIn(rig.disk, onStick) == "A");
    CHECK(rig.offered() == Names{"B"});
    CHECK(rig.dot());
}

TEST_CASE("a note cannot be read once at a start: work after Recover is not dropped when the drive is back")
{
    for (int failing = 1; failing <= 6; ++failing) {
        CAPTURE(failing);
        Rig rig;
        rig.app->change("A");
        rig.app->wait(8);
        bool gone = false;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (!gone && kind == "look" && path == onStick && rig.disk.has(onStick)) {
                gone = true;
                rig.disk.removedDrives.insert(stick);
            }
        };
        CHECK(!rig.app->save(onStick).finished);
        rig.killAndStart();
        rig.disk.beforeCall = {};

        int notes = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            const std::string name = textOf(path.filename());
            if (kind != "read" || name.find(".note") == std::string::npos)
                return;
            rig.disk.repair();
            if (++notes == failing)
                rig.disk.failEvery("read", name, DiskResult::inUse);
        };
        auto copies = rig.app->leftCopies();
        rig.disk.beforeCall = {};
        rig.disk.repair();
        if (copies.empty()) {
            rig.killAndStart();
            copies = rig.app->leftCopies();
        }
        REQUIRE(copies.size() == 1);
        rig.app->recover(copies[0]);
        rig.app->change("B");
        rig.app->wait(8);
        std::vector<fs::path> copyOfB;
        for (const fs::path& path : rig.disk.filesIn(TestApp::privateFolder))
            if (path.extension() == ".song")
                copyOfB.push_back(path);
        REQUIRE(copyOfB.size() == 1);
        rig.disk.removedDrives.clear();
        rig.app->wait(11);
        CHECK(rig.disk.has(copyOfB[0]));
        CHECK(rig.offered() == Names{"B"});
        CHECK(songIn(rig.disk, onStick) == "A");
    }
}

TEST_CASE("an export changes nothing else")
{
    const fs::path copy = desktop / "For a friend.rib";
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    CHECK(rig.app->saveCopy(copy).saved);
    CHECK(songIn(rig.disk, copy) == "B");
    CHECK(rig.keeper().file() == song);
    CHECK(rig.dot());
    CHECK(rig.offered() == Names{"B"});

    // One that cannot finish does not touch the dot either.
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!rig.app->saveCopy(copy, rig.app->agree(copy)).finished);
    CHECK(rig.offered() == Names{"B"}); // It is in the exported file, but not in the song's own.
    rig.app->change("A");
    rig.app->finishAll();
    CHECK(!rig.dot());

    CHECK(rig.app->saveCopy(song, rig.app->agree(song)).error.message.find("own file") != std::string::npos);
    CHECK(songIn(rig.disk, song) == "A");
    CHECK(rig.app->saveCopy(copy).trouble == SaveTrouble::nameIsTaken);
    CHECK(!rig.dot());
}

TEST_CASE("the song's own file has been changed by something else")
{
    SavedRig rig;
    const std::string theirs = songToText(*songNamed("Theirs"), test::synthRules()).value();
    rig.disk.put(song, theirs);
    rig.app->change("B");
    CHECK(rig.app->save(song).trouble == SaveTrouble::nameIsTaken);
    CHECK(rig.disk.at(song) == theirs);
    CHECK(rig.dot());
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
    CHECK(songIn(rig.disk, song) == "B");
    CHECK(!rig.dot());
}

TEST_CASE("another program takes the name while a save waits: its file stays")
{
    const fs::path other = desktop / "Other.rib";
    const std::string theirs = "from another program";
    for (const bool wasFree : {true, false})
        for (const bool isExport : {true, false}) {
            CAPTURE(wasFree);
            CAPTURE(isExport);
            SavedRig rig;
            if (!wasFree)
                rig.disk.put(other, "the file that the person agreed to replace");
            SaveEnd end;
            const auto then = [&](const SaveEnd& answer) { end = answer; };
            if (isExport)
                rig.keeper().saveCopy(rig.keeper().songToExport(), other, rig.app->agree(other), then);
            else
                rig.keeper().save(other, rig.app->agree(other), then);
            rig.disk.put(other, theirs);
            rig.app->finishAll();
            CHECK(end.trouble == SaveTrouble::nameIsTaken);
            CHECK(rig.disk.at(other) == theirs);
        }
}

TEST_CASE("Save after opening a file replaces it, and Save as leaves it alone")
{
    SavedRig rig;
    rig.app->openFile(song);
    CHECK(!rig.dot());
    CHECK(rig.keeper().file() == song);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    rig.app->change("B");
    CHECK(rig.app->save(song).saved);
    CHECK(songIn(rig.disk, song) == "B");

    rig.app->change("C");
    const fs::path other = desktop / "Other.rib";
    CHECK(rig.app->save(other).saved);
    CHECK(songIn(rig.disk, song) == "B");
    CHECK(songIn(rig.disk, other) == "C");
    CHECK(rig.keeper().file() == other);
}

TEST_CASE("a newer or repaired file is protected until the song has another name")
{
    Rig rig;
    std::string original;
    SUBCASE("of today")
    {
        original = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(), "\"tempo\": 120",
                             "\"tempo\": 9999");
    }
    SUBCASE("with 8 tracks")
    {
        original = test::with(test::versionOneFile("Sample.rib"), "\"tempo\": 133", "\"tempo\": 9999");
    }
    rig.disk.put(song, original);
    rig.app->openFile(song);
    CHECK(!rig.dot());
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(song).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(song) == original);

    // After a crash, too.
    rig.app->change("Changed");
    rig.app->wait(8);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);

    CHECK(rig.app->save(desktop / "New name.rib").saved);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(rig.disk.at(song) == original);
}

TEST_CASE("the file of a song that sounds a little different now is protected until the song has another name")
{
    SoundRules changed = test::synthRules();
    changed.soundsDifferentNow = [](const Instrument&, const Song&, int) { return true; };
    SoundRules beforeCrash = test::synthRules();
    SoundRules afterCrash = test::synthRules();
    SUBCASE("since it was opened") { beforeCrash = changed; }
    SUBCASE("since an older version left a recovery copy of it") { afterCrash = changed; }

    Rig rig;
    const std::string original = songToText(*songNamed("A"), test::synthRules()).value();
    rig.disk.put(song, original);
    rig.killAndStart(beforeCrash);
    rig.app->openFile(song);
    rig.app->change("B");
    rig.app->wait(8);
    rig.killAndStart(afterCrash);
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(song) == original);

    CHECK(rig.app->save(desktop / "New name.rib").saved);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(rig.disk.at(song) == original);
}

TEST_CASE("a repaired song whose list of saved files cannot be read still keeps its original unchanged")
{
    for (int failing = 1; failing <= 8; ++failing) {
        CAPTURE(failing);
        Rig rig;
        const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                               "\"tempo\": 120", "\"tempo\": 9999");
        rig.disk.put(song, damaged);
        rig.app->openFile(song);
        rig.app->change("Changed");
        rig.app->wait(8);
        const auto onDisk = rig.copies();
        REQUIRE(onDisk.size() == 1);
        const fs::path runFolder = onDisk[0].parent_path();
        rig.killAndStart();
        int lists = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
            if (kind != "list" || folder != runFolder)
                return;
            rig.disk.repair();
            if (++lists == failing)
                rig.disk.failEvery("list", textOf(folder.filename()), DiskResult::notAllowed);
        };
        auto copies = rig.app->leftCopies();
        rig.disk.beforeCall = {};
        rig.disk.repair();
        if (copies.empty()) {
            rig.killAndStart();
            copies = rig.app->leftCopies();
        }
        REQUIRE(copies.size() == 1);
        rig.app->recover(copies[0]);
        CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
        CHECK(rig.disk.at(song) == damaged);
    }
}

TEST_CASE("a repaired song whose list of saved files could not be read stays protected after a second crash")
{
    for (int failing = 1; failing <= 8; ++failing) {
        CAPTURE(failing);
        Rig rig;
        const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                               "\"tempo\": 120", "\"tempo\": 9999");
        rig.disk.put(song, damaged);
        rig.app->openFile(song);
        rig.app->change("Changed");
        rig.app->wait(8);
        const auto onDisk = rig.copies();
        REQUIRE(onDisk.size() == 1);
        const fs::path runFolder = onDisk[0].parent_path();
        rig.killAndStart();
        int lists = 0;
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
            if (kind != "list" || folder != runFolder)
                return;
            rig.disk.repair();
            if (++lists == failing)
                rig.disk.failEvery("list", textOf(folder.filename()), DiskResult::notAllowed);
        };
        auto copies = rig.app->leftCopies();
        rig.disk.beforeCall = {};
        rig.disk.repair();
        if (copies.empty()) {
            rig.killAndStart();
            copies = rig.app->leftCopies();
        }
        REQUIRE(copies.size() == 1);
        rig.app->recover(copies[0]);
        copies.clear();
        rig.app->change("Second");
        rig.app->wait(8);
        rig.killAndStart();
        const auto next = rig.app->leftCopies();
        REQUIRE(next.size() == 1);
        rig.app->recover(next[0]);
        CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
        CHECK(rig.disk.at(song) == damaged);
    }
}

TEST_CASE("facts that cannot be read: an existing file is refused, a free name works, and Save after that works without a question")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    const auto onDisk = rig.copies();
    REQUIRE(onDisk.size() == 1);
    fs::path facts = onDisk[0];
    facts.replace_extension(".json");
    const fs::path other = desktop / "Other.rib";
    const std::string theirs = songToText(*songNamed("Other"), test::synthRules()).value();
    rig.disk.put(other, theirs);
    rig.killAndStart();
    rig.disk.failEvery("read", textOf(facts.filename()), DiskResult::notAllowed);
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    rig.disk.repair();
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    const std::string refusal =
        "The app could not read which file this song came from. So it must not replace a file. Choose a name that is not taken.";
    const SaveEnd replaced = rig.app->save(other, rig.app->agree(other));
    CHECK(replaced.error.kind == ErrorKind::refused);
    CHECK(replaced.error.message == refusal);
    CHECK(rig.disk.at(other) == theirs);
    const SaveEnd exported = rig.app->saveCopy(rig.keeper().songToExport(), other, rig.app->agree(other));
    CHECK(exported.error.kind == ErrorKind::refused);
    CHECK(exported.error.message == refusal);
    CHECK(rig.disk.at(other) == theirs);
    const fs::path free = desktop / "Free.rib";
    CHECK(rig.app->save(free).saved);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(songIn(rig.disk, free) == "B");
    rig.app->change("C");
    CHECK(rig.app->save(free).saved);
    CHECK(songIn(rig.disk, free) == "C");
}

TEST_CASE("recovery with readable facts goes on as today with its suggested file")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "B");
    CHECK(copies[0].original == song);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
    CHECK(songIn(rig.disk, song) == "B");
}

TEST_CASE("a repaired song saved under a new name stays protected against its original after a crash")
{
    Rig rig;
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                           "\"tempo\": 120", "\"tempo\": 9999");
    rig.disk.put(song, damaged);
    rig.app->openFile(song);
    const fs::path newName = desktop / "New name.rib";
    rig.app->change("B");
    CHECK(rig.app->save(newName).saved);
    rig.app->change("C");
    rig.app->wait(8);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].original == newName);
    rig.app->recover(copies[0]);
    CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(song) == damaged);
}

TEST_CASE("Save as to a link that leads to the protected file is refused when the comparison fails")
{
    Rig rig;
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                           "\"tempo\": 120", "\"tempo\": 9999");
    rig.disk.put(song, damaged);
    const fs::path link = desktop / "Link.rib";
    rig.disk.links[link] = song;
    rig.app->openFile(song);
    rig.disk.failComparisons();
    const SaveEnd end = rig.app->save(link, rig.app->agree(link));
    CHECK(end.error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(song) == damaged);
}

TEST_CASE("the protected original is gone: the song goes on in its new file")
{
    for (const bool driveIsGone : {false, true}) {
        CAPTURE(driveIsGone);
        Rig rig;
        const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                               "\"tempo\": 120", "\"tempo\": 9999");
        const std::string theirs = songToText(*songNamed("Other"), test::synthRules()).value();
        const fs::path other = desktop / "Other.rib";
        rig.disk.put(onStick, damaged);
        rig.disk.put(other, theirs);
        rig.app->openFile(onStick);
        CHECK(rig.app->save(song).saved);
        if (driveIsGone)
            rig.disk.removedDrives.insert(stick);
        else
            rig.disk.takeAway(onStick);

        rig.app->change("B");
        CHECK(rig.app->save(song).saved);
        CHECK(songIn(rig.disk, song) == "B");
        CHECK(!rig.dot());

        // Without the drive, nobody can say that this is not the original under another name.
        const SaveEnd end = rig.app->save(other, rig.app->agree(other));
        CHECK(end.saved == !driveIsGone);
        CHECK((end.error.kind == ErrorKind::refused) == driveIsGone);
        CHECK((rig.disk.at(other) == theirs) == driveIsGone);
        CHECK(rig.app->save(desktop / "Free.rib").saved);
    }
}

TEST_CASE("a copy to pass on does not replace the song's own file when the comparison fails")
{
    SavedRig rig;
    const fs::path other = desktop / "Other.rib";
    rig.disk.put(other, *rig.disk.at(song));
    rig.app->change("B");
    rig.disk.failComparisons();
    CHECK(rig.app->saveCopy(other, rig.app->agree(other)).error.kind == ErrorKind::refused);
    CHECK(songIn(rig.disk, other) == "A");
    CHECK(rig.app->saveCopy(desktop / "Free.rib").saved);
}

TEST_CASE("a free name can be saved while the comparison fails")
{
    Rig rig;
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                           "\"tempo\": 120", "\"tempo\": 9999");
    rig.disk.put(song, damaged);
    rig.app->openFile(song);
    rig.disk.failComparisons();
    const fs::path free = desktop / "Free.rib";
    CHECK(rig.app->save(free).saved);
    CHECK(songIn(rig.disk, free) == "Damaged");
    CHECK(rig.disk.at(song) == damaged);
}

TEST_CASE("a recovery copy with a field that this version does not know, its note without the flag: after recovering, a save to the original is refused in the same way as for a newer song that was opened normally")
{
    Rig rig;
    rig.disk.put(song, songToText(*songNamed("A"), test::synthRules()).value());
    rig.app->openFile(song);
    rig.app->change("B");
    rig.app->wait(8);
    fs::path copy;
    for (const fs::path& path : rig.disk.filesIn(TestApp::privateFolder))
        if (path.extension() == ".song")
            copy = path;
    REQUIRE(!copy.empty());
    rig.disk.put(copy, test::with(rig.disk.at(copy).value(), "\"order\":", R"("later":1,"order":)"));
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK_FALSE(copies[0].keepOriginal);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
    CHECK(songIn(rig.disk, song) == "A");
}

TEST_CASE("the flag in the note is true and the copy loses nothing: still protected")
{
    Rig rig;
    rig.disk.put(song, songToText(*songNamed("A"), test::synthRules()).value());
    rig.app->openFile(song);
    rig.app->change("B");
    rig.app->wait(8);
    fs::path copy;
    for (const fs::path& path : rig.disk.filesIn(TestApp::privateFolder))
        if (path.extension() == ".song")
            copy = path;
    REQUIRE(!copy.empty());
    fs::path facts = copy;
    facts.replace_extension(".json");
    rig.disk.put(facts, test::with(rig.disk.at(facts).value(), "\"keepOriginal\": false", "\"keepOriginal\": true"));
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].keepOriginal);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksForName);
    CHECK(rig.app->save(song, rig.app->agree(song)).error.kind == ErrorKind::refused);
    CHECK(songIn(rig.disk, song) == "A");
}

TEST_CASE("neither: Save writes to the original as before")
{
    Rig rig;
    rig.disk.put(song, songToText(*songNamed("A"), test::synthRules()).value());
    rig.app->openFile(song);
    rig.app->change("B");
    rig.app->wait(8);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK_FALSE(copies[0].keepOriginal);
    rig.app->recover(copies[0]);
    CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
    CHECK(songIn(rig.disk, song) == "B");
}

TEST_CASE("a newer or repaired file stays, even when the person picks it and agrees to replace it")
{
    const fs::path otherName = stick / "Link to song.rib";
    Rig rig;
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), test::synthRules()).value(),
                                           "\"tempo\": 120", "\"tempo\": 9999");
    rig.disk.put(song, damaged);
    rig.disk.links[otherName] = song;
    rig.app->openFile(song);
    const auto checkItStays = [&] {
        for (const fs::path& name : {song, otherName}) {
            CAPTURE(name);
            CHECK(rig.app->save(name, rig.app->agree(name)).error.kind == ErrorKind::refused);
            CHECK(rig.app->saveCopy(name, rig.app->agree(name)).error.kind == ErrorKind::refused);
            CHECK(rig.disk.at(song) == damaged);
        }
    };
    checkItStays();
    CHECK(rig.app->save(desktop / "New name.rib").saved);
    checkItStays();

    // It is the original of that song only, also when that is exported once more.
    const SongToExport exported = rig.keeper().songToExport();
    rig.app->open("Another song");
    CHECK(rig.app->saveCopy(exported, otherName, rig.app->agree(song)).error.kind == ErrorKind::refused);
    CHECK(rig.disk.at(song) == damaged);
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
}

TEST_CASE("an export that is tried again writes the song that it was started with")
{
    const fs::path copy = desktop / "For a friend.rib";
    SavedRig rig;
    const SongToExport exported = rig.keeper().songToExport();
    rig.disk.failEvery("make file", ".saving", DiskResult::full);
    CHECK(!rig.app->saveCopy(exported, copy).saved);
    rig.app->open("Another song");
    rig.disk.repair();
    CHECK(rig.app->saveCopy(exported, copy).saved);
    CHECK(songIn(rig.disk, copy) == "A");
}

TEST_CASE("after a crash the song is offered with what a person needs to choose")
{
    SavedRig rig;
    rig.app->wait(100);
    rig.app->change("B");
    rig.app->wait(8);
    rig.killAndStart();
    auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "B");
    CHECK(copies[0].original == song);
    CHECK(copies[0].originalSaved);
    CHECK(copies[0].secondsSince1970 >= 100);

    rig.app->recover(copies[0]);
    CHECK(rig.dot());
    CHECK(rig.keeper().file() == song);
    CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
    CHECK(rig.app->save(song).trouble == SaveTrouble::nameIsTaken);
    CHECK(songIn(rig.disk, song) == "A");
    CHECK(rig.app->save(song, rig.app->agree(song)).saved);
    CHECK(songIn(rig.disk, song) == "B");
    CHECK(!rig.dot());
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(rig.offered().empty());
}

TEST_CASE("Later asks again at the next start, and Delete does not")
{
    Rig rig;
    rig.app->change("A");
    rig.app->wait(8);
    rig.killAndStart();
    CHECK(rig.app->leftCopies().size() == 1);
    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(rig.app->deleteCopy(copies[0]));
    CHECK(rig.offered().empty());
}

TEST_CASE("nothing is asked when the recovered song is in its file already")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    // As if the crash came between the last step of a save and dropping the copy.
    rig.disk.put(song, songToText(*songNamed("B"), test::synthRules()).value());
    CHECK(rig.offered().empty());
}

TEST_CASE("a second running copy of the app keeps its hands off the first one's copies")
{
    Rig rig;
    rig.app->change("A");
    rig.app->wait(8);
    TestApp second(rig.disk);
    CHECK(second.leftCopies().empty());
    CHECK(rig.offered() == Names{"A"});
}

TEST_CASE("after a crash with two songs open, each copy says which of the two it was")
{
    Rig rig;
    TestApp forB(rig.disk, {}, {}, test::synthRules(), WhichSong::b);
    forB.open("New song");
    rig.app->change("One");
    forB.change("Two");
    rig.app->wait(8);
    forB.wait(8);

    FakeDisk left = rig.disk;
    left.killApp();
    TestApp next(left);
    std::map<std::string, WhichSong> found;
    for (const LeftCopy& copy : next.leftCopies())
        found[copy.title] = copy.openAs;
    REQUIRE(found.size() == 2);
    CHECK(found.at("One") == WhichSong::a);
    CHECK(found.at("Two") == WhichSong::b);
}

TEST_CASE("a copy that gets a folder of its own still says which of the two songs it was")
{
    Rig rig;
    TestApp forB(rig.disk, {}, {}, test::synthRules(), WhichSong::b);
    forB.open("New song");
    forB.change("Two");
    forB.wait(8);

    FakeDisk left = rig.disk;
    left.killApp();
    auto found = findLeftBehind(left, TestApp::privateFolder);
    REQUIRE(found.copies.size() == 1);
    REQUIRE(moveToOwnFolder(left, TestApp::privateFolder, found.copies[0]));
    found = {}; // Nobody holds the folders any more, so the next start reads what is on the disk.
    const auto next = findLeftBehind(left, TestApp::privateFolder);
    REQUIRE(next.copies.size() == 1);
    CHECK(next.copies[0].title == "Two");
    CHECK(next.copies[0].openAs == WhichSong::b);
}

TEST_CASE("a copy that gets a folder of its own leaves nothing behind in the one before it")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    FakeDisk left = rig.disk;
    left.killApp();
    const auto found = findLeftBehind(left, TestApp::privateFolder);
    REQUIRE(found.copies.size() == 1);
    const auto before = found.copies[0].copy.parent_path();
    REQUIRE(left.filesIn(before).size() == 4); // The song, its facts, the note about the save, and the lock.
    const auto moved = moveToOwnFolder(left, TestApp::privateFolder, found.copies[0]);
    REQUIRE(moved);
    CHECK(songIn(left, moved.value().copy) == "B");
    CHECK(left.filesIn(before).empty());
    CHECK_FALSE(left.folders.contains(before));
}

TEST_CASE("a copy cannot be written: it is told once, and tried again")
{
    Rig rig;
    rig.disk.failEvery("make file", "copy-", DiskResult::full);
    rig.app->change("A");
    rig.app->wait(30);
    REQUIRE(rig.app->troubles.size() == 1);
    CHECK(rig.app->troubles[0].kind == Kind::noCopies);
    CHECK(!rig.app->troubles[0].error.message.empty());
    rig.disk.repair();
    rig.app->wait(10);
    CHECK(rig.offered() == Names{"A"});
}

TEST_CASE("the app has no folder of its own: nothing is lost, and it goes on trying")
{
    FakeDisk disk;
    disk.folders = {fs::path("/"), desktop, fs::path("/") / "private"};
    disk.failEvery("make folder", "", DiskResult::notAllowed);
    TestApp app(disk);
    app.open("New song");
    app.change("A");
    const SaveEnd end = app.save(song);
    CHECK(!end.saved);
    CHECK(!end.error.message.empty());
    CHECK(app.keeper->hasUnsavedChanges());
    app.wait(20);
    REQUIRE(app.troubles.size() == 1);
    CHECK(app.troubles[0].kind == Kind::noCopies);
    disk.repair();
    app.wait(10);
    CHECK(TestApp::offeredAfterKilling(disk) == Names{"A"});
    CHECK(app.save(song).saved);
    CHECK(!app.keeper->hasUnsavedChanges());
}

TEST_CASE("the app gets its own folder later: the next saves know the song's file")
{
    FakeDisk disk;
    disk.folders = {fs::path("/"), desktop, fs::path("/") / "private"};
    disk.failEvery("make folder", "", DiskResult::notAllowed);
    TestApp app(disk);
    app.open("New song");
    app.change("A");
    disk.repair();
    CHECK(app.save(song).saved);
    app.change("B");
    CHECK(app.save(song).saved);
    CHECK(songIn(disk, song) == "B");
    CHECK(app.saveCopy(song, app.agree(song)).error.kind == ErrorKind::refused);
}

TEST_CASE("the open song's file is deleted in the list: the dot comes back, and Save writes it again")
{
    SavedRig rig;
    rig.disk.takeAway(song);
    std::optional<bool> dotInAnswer;
    const auto then = [&] { dotInAnswer = rig.dot(); };
    rig.keeper().fileWasDeleted(desktop / "Something else.rib", then);
    CHECK(!dotInAnswer);
    rig.app->finishAll();
    CHECK(dotInAnswer == false);
    rig.keeper().fileWasDeleted(song, then);
    rig.app->finishAll();
    CHECK(dotInAnswer == true);
    CHECK(rig.dot());
    CHECK(rig.app->save(rig.keeper().file()).saved);
    CHECK(!rig.dot());
}

TEST_CASE("the open song's file is deleted, and the app closes at once: closing waits until the dot is right")
{
    SavedRig rig;
    rig.disk.takeAway(song);
    rig.keeper().fileWasDeleted(song, [] {});
    std::optional<bool> dotWhenAsked;
    rig.keeper().whenNoSaveRuns([&] { dotWhenAsked = rig.dot(); });
    while (rig.app->step(Lane::screen)) {
    }
    CHECK(!dotWhenAsked);
    rig.app->finishAll();
    CHECK(dotWhenAsked == true);
}

TEST_CASE("before another song is opened, saves end and the dot is right")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    rig.keeper().save(song, {}, [](const SaveEnd&) {});
    bool asked = false;
    rig.keeper().whenNoSaveRuns([&] {
        asked = true;
        CHECK(!rig.dot());
        CHECK(!rig.keeper().isSaving());
    });
    CHECK(!asked);
    rig.app->finishAll();
    CHECK(asked);
}

TEST_CASE("files left behind by a save are told at every start until the person has seen where they are")
{
    SavedRig rig;
    rig.app->change("B");
    // Another program takes the name between the two renames, so the old file cannot get it back.
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == song)
            rig.disk.put(song, "from another program");
    };
    const SaveEnd end = rig.app->save(song);
    rig.disk.beforeCall = {};
    CHECK(end.finished);
    REQUIRE(end.leftThere.size() == 1);
    CHECK(songIn(rig.disk, end.leftThere[0]) == "A");

    // The app is gone before the page could show it.
    for (int start = 1; start <= 2; ++start) {
        rig.killAndStart();
        static_cast<void>(rig.app->leftCopies());
        REQUIRE(rig.app->troubles.size() == 1);
        CHECK(rig.app->troubles[0].kind == Kind::filesLeft);
        CHECK(rig.app->troubles[0].save.leftThere == end.leftThere);
        rig.app->wait(30);
        CHECK(rig.app->troubles.size() == 1);
    }
    rig.keeper().filesWereShown(rig.app->troubles[0].save);
    rig.app->finishAll();
    rig.killAndStart();
    static_cast<void>(rig.app->leftCopies());
    CHECK(rig.app->troubles.empty());
    CHECK(songIn(rig.disk, end.leftThere[0]) == "A");
}

TEST_CASE("after giving up a save the person hears where its files are")
{
    SavedRig rig;
    rig.app->change("B");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!rig.app->save(song).finished);
    REQUIRE(rig.app->troubles.size() == 1);
    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    REQUIRE(rig.app->troubles.size() == 2);
    CHECK(rig.app->troubles[1].kind == Kind::filesLeft);
    REQUIRE(rig.app->troubles[1].save.leftThere.size() == 1);
    CHECK(songIn(rig.disk, rig.app->troubles[1].save.leftThere[0]) == "A");
    CHECK(!rig.dot());

    // From now on the files stay as they are.
    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.app->save(song).saved);
    CHECK(rig.disk.filesIn(desktop).size() == 2);
    rig.keeper().filesWereShown(rig.app->troubles[1].save);
    rig.app->finishAll();
    rig.app.reset();
    CHECK(rig.disk.filesIn(TestApp::privateFolder).empty());
    CHECK(rig.disk.filesIn(desktop).size() == 2);
}

TEST_CASE("giving up while the app cannot read its own notes: it goes on quietly")
{
    SavedRig rig;
    rig.app->change("B");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!rig.app->save(song).finished);
    REQUIRE(rig.app->troubles.size() == 1);
    rig.disk.failEvery("read", ".note", DiskResult::notAllowed);
    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    CHECK(rig.app->troubles.size() == 1);
    rig.app->wait(30);
    CHECK(rig.app->troubles.size() == 1);

    rig.disk.repair();
    rig.app->wait(11);
    CHECK(!rig.dot());
    CHECK(rig.disk.filesIn(desktop).size() == 1);
}

TEST_CASE("giving up a save whose recovery copy cannot be removed goes on quietly")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    REQUIRE(rig.offered() == Names{"B"});
    rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
    const auto end = rig.app->save(song);
    CHECK(end.saved);
    CHECK(!end.finished);
    REQUIRE(rig.app->troubles.size() == 1);
    CHECK(rig.app->troubles[0].kind == Kind::saveNotFinished);

    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    CHECK(rig.app->troubles.size() == 1);
    rig.app->wait(30);
    CHECK(rig.app->troubles.size() == 1);
    CHECK(rig.dot());

    rig.disk.repair();
    rig.app->wait(11);
    CHECK(!rig.dot());
    rig.app.reset();
    CHECK(rig.disk.filesIn(TestApp::privateFolder).empty());
    CHECK(songIn(rig.disk, song) == "B");
}

TEST_CASE("after a new start with the copy still locked, giving up asks once and offers no older copy")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
    CHECK(!rig.app->save(song).finished);
    REQUIRE(rig.app->troubles.size() == 1);
    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    CHECK(rig.app->troubles.size() == 1);

    rig.killAndStart();
    const auto copies = rig.app->leftCopies();
    CHECK(copies.empty());
    REQUIRE(rig.app->troubles.size() == 1);
    CHECK(rig.app->troubles[0].kind == Kind::saveNotFinished);
    rig.keeper().giveUp(rig.app->troubles[0].number);
    rig.app->finishAll();
    rig.app->wait(30);
    CHECK(rig.app->troubles.size() == 1);
}

TEST_CASE("nothing is left in the app's folder when it closes after everything is saved")
{
    SavedRig rig;
    rig.app->change("B");
    rig.app->wait(8);
    CHECK(rig.app->save(song).saved);
    rig.app.reset();
    CHECK(rig.disk.filesIn(TestApp::privateFolder).empty());
    CHECK(rig.disk.filesIn(desktop).size() == 1);
}
