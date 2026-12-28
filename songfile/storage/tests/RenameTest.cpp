#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::Stopped;
using test::TestApp;

namespace {

namespace fs = std::filesystem;
using Lane = TestApp::Lane;
using Paths = std::vector<fs::path>;

const fs::path desktop = fs::path("/") / "desktop";
const fs::path stick = fs::path("/") / "stick";
const fs::path oldName = desktop / "Bus.rib";
const fs::path newName = desktop / "Night bus.rib";
const fs::path other = desktop / "Other.rib";
const fs::path letter = desktop / "Letter.txt";

std::string textOfSong(const std::string& name)
{
    return songToText(*songNamed(name), test::synthRules()).value();
}

/// The song A is open and saved as Bus.rib. Two files of somebody else are beside it.
struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"), desktop, stick, fs::path("/") / "private"};
        disk.put(other, textOfSong("Other"));
        disk.put(letter, "a letter");
        app.emplace(disk);
        app->open("New song");
        app->change("A");
        REQUIRE(app->save(oldName).saved);
        REQUIRE(!dot());
    }
    /// The app still uses the disk while it closes, when the test's own variables are gone.
    ~Rig() { disk.beforeCall = {}; }

    SongKeeper& keeper() { return *app->keeper; }
    bool dot() { return keeper().hasUnsavedChanges(); }

    /// Work that is not saved, with a recovery copy of it.
    void leaveUnsaved(const std::string& song)
    {
        app->change(song);
        app->wait(8);
    }

    /// The person did nothing more before the app was gone.
    void killAndStart()
    {
        const auto files = disk.files;
        const auto folders = disk.folders;
        disk.beforeCall = {};
        disk.repair();
        app.reset();
        disk.restart();
        disk.files = files;
        disk.folders = folders;
        disk.killApp();
        app.emplace(disk);
        left = app->leftCopies();
        app->wait(11);
    }

    /// The song is in this file alone, nothing else has come, and the files of others are as they were.
    void checkOnly(const fs::path& file, const std::string& song)
    {
        CHECK(songIn(disk, file) == song);
        Paths expected{file, other, letter};
        std::ranges::sort(expected);
        Paths there = disk.filesIn(desktop);
        const Paths onStick = disk.filesIn(stick);
        there.insert(there.end(), onStick.begin(), onStick.end());
        std::ranges::sort(there);
        for (const KeeperTrouble& trouble : app->troubles) // The start after a crash says what it could not remove.
            for (const fs::path& each : trouble.save.leftThere)
                std::erase(there, each);
        CHECK(there == expected);
        CHECK(disk.at(other) == textOfSong("Other"));
        CHECK(disk.at(letter) == "a letter");
    }

    FakeDisk disk;
    std::optional<TestApp> app;
    std::vector<LeftCopy> left;
};

void checkNotRenamed(const RenameEnd& end, SaveTrouble trouble)
{
    CHECK(!end.renamed);
    CHECK(end.before == oldName);
    CHECK(end.file == oldName);
    CHECK(end.trouble == trouble);
    CHECK(!end.error.message.empty());
}

/// Stops the app at each point of this work, and starts it again.
void stopAnywhere(const std::function<void(Rig&)>& prepare, const std::function<void(Rig&)>& work,
                  const std::function<void(Rig&)>& check)
{
    const auto stops = [&] {
        Rig rig;
        prepare(rig);
        rig.disk.restart();
        work(rig);
        return rig.disk.stops();
    }();
    REQUIRE(!stops.empty());
    for (const auto& [call, moment] : stops) {
        Rig rig;
        prepare(rig);
        rig.disk.restart();
        rig.disk.stopAt(call, moment);
        bool isStopped = false;
        try {
            work(rig);
        } catch (const Stopped&) {
            isStopped = true;
        }
        CHECK(isStopped);
        CAPTURE(rig.disk.call(call));
        CAPTURE(call);
        rig.killAndStart();
        check(rig);
    }
}

} // namespace

