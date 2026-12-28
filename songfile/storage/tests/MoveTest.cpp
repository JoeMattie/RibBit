#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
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

const fs::path desktop = fs::path("/") / "desktop";
const fs::path songs = desktop / "Songs";
const fs::path drafts = songs / "Drafts";
const fs::path stick = fs::path("/") / "stick";
const fs::path open = songs / "Bus.rib";
const fs::path openInDrafts = drafts / "Bus.rib";
const fs::path other = songs / "Lake.rib";
const fs::path otherInDrafts = drafts / "Lake.rib";
const fs::path letter = drafts / "Letter.txt";

std::string textOfSong(const std::string& name)
{
    return songToText(*songNamed(name), test::synthRules()).value();
}

std::string damagedSong()
{
    return test::with(textOfSong("Damaged"), "\"tempo\": 120", "\"tempo\": 9999");
}

std::vector<fs::path> namesOf(const std::map<fs::path, std::string>& files)
{
    std::vector<fs::path> names;
    for (const auto& [name, contents] : files)
        names.push_back(name);
    return names;
}

/// The song A is open and saved as Bus.rib. Another song is beside it, and somebody's letter is in Drafts.
struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"), desktop, songs, drafts, stick, fs::path("/") / "private"};
        disk.driveNumbers = {{desktop, "1"}, {stick, "2"}, {fs::path("/") / "private", "1"}};
        disk.put(other, textOfSong("Lake"));
        disk.put(letter, "a letter");
        app.emplace(disk);
        app->open("New song");
        app->change("A");
        REQUIRE(app->save(open).saved);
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

    void openDamaged()
    {
        disk.put(open, damagedSong());
        app->openFile(open);
        REQUIRE(keeper().nextSave() == NextSave::asksForName);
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

    /// These songs are there, byte for byte, and nothing else but the letter.
    void checkOnly(const std::map<fs::path, std::string>& expected)
    {
        std::map<fs::path, std::string> there;
        for (const fs::path& drive : {desktop, stick})
            for (const fs::path& file : disk.filesIn(drive))
                if (file != letter)
                    there[file] = disk.at(file).value();
        CHECK(namesOf(there) == namesOf(expected));
        CHECK((there == expected)); // In brackets, so that a failure does not print whole songs.
        CHECK(disk.at(letter) == "a letter");
    }

    FakeDisk disk;
    std::optional<TestApp> app;
    std::vector<LeftCopy> left;
};

void checkStays(const RenameEnd& end, const fs::path& file, std::optional<DiskResult> reason)
{
    CHECK(!end.renamed);
    CHECK(end.file == file);
    CHECK(end.reason == reason);
    CHECK(end.trouble != SaveTrouble::none);
    CHECK(!end.error.message.empty());
}

using Work = std::function<void(Rig&)>;

/// Stops the app at each point of this work, and starts it again.
void stopAnywhere(const Work& prepare, const Work& work, const Work& check)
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
        CHECK_THROWS_AS(work(rig), Stopped);
        CAPTURE(rig.disk.call(call));
        CAPTURE(call);
        rig.killAndStart();
        check(rig);
    }
}

void checkTaken(const fs::path& song)
{
    Rig rig;
    const fs::path to = drafts / song.filename();
    const std::string before = rig.disk.at(song).value();
    SUBCASE("by a song")
    {
        rig.disk.put(to, "theirs");
        checkStays(rig.app->moveFile(song, to), song, DiskResult::taken);
        CHECK(rig.disk.at(to) == "theirs");
    }
    SUBCASE("by the same song")
    {
        rig.disk.put(to, before);
        checkStays(rig.app->moveFile(song, to), song, DiskResult::taken);
        CHECK(rig.disk.at(to) == before);
    }
    SUBCASE("by a song with other capitals, on a drive for which that is the same name")
    {
        rig.disk.drivesThatIgnoreCase = {desktop, fs::path("/")};
        const fs::path theirs = drafts / withSmallLetters(textOf(song.filename()));
        rig.disk.put(theirs, "theirs");
        checkStays(rig.app->moveFile(song, to), song, DiskResult::taken);
        CHECK(rig.disk.at(theirs) == "theirs");
    }
    SUBCASE("by a folder")
    {
        rig.disk.folders.insert(to);
        checkStays(rig.app->moveFile(song, to), song, DiskResult::taken);
    }
    SUBCASE("only right before the move")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == to)
                rig.disk.put(to, "theirs");
        };
        checkStays(rig.app->moveFile(song, to), song, DiskResult::taken);
        CHECK(rig.disk.at(to) == "theirs");
    }
    CHECK(rig.disk.at(song) == before);
    CHECK(rig.keeper().file() == open);
    CHECK(!rig.dot());
}

