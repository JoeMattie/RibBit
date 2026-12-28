#include "songfile/format/SongText.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/SeveralFiles.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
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

const fs::path desktop = fs::path("/") / "desktop";
const fs::path songs = desktop / "Songs";
const fs::path drafts = songs / "Drafts";
const fs::path stick = fs::path("/") / "stick";
const fs::path lake = songs / "Lake.rib";
const fs::path letter = drafts / "Letter.txt";
constexpr int versions = 7;

fs::path version(int number, const std::string& song = "Bus")
{
    return songs / (song + " v" + std::to_string(number) + ".rib");
}

fs::path inDrafts(const fs::path& file)
{
    return drafts / file.filename();
}

std::vector<std::string> namesOf(const std::vector<FileStep>& steps)
{
    std::vector<std::string> names;
    for (const FileStep& step : steps)
        names.push_back(textOf(step.file.stem()));
    return names;
}

std::vector<std::string> namesOf(const std::vector<FileThatStays>& files)
{
    std::vector<FileStep> steps;
    for (const FileThatStays& file : files)
        steps.push_back(file.step);
    return namesOf(steps);
}

using Names = std::vector<std::string>;

/// The three kinds of work with all versions of Bus.
enum class Kind { move, rename, deletion };

/// In the order that each kind needs: the open song is renamed first, and the newest version is deleted last.
std::vector<FileStep> stepsFor(Kind kind)
{
    std::vector<FileStep> steps;
    for (int number = 1; number <= versions; ++number)
        steps.push_back({version(number), kind == Kind::move     ? inDrafts(version(number))
                                          : kind == Kind::rename ? version(number, "Late bus")
                                                                 : fs::path()});
    if (kind == Kind::rename)
        std::rotate(steps.begin(), steps.begin() + 2, steps.begin() + 3);
    return steps;
}

/// Seven versions of Bus, another song and somebody's letter. The third version is open with work that is not saved,
/// or the other song when Bus is to be deleted.
struct Rig {
    explicit Rig(Kind itsKind) : kind(itsKind)
    {
        disk.folders = {fs::path("/"), desktop, songs, drafts, stick, fs::path("/") / "private"};
        disk.driveNumbers = {{desktop, "1"}, {stick, "2"}, {fs::path("/") / "private", "1"}};
        for (int number = 1; number <= versions; ++number)
            disk.put(version(number), textOfVersion(number));
        disk.put(lake, textOf("Lake"));
        disk.put(letter, "a letter");
        for (const FileStep& step : stepsFor(kind))
            asked[step.file] = checksumOf(disk.at(step.file).value());
        app.emplace(disk);
        app->openFile(kind == Kind::deletion ? lake : version(3));
        app->change("not saved");
        app->wait(8);
        REQUIRE(app->keeper->hasUnsavedChanges());
        disk.restart();
    }
    /// The app still uses the disk while it closes, when the test's own variables are gone.
    ~Rig() { disk.beforeCall = {}; }

    static std::string textOf(const std::string& name)
    {
        return songToText(*songNamed(name), test::synthRules()).value();
    }
    static std::string textOfVersion(int number) { return textOf("version " + std::to_string(number)); }

    /// Moves and renames as the app does, and deletes only what is still the same as when the person was asked.
    void doStep(const FileStep& step, SeveralFilesParts::Tried then)
    {
        if (!step.newFile.empty())
            return app->keeper->moveFile(step.file, step.newFile,
                                         [then](const RenameEnd& end) { then(problemOf(end)); });
        const DiskResult gone = disk.removeOurs(step.file, asked.at(step.file));
        app->keeper->fileWasDeleted(step.file, [then, gone] {
            then(gone == DiskResult::done
                     ? std::nullopt
                     : std::optional(SaveProblem{SaveTrouble::other, {ErrorKind::cannotWrite, "It stays."}, gone}));
        });
    }

    SeveralFilesEnd change(const std::vector<FileStep>& steps)
    {
        // Shared, because a test can stop the app in the middle of it.
        const auto later = std::make_shared<std::deque<std::function<void()>>>();
        const auto answer = std::make_shared<std::optional<SeveralFilesEnd>>();
        changeSeveral(steps,
                      {.onOtherThread =
                           [later](const SeveralFilesParts::Look& look, SeveralFilesParts::Seen seen) {
                               later->push_back([look, seen = std::move(seen)] { seen(look()); });
                           },
                       .doStep = [this](const FileStep& step,
                                        SeveralFilesParts::Tried then) { doStep(step, std::move(then)); },
                       .disk = disk},
                      [answer](const SeveralFilesEnd& end) {
                          CHECK(!*answer);
                          *answer = end;
                      });
        CHECK(!*answer);
        while (!later->empty()) {
            std::exchange(*later, {}).front()();
            app->finishAll();
        }
        REQUIRE(*answer);
        return **answer;
    }
    SeveralFilesEnd change() { return change(stepsFor(kind)); }