TEST_CASE("rename: the song is saved, and then its file gets the new name")
{
    Rig rig;
    rig.app->change("B");
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.saved);
    CHECK(save.finished);
    CHECK(save.file == oldName);
    CHECK(end.renamed);
    CHECK(end.trouble == SaveTrouble::none);
    CHECK(end.before == oldName);
    CHECK(end.file == newName);
    CHECK(end.content == checksumOf(textOfSong("B")));
    rig.checkOnly(newName, "B");
    CHECK(rig.keeper().file() == newName);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(!rig.dot());
    CHECK(rig.app->troubles.empty());

    rig.app->change("C");
    CHECK(rig.app->save(rig.keeper().file()).saved);
    rig.checkOnly(newName, "C");
    CHECK(!rig.dot());
}

TEST_CASE("rename: it writes the title that the song has, whatever the new name is")
{
    Rig rig;
    rig.app->change("The title of the caller");
    CHECK(rig.app->rename(newName).rename.renamed);
    rig.checkOnly(newName, "The title of the caller");
}

TEST_CASE("rename: the second step alone changes only the name")
{
    Rig rig;
    rig.leaveUnsaved("B");
    const std::string before = rig.disk.at(oldName).value();
    const RenameEnd end = rig.app->renameFile(newName);
    CHECK(end.renamed);
    CHECK(end.content == checksumOf(before));
    rig.checkOnly(newName, "A");
    CHECK(rig.keeper().file() == newName);
    CHECK(rig.dot());

    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
    CHECK(rig.left[0].original == newName);
    rig.app->recover(rig.left[0]);
    CHECK(rig.app->save(rig.keeper().file(), rig.app->agree(newName)).saved);
    rig.checkOnly(newName, "B");
}

TEST_CASE("rename: into another folder on the same drive")
{
    Rig rig;
    CHECK(rig.app->renameFile(stick / "Bus.rib").renamed);
    rig.checkOnly(stick / "Bus.rib", "A");
    CHECK(rig.keeper().file() == stick / "Bus.rib");
}

TEST_CASE("rename: to the name that it has")
{
    Rig rig;
    rig.app->change("B");
    const auto [save, end] = rig.app->rename(oldName);
    CHECK(save.saved);
    CHECK(end.renamed);
    rig.checkOnly(oldName, "B");
}

TEST_CASE("rename: only the capital letters change")
{
    Rig rig;
    SUBCASE("on a drive for which that is the same name") { rig.disk.drivesThatIgnoreCase = {desktop, fs::path("/")}; }
    SUBCASE("on another drive") {}
    rig.app->change("B");
    CHECK(rig.app->rename(desktop / "BUS.rib").rename.renamed);
    rig.checkOnly(desktop / "BUS.rib", "B");
    CHECK(rig.keeper().file() == desktop / "BUS.rib");
    rig.app->change("C");
    CHECK(rig.app->save(rig.keeper().file()).saved);
    rig.checkOnly(desktop / "BUS.rib", "C");
}

TEST_CASE("rename: a taken name stays with its file, and the song is saved under its old one")
{
    Rig rig;
    rig.app->change("B");
    SUBCASE("by a song")
    {
        const auto [save, end] = rig.app->rename(other);
        CHECK(save.saved);
        checkNotRenamed(end, SaveTrouble::nameIsTaken);
    }
    SUBCASE("by a song with other capital letters")
    {
        rig.disk.drivesThatIgnoreCase = {desktop, fs::path("/")};
        const auto [save, end] = rig.app->rename(desktop / "OTHER.rib");
        CHECK(save.saved);
        checkNotRenamed(end, SaveTrouble::nameIsTaken);
    }
    SUBCASE("by a folder")
    {
        rig.disk.folders.insert(newName);
        const auto [save, end] = rig.app->rename(newName);
        CHECK(save.saved);
        checkNotRenamed(end, SaveTrouble::other);
    }
    rig.checkOnly(oldName, "B");
    CHECK(rig.keeper().file() == oldName);
    CHECK(!rig.dot());
    rig.killAndStart();
    CHECK(rig.left.empty());
    rig.checkOnly(oldName, "B");
}

TEST_CASE("rename: a name that is taken right before the rename stays with that file")
{
    Rig rig;
    rig.app->change("B");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == newName)
            rig.disk.put(newName, "from another program");
    };
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.saved);
    checkNotRenamed(end, SaveTrouble::nameIsTaken);
    CHECK(rig.disk.at(newName) == "from another program");
    CHECK(songIn(rig.disk, oldName) == "B");
}