void checkWhyItStays(const fs::path& song)
{
    Rig rig;
    fs::path to = drafts / song.filename();
    std::optional<DiskResult> reason;
    SaveTrouble trouble = SaveTrouble::other;
    SUBCASE("another program has it open")
    {
        rig.disk.failEvery("rename", textOf(song.filename()), DiskResult::inUse);
        reason = DiskResult::inUse;
    }
    SUBCASE("nobody may change the folder")
    {
        rig.disk.failEvery("rename", textOf(song.filename()), DiskResult::notAllowed);
        reason = DiskResult::notAllowed;
    }
    SUBCASE("the folder is on another drive")
    {
        to = stick / song.filename();
        reason = DiskResult::otherDrive;
    }
    SUBCASE("the folder is gone")
    {
        rig.disk.takeAway(letter);
        rig.disk.folders.erase(drafts);
        reason = DiskResult::unreachable;
    }
    SUBCASE("the drive could replace a file")
    {
        rig.disk.drivesThatCannotRename = {drafts};
        trouble = SaveTrouble::driveIsNotSafe;
    }
    SUBCASE("the drive is a stick, where a file can lose its name during a rename")
    {
        rig.disk.drivesThatRenameInSteps = {drafts};
        trouble = SaveTrouble::driveIsNotSafe;
    }
    SUBCASE("the drive gives another error")
    {
        rig.disk.failEvery("rename", textOf(song.filename()), DiskResult::failed);
        reason = DiskResult::failed;
    }
    const RenameEnd end = rig.app->moveFile(song, to);
    checkStays(end, song, reason);
    CHECK(end.trouble == trouble);
    CHECK(rig.keeper().file() == open);
    CHECK(!rig.dot());
    rig.disk.repair();
    rig.disk.put(letter, "a letter");
    rig.checkOnly({{open, textOfSong("A")}, {other, textOfSong("Lake")}});
}

void checkLostAnswer(const fs::path& song)
{
    Rig rig;
    const fs::path to = drafts / song.filename();
    const std::string before = rig.disk.at(song).value();
    rig.disk.failEvery("rename", textOf(song.filename()), DiskResult::unreachable);
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind != "rename" || path != to || !rig.disk.has(song))
            return;
        rig.disk.put(to, before);
        rig.disk.takeAway(song);
    };
    const RenameEnd end = rig.app->moveFile(song, to);
    CHECK(end.renamed);
    CHECK(end.file == to);
    CHECK(rig.keeper().file() == (song == open ? openInDrafts : open));
}

} // namespace

TEST_CASE("move: a song that is not open")
{
    Rig rig;
    rig.leaveUnsaved("B");
    const auto before = rig.disk.files.at(other);
    const RenameEnd end = rig.app->moveFile(other, otherInDrafts);
    CHECK(end.renamed);
    CHECK(end.trouble == SaveTrouble::none);
    CHECK(end.before == other);
    CHECK(end.file == otherInDrafts);
    CHECK(end.content == checksumOf(before.contents));
    CHECK(rig.disk.files.at(otherInDrafts).identity == before.identity);
    CHECK(rig.disk.files.at(otherInDrafts).changed == before.changed);
    rig.checkOnly({{open, textOfSong("A")}, {otherInDrafts, before.contents}});
    CHECK(rig.keeper().file() == open);
    CHECK(rig.dot());

    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    CHECK(rig.left[0].original == open);
}