    /// Each version is in exactly one place, with the same bytes, and so is all else. `isDone` is what has gone.
    void checkFiles(const std::function<bool(const fs::path& file)>& isDone)
    {
        std::map<fs::path, std::string> expected{{lake, textOf("Lake")}, {letter, "a letter"}};
        for (const FileStep& step : stepsFor(kind)) {
            const std::string text = textOfVersion(std::stoi(iconsequence::textOf(step.file.stem()).substr(5)));
            if (!isDone(step.file))
                expected[step.file] = text;
            else if (!step.newFile.empty())
                expected[step.newFile] = text;
        }
        std::map<fs::path, std::string> there;
        for (const fs::path& drive : {desktop, stick})
            for (const fs::path& file : disk.filesIn(drive))
                there[file] = disk.at(file).value();
        CHECK((there == expected)); // In brackets, so that a failure does not print whole songs.
    }
    void checkAllDone()
    {
        checkFiles([](const fs::path&) { return true; });
    }
    void checkNothingDone()
    {
        checkFiles([](const fs::path&) { return false; });
    }

    /// The person did nothing more before the app was gone.
    std::vector<LeftCopy> killAndStart()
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
        const auto left = app->leftCopies();
        app->wait(11);
        return left;
    }

    const Kind kind;
    FakeDisk disk;
    std::map<fs::path, Checksum> asked;
    std::optional<TestApp> app;
};

/// For moving and renaming, where a new name can be in the way.
/// `block` puts something in the way of the third step.
void checkNothingBegins(const std::function<void(Rig&, const FileStep& third)>& block, std::optional<DiskResult> reason,
                        std::size_t stepInTheWay = 2)
{
    for (const Kind kind : {Kind::move, Kind::rename}) {
        Rig rig(kind);
        const std::vector<FileStep> steps = stepsFor(kind);
        block(rig, steps[2]);
        const auto before = rig.disk.files;
        const SeveralFilesEnd end = rig.change();
        REQUIRE(end.inTheWay);
        CHECK(end.inTheWay->why.reason == reason);
        CHECK(!end.inTheWay->why.error.message.empty());
        CHECK(end.inTheWay->step == steps[stepInTheWay]);
        CHECK(end.done.empty());
        CHECK(end.stayed.empty());
        CHECK(!end.isWhole());
        for (const auto& [file, was] : before)
            CHECK(rig.disk.files.at(file).identity == was.identity);
        CHECK(rig.disk.files.size() == before.size());
    }
}

} // namespace

TEST_CASE("several files: all of them are done, in the order that was asked for")
{
    for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
        Rig rig(kind);
        const SeveralFilesEnd end = rig.change();
        CHECK(end.isWhole());
        CHECK(end.done == stepsFor(kind));
        CHECK(end.left().empty());
        rig.checkAllDone();
        CHECK(rig.app->keeper->hasUnsavedChanges());
        CHECK(rig.app->keeper->file() == (kind == Kind::move     ? inDrafts(version(3))
                                          : kind == Kind::rename ? version(3, "Late bus")
                                                                 : lake));
    }
}

TEST_CASE("several files: none at all is no work")
{
    Rig rig(Kind::move);
    CHECK(rig.change({}).isWhole());
    rig.checkNothingDone();
}

TEST_CASE("several files: nothing begins when one name is taken")
{
    SUBCASE("by a file")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) { rig.disk.put(third.newFile, "theirs"); },
            DiskResult::taken);
    }
    SUBCASE("by a folder")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) { rig.disk.folders.insert(third.newFile); },
            DiskResult::taken);
    }
    SUBCASE("by a link to the file itself")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) {
                rig.disk.put(third.newFile, "");
                rig.disk.links[third.newFile] = third.file;
            },
            DiskResult::taken);
    }
    SUBCASE("with other capitals, on a drive for which that is the same name")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) {
                rig.disk.drivesThatIgnoreCase = {desktop, fs::path("/")};
                const std::string name = withSmallLetters(textOf(third.newFile.filename()));
                rig.disk.put(third.newFile.parent_path() / name, "theirs");
            },
            DiskResult::taken);
    }
}

