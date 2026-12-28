#include "songfile/storage/FileSaver.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;

namespace {

namespace fs = std::filesystem;

const fs::path exports = fs::path("/") / "exports";
const fs::path all = fs::path("/") / "private" / "Saves";
const fs::path target = exports / "Song.wav";

struct Rig {
    Rig() { disk.folders = {fs::path("/"), exports, fs::path("/") / "private"}; }

    FileToSave file(const std::string& text) const
    {
        const auto there = disk.at(target);
        return {.target = target,
                .mayReplace = {.agreed = there ? std::optional(checksumOf(*there)) : std::nullopt},
                .write = [text](const WriteBytes& write) { return write(std::as_bytes(std::span(text))); }};
    }

    FakeDisk disk;
};

} // namespace

TEST_CASE("an export is saved, and the app's folder is empty again afterwards")
{
    Rig rig;
    {
        FileSaver saver(rig.disk, all);
        CHECK(saver.settle().empty());
        CHECK(!saver.whyNot(target, 1));
        const SaveEnd end = saver.save(rig.file("sound"));
        CHECK(end.saved);
        CHECK(!end.newestCopy);
        CHECK(saver.settle().empty());
    }
    CHECK(rig.disk.at(target) == "sound");
    CHECK(rig.disk.filesIn(all).empty());
    CHECK(rig.disk.filesIn(exports).size() == 1);
}

TEST_CASE("what a crash leaves of an export is settled at the next start, and told once")
{
    Rig rig;
    rig.disk.put(target, "older");
    int calls = 0;
    {
        FakeDisk trial = rig.disk;
        FileSaver saver(trial, all);
        CHECK(saver.save(rig.file("sound")).saved);
        calls = trial.calls();
    }
    for (int call = 1; call <= calls; ++call) {
        FakeDisk disk = rig.disk;
        disk.stopAt(call, FakeDisk::Moment::after);
        {
            FileSaver saver(disk, all);
            CHECK_THROWS_AS(static_cast<void>(saver.save(rig.file("sound"))), Stopped);
        }
        disk.restart();
        {
            FileSaver next(disk, all);
            const auto news = next.settle();
            const auto files = disk.filesIn(exports);
            CHECK((disk.at(target) == "older" || disk.at(target) == "sound"));
            CHECK(files.size() == 1 + news.size());
            for (const SaveEnd& end : news) {
                CHECK(end.leftThere.size() == 1);
                next.filesWereShown(end);
            }
            CHECK(next.settle().empty());
        }
        CHECK(disk.filesIn(all).empty());
    }
}

TEST_CASE("only the new file of an export is left and another file has the name: it stays, and is told once")
{
    Rig rig;
    rig.disk.put(target, "older");
    rig.disk.beforeCall = [](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == target)
            throw Stopped{};
    };
    {
        FileSaver saver(rig.disk, all);
        CHECK_THROWS_AS(static_cast<void>(saver.save(rig.file("sound"))), Stopped);
    }
    rig.disk.beforeCall = {};
    rig.disk.killApp();
    fs::path newFile;
    for (const fs::path& path : rig.disk.filesIn(exports))
        if (path.extension() == ".saving")
            newFile = path;
        else
            rig.disk.takeAway(path);
    REQUIRE(rig.disk.at(newFile) == "sound");
    rig.disk.put(target, "from somebody else");

    FileSaver saver(rig.disk, all);
    const auto told = saver.settle();
    REQUIRE(told.size() == 1);
    CHECK(told.front().leftThere == std::vector{newFile});
    CHECK(saver.settle().empty());
    CHECK(saver.save(rig.file("sound once more")).saved);
    CHECK(saver.settle().empty());
    CHECK(rig.disk.at(newFile) == "sound");
    saver.filesWereShown(told.front());
    CHECK(saver.settle().empty());
    CHECK(rig.disk.at(newFile) == "sound");
    CHECK(rig.disk.at(target) == "sound once more");
}

