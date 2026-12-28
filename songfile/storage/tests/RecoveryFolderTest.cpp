#include "songfile/storage/LeftCopies.h"
#include "songfile/storage/RecoveryFolder.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <span>
#include <string>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;

namespace {

namespace fs = std::filesystem;

const fs::path all = fs::path("/") / "private" / "Recovery";
const fs::path song = fs::path("/") / "desktop" / "Song.rib";
const fs::path elsewhere = fs::path("/") / "stick" / "Song.rib";

struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"), fs::path("/") / "private"};
        folder = std::make_unique<RecoveryFolder>(disk, RunFolder::make(disk, all));
    }
    /// The folder still uses the disk while it closes, when the test's own variables are gone.
    ~Rig() { disk.beforeCall = {}; }

    Status write(std::uint64_t number, const std::string& text, const fs::path& original = {})
    {
        return folder->write(number, text, {.title = "Song " + text, .original = original, .secondsSince1970 = 5});
    }

    FakeDisk disk;
    std::unique_ptr<RecoveryFolder> folder;
};

std::optional<RecoveryCopy> copyAfterKilling(FakeDisk disk)
{
    disk.beforeCall = {};
    disk.repair();
    disk.killApp();
    auto found = RunFolder::leftBehind(disk, all).value();
    if (found.empty())
        return std::nullopt;
    const auto newest = RecoveryFolder(disk, std::move(found[0])).newestCopy();
    return newest && newest.value() ? newest.value() : std::nullopt;
}

/// What the next start offers.
std::string offeredAfterKilling(const FakeDisk& disk)
{
    const auto copy = copyAfterKilling(disk);
    return copy ? disk.at(copy->file).value_or("nothing") : "";
}

} // namespace

TEST_CASE("only the newest recovery copy is kept, with its title and time")
{
    Rig rig;
    CHECK(rig.write(1, "A"));
    CHECK(rig.write(2, "B"));
    const auto newest = rig.folder->newestCopy();
    REQUIRE(newest);
    const auto copy = newest.value();
    REQUIRE(copy);
    CHECK(copy->number == 2);
    CHECK(copy->facts.title == "Song B");
    CHECK(copy->facts.secondsSince1970 == 5);
    CHECK(offeredAfterKilling(rig.disk) == "B");
    CHECK(rig.disk.filesIn(all).size() == 3); // The copy, what is known about it, and the lock.
}

TEST_CASE("a copy of the only song is written as releases with one song did, and one of B says so")
{
    Rig rig;
    const auto written = [&rig](std::uint64_t number, WhichSong openAs) {
        CHECK(rig.folder->write(number, "text", {.title = "Song", .openAs = openAs}));
        const auto facts = rig.disk.at(rig.folder->path() / ("copy-" + std::to_string(number) + ".json"));
        const auto copy = rig.folder->newestCopy();
        REQUIRE((facts && copy && copy.value()));
        CHECK(copy.value()->facts.openAs == openAs);
        return *facts;
    };
    CHECK(written(1, WhichSong::a).find("openAs") == std::string::npos);
    CHECK(written(2, WhichSong::b).find("openAs") != std::string::npos);
}

TEST_CASE("what is known about a copy of A is the same text as in releases with one song")
{
    Rig rig;
    CHECK(rig.write(1, "A"));
    const std::string expected = "{\n"
                                 "  \"title\": \"Song A\",\n"
                                 "  \"original\": \"\",\n"
                                 "  \"keepOriginal\": false,\n"
                                 "  \"songBegan\": 0,\n"
                                 "  \"written\": 5,\n"
                                 "  \"content\": \"" + checksumOf("A").toText() + "\"\n"
                                 "}\n";
    CHECK(rig.disk.at(rig.folder->path() / "copy-1.json") == expected);
}