TEST_CASE("rename: a read-only file, folder or drive")
{
    Rig rig;
    rig.app->change("B");
    SUBCASE("the file")
    {
        rig.disk.readOnly = {oldName};
        const auto [save, end] = rig.app->rename(newName);
        CHECK(save.trouble == SaveTrouble::mayNotBeChanged);
        CHECK(!end.renamed);
        checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::mayNotBeChanged);
        rig.checkOnly(oldName, "A");
        CHECK(rig.dot());
    }
    SUBCASE("the folder")
    {
        rig.disk.failEvery("make file", ".saving", DiskResult::notAllowed);
        rig.disk.failEvery("rename", "Night bus", DiskResult::notAllowed);
        const auto [save, end] = rig.app->rename(newName);
        CHECK(!save.saved);
        CHECK(!end.renamed);
        checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
        rig.checkOnly(oldName, "A");
        CHECK(rig.dot());
    }
    SUBCASE("a drive that could replace a file")
    {
        rig.disk.drivesThatCannotRename = {desktop};
        CHECK(rig.app->rename(newName).save.trouble == SaveTrouble::driveIsNotSafe);
        checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::driveIsNotSafe);
        rig.checkOnly(oldName, "A");
    }
}

TEST_CASE("rename: a stick can take a save, but it could lose a song during a rename")
{
    Rig rig;
    rig.disk.drivesThatRenameInSteps = {desktop};
    rig.app->change("B");
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.saved);
    checkNotRenamed(end, SaveTrouble::driveIsNotSafe);
    CHECK(end.error.message ==
          "Files cannot be renamed or moved safely on this drive. Save a new one instead.");
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::driveIsNotSafe);
    rig.checkOnly(oldName, "B");
    CHECK(!rig.dot());
}

TEST_CASE("rename: another program has the file open, and the song is saved under its old name")
{
    Rig rig;
    rig.app->change("B");
    rig.disk.failEvery("rename", "Night bus", DiskResult::inUse);
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.saved);
    checkNotRenamed(end, SaveTrouble::other);
    CHECK(end.error.message.find("in use") != std::string::npos);
    rig.checkOnly(oldName, "B");
    CHECK(!rig.dot());

    rig.disk.repair();
    CHECK(rig.app->renameFile(newName).renamed);
    rig.checkOnly(newName, "B");
}

TEST_CASE("rename: somebody has deleted the file")
{
    Rig rig;
    rig.disk.takeAway(oldName);
    SUBCASE("the save writes it again")
    {
        CHECK(rig.app->rename(newName).rename.renamed);
        rig.checkOnly(newName, "A");
        CHECK(!rig.dot());
    }
    SUBCASE("without a save there is nothing to rename")
    {
        checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
        CHECK(!rig.disk.has(newName));
        CHECK(!rig.disk.has(oldName));
    }
}

TEST_CASE("rename: something else has changed the file")
{
    Rig rig;
    rig.disk.put(oldName, textOfSong("Theirs"));
    rig.app->change("B");
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.trouble == SaveTrouble::nameIsTaken);
    CHECK(!end.renamed);
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
    rig.checkOnly(oldName, "Theirs");
    CHECK(rig.dot());

    CHECK(rig.app->rename(newName, rig.app->agree(oldName)).rename.renamed);
    rig.checkOnly(newName, "B");
}

TEST_CASE("rename: something else has changed the file between the two steps")
{
    Rig rig;
    rig.app->change("B");
    CHECK(rig.app->save(oldName).saved);
    rig.disk.put(oldName, textOfSong("Theirs"));
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
    rig.checkOnly(oldName, "Theirs");
}

TEST_CASE("rename: a song without a file, and one whose file must stay as it is")
{
    SUBCASE("a new song")
    {
        Rig rig;
        rig.app->open("New song");
        const auto [save, end] = rig.app->rename(newName);
        CHECK(!save.saved);
        CHECK(!end.renamed);
        CHECK(!rig.app->renameFile(newName).renamed);
        rig.checkOnly(oldName, "A");
    }
    SUBCASE("a damaged song")
    {
        Rig rig;
        const std::string damaged = test::with(textOfSong("Damaged"), "\"tempo\": 120", "\"tempo\": 9999");
        rig.disk.put(oldName, damaged);
        rig.app->openFile(oldName);
        const auto [save, end] = rig.app->rename(newName, rig.app->agree(oldName));
        CHECK(save.error.kind == ErrorKind::refused);
        CHECK(!end.renamed);
        CHECK(!rig.app->renameFile(newName).renamed);
        CHECK(rig.disk.at(oldName) == damaged);
        CHECK(!rig.disk.has(newName));
    }
}