TEST_CASE("a save that cannot finish is told once, and again when it has ended")
{
    Rig rig;
    rig.disk.put(target, "older");
    FileSaver saver(rig.disk, all);
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    const SaveEnd end = saver.save(rig.file("sound"));
    CHECK(end.saved);
    CHECK(!end.finished);
    saver.filesWereShown(end); // The app still tries to remove them.
    CHECK(saver.settle().empty());
    rig.disk.repair();
    const auto news = saver.settle();
    REQUIRE(news.size() == 1);
    CHECK(news[0].finished);
    CHECK(news[0].saved);
    CHECK(saver.settle().empty());
    CHECK(rig.disk.filesIn(exports).size() == 1);
}

TEST_CASE("the app cannot list the notes of an earlier run once: it looks again")
{
    Rig rig;
    rig.disk.put(target, "older");
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    CHECK(!FileSaver(rig.disk, all).save(rig.file("sound")).finished);
    rig.disk.repair();
    FileSaver next(rig.disk, all);
    rig.disk.failEvery("list", "saves", DiskResult::notAllowed);
    CHECK(next.settle().empty());
    rig.disk.repair();
    CHECK(next.settle().empty());
    CHECK(rig.disk.filesIn(exports).size() == 1);
}

TEST_CASE("giving up an export leaves its files where they are")
{
    Rig rig;
    rig.disk.put(target, "older");
    FileSaver saver(rig.disk, all);
    rig.disk.failEvery("remove", " backup", DiskResult::inUse);
    const SaveEnd end = saver.save(rig.file("sound"));
    REQUIRE(!end.finished);
    const auto left = saver.giveUp(end);
    REQUIRE(left);
    CHECK(left->leftThere == end.leftThere);
    rig.disk.repair();
    CHECK(saver.settle().empty());
    CHECK(rig.disk.filesIn(exports).size() == 2);
    saver.filesWereShown(*left);
    CHECK(FileSaver(rig.disk, all).settle().empty());
    CHECK(rig.disk.filesIn(exports).size() == 2);
}

TEST_CASE("files left behind by an export are told at every start until the person has seen where they are")
{
    Rig rig;
    rig.disk.put(target, "older");
    std::vector<fs::path> left;
    {
        FileSaver saver(rig.disk, all);
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == target)
                rig.disk.put(target, "from another program");
        };
        left = saver.save(rig.file("sound")).leftThere;
        rig.disk.beforeCall = {};
        REQUIRE(left.size() == 1);
        CHECK(saver.settle().empty()); // The caller has just heard it.
    }
    for (int start = 1; start <= 2; ++start) {
        FileSaver next(rig.disk, all);
        const auto news = next.settle();
        REQUIRE(news.size() == 1);
        CHECK(news[0].leftThere == left);
        CHECK(next.settle().empty());
        if (start == 2)
            next.filesWereShown(news[0]);
    }
    CHECK(FileSaver(rig.disk, all).settle().empty());
    CHECK(rig.disk.at(left[0]) == "older");
}

TEST_CASE("scratch files go at the next start, but not while their app is running")
{
    Rig rig;
    auto first = std::make_unique<FileSaver>(rig.disk, all);
    const fs::path scratch = first->scratchFolder() / "export-abc.tmp";
    rig.disk.put(scratch, "half a song");
    {
        FileSaver second(rig.disk, all);
        CHECK(second.settle().empty());
        CHECK(second.scratchFolder() != first->scratchFolder());
        CHECK(rig.disk.has(scratch));
    }
    // The first one is killed: it does not tidy up.
    FakeDisk later = rig.disk;
    later.killApp();
    FileSaver next(later, all);
    CHECK(next.settle().empty());
    CHECK(later.filesIn(all).empty());
}

TEST_CASE("without a folder of its own nothing is saved, and it says so")
{
    Rig rig;
    rig.disk.failEvery("make folder", "", DiskResult::notAllowed);
    FileSaver saver(rig.disk, all);
    const SaveEnd end = saver.save(rig.file("sound"));
    CHECK(!end.saved);
    CHECK(!end.error.message.empty());
    CHECK(saver.scratchFolder().empty());
    rig.disk.repair();
    CHECK(saver.save(rig.file("sound")).saved);
}