TEST_CASE("a copy that names an unknown place, or whose facts are damaged, is offered all the same, for A")
{
    Rig rig;
    CHECK(rig.folder->write(1, "text", {.title = "Song", .original = song, .openAs = WhichSong::b}));
    const fs::path file = rig.folder->path() / "copy-1.json";
    std::string facts = rig.disk.at(file).value_or("");
    const std::string entry = "\"openAs\": \"B\"";
    const std::size_t place = facts.find(entry);
    REQUIRE(place != std::string::npos);
    bool isDamaged = false;
    SUBCASE("an unknown text")
    {
        facts.replace(place, entry.size(), "\"openAs\": \"C\"");
    }
    SUBCASE("a value that is not a text")
    {
        facts.replace(place, entry.size(), "\"openAs\": 2");
    }
    SUBCASE("facts that end too early")
    {
        facts.resize(place);
        isDamaged = true;
    }
    rig.disk.put(file, facts);
    const auto newest = rig.folder->newestCopy();
    REQUIRE((newest && newest.value()));
    const CopyFacts& found = newest.value()->facts;
    CHECK(found.openAs == WhichSong::a);
    CHECK(found.title == (isDamaged ? "" : "Song"));
    CHECK(found.original == (isDamaged ? fs::path{} : song));
    CHECK(found.keepOriginal == isDamaged); // Nobody knows its file then, so none may be replaced.
    CHECK(found.originalUnknown == isDamaged);
}

TEST_CASE("late recovery copy: an older one that ends after a newer one does not count")
{
    Rig rig;
    bool held = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (held || kind != "read back" || textOf(path.filename()) != "copy-2.unfinished")
            return;
        held = true;
        CHECK(rig.write(3, "C"));
    };
    CHECK(rig.write(2, "B"));
    REQUIRE(held);
    CHECK(offeredAfterKilling(rig.disk) == "C");
    CHECK(rig.disk.filesIn(all).size() == 3);
}

TEST_CASE("Don't save while a copy is being written, and deleting fails at first")
{
    Rig rig;
    CHECK(rig.write(1, "A"));
    bool held = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (held || kind != "read back" || textOf(path.filename()) != "copy-2.unfinished")
            return;
        held = true;
        rig.disk.failEvery("remove", "copy-1", DiskResult::inUse);
        CHECK(!rig.folder->drop(2));
        CHECK(offeredAfterKilling(rig.disk) == "A");
        rig.disk.repair();
        CHECK(rig.folder->drop(2));
    };
    CHECK(rig.write(2, "B"));
    REQUIRE(held);
    CHECK(offeredAfterKilling(rig.disk).empty());
}

TEST_CASE("when the oldest copy cannot be deleted, the newer ones stay too")
{
    Rig rig;
    rig.disk.failEvery("remove", "copy-1", DiskResult::inUse);
    CHECK(rig.write(1, "A"));
    CHECK(rig.write(2, "B"));
    CHECK(!rig.folder->drop(2));
    CHECK(offeredAfterKilling(rig.disk) == "B");
    rig.disk.repair();
    CHECK(rig.folder->drop(2));
    CHECK(offeredAfterKilling(rig.disk).empty());
}

TEST_CASE("the copies of a closed song do not hold up those of the next one")
{
    Rig rig;
    CHECK(rig.write(1, "A"));
    rig.disk.failEvery("remove", "copy-1", DiskResult::inUse);
    CHECK(!rig.folder->dropClosedSong(1));
    CHECK(rig.write(2, "B"));
    CHECK(rig.folder->drop(2));
    CHECK(offeredAfterKilling(rig.disk) == "A");
    rig.disk.repair();
    CHECK(rig.folder->dropClosedSong(1));
    CHECK(offeredAfterKilling(rig.disk).empty());
}

TEST_CASE("one call fails once while a copy is dropped: a copy that stays still knows its song's file")
{
    for (const bool isClosed : {true, false})
        for (int call = 1; call <= 12; ++call) { // It takes fewer than that.
            CAPTURE(isClosed);
            CAPTURE(call);
            Rig rig;
            CHECK(rig.write(1, "A", song));
            rig.disk.restart();
            rig.disk.failFrom(call, DiskResult::inUse);
            rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
                if (rig.disk.calls() == call)
                    rig.disk.repair();
            };
            const bool isGone = isClosed ? rig.folder->dropClosedSong(1) : rig.folder->drop(1);
            const auto left = copyAfterKilling(rig.disk);
            CHECK(!(left && isGone));
            CHECK((!left || left->facts.original == song));
        }
}