TEST_CASE("rename: a recovered song asks before it replaces its file")
{
    Rig rig;
    rig.leaveUnsaved("B");
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    rig.app->recover(rig.left[0]);
    CHECK(rig.app->rename(newName).save.trouble == SaveTrouble::nameIsTaken);
    CHECK(!rig.app->renameFile(newName).renamed);
    rig.checkOnly(oldName, "A");
    CHECK(rig.app->rename(newName, rig.app->agree(oldName)).rename.renamed);
    rig.checkOnly(newName, "B");
}

TEST_CASE("rename: it waits until a save of the file has tidied up")
{
    // The note of such a save gives the old name an older content, if the new one is not under it.
    Rig rig;
    rig.app->change("B");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    const auto [save, end] = rig.app->rename(newName);
    CHECK(save.saved);
    CHECK(!save.finished);
    checkNotRenamed(end, SaveTrouble::other);
    CHECK(songIn(rig.disk, oldName) == "B");
    CHECK(!rig.disk.has(newName));

    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.app->renameFile(newName).renamed);
    rig.checkOnly(newName, "B");
    rig.killAndStart();
    CHECK(rig.left.empty());
    rig.checkOnly(newName, "B");
}

TEST_CASE("rename: it also waits for a save of the file in another copy of the app")
{
    Rig rig;
    TestApp another(rig.disk);
    another.openFile(oldName);
    another.change("Theirs");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!another.save(oldName).finished);
    rig.disk.repair();
    rig.app->openFile(oldName);
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
    another.wait(11);
    CHECK(rig.app->renameFile(newName).renamed);
    rig.checkOnly(newName, "Theirs");
}

TEST_CASE("rename: nobody can say whether a save of the file is open")
{
    Rig rig;
    rig.disk.failEvery("list", "saves", DiskResult::inUse);
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
    rig.disk.repair();
    rig.checkOnly(oldName, "A");
    CHECK(rig.app->renameFile(newName).renamed);
}

TEST_CASE("rename: the app cannot note where the recovery copy belongs, so the name stays")
{
    Rig rig;
    rig.disk.failEvery("make file", "saved-", DiskResult::full);
    checkNotRenamed(rig.app->renameFile(newName), SaveTrouble::other);
    rig.checkOnly(oldName, "A");
}

TEST_CASE("rename: the drive reports an error, although the file has its new name")
{
    Rig rig;
    rig.app->change("B");
    rig.disk.failEvery("rename", "Night bus", DiskResult::unreachable);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind != "rename" || path != newName || !rig.disk.has(oldName))
            return;
        rig.disk.put(newName, rig.disk.at(oldName).value());
        rig.disk.takeAway(oldName);
    };
    CHECK(rig.app->rename(newName).rename.renamed);
    rig.checkOnly(newName, "B");
    CHECK(rig.keeper().file() == newName);
    CHECK(!rig.dot());
}

TEST_CASE("rename: two ways to write one name")
{
    Rig rig;
    const fs::path apart = desktop / pathOf("Cafe\u0301.rib");
    const fs::path together = desktop / pathOf("Café.rib");
    CHECK(rig.app->renameFile(apart).renamed);
    SUBCASE("the drive takes both for the same, so nothing has to change")
    {
        rig.disk.links[together] = apart;
        rig.disk.failEvery("rename", textOf(together.filename()), DiskResult::taken);
        const RenameEnd end = rig.app->renameFile(together);
        CHECK(end.renamed);
        CHECK(end.file == apart);
        rig.disk.links.clear();
    }
    SUBCASE("a second name of the same file is taken")
    {
        rig.disk.put(together, rig.disk.at(apart).value());
        rig.disk.links[together] = apart;
        CHECK(rig.app->renameFile(together).trouble == SaveTrouble::nameIsTaken);
        rig.disk.links.clear();
        rig.disk.takeAway(together);
    }
    CHECK(rig.keeper().file() == apart);
    rig.checkOnly(apart, "A");
}