TEST_CASE("move: the open song goes on in its new place, with its unsaved changes")
{
    Rig rig;
    rig.leaveUnsaved("B");
    CHECK(rig.app->moveFile(open, openInDrafts).renamed);
    rig.checkOnly({{openInDrafts, textOfSong("A")}, {other, textOfSong("Lake")}});
    CHECK(rig.keeper().file() == openInDrafts);
    CHECK(rig.keeper().nextSave() == NextSave::goesAhead);
    CHECK(rig.dot());
    SUBCASE("Save writes it there")
    {
        CHECK(rig.app->save(rig.keeper().file()).saved);
        rig.checkOnly({{openInDrafts, textOfSong("B")}, {other, textOfSong("Lake")}});
        CHECK(!rig.dot());
    }
    SUBCASE("undo to what is in the file takes the dot away")
    {
        rig.app->change("A");
        rig.app->wait(1);
        CHECK(!rig.dot());
    }
    SUBCASE("after a crash, its recovery copy is for the new place, whatever has the old name by then")
    {
        rig.disk.put(open, textOfSong("Theirs"));
        rig.killAndStart();
        REQUIRE(rig.left.size() == 1);
        CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
        CHECK(rig.left[0].original == openInDrafts);
        rig.app->recover(rig.left[0]);
        CHECK(rig.app->save(rig.keeper().file(), rig.app->agree(openInDrafts)).saved);
        CHECK(songIn(rig.disk, openInDrafts) == "B");
        CHECK(songIn(rig.disk, open) == "Theirs");
    }
    SUBCASE("and back again")
    {
        CHECK(rig.app->moveFile(openInDrafts, open).renamed);
        CHECK(rig.app->save(rig.keeper().file()).saved);
        rig.checkOnly({{open, textOfSong("B")}, {other, textOfSong("Lake")}});
    }
}

TEST_CASE("move: a taken name stays with its file, and so does the song")
{
    SUBCASE("the open song") { checkTaken(open); }
    SUBCASE("another song") { checkTaken(other); }
}

TEST_CASE("move: why a song stays where it is")
{
    SUBCASE("the open song") { checkWhyItStays(open); }
    SUBCASE("another song") { checkWhyItStays(other); }
}

TEST_CASE("move: the song is not there any more")
{
    Rig rig;
    rig.disk.takeAway(other);
    checkStays(rig.app->moveFile(other, otherInDrafts), other, DiskResult::missing);
    rig.checkOnly({{open, textOfSong("A")}});
}

TEST_CASE("move: a link stays, and so does the song that it leads to")
{
    Rig rig;
    const fs::path link = songs / "Link.rib";
    rig.disk.put(link, "");
    rig.disk.links[link] = other;
    const RenameEnd end = rig.app->moveFile(link, drafts / "Link.rib");
    CHECK(!end.renamed);
    CHECK(end.error.message.find("link") != std::string::npos);
    CHECK(rig.disk.has(link));
    CHECK(rig.disk.has(other));
    CHECK(!rig.disk.has(drafts / "Link.rib"));
}

TEST_CASE("move: a read-only song can go, and it stays read-only")
{
    Rig rig;
    rig.disk.readOnly = {open, openInDrafts};
    CHECK(rig.app->moveFile(open, openInDrafts).renamed);
    rig.checkOnly({{openInDrafts, textOfSong("A")}, {other, textOfSong("Lake")}});
    rig.app->change("B");
    CHECK(rig.app->save(rig.keeper().file()).trouble == SaveTrouble::mayNotBeChanged);
    rig.checkOnly({{openInDrafts, textOfSong("A")}, {other, textOfSong("Lake")}});
}

TEST_CASE("move: a song that is only in the cloud is not fetched")
{
    Rig rig;
    rig.disk.onlyInCloud = {other, otherInDrafts};
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        CHECK((kind != "read" || path.filename() != other.filename()));
    };
    const RenameEnd end = rig.app->moveFile(other, otherInDrafts);
    CHECK(end.renamed);
    CHECK(!end.content);
    rig.checkOnly({{open, textOfSong("A")}, {otherInDrafts, textOfSong("Lake")}});
}

TEST_CASE("move: something else has changed the song's file, so Save asks in the new place, too")
{
    Rig rig;
    rig.disk.put(open, textOfSong("Theirs"));
    rig.app->change("B");
    CHECK(rig.app->moveFile(open, openInDrafts).renamed);
    CHECK(rig.app->save(rig.keeper().file()).trouble == SaveTrouble::nameIsTaken);
    rig.checkOnly({{openInDrafts, textOfSong("Theirs")}, {other, textOfSong("Lake")}});
    CHECK(rig.dot());
    CHECK(rig.app->save(rig.keeper().file(), rig.app->agree(openInDrafts)).saved);
    rig.checkOnly({{openInDrafts, textOfSong("B")}, {other, textOfSong("Lake")}});
}