TEST_CASE("the copy of a closed song that cannot be deleted knows its last file, also after the next song is saved")
{
    Rig rig;
    CHECK(rig.write(2, "A", song)); // While save 1 ran, which put the song in another place.
    CHECK(rig.folder->saved(1, elsewhere));
    rig.disk.failEvery("remove", "copy-2", DiskResult::inUse);
    CHECK(!rig.folder->dropClosedSong(2));
    CHECK(rig.folder->saved(3, song));
    const auto left = copyAfterKilling(rig.disk);
    REQUIRE(left);
    CHECK(left->facts.original == elsewhere);
}

TEST_CASE("a copy that is stopped or fails at any call leaves the one before it")
{
    int calls = 0;
    {
        Rig rig;
        CHECK(rig.write(1, "A"));
        rig.disk.restart();
        CHECK(rig.write(2, "B"));
        calls = rig.disk.calls();
    }
    for (int call = 1; call <= calls; ++call)
        for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
            Rig rig;
            CHECK(rig.write(1, "A"));
            rig.disk.restart();
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(static_cast<void>(rig.write(2, "B")), Stopped);
            FakeDisk later = rig.disk;
            later.restart();
            const std::string offered = offeredAfterKilling(later);
            CHECK((offered == "A" || offered == "B"));
        }
    for (int call = 1; call <= calls; ++call)
        for (const DiskResult failure : {DiskResult::full, DiskResult::inUse, DiskResult::failed}) {
            Rig rig;
            CHECK(rig.write(1, "A"));
            rig.disk.restart();
            rig.disk.failFrom(call, failure);
            const Status written = rig.write(2, "B");
            const std::string offered = offeredAfterKilling(rig.disk);
            CHECK((offered == "B" || (offered == "A" && !written)));
        }
}

TEST_CASE("a copy that the drive spoils under its final name does not cost the one before it")
{
    for (const bool canRemoveIt : {true, false}) {
        CAPTURE(canRemoveIt);
        Rig rig;
        CHECK(rig.write(1, "A"));
        const fs::path copy = rig.folder->notes().parent_path() / "copy-2.song";
        rig.disk.beforeCall = [&](const std::string&, const fs::path&) {
            if (rig.disk.has(copy))
                rig.disk.files[copy].contents = "not what was written";
        };
        if (!canRemoveIt)
            rig.disk.failEvery("remove", "copy-2.song", DiskResult::inUse);
        CHECK(!rig.write(2, "B"));
        CHECK(offeredAfterKilling(rig.disk) == "A");
        rig.disk.repair();
        rig.disk.beforeCall = {};
        CHECK(rig.write(3, "C"));
        CHECK(offeredAfterKilling(rig.disk) == "C");
    }
}

TEST_CASE("a copy that cannot be read right after its rename is offered all the same, if it is whole")
{
    Rig rig;
    CHECK(rig.write(1, "A"));
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path.filename() == "copy-2.song")
            rig.disk.failEvery("read", "copy-2.song", DiskResult::inUse);
    };
    static_cast<void>(rig.write(2, "B"));
    rig.disk.beforeCall = {};
    CHECK(offeredAfterKilling(rig.disk) == "B");
    rig.disk.repair();
    CHECK(rig.write(3, "C"));
    CHECK(offeredAfterKilling(rig.disk) == "C");
    CHECK(rig.folder->drop(3));
    CHECK(offeredAfterKilling(rig.disk).empty());
}

TEST_CASE("a song file missing from one list and back in the next one is not deleted")
{
    Rig rig;
    CHECK(rig.write(4, "A", song));
    const fs::path folder = rig.folder->path();
    fs::path copyFile;
    for (const fs::path& path : rig.disk.filesIn(folder))
        if (path.extension() == ".song")
            copyFile = path;
    REQUIRE(!copyFile.empty());
    fs::path facts = copyFile;
    facts.replace_extension(".json");
    const std::string copyText = rig.disk.at(copyFile).value();
    bool hidden = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (!hidden && kind == "list" && path == folder) {
            hidden = true;
            rig.disk.takeAway(copyFile);
        } else if (hidden && !rig.disk.has(copyFile)) {
            rig.disk.put(copyFile, copyText);
        }
    };
    rig.folder->removeIfEmpty();
    rig.disk.beforeCall = {};
    CHECK(rig.disk.has(copyFile));
    CHECK(rig.disk.has(facts));
    const auto copy = copyAfterKilling(rig.disk);
    REQUIRE(copy);
    CHECK(copy->facts.title == "Song A");
    CHECK(copy->facts.original == song);
}