TEST_CASE("several files: nothing begins when the folder cannot be used")
{
    SUBCASE("it is gone")
    {
        Rig rig(Kind::move);
        std::vector<FileStep> steps = stepsFor(Kind::move);
        for (FileStep& step : steps)
            step.newFile = songs / "Gone" / step.file.filename();
        CHECK(rig.change(steps).inTheWay->why.reason == DiskResult::unreachable);
        rig.checkNothingDone();
    }
    SUBCASE("it is on another drive")
    {
        Rig rig(Kind::move);
        std::vector<FileStep> steps = stepsFor(Kind::move);
        for (FileStep& step : steps)
            step.newFile = stick / step.file.filename();
        CHECK(rig.change(steps).inTheWay->why.reason == DiskResult::otherDrive);
        rig.checkNothingDone();
    }
    SUBCASE("its drive could replace a file")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) { rig.disk.drivesThatCannotRename = {third.newFile.parent_path()}; },
            std::nullopt, 0);
    }
    SUBCASE("its drive is a stick, where a file can lose its name during a rename")
    {
        checkNothingBegins(
            [](Rig& rig, const FileStep& third) { rig.disk.drivesThatRenameInSteps = {third.newFile.parent_path()}; },
            std::nullopt, 0);
    }
    SUBCASE("the drive is out")
    {
        for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
            Rig rig(kind);
            rig.disk.removedDrives = {desktop};
            const SeveralFilesEnd end = rig.change();
            REQUIRE(end.inTheWay);
            CHECK(end.inTheWay->why.reason == DiskResult::unreachable);
            rig.disk.removedDrives.clear();
            rig.checkNothingDone();
        }
    }
}

TEST_CASE("several files: nothing begins when one of them has a second name for its data on a stick")
{
    for (const Kind kind : {Kind::move, Kind::rename}) {
        Rig rig(kind);
        const std::vector<FileStep> steps = stepsFor(kind);
        const fs::path second = songs / "Bus x new.rib";
        rig.disk.drivesThatRenameInSteps = {songs, drafts};
        rig.disk.keepsBothNames = true;
        rig.disk.files[second] = rig.disk.files.at(steps.front().file);
        const SeveralFilesEnd end = rig.change(steps);
        REQUIRE(end.inTheWay);
        CHECK(end.inTheWay->step == steps.front());
        CHECK(end.inTheWay->why.trouble == SaveTrouble::dataHasTwoNames);
        rig.disk.takeAway(second);
        rig.checkNothingDone();
    }
}

TEST_CASE("several files: nothing begins when only one of the new paths is too long")
{
    Rig rig(Kind::move);
    std::vector<FileStep> steps = stepsFor(Kind::move);
    steps[4].newFile = drafts / (std::string(longestPath, 'a') + ".rib");
    const SeveralFilesEnd end = rig.change(steps);
    REQUIRE(end.inTheWay);
    CHECK(end.inTheWay->step == steps[4]);
    CHECK(end.inTheWay->why.error.message == "The path would be too long.");
    rig.checkNothingDone();
}

TEST_CASE("several files: only the capitals of the names change")
{
    Rig rig(Kind::move);
    rig.disk.drivesThatIgnoreCase = {desktop, fs::path("/")};
    std::vector<FileStep> steps;
    for (int number = 1; number <= versions; ++number)
        steps.push_back({version(number), version(number, "BUS")});
    CHECK(rig.change(steps).isWhole());
    for (int number = 1; number <= versions; ++number)
        CHECK(rig.disk.at(version(number, "BUS")) == Rig::textOfVersion(number));
}

TEST_CASE("several files: those that are in use stay, all others go, and Try again takes the rest")
{
    for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
        Rig rig(kind);
        const auto isHeld = [](const fs::path& file) {
            return file == version(1) || file == version(4) || file == version(7);
        };
        for (const char* name : {"v1", "v4", "v7"})
            rig.disk.failEvery(kind == Kind::deletion ? "remove" : "rename", name, DiskResult::inUse);
        const SeveralFilesEnd end = rig.change();
        CHECK(!end.inTheWay);
        CHECK(!end.isWhole());
        CHECK(end.done.size() == 4);
        CHECK(namesOf(end.stayed) == Names{"Bus v1", "Bus v4", "Bus v7"});
        for (const FileThatStays& file : end.stayed)
            CHECK(file.why.reason == DiskResult::inUse);
        rig.checkFiles([&](const fs::path& file) { return !isHeld(file); });

        rig.disk.repair();
        const SeveralFilesEnd again = rig.change(end.left());
        CHECK(again.isWhole());
        CHECK(namesOf(again.done) == Names{"Bus v1", "Bus v4", "Bus v7"});
        rig.checkAllDone();
    }
}