TEST_CASE("move: a file that must stay as it is stays so in its new place")
{
    Rig rig;
    rig.openDamaged();
    const auto checkProtected = [&] {
        CHECK(rig.keeper().nextSave() == NextSave::asksForName);
        CHECK(rig.app->save(openInDrafts, rig.app->agree(openInDrafts)).error.kind == ErrorKind::refused);
        CHECK(rig.app->saveCopy(openInDrafts, rig.app->agree(openInDrafts)).error.kind == ErrorKind::refused);
        CHECK(rig.disk.at(openInDrafts) == damagedSong());
    };
    SUBCASE("the open song's own")
    {
        rig.leaveUnsaved("B");
        CHECK(rig.app->moveFile(open, openInDrafts).renamed);
        CHECK(rig.keeper().file() == openInDrafts);
        checkProtected();
        SUBCASE("and the old name is free")
        {
            CHECK(rig.app->save(open).saved);
            CHECK(songIn(rig.disk, open) == "B");
            CHECK(rig.disk.at(openInDrafts) == damagedSong());
        }
        SUBCASE("also after a crash")
        {
            rig.killAndStart();
            REQUIRE(rig.left.size() == 1);
            CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
            rig.app->recover(rig.left[0]);
            checkProtected();
        }
    }
    SUBCASE("the one that the open song came from, after Save as")
    {
        const fs::path repaired = songs / "Repaired.rib";
        CHECK(rig.app->save(repaired).saved);
        rig.leaveUnsaved("B");
        CHECK(rig.app->moveFile(open, openInDrafts).renamed);
        CHECK(rig.keeper().file() == repaired);
        const auto checkOriginal = [&] {
            CHECK(rig.app->save(openInDrafts, rig.app->agree(openInDrafts)).error.kind == ErrorKind::refused);
            CHECK(rig.disk.at(openInDrafts) == damagedSong());
        };
        checkOriginal();
        SUBCASE("also after a crash")
        {
            rig.killAndStart();
            REQUIRE(rig.left.size() == 1);
            CHECK(rig.left[0].original == repaired);
            rig.app->recover(rig.left[0]);
            CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
            checkOriginal();
        }
    }
}

TEST_CASE("move: a recovered song that nobody has saved yet")
{
    Rig rig;
    rig.leaveUnsaved("B");
    rig.killAndStart();
    REQUIRE(rig.left.size() == 1);
    rig.app->recover(rig.left[0]);
    CHECK(rig.app->moveFile(open, openInDrafts).renamed);
    CHECK(rig.keeper().file() == openInDrafts);
    CHECK(rig.dot());
    SUBCASE("still asks before it replaces its file") {}
    SUBCASE("also after another crash")
    {
        rig.disk.put(open, textOfSong("Theirs"));
        rig.killAndStart();
        REQUIRE(rig.left.size() == 1);
        CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
        CHECK(rig.left[0].original == openInDrafts);
        rig.app->recover(rig.left[0]);
    }
    CHECK(rig.keeper().nextSave() == NextSave::asksToReplace);
    CHECK(rig.app->save(openInDrafts).trouble == SaveTrouble::nameIsTaken);
    CHECK(rig.app->save(openInDrafts, rig.app->agree(openInDrafts)).saved);
    CHECK(songIn(rig.disk, openInDrafts) == "B");
}

TEST_CASE("move: Save before the answer has come goes to the new place")
{
    Rig rig;
    bool isSaved = false;
    rig.keeper().moveFile(open, openInDrafts, [](const RenameEnd& end) { CHECK(end.renamed); });
    REQUIRE(rig.keeper().file() == open);
    CHECK(rig.keeper().isSaving());
    rig.app->change("B");
    rig.keeper().save(open, {}, [&](const SaveEnd& end) { isSaved = end.saved; });
    rig.app->finishAll();
    CHECK(isSaved);
    CHECK(!rig.keeper().isSaving());
    CHECK(rig.keeper().file() == openInDrafts);
    CHECK(!rig.dot());
    rig.checkOnly({{openInDrafts, textOfSong("B")}, {other, textOfSong("Lake")}});
}