TEST_CASE("rename: Save before the answer has come goes to the new name")
{
    Rig rig;
    rig.app->change("B");
    bool isRenamed = false;
    bool isSaved = false;
    SUBCASE("once")
    {
        rig.keeper().rename(newName, {}, [&](const SaveEnd&, const RenameEnd& end) { isRenamed = end.renamed; });
        while (!rig.disk.has(newName)) // The screen has not heard of it.
            REQUIRE((rig.app->step(Lane::saves) || rig.app->step(Lane::screen)));
    }
    SUBCASE("and Rename twice")
    {
        rig.keeper().renameFile(desktop / "Late bus.rib", [](const RenameEnd& end) { CHECK(end.renamed); });
        rig.keeper().renameFile(newName, [&](const RenameEnd& end) { isRenamed = end.renamed; });
    }
    REQUIRE(rig.keeper().file() == oldName);
    CHECK(rig.keeper().isSaving());
    rig.app->change("C");
    rig.keeper().save(oldName, {}, [&](const SaveEnd& end) {
        isSaved = end.saved;
        CHECK(end.file == newName);
    });
    rig.app->finishAll();
    CHECK(isRenamed);
    CHECK(isSaved);
    rig.checkOnly(newName, "C");
    CHECK(rig.keeper().file() == newName);
    CHECK(!rig.dot());
}

TEST_CASE("rename: Save as to the old name after a rename makes a new file")
{
    Rig rig;
    CHECK(rig.app->renameFile(newName).renamed);
    rig.app->change("B");
    CHECK(rig.app->save(oldName).saved);
    CHECK(songIn(rig.disk, newName) == "A");
    CHECK(songIn(rig.disk, oldName) == "B");
    CHECK(rig.keeper().file() == oldName);
}

TEST_CASE("rename: Save as was chosen before it, so the song has another file by then")
{
    Rig rig;
    const fs::path onStick = stick / "Bus.rib";
    bool isRenamed = false;
    rig.keeper().save(onStick, {}, [](const SaveEnd& end) { CHECK(end.saved); });
    rig.keeper().renameFile(newName, [&](const RenameEnd& end) { isRenamed = end.renamed; });
    rig.app->finishAll();
    CHECK(!isRenamed);
    CHECK(songIn(rig.disk, oldName) == "A");
    CHECK(songIn(rig.disk, onStick) == "A");
    CHECK(rig.keeper().file() == onStick);
}

TEST_CASE("rename: undo to the saved song while it runs takes the dot away")
{
    Rig rig;
    rig.app->change("B");
    rig.keeper().renameFile(newName, [](const RenameEnd& end) { CHECK(end.renamed); });
    rig.app->change("A");
    rig.app->finishAll();
    CHECK(!rig.dot());
    rig.checkOnly(newName, "A");
    rig.killAndStart();
    CHECK(rig.left.empty());
}

TEST_CASE("rename: before another song is opened, it has ended")
{
    Rig rig;
    rig.app->change("B");
    bool isRenamed = false;
    bool isFree = false;
    rig.keeper().rename(newName, {}, [&](const SaveEnd&, const RenameEnd& end) {
        CHECK(!isFree);
        isRenamed = end.renamed;
    });
    rig.keeper().whenNoSaveRuns([&] { isFree = true; });
    rig.app->finishAll();
    CHECK(isRenamed);
    CHECK(isFree);
    CHECK(!rig.keeper().isSaving());
}

TEST_CASE("rename: the recovery copy stays with the song when another file gets the old name")
{
    Rig rig;
    rig.leaveUnsaved("B");
    CHECK(rig.app->renameFile(newName).renamed);
    SUBCASE("at once") {}
    SUBCASE("after a newer copy")
    {
        rig.leaveUnsaved("C");
    }
    rig.disk.put(oldName, textOfSong("Theirs"));
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == newName);
}

TEST_CASE("rename: stopped anywhere, the song is complete under one of the two names")
{
    const auto prepare = [](Rig& rig) { rig.leaveUnsaved("B"); };
    const auto work = [](Rig& rig) { rig.app->rename(newName); };
    stopAnywhere(prepare, work, [](Rig& rig) {
        const bool hasNew = rig.disk.has(newName);
        const fs::path file = hasNew ? newName : oldName;
        const bool isSaved = songIn(rig.disk, file) == "B";
        rig.checkOnly(file, isSaved ? "B" : "A");
        CHECK((isSaved || !hasNew));
        CHECK(rig.left.size() == (isSaved ? 0U : 1U));
        for (const LeftCopy& copy : rig.left) {
            CHECK(songIn(rig.disk, copy.copy) == "B");
            CHECK(copy.original == file);
        }
    });
}