TEST_CASE("several files: one that is changed after the question is not deleted")
{
    Rig rig(Kind::deletion);
    rig.disk.put(version(5), "changed meanwhile");
    const SeveralFilesEnd end = rig.change();
    CHECK(namesOf(end.stayed) == Names{"Bus v5"});
    CHECK(end.stayed.at(0).why.reason == DiskResult::notOurs);
    CHECK(rig.disk.at(version(5)) == "changed meanwhile");
    CHECK(end.done.size() == 6);
}

TEST_CASE("several files: what comes into the folder meanwhile is not touched")
{
    const fs::path newer = version(8);
    for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
        Rig rig(kind);
        rig.disk.beforeCall = [&](const std::string& call, const fs::path&) {
            if ((call == "rename" || call == "remove") && !rig.disk.has(newer))
                rig.disk.put(newer, "theirs");
        };
        CHECK(rig.change().isWhole());
        CHECK(rig.disk.at(newer) == "theirs");
    }
}

TEST_CASE("several files: a name that is taken only after the look stops nobody but its own file")
{
    for (const Kind kind : {Kind::move, Kind::rename}) {
        Rig rig(kind);
        const FileStep fifth = stepsFor(kind).at(4);
        rig.disk.beforeCall = [&](const std::string& call, const fs::path& path) {
            if (call == "rename" && path == fifth.newFile)
                rig.disk.put(path, "theirs");
        };
        const SeveralFilesEnd end = rig.change();
        REQUIRE(end.stayed.size() == 1);
        CHECK(end.stayed[0].step == fifth);
        CHECK(end.stayed[0].why.reason == DiskResult::taken);
        CHECK(end.done.size() == 6);
        CHECK(rig.disk.at(fifth.newFile) == "theirs");
        CHECK(rig.disk.has(fifth.file));
    }
}

TEST_CASE("several files: one that somebody has taken away is not there for Try again")
{
    for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
        Rig rig(kind);
        rig.disk.takeAway(version(2));
        const SeveralFilesEnd end = rig.change();
        CHECK(!end.inTheWay);
        CHECK(namesOf(end.stayed) == Names{"Bus v2"});
        CHECK(end.stayed.at(0).why.reason == DiskResult::missing);
        CHECK(end.left().empty());
        CHECK(end.done.size() == 6);
    }
}

TEST_CASE("several files: stopped anywhere, each file is whole in one place, and the same work can be finished")
{
    for (const Kind kind : {Kind::move, Kind::rename, Kind::deletion}) {
        const auto stops = [&] {
            Rig rig(kind);
            rig.change();
            return rig.disk.stops();
        }();
        REQUIRE(stops.size() >= versions);
        std::set<std::size_t> done; // How many were done when the app was stopped.
        for (const auto& [call, moment] : stops) {
            Rig rig(kind);
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(rig.change(), Stopped);
            CAPTURE(rig.disk.call(call));
            CAPTURE(call);
            const std::vector<LeftCopy> left = rig.killAndStart();
            std::vector<FileStep> rest;
            for (const FileStep& step : stepsFor(kind))
                if (rig.disk.has(step.file))
                    rest.push_back(step);
            done.insert(versions - rest.size());
            rig.checkFiles([&](const fs::path& file) { return !rig.disk.has(file); });

            const std::vector<FileStep> all = stepsFor(kind);
            CHECK(std::equal(rest.rbegin(), rest.rend(), all.rbegin())); // So the newest is deleted last.
            REQUIRE(left.size() == 1);
            CHECK(songIn(rig.disk, left[0].copy) == "not saved");
            CHECK(rig.disk.has(left[0].original));
            if (kind != Kind::deletion)
                CHECK(rig.disk.at(left[0].original) == Rig::textOfVersion(3));

            CHECK(rig.change(rest).isWhole());
            rig.checkAllDone();
        }
        CHECK(done.size() >= versions); // With none to all but one done, whatever else the last step does.
    }
}