TEST_CASE("move: it waits until a save of the file has tidied up")
{
    Rig rig;
    rig.app->change("B");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!rig.app->save(open).finished);
    checkStays(rig.app->moveFile(open, openInDrafts), open, std::nullopt);
    CHECK(songIn(rig.disk, open) == "B");
    CHECK(rig.app->moveFile(other, otherInDrafts).renamed); // That save has nothing to do with this one.
    rig.disk.repair();
    rig.app->wait(11);
    CHECK(rig.app->moveFile(open, openInDrafts).renamed);
    rig.checkOnly({{openInDrafts, textOfSong("B")}, {otherInDrafts, textOfSong("Lake")}});
}

TEST_CASE("move: the drive reports an error, although the file is in its new place")
{
    SUBCASE("the open song") { checkLostAnswer(open); }
    SUBCASE("another song") { checkLostAnswer(other); }
}

TEST_CASE("move: stopped anywhere, the open song is whole in one place, and its unsaved work comes back for that one")
{
    bool wasOld = false;
    bool wasNew = false;
    stopAnywhere([](Rig& rig) { rig.leaveUnsaved("B"); },
                 [](Rig& rig) { rig.app->moveFile(open, openInDrafts); },
                 [&](Rig& rig) {
                     const fs::path file = rig.disk.has(openInDrafts) ? openInDrafts : open;
                     (file == open ? wasOld : wasNew) = true;
                     rig.checkOnly({{file, textOfSong("A")}, {other, textOfSong("Lake")}});
                     REQUIRE(rig.left.size() == 1);
                     CHECK(songIn(rig.disk, rig.left[0].copy) == "B");
                     CHECK(rig.left[0].original == file);
                 });
    CHECK(wasOld);
    CHECK(wasNew);
}

TEST_CASE("move: stopped anywhere, a file that must stay as it is is whole in one place, and it stays protected there")
{
    stopAnywhere(
        [](Rig& rig) {
            rig.openDamaged();
            rig.leaveUnsaved("B");
        },
        [](Rig& rig) { rig.app->moveFile(open, openInDrafts); },
        [](Rig& rig) {
            const fs::path file = rig.disk.has(openInDrafts) ? openInDrafts : open;
            rig.checkOnly({{file, damagedSong()}, {other, textOfSong("Lake")}});
            REQUIRE(rig.left.size() == 1);
            CHECK(rig.left[0].original == file);
            CHECK(rig.left[0].protectedFile == file);
            rig.app->recover(rig.left[0]);
            CHECK(rig.app->save(file, rig.app->agree(file)).error.kind == ErrorKind::refused);
            CHECK(rig.disk.at(file) == damagedSong());
        });
}

TEST_CASE("move: whatever call fails, each song is whole in one place, and the app knows in which")
{
    const std::vector<DiskResult> ways{DiskResult::inUse, DiskResult::full, DiskResult::unreachable,
                                       DiskResult::notAllowed, DiskResult::failed};
    for (const bool isOpen : {true, false})
        for (const bool goesOn : {false, true}) // The same call works the next time, or that drive is gone for good.
            for (const DiskResult way : ways) {
                const fs::path song = isOpen ? open : other;
                const fs::path to = isOpen ? openInDrafts : otherInDrafts;
                const int calls = [&] {
                    Rig rig;
                    rig.leaveUnsaved("B");
                    rig.disk.restart();
                    rig.app->moveFile(song, to);
                    return rig.disk.calls();
                }();
                for (int call = 1; call <= calls; ++call) {
                    Rig rig;
                    rig.leaveUnsaved("B");
                    rig.disk.restart();
                    goesOn ? rig.disk.failFrom(call, way) : rig.disk.failOnly(call, way);
                    const RenameEnd end = rig.app->moveFile(song, to);
                    CAPTURE(rig.disk.call(call));
                    CAPTURE(call);
                    CAPTURE(isOpen);
                    CAPTURE(goesOn);
                    CHECK((end.renamed || !end.error.message.empty()));
                    rig.disk.repair();
                    rig.app->wait(11);
                    const fs::path expectedOpen = isOpen && end.renamed ? openInDrafts : open;
                    rig.checkOnly({{expectedOpen, textOfSong("A")},
                                   {!isOpen && end.renamed ? otherInDrafts : other, textOfSong("Lake")}});
                    CHECK(rig.keeper().file() == expectedOpen);
                    CHECK(rig.dot());
                    CHECK(rig.app->save(rig.keeper().file()).saved);
                    CHECK(songIn(rig.disk, expectedOpen) == "B");
                }
            }
}