TEST_CASE("rename: stopped anywhere in the second step, unsaved work comes back for the file that is there")
{
    const auto prepare = [](Rig& rig) { rig.leaveUnsaved("B"); };
    const auto work = [](Rig& rig) { rig.app->renameFile(newName); };
    bool wasOld = false;
    bool wasNew = false;
    stopAnywhere(prepare, work, [&](Rig& rig) {
        const fs::path file = rig.disk.has(newName) ? newName : oldName;
        (file == newName ? wasNew : wasOld) = true;
        rig.checkOnly(file, "A");
        REQUIRE(rig.left.size() == 1);
        CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
        CHECK(rig.left[0].original == file);
    });
    CHECK(wasOld);
    CHECK(wasNew);
}

TEST_CASE("rename: stopped anywhere while newer work gets its recovery copy")
{
    const auto prepare = [](Rig& rig) { rig.leaveUnsaved("B"); };
    const auto work = [](Rig& rig) {
        rig.keeper().renameFile(newName, [](const RenameEnd&) {});
        rig.app->change("C");
        for (int second = 0; second < 8; ++second) { // The drive with the song is slow.
            rig.app->now += std::chrono::seconds(1);
            rig.keeper().tick();
            while (rig.app->step(Lane::copies) || rig.app->step(Lane::screen)) {
            }
        }
        rig.app->finishAll();
    };
    stopAnywhere(prepare, work, [&](Rig& rig) {
        const fs::path file = rig.disk.has(newName) ? newName : oldName;
        rig.checkOnly(file, "A");
        REQUIRE(rig.left.size() == 1);
        CHECK(rig.left[0].original == file);
    });
}

TEST_CASE("rename: the song's file was deleted, and then the app is killed: the recovery copy is not for the new name")
{
    Rig rig;
    rig.leaveUnsaved("B");
    rig.disk.takeAway(oldName);
    CHECK(!rig.app->renameFile(newName).renamed);
    rig.disk.put(newName, textOfSong("Theirs"));
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == oldName);
}

TEST_CASE("rename: it did not work, and then other files get both names: the recovery copy is still for the old one")
{
    Rig rig;
    rig.leaveUnsaved("B");
    rig.disk.failEvery("rename", "Night bus", DiskResult::inUse);
    CHECK(!rig.app->renameFile(newName).renamed);
    rig.disk.repair();
    rig.disk.takeAway(oldName);
    rig.disk.put(newName, textOfSong("Theirs"));
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == oldName);
}

TEST_CASE("rename: after Save as, the recovery copy is for that file")
{
    Rig rig;
    CHECK(rig.app->renameFile(newName).renamed);
    CHECK(rig.app->save(stick / "Bus.rib").saved);
    rig.leaveUnsaved("B");
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == stick / "Bus.rib");
}

TEST_CASE("rename: nothing is left in the app's folder when it closes")
{
    Rig rig;
    rig.leaveUnsaved("B");
    CHECK(rig.app->rename(newName).rename.renamed);
    rig.app.reset();
    CHECK(rig.disk.filesIn(TestApp::privateFolder).empty());
}

TEST_CASE("rename: whatever call fails, the song is complete under one of the two names, and the app knows which")
{
    for (const DiskResult way : {DiskResult::inUse, DiskResult::full, DiskResult::unreachable, DiskResult::notAllowed}) {
        const int calls = [] {
            Rig rig;
            rig.leaveUnsaved("B");
            rig.disk.restart();
            rig.app->rename(newName);
            return rig.disk.calls();
        }();
        for (int call = 1; call <= calls; ++call) {
            Rig rig;
            rig.leaveUnsaved("B");
            rig.disk.restart();
            rig.disk.failOnly(call, way);
            const auto [save, end] = rig.app->rename(newName);
            CAPTURE(rig.disk.call(call));
            CAPTURE(call);
            rig.app->wait(11);
            const bool isSaved = songIn(rig.disk, rig.keeper().file()) == "B";
            CHECK((isSaved || !save.saved)); // One that is not finished can end well later.
            CHECK((save.saved || !end.renamed));
            CHECK(rig.keeper().file() == (end.renamed ? newName : oldName));
            CHECK(rig.dot() == !isSaved);
            rig.checkOnly(rig.keeper().file(), isSaved ? "B" : "A");
        }
    }
}

