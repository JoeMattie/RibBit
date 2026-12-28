#include "songfile/storage/tests/TestApp.h"

#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <map>
#include <utility>

namespace iconsequence::test {

namespace fs = std::filesystem;

const fs::path TestApp::privateFolder = fs::path("/") / "private" / "Recovery";

SongState songNamed(const std::string& name)
{
    auto song = std::make_shared<Song>(makeNewSong());
    song->name = name;
    return song;
}

std::optional<std::string> songIn(const FakeDisk& disk, const fs::path& file)
{
    // The same few songs are looked at many thousand times.
    static std::map<std::string, std::string> known;
    const auto contents = disk.at(file);
    if (!contents)
        return std::nullopt;
    const auto before = known.find(*contents);
    if (before != known.end())
        return before->second;
    const auto opened = songFromText(*contents, synthRules());
    REQUIRE(opened);
    if (known.size() > 1'000)
        known.clear();
    return known[*contents] = opened.value().song.name;
}

TestApp::TestApp(FakeDisk& usedDisk, const std::filesystem::path& home, const UserFolders& user,
                 const SoundRules& rules, WhichSong openAs)
    : disk(usedDisk)
{
    const auto into = [](std::deque<std::function<void()>>& lane) {
        return [&lane](std::function<void()> work) { lane.push_back(std::move(work)); };
    };
    keeper = makeSongKeeper({.disk = disk,
                             .folder = privateFolder,
                             .rules = rules,
                             .saves = into(saves),
                             .copies = into(copies),
                             .screen = into(screen),
                             .clock = [this] { return now; },
                             .secondsSince1970 = [this] { return now.count() / 1'000; },
                             .home = home,
                             .user = user,
                             .openAs = openAs});
    keeper->onTrouble = [this](const KeeperTrouble& trouble) { troubles.push_back(trouble); };
}

bool TestApp::step(Lane lane)
{
    auto& waiting = lane == Lane::saves ? saves : lane == Lane::copies ? copies : screen;
    if (waiting.empty())
        return false;
    const std::function<void()> work = std::move(waiting.front());
    waiting.pop_front();
    work();
    return true;
}

void TestApp::finishAll()
{
    while (step(Lane::saves) || step(Lane::copies) || step(Lane::screen)) {
    }
}

void TestApp::wait(int seconds)
{
    for (int second = 0; second < seconds; ++second) {
        now += std::chrono::seconds(1);
        keeper->tick();
        finishAll();
    }
}

void TestApp::open(const std::string& song, SongOrigin origin)
{
    keeper->songOpened(songNamed(song), std::move(origin));
    finishAll();
}

void TestApp::openFile(const fs::path& file)
{
    std::optional<ReadSong> song;
    keeper->read(file, [&](Result<ReadSong> read) {
        REQUIRE(read);
        song = std::move(read).value();
    });
    finishAll();
    REQUIRE(song);
    keeper->songOpened(std::make_shared<const Song>(song->song), song->origin);
    finishAll();
}

SaveEnd TestApp::save(const fs::path& file, Agreed agreed)
{
    std::optional<SaveEnd> answer;
    keeper->save(file, agreed, [&](const SaveEnd& end) { answer = end; });
    CHECK(!answer);
    finishAll();
    REQUIRE(answer);
    return *answer;
}

SaveEnd TestApp::saveCopy(const fs::path& file, Agreed agreed)
{
    return saveCopy(keeper->songToExport(), file, agreed);
}

SaveEnd TestApp::saveCopy(const SongToExport& song, const fs::path& file, Agreed agreed)
{
    std::optional<SaveEnd> answer;
    keeper->saveCopy(song, file, agreed, [&](const SaveEnd& end) { answer = end; });
    finishAll();
    REQUIRE(answer);
    return *answer;
}

TestApp::Renamed TestApp::rename(const fs::path& newFile, Agreed agreed)
{
    std::optional<Renamed> answer;
    keeper->rename(newFile, agreed, [&](const SaveEnd& save, const RenameEnd& end) { answer = {save, end}; });
    CHECK(!answer);
    finishAll();
    REQUIRE(answer);
    return *answer;
}

RenameEnd TestApp::renameFile(const fs::path& newFile)
{
    std::optional<RenameEnd> answer;
    keeper->renameFile(newFile, [&](const RenameEnd& end) { answer = end; });
    CHECK(!answer);
    finishAll();
    REQUIRE(answer);
    return *answer;
}

RenameEnd TestApp::moveFile(const fs::path& file, const fs::path& newFile)
{
    std::optional<RenameEnd> answer;
    keeper->moveFile(file, newFile, [&](const RenameEnd& end) { answer = end; });
    CHECK(!answer);
    finishAll();
    REQUIRE(answer);
    return *answer;
}

bool TestApp::dropCopies()
{
    std::optional<bool> answer;
    keeper->dropCopies([&](bool gone) { answer = gone; });
    finishAll();
    REQUIRE(answer);
    return *answer;
}

std::vector<LeftCopy> TestApp::leftCopies()
{
    std::optional<std::vector<LeftCopy>> answer;
    keeper->findLeftCopies([&](std::vector<LeftCopy> found) { answer = std::move(found); });
    finishAll();
    REQUIRE(answer);
    return *answer;
}

void TestApp::recover(const LeftCopy& copy)
{
    std::optional<ReadSong> song;
    keeper->recover(copy, [&](Result<ReadSong> read) {
        REQUIRE(read);
        song = std::move(read).value();
    });
    finishAll();
    REQUIRE(song);
    keeper->songOpened(std::make_shared<const Song>(song->song), song->origin);
    finishAll();
}

bool TestApp::deleteCopy(const LeftCopy& copy)
{
    std::optional<bool> answer;
    keeper->deleteCopy(copy, [&](bool gone) { answer = gone; });
    finishAll();
    REQUIRE(answer);
    return *answer;
}

std::vector<std::string> TestApp::offeredAfterKilling(FakeDisk disk)
{
    disk.beforeCall = {};
    disk.repair();
    disk.killApp();
    TestApp next(disk);
    std::vector<std::string> names;
    for (const LeftCopy& copy : next.leftCopies())
        names.push_back(songIn(disk, copy.copy).value_or("nothing"));
    return names;
}

} // namespace iconsequence::test