TEST_CASE("a folder of an earlier run that cannot be opened is told only when there may be work in it")
{
    FakeDisk disk;
    const fs::path run = all / "app-1";
    disk.folders = {fs::path("/"), all.parent_path(), all, run};
    disk.failEvery("lock", "", DiskResult::notAllowed);
    const auto told = [&] {
        std::vector<fs::path> notReadable;
        CHECK(RunFolder::leftBehind(disk, all, &notReadable));
        return notReadable;
    };
    CHECK(told().empty());
    disk.failEvery("list", "app-1", DiskResult::notAllowed);
    CHECK(told() == std::vector{run});
    disk.repair();
    disk.failEvery("lock", "", DiskResult::notAllowed);
    disk.put(run / "song-1.rib", "bus");
    CHECK(told() == std::vector{run});
}

TEST_CASE("the numbers go on after those in the folder and in its notes")
{
    Rig rig;
    CHECK(rig.folder->newestNumber() == 0);
    CHECK(rig.write(4, "A"));
    const fs::path notes = rig.folder->notes();
    rig.folder.reset();
    rig.disk.killApp();
    auto left = RunFolder::leftBehind(rig.disk, all).value();
    REQUIRE(left.size() == 1);
    CHECK(RecoveryFolder(rig.disk, std::move(left[0])).newestNumber() == 4);
    static_cast<void>(rig.disk.makeFolder(notes));
    rig.disk.put(notes / "save-1.note",
                 "\n{\"folder\":\"/x\",\"name\":\"a\",\"temporary\":\"b\",\"backup\":\"c\",\"newestCopy\":\"9\"}\n");
    left = RunFolder::leftBehind(rig.disk, all).value();
    REQUIRE(left.size() == 1);
    CHECK(RecoveryFolder(rig.disk, std::move(left[0])).newestNumber() == 9);
    rig.disk.failEvery("read", ".note", DiskResult::inUse);
    left = RunFolder::leftBehind(rig.disk, all).value();
    REQUIRE(left.size() == 1);
    CHECK(!RecoveryFolder(rig.disk, std::move(left[0])).isReadable());
}

TEST_CASE("a song on a stick is still offered while a second name leads to its data, also after the person knows that")
{
    const fs::path stick = elsewhere.parent_path();
    FakeDisk disk;
    disk.folders = {fs::path("/"), fs::path("/") / "private", stick};
    disk.drivesThatRenameInSteps = {stick};
    disk.keepsBothNames = true;
    const std::string text = "the song";
    {
        SongFolder folder(disk, RunFolder::make(disk, all), {});
        REQUIRE(folder.copies.write(1, text, {.title = "Song", .original = elsewhere, .secondsSince1970 = 5}));
        disk.beforeCall = [](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == elsewhere)
                throw Stopped{};
        };
        const FileToSave file{.target = elsewhere,
                              .mayReplace = {},
                              .write = [&](const WriteBytes& write) { return write(std::as_bytes(std::span(text))); },
                              .newestCopy = 1};
        CHECK_THROWS_AS(static_cast<void>(folder.saves.save(file)), Stopped);
        disk.beforeCall = {};
    }
    disk.killApp();
    REQUIRE(disk.filesIn(stick).size() == 1);
    const fs::path second = disk.filesIn(stick).front();
    disk.files[elsewhere] = disk.files.at(second);

    for (const bool personKnows : {false, true}) {
        CAPTURE(personKnows);
        const LeftBehind left = findLeftBehind(disk, all);
        CHECK(left.copies.size() == 1);
        REQUIRE(left.saves.size() == (personKnows ? 0U : 1U));
        for (const EarlierSave& save : left.saves) {
            CHECK(!save.end.saved);
            CHECK(save.end.leftThere == std::vector{second});
            CHECK(forgetSave(disk, save.end));
        }
    }
    disk.takeAway(second); // Disk Utility has repaired the stick.
    CHECK(findLeftBehind(disk, all).copies.empty());
}