TEST_CASE("rename: Save as to an earlier name while another rename is on its way makes a new file")
{
    Rig rig;
    const fs::path between = desktop / "Late bus.rib";
    CHECK(rig.app->renameFile(between).renamed); // The screen has heard of this one.
    rig.keeper().renameFile(newName, [](const RenameEnd& end) { CHECK(end.renamed); });
    while (!rig.disk.has(newName)) // But not of this one.
        REQUIRE(rig.app->step(Lane::saves));
    REQUIRE(rig.keeper().file() == between);
    rig.app->change("B");
    bool isSaved = false;
    rig.keeper().save(oldName, {}, [&](const SaveEnd& end) {
        isSaved = end.saved;
        CHECK(end.file == oldName);
    });
    rig.app->finishAll();
    CHECK(isSaved);
    CHECK(songIn(rig.disk, oldName) == "B");
    CHECK(songIn(rig.disk, newName) == "A");
    CHECK(rig.keeper().file() == oldName);
}

TEST_CASE("rename: a copy of the song before that could not be deleted stays with its own file")
{
    Rig rig;
    rig.leaveUnsaved("B"); // For Bus.rib. The person does not want it.
    rig.disk.failEvery("remove", "copy-", DiskResult::inUse);
    rig.app->openFile(other);
    SUBCASE("with a new name") { CHECK(rig.app->renameFile(newName).renamed); }
    SUBCASE("stopped right after the new name")
    {
        rig.disk.afterCall = [&](const std::string& kind, const fs::path&) {
            if (kind == "rename" && rig.disk.has(newName))
                throw Stopped{};
        };
        CHECK_THROWS_AS(rig.app->renameFile(newName), Stopped);
        rig.disk.afterCall = {};
    }
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
    CHECK(rig.left[0].original == oldName);
}

TEST_CASE("rename: another program replaces the file right before it gets its new name")
{
    Rig rig;
    rig.leaveUnsaved("B");
    bool isOldNameTaken = false;
    SUBCASE("and the old name is free again") {}
    SUBCASE("and the old name is taken again") { isOldNameTaken = true; }
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename" && !rig.disk.has(newName))
            rig.disk.put(oldName, "theirs");
    };
    rig.disk.afterCall = [&](const std::string& kind, const fs::path&) {
        if (kind == "rename" && rig.disk.has(newName) && std::exchange(isOldNameTaken, false)) {
            rig.disk.beforeCall = {};
            rig.disk.put(oldName, "a third one");
        }
    };
    const RenameEnd end = rig.app->renameFile(newName);
    rig.disk.beforeCall = rig.disk.afterCall = {};
    CHECK(!end.renamed);
    CHECK(end.file == oldName);
    CHECK(rig.keeper().file() == oldName);
    CHECK(!end.error.message.empty());
    const auto atOldName = rig.disk.at(oldName);
    const auto atNewName = rig.disk.at(newName);
    CHECK((atOldName == "theirs" || atNewName == "theirs")); // It is never lost.
    CHECK((atOldName == "theirs" ? !atNewName : atOldName == "a third one"));
    CHECK(rig.app->save(oldName).trouble == SaveTrouble::nameIsTaken); // And never taken for ours.
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == oldName);
}

TEST_CASE("rename: the file under its new name cannot be read right after the rename")
{
    Rig rig;
    rig.leaveUnsaved("B");
    rig.disk.failEvery("read", "Night bus", DiskResult::inUse);
    const RenameEnd end = rig.app->renameFile(newName);
    CHECK(end.renamed);
    CHECK(end.file == newName);
    CHECK(!end.content.has_value());
    CHECK(rig.keeper().file() == newName);
    CHECK(songIn(rig.disk, newName) == "A");
    rig.disk.repair();
    CHECK(rig.app->save(newName).trouble == SaveTrouble::nameIsTaken);
    CHECK(songIn(rig.disk, newName) == "A");
    CHECK(rig.dot());
}
