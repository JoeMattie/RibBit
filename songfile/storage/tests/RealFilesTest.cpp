#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/Environment.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/BringOver.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FileSaver.h"
#include "songfile/storage/FolderNames.h"
#include "songfile/storage/FolderReader.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/KeeperParts.h"
#include "songfile/storage/OwnSounds.h"
#include "songfile/storage/RunFolder.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/SongKeeper.h"
#include "songfile/storage/SoundFolders.h"
#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/WorkQueue.h"
#include "songfile/storage/tests/KilledProcess.h"
#include "songfile/storage/tests/WatchedDisk.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#ifdef __APPLE__
#include <sys/stat.h>
#endif

using namespace iconsequence;
using test::synthRules;
using test::WatchedDisk;

namespace {

namespace fs = std::filesystem;
using std::chrono::milliseconds;

/// A new folder that goes again at the end of the test.
class TemporaryFolder {
public:
    TemporaryFolder()
        : path(fs::canonical(fs::temp_directory_path()) / ("iconsequence-test-" + std::to_string(std::random_device()())))
    {
        fs::create_directories(path);
    }
    ~TemporaryFolder()
    {
        std::error_code error;
        fs::remove_all(path, error);
    }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    const fs::path path;
};

void put(const fs::path& path, const std::string& text)
{
    std::ofstream(path, std::ios::binary) << text;
}

std::string textIn(const fs::path& path)
{
    std::string text;
    return realDisk().read(path, 100'000'000, text) == DiskResult::done ? text : "(cannot be read)";
}

std::vector<std::string> namesIn(const fs::path& folder)
{
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(folder))
        names.push_back(textOf(entry.path().filename()));
    std::ranges::sort(names);
    return names;
}

using Names = std::vector<std::string>;

SongState songNamed(const std::string& name)
{
    auto song = std::make_shared<Song>(songWithFourPatterns());
    song->name = name;
    return song;
}

/// A SongKeeper with its real threads. This thread is the screen's.
class RealApp {
public:
    /// A clock that runs faster makes a test shorter.
    explicit RealApp(const fs::path& folder, int speed = 1, fs::path home = {}, UserFolders user = {})
    {
        const auto newLane = [] {
            return [thread = std::make_shared<WorkQueue>()](std::function<void()> work) { thread->add(std::move(work)); };
        };
        keeper = makeSongKeeper({.disk = disk,
                                 .folder = folder,
                                 .rules = synthRules(),
                                 .saves = newLane(),
                                 .copies = newLane(),
                                 .screen =
                                     [this](std::function<void()> work) {
                                         const std::lock_guard guard(mutex);
                                         waiting.push_back(std::move(work));
                                     },
                                 .clock =
                                     [speed] {
                                         const auto now = std::chrono::steady_clock::now().time_since_epoch();
                                         return std::chrono::duration_cast<milliseconds>(now * speed);
                                     },
                                 .secondsSince1970 = [] { return std::int64_t{1'000}; },
                                 .home = std::move(home),
                                 .user = std::move(user)});
        keeper->songOpened(songNamed("New song"), {});
    }

    void work()
    {
        keeper->tick();
        std::deque<std::function<void()>> now;
        {
            const std::lock_guard guard(mutex);
            now.swap(waiting);
        }
        for (const auto& work : now)
            work();
    }

    template <typename IsDone>
    bool workUntil(IsDone isDone)
    {
        // The thread check alone needs 20 seconds to save the largest song.
        const auto start = std::chrono::steady_clock::now();
        while (!isDone()) {
            if (std::chrono::steady_clock::now() - start > std::chrono::minutes(2))
                return false;
            work();
            std::this_thread::sleep_for(milliseconds(1));
        }
        return true;
    }

    SaveEnd save(const fs::path& file, Agreed agreed = {})
    {
        std::optional<SaveEnd> answer;
        keeper->save(file, agreed, [&](const SaveEnd& end) { answer = end; });
        REQUIRE(workUntil([&] { return answer.has_value(); }));
        return *answer;
    }

    /// Saves the song first.
    RenameEnd rename(const fs::path& newFile)
    {
        std::optional<RenameEnd> answer;
        keeper->rename(newFile, {}, [&](const SaveEnd&, const RenameEnd& end) { answer = end; });
        REQUIRE(workUntil([&] { return answer.has_value(); }));
        return *answer;
    }

    RenameEnd move(const fs::path& file, const fs::path& newFile)
    {
        std::optional<RenameEnd> answer;
        keeper->moveFile(file, newFile, [&](const RenameEnd& end) { answer = end; });
        REQUIRE(workUntil([&] { return answer.has_value(); }));
        return *answer;
    }

    SaveEnd saveCopy(const fs::path& file, Agreed agreed = {})
    {
        std::optional<SaveEnd> answer;
        keeper->saveCopy(keeper->songToExport(), file, agreed, [&](const SaveEnd& end) { answer = end; });
        REQUIRE(workUntil([&] { return answer.has_value(); }));
        return *answer;
    }

    ReadSong read(const fs::path& file)
    {
        std::optional<ReadSong> song;
        keeper->read(file, [&](Result<ReadSong> read) {
            REQUIRE(read);
            song = std::move(read).value();
        });
        REQUIRE(workUntil([&] { return song.has_value(); }));
        return std::move(*song);
    }

    std::vector<LeftCopy> leftCopies()
    {
        std::optional<std::vector<LeftCopy>> answer;
        keeper->findLeftCopies([&](std::vector<LeftCopy> found) { answer = std::move(found); });
        REQUIRE(workUntil([&] { return answer.has_value(); }));
        return *answer;
    }

private:
    WatchedDisk disk;
    std::mutex mutex;
    std::deque<std::function<void()>> waiting;

public:
    std::unique_ptr<SongKeeper> keeper; ///< It goes first, and its threads still use the rest until then.
};

/// Windows lets everybody make a junction, but not a link.
bool linkFolder(const fs::path& target, const fs::path& link)
{
    std::error_code error;
    fs::create_directory_symlink(target, link, error);
#ifdef _WIN32
    const std::wstring joint = L"mklink /J \"" + link.wstring() + L"\" \"" + target.wstring() + L"\" > NUL";
    if (error && ::_wsystem(joint.c_str()) == 0)
        return true;
#endif
    if (error)
        MESSAGE("Left out, because this person may not make links here: ", error.message());
    return !error;
}

} // namespace

TEST_CASE("real files: no call replaces or removes a file that it should not")
{
    const TemporaryFolder folder;
    Disk& disk = realDisk();
    const fs::path one = folder.path / pathOf("One 😀.txt");
    const fs::path two = folder.path / "Two.txt";
    put(one, "one");
    put(two, "two");

    CHECK(disk.canRenameSafely(folder.path));
    CHECK(disk.rename(one, two) == DiskResult::taken);
    CHECK(textIn(one) == "one");
    CHECK(textIn(two) == "two");
    CHECK(writeNewFile(disk, two, "new") == DiskResult::taken);
    CHECK(textIn(two) == "two");
    CHECK(disk.removeOurs(two, checksumOf("other")) == DiskResult::notOurs);
    CHECK(disk.removeOurs(two, checksumOf("tw")) == DiskResult::notOurs);
    CHECK(textIn(two) == "two");
    CHECK(disk.removeOurs(two, checksumOf("two")) == DiskResult::done);
    CHECK(disk.removeOurs(two, checksumOf("two")) == DiskResult::missing);
    CHECK(disk.rename(one, two) == DiskResult::done);
    CHECK(namesIn(folder.path) == Names{"Two.txt"});

    CHECK(disk.makeFolder(folder.path / "a" / "b") == DiskResult::done);
    CHECK(disk.makeFolder(folder.path / "a" / "b") == DiskResult::done);
    CHECK(disk.rename(two, folder.path / "a") == DiskResult::taken);
    CHECK(disk.removeEmptyFolder(folder.path / "a") == DiskResult::taken);
    CHECK(disk.removeEmptyFolder(folder.path / "a" / "b") == DiskResult::done);
}

TEST_CASE("real files: a sound that another program has open is deleted on a Mac, and stays whole on Windows")
{
    const TemporaryFolder folder;
    const fs::path sound = folder.path / "Bass.bit";
    put(sound, "a bass");
    std::ifstream other(sound, std::ios::binary);
    REQUIRE(other.is_open());
    const DiskResult whileOpen = realDisk().removeOurs(sound, checksumOf("a bass"));
    if constexpr (fs::path::preferred_separator == '/') {
        CHECK(whileOpen == DiskResult::done);
    } else {
        CHECK(whileOpen == DiskResult::inUse);
        other.close();
        CHECK(textIn(sound) == "a bass");
        CHECK(realDisk().removeOurs(sound, checksumOf("a bass")) == DiskResult::done);
    }
    CHECK(namesIn(folder.path).empty());
}

TEST_CASE("real files: a link is told from an ordinary folder and an ordinary file")
{
    const TemporaryFolder folder;
    Disk& disk = realDisk();
    const fs::path subfolder = folder.path / "Folder";
    const fs::path file = folder.path / "File.txt";
    fs::create_directories(subfolder);
    put(file, "content");
    CHECK(!disk.isLink(folder.path));
    CHECK(!disk.isLink(subfolder));
    CHECK(!disk.isLink(file));

    const fs::path toFolder = folder.path / "Link to folder";
    const fs::path toNothing = folder.path / "Link to nothing";
    REQUIRE(linkFolder(subfolder, toFolder));
    REQUIRE(linkFolder(folder.path / "Nothing", toNothing));
    CHECK(disk.isLink(toFolder));
    CHECK(disk.isLink(toNothing));
}

TEST_CASE("real files: a link in the place of a backup stays, and so does what it leads to")
{
    const TemporaryFolder folder;
    const fs::path outside = folder.path / "Outside.txt";
    const fs::path link = folder.path / "Backup.txt";
    const std::string text = "the content";
    put(outside, text);
    std::error_code error;
    fs::create_symlink(outside, link, error);
    if (error)
        return; // Windows allows that only to some people.
    Disk& disk = realDisk();
    CHECK(disk.removeOurs(link, checksumOf(text)) == DiskResult::notOurs);
    CHECK(fs::is_symlink(link));
    CHECK(textIn(outside) == text);
    CHECK(disk.removeOurs(outside, checksumOf(text)) == DiskResult::done);
    CHECK(!fs::exists(outside));
}

TEST_CASE("real files: what a name stands for")
{
    const TemporaryFolder folder;
    Disk& disk = realDisk();
    const fs::path file = folder.path / "One.txt";
    put(file, "12345");
    CHECK(disk.look(file) == Found::file);
    CHECK(disk.look(folder.path) == Found::folder);
    CHECK(disk.look(folder.path / "nothing") == Found::nothing);
    CHECK(disk.look(folder.path / "nothing" / "One.txt") == Found::unreachable);
    std::string text;
    CHECK(disk.read(folder.path / "nothing", 10, text) == DiskResult::missing);
    CHECK(disk.read(folder.path / "nothing" / "One.txt", 10, text) == DiskResult::unreachable);
    CHECK(disk.read(file, 5, text) == DiskResult::done);
    CHECK(disk.read(file, 4, text) == DiskResult::tooBig);
    CHECK(text == "12345");
    CHECK(disk.read(file, 1, text) == DiskResult::tooBig);
    CHECK(text == "12"); // Of a large file, only the beginning is read.
    CHECK(disk.canChange(file));
    CHECK(disk.freeSpace(folder.path).value_or(0) > 0);
    CHECK(disk.isSameFile(file, folder.path / "." / "One.txt").value_or(false));
    fs::permissions(file, fs::perms::owner_read);
    CHECK(!disk.canChange(file));
    fs::permissions(file, fs::perms::owner_all);
}

TEST_CASE("real files: a file that is being written")
{
    const TemporaryFolder folder;
    Disk& disk = realDisk();
    const fs::path path = folder.path / "New.txt";
    std::unique_ptr<NewFile> file;
    REQUIRE(disk.makeFile(path, file) == DiskResult::done);
    CHECK(file->write("some ") == DiskResult::done);
    CHECK(file->write("text") == DiskResult::done);
    CHECK(file->flush() == DiskResult::done);
    Checksum content;
    CHECK(file->readBack(content, {}) == DiskResult::done);
    CHECK(content == checksumOf("some text"));
    CHECK(file->discard() == DiskResult::done);
    file.reset();
    CHECK(namesIn(folder.path).empty());

    // Another program puts its own file there. On Windows it cannot do that.
    REQUIRE(disk.makeFile(path, file) == DiskResult::done);
    std::error_code error;
    fs::rename(path, folder.path / "Moved.txt", error);
    if (!error) {
        put(path, "theirs");
        CHECK(file->discard() == DiskResult::notOurs);
        CHECK(textIn(path) == "theirs");
    }
}

TEST_CASE("real files: only one of two gets a lock, and the next one after it")
{
    const TemporaryFolder folder;
    std::unique_ptr<FolderLock> first;
    CHECK(realDisk().lock(folder.path / "lock", first) == DiskResult::done);
    CHECK(first);
    std::unique_ptr<FolderLock> second;
    CHECK(realDisk().lock(folder.path / "lock", second) == DiskResult::inUse);
    CHECK(!second);
    first.reset();
    CHECK(realDisk().lock(folder.path / "lock", second) == DiskResult::done);
    CHECK(second);
}

TEST_CASE("real files: a song is saved, replaced and opened again, also through a link")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    const fs::path file = songs / pathOf("Größe 😀.rib");
    {
        RealApp app(folder.path / "private");
        app.keeper->songChanged(songNamed("A"));
        CHECK(app.save(file).saved);
        app.keeper->songChanged(songNamed("B"));
        CHECK(app.save(file).saved);
        CHECK(app.workUntil([&] { return !app.keeper->hasUnsavedChanges(); }));
        std::error_code error;
        const fs::path link = folder.path / "Link.rib";
        fs::create_symlink(file, link, error); // Windows allows that only to some people.
        if (!error) {
            app.keeper->songChanged(songNamed("C"));
            CHECK(app.save(link).saved);
            CHECK(fs::is_symlink(link));
        }
        const auto opened = openSongFile(realDisk(), file, synthRules());
        REQUIRE(opened);
        CHECK(opened.value().song.name == (error ? "B" : "C"));
        put(file, "theirs");
        app.keeper->songChanged(songNamed("D"));
        CHECK(app.save(file).trouble == SaveTrouble::nameIsTaken);
        CHECK(textIn(file) == "theirs");
    }
    CHECK(namesIn(songs).size() == 1);
}

TEST_CASE("real files: when the folder of the song was deleted, the reason is the folder and not the drive")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs", other = folder.path / "Other.rib";
    put(other, "another song");
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    const std::string why = "The folder cannot be found. Its drive may have been taken out.";
    const SaveEnd end = app.save(songs / "Bus.rib");
    CHECK_FALSE(end.saved);
    CHECK(end.trouble == SaveTrouble::other); // So the app offers to try again.
    CHECK(end.error.message == why);
    const RenameEnd moved = app.move(other, songs / "Other.rib");
    CHECK_FALSE(moved.renamed);
    CHECK(moved.reason == DiskResult::unreachable);
    CHECK(textIn(other) == "another song");
    CHECK_FALSE(fs::exists(songs));

    fs::create_directories(songs);
    CHECK(app.save(songs / "Bus.rib").saved);
    CHECK(namesIn(songs) == Names{"Bus.rib"});
}

TEST_CASE("real files: a song gets another name, and the files beside it stay as they are")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    put(songs / "Letter.txt", "a letter");
    put(songs / "Other.rib", "another song");
    const auto checkNames = [&](const std::string& song) {
        Names expected{"Letter.txt", "Other.rib", song};
        std::ranges::sort(expected);
        CHECK(namesIn(songs) == expected);
        CHECK(textIn(songs / "Letter.txt") == "a letter");
        CHECK(textIn(songs / "Other.rib") == "another song");
        const auto opened = openSongFile(realDisk(), songs / pathOf(song), synthRules());
        REQUIRE(opened);
        return opened.value().song.name;
    };
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(songs / "night bus.rib").saved);

    app.keeper->songChanged(songNamed("B"));
    CHECK(app.rename(songs / pathOf("Größe 😀.rib")).renamed);
    CHECK(checkNames("Größe 😀.rib") == "B");
    CHECK(app.rename(songs / "late bus.rib").renamed);

    // Only the capital letters change, which is the same name for most drives.
    app.keeper->songChanged(songNamed("C"));
    const RenameEnd end = app.rename(songs / "Late BUS.rib");
    CHECK(end.renamed);
    CHECK(end.file == songs / "Late BUS.rib");
    CHECK(checkNames("Late BUS.rib") == "C");
    app.keeper->songChanged(songNamed("D"));
    CHECK(app.save(app.keeper->file()).saved);
    CHECK(checkNames("Late BUS.rib") == "D");

    CHECK(app.rename(songs / "Other.rib").trouble == SaveTrouble::nameIsTaken);
    CHECK(app.keeper->file() == songs / "Late BUS.rib");
    CHECK(checkNames("Late BUS.rib") == "D");
    CHECK(app.workUntil([&] { return !app.keeper->hasUnsavedChanges(); }));
}

TEST_CASE("real files: a new name whose accent is written in another way is not taken")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(songs / pathOf("Cafe\u0301.rib")).saved);
    app.keeper->songChanged(songNamed("B"));
    CHECK(app.rename(songs / pathOf("Café.rib")).renamed);
    app.keeper->songChanged(songNamed("C"));
    CHECK(app.save(app.keeper->file()).saved);
    REQUIRE(namesIn(songs).size() == 1);
    const auto opened = openSongFile(realDisk(), songs / pathOf(namesIn(songs)[0]), synthRules());
    REQUIRE(opened);
    CHECK(opened.value().song.name == "C");
}

TEST_CASE("real files: a song that was opened through a link gets another name, and the link stays")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    const fs::path link = folder.path / "Link.rib";
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(songs / "Bus.rib").saved);
    std::error_code error;
    fs::create_symlink(songs / "Bus.rib", link, error); // Windows allows that only to some people.
    if (error)
        return;
    const ReadSong read = app.read(link);
    app.keeper->songOpened(std::make_shared<const Song>(read.song), read.origin);
    CHECK(app.keeper->file() == songs / "Bus.rib");
    CHECK(app.rename(songs / "Night bus.rib").renamed);
    CHECK(namesIn(songs) == Names{"Night bus.rib"});
    CHECK(fs::is_symlink(link));
    CHECK(!fs::exists(link));

    // A link in the place of the new name is not replaced either.
    CHECK(app.rename(folder.path / "Link.rib").trouble == SaveTrouble::nameIsTaken);
    CHECK(namesIn(songs) == Names{"Night bus.rib"});
}

TEST_CASE("real files: a read-only song, or one in a read-only folder, keeps its name")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(songs / "Bus.rib").saved);
    const auto writing = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
    const auto renameFile = [&] {
        std::optional<RenameEnd> answer;
        app.keeper->renameFile(songs / "Night bus.rib", [&](const RenameEnd& end) { answer = end; });
        REQUIRE(app.workUntil([&] { return answer.has_value(); }));
        return *answer;
    };
    fs::permissions(songs / "Bus.rib", writing, fs::perm_options::remove);
    CHECK(app.rename(songs / "Night bus.rib").renamed == false);
    CHECK(renameFile().trouble == SaveTrouble::mayNotBeChanged);
    fs::permissions(songs / "Bus.rib", writing, fs::perm_options::add);
    if constexpr (fs::path::preferred_separator == '/') { // On Windows, a folder has another kind of rights.
        fs::permissions(songs, writing, fs::perm_options::remove);
        CHECK(app.rename(songs / "Night bus.rib").renamed == false);
        CHECK(renameFile().trouble == SaveTrouble::other);
        fs::permissions(songs, writing, fs::perm_options::add);
    }
    CHECK(namesIn(songs) == Names{"Bus.rib"});
    CHECK(renameFile().renamed);
    CHECK(namesIn(songs) == Names{"Night bus.rib"});
}

#ifdef __APPLE__
TEST_CASE("real files: a song that is locked in Finder does not move, and the reason names the file")
{
    const TemporaryFolder folder;
    const fs::path song = folder.path / "Bus.rib";
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(song).saved);
    REQUIRE(::chflags(song.c_str(), UF_IMMUTABLE) == 0);
    std::optional<RenameEnd> answer;
    fs::create_directories(folder.path / "Drafts");
    app.keeper->moveFile(song, folder.path / "Drafts/Bus.rib", [&](const RenameEnd& end) { answer = end; });
    CHECK(app.workUntil([&] { return answer.has_value(); }));
    REQUIRE(::chflags(song.c_str(), 0) == 0);
    REQUIRE(answer);
    CHECK_FALSE(answer->renamed);
    CHECK(answer->reason == DiskResult::locked);
    CHECK(answer->error.message == "This file is locked.");
    CHECK(fs::exists(song));
}
#endif

TEST_CASE("real files: a sound moves to a folder, which gets other capitals and goes when only the system is in it")
{
    const TemporaryFolder folder;
    FileSaver saver(realDisk(), folder.path / "private");
    const fs::path drums = folder.path / "drums";
    REQUIRE(makeSoundFolder(realDisk(), drums));
    Instrument kick = makeNewSong().instruments[0];
    kick.name = "Kick";
    const auto saved = saveOwnSound(realDisk(), saver, folder.path, kick, synthRules());
    REQUIRE(saved.sound);
    const MovedSound moved = moveOwnSound(realDisk(), saver, drums, *saved.sound);
    REQUIRE(moved.sound);
    CHECK(contentNow(realDisk(), drums / "Kick.bit") == saved.sound->content);
    CHECK_FALSE(fs::exists(folder.path / "Kick.bit"));

    REQUIRE(renameSoundFolder(realDisk(), drums, folder.path / "Drums"));
    std::vector<std::string> names;
    REQUIRE(realDisk().listFolders(folder.path, names) == DiskResult::done);
    CHECK(std::ranges::count(names, "Drums") == 1);
    REQUIRE(makeSoundFolder(realDisk(), folder.path / "Bass"));
    CHECK_FALSE(renameSoundFolder(realDisk(), folder.path / "Drums", folder.path / "Bass"));

    CHECK_FALSE(removeSoundFolder(realDisk(), folder.path / "Drums"));
    const auto there = readOwnSounds(realDisk(), folder.path / "Drums", synthRules());
    REQUIRE(there.value().sounds.size() == 1);
    REQUIRE(removeOwnSound(realDisk(), there.value().sounds[0]));
    std::ofstream(folder.path / "Drums/.DS_Store") << "how Finder shows it";
    CHECK(removeSoundFolder(realDisk(), folder.path / "Drums"));
    CHECK_FALSE(fs::exists(folder.path / "Drums"));
}

TEST_CASE("real files: a song that another program has open gets its new name on a Mac, and keeps the old one on Windows")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    fs::create_directories(songs);
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    REQUIRE(app.save(songs / "Bus.rib").saved);
    std::ifstream other(songs / "Bus.rib", std::ios::binary);
    REQUIRE(other.is_open());
    std::optional<RenameEnd> answer;
    app.keeper->renameFile(songs / "Night bus.rib", [&](const RenameEnd& end) { answer = end; });
    REQUIRE(app.workUntil([&] { return answer.has_value(); }));
    const bool isMac = fs::path::preferred_separator == '/';
    CHECK(answer->renamed == isMac);
    CHECK(namesIn(songs) == Names{isMac ? "Night bus.rib" : "Bus.rib"});
    if (!isMac)
        CHECK(answer->error.message.find("in use") != std::string::npos);
    other.close();
    CHECK(app.rename(songs / "Late bus.rib").renamed);
    CHECK(namesIn(songs) == Names{"Late bus.rib"});
}

/// The song A is open and saved as Bus.rib, and a folder is beside it.
struct MoveRig {
    MoveRig()
    {
        fs::create_directories(drafts);
        app.keeper->songChanged(songNamed("A"));
        REQUIRE(app.save(songs / "Bus.rib").saved);
        app.keeper->songChanged(songNamed("B")); // Not saved.
        contents = textIn(songs / "Bus.rib");
    }

    /// The song is whole, and in this folder only.
    void checkOnlyIn(const fs::path& place)
    {
        CHECK(textIn(place / "Bus.rib") == contents);
        CHECK(fs::exists(songs / "Bus.rib") == (place == songs));
        CHECK(fs::exists(drafts / "Bus.rib") == (place == drafts));
        CHECK(app.keeper->file() == place / "Bus.rib");
        CHECK(app.keeper->hasUnsavedChanges());
    }

    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    const fs::path drafts = songs / "Drafts";
    std::string contents;
    RealApp app{folder.path / "private"};
};

TEST_CASE("real files: a song is moved with its date and its rights")
{
    MoveRig rig;
    const fs::path other = rig.songs / pathOf("Größe 😀.rib");
    put(other, "another song");
    const auto changed = fs::last_write_time(other) - std::chrono::hours(100);
    fs::last_write_time(other, changed);
    fs::permissions(other, fs::perms::owner_read, fs::perm_options::replace);
    const auto rights = fs::status(other).permissions();
    const RenameEnd end = rig.app.move(other, rig.drafts / other.filename());
    CHECK(end.renamed);
    CHECK(end.content == checksumOf("another song"));
    CHECK(namesIn(rig.drafts) == Names{textOf(other.filename())});
    CHECK(textIn(end.file) == "another song");
    CHECK((fs::last_write_time(end.file) == changed));
    CHECK((fs::status(end.file).permissions() == rights));
    fs::permissions(end.file, fs::perms::owner_all, fs::perm_options::replace); // Windows deletes no read-only file.
    rig.checkOnlyIn(rig.songs);

    CHECK(rig.app.move(rig.songs / "Bus.rib", rig.drafts / "Bus.rib").renamed);
    rig.checkOnlyIn(rig.drafts);
    CHECK(rig.app.save(rig.app.keeper->file()).saved);
    CHECK(namesIn(rig.songs) == Names{"Drafts"});
    CHECK(openSongFile(realDisk(), rig.drafts / "Bus.rib", synthRules()).value().song.name == "B");
}

TEST_CASE("real files: a moved song replaces nothing, also not with other capitals")
{
    MoveRig rig;
    std::string theirs = "Bus.rib";
    SUBCASE("the same name") {}
    SUBCASE("other capitals")
    {
        theirs = "bUS.rib";
        put(rig.drafts / theirs, "");
        if (!fs::exists(rig.drafts / "Bus.rib")) // Not on every drive.
            return;
    }
    put(rig.drafts / theirs, "theirs");
    CHECK(rig.app.move(rig.songs / "Bus.rib", rig.drafts / "Bus.rib").reason == DiskResult::taken);
    CHECK(namesIn(rig.drafts) == Names{theirs});
    CHECK(textIn(rig.drafts / theirs) == "theirs");
    CHECK(textIn(rig.songs / "Bus.rib") == rig.contents);
}

TEST_CASE("real files: the open song is moved, whatever path leads to it")
{
    MoveRig rig;
    fs::path chosen = rig.songs / "Bus.rib";
    SUBCASE("through a folder that is a link")
    {
        chosen = rig.folder.path / "Link" / "Bus.rib";
        if (!linkFolder(rig.songs, chosen.parent_path()))
            return;
    }
    SUBCASE("with other capitals")
    {
        chosen = rig.songs / "bUS.rib";
        if (!fs::exists(chosen))
            return;
    }
    CHECK(rig.app.move(chosen, rig.drafts / "Bus.rib").renamed);
    rig.checkOnlyIn(rig.drafts);
}

TEST_CASE("real files: a link to the open song stays, and a second name of its file goes alone")
{
    MoveRig rig;
    const fs::path name = rig.songs / "Second.rib";
    std::error_code error;
    bool isLink = false;
    SUBCASE("a link")
    {
        isLink = true;
        fs::create_symlink(rig.songs / "Bus.rib", name, error); // Windows allows that only to some people.
    }
    SUBCASE("a second name") { fs::create_hard_link(rig.songs / "Bus.rib", name, error); }
    if (error)
        return;
    const RenameEnd end = rig.app.move(name, rig.drafts / "Second.rib");
    CHECK(end.renamed == !isLink);
    CHECK(namesIn(rig.drafts) == (isLink ? Names{} : Names{"Second.rib"}));
    rig.checkOnlyIn(rig.songs);
}

TEST_CASE("real files: a song that another program has open is moved on a Mac, and stays on Windows")
{
    MoveRig rig;
    const bool isMac = fs::path::preferred_separator == '/';
    std::ifstream other(rig.songs / "Bus.rib", std::ios::binary);
    REQUIRE(other.is_open());
    const RenameEnd end = rig.app.move(rig.songs / "Bus.rib", rig.drafts / "Bus.rib");
    CHECK(end.renamed == isMac);
    CHECK(end.reason == (isMac ? std::nullopt : std::optional(DiskResult::inUse)));
    rig.checkOnlyIn(isMac ? rig.drafts : rig.songs);
    other.close();
    if (!isMac)
        CHECK(rig.app.move(rig.songs / "Bus.rib", rig.drafts / "Bus.rib").renamed);
    rig.checkOnlyIn(rig.drafts);
}

#ifndef _WIN32 // On Windows, a folder has another kind of rights.
TEST_CASE("real files: a song does not leave a folder that nobody may change, and does not come into one")
{
    MoveRig rig;
    const fs::path closed = [&] {
        fs::path chosen = rig.songs;
        SUBCASE("out of it") {}
        SUBCASE("into it") { chosen = rig.drafts; }
        return chosen;
    }();
    fs::permissions(closed, fs::perms::owner_write, fs::perm_options::remove);
    const RenameEnd end = rig.app.move(rig.songs / "Bus.rib", rig.drafts / "Bus.rib");
    fs::permissions(closed, fs::perms::owner_write, fs::perm_options::add);
    CHECK(end.reason == DiskResult::notAllowed);
    rig.checkOnlyIn(rig.songs);
}
#endif

#ifdef __APPLE__ // Every Mac has a second drive in this place, and nobody can write there.
TEST_CASE("real files: a song is not moved to another drive")
{
    MoveRig rig;
    CHECK(rig.app.move(rig.songs / "Bus.rib", fs::path("/usr/share/Bus.rib")).reason == DiskResult::otherDrive);
    rig.checkOnlyIn(rig.songs);
}
#endif

TEST_CASE("real files: the original of a repaired song stays, whatever name leads to it")
{
    const TemporaryFolder folder;
    const fs::path original = folder.path / "Song.rib";
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), synthRules()).value(), "\"tempo\": 120",
                                           "\"tempo\": 9999");
    put(original, damaged);
    std::vector<fs::path> names{original, folder.path / "." / "Song.rib"};
    std::error_code error;
    const fs::path link = folder.path / "Link.rib";
    fs::create_symlink(original, link, error); // Windows allows that only to some people.
    if (!error)
        names.push_back(link);
    const fs::path otherCase = folder.path / "SONG.rib";
    if (fs::exists(otherCase)) // Not on every drive.
        names.push_back(otherCase);
    MESSAGE(names.size(), " names lead to the file");

    RealApp app(folder.path / "private");
    const ReadSong song = app.read(original);
    app.keeper->songOpened(std::make_shared<const Song>(song.song), song.origin);
    for (const fs::path& name : names) {
        CAPTURE(name);
        CHECK(app.save(name, contentNow(realDisk(), name)).error.kind == ErrorKind::refused);
        CHECK(textIn(original) == damaged);
    }
}

TEST_CASE("real files: an imported copy of a partly read song stays through a linked Songs folder")
{
    const TemporaryFolder folder;
    const std::string damaged = test::with(songToText(*songNamed("Lake"), synthRules()).value(), "\"tempo\": 120",
                                           "\"tempo\": 9999");
    for (const bool hasNote : {true, false})
        for (const bool isExport : {false, true}) {
            CAPTURE(hasNote);
            CAPTURE(isExport);
            const std::string name = hasNote ? (isExport ? "with note export" : "with note save")
                                             : (isExport ? "without note export" : "without note save");
            const fs::path base = folder.path / name;
            const HomeOfSongs older{base / "Documents" / "Old", true};
            const HomeOfSongs home{base / "RibBit"};
            const UserFolders user{base, base / "Documents", base / "Private" / "Places"};
            fs::create_directories(older.at("Songs"));
            fs::create_directories(home.at("Songs"));
            const fs::path original = older.at("Songs/Lake.rib");
            const fs::path imported = home.at("Songs/Lake.rib");
            put(original, damaged);
            REQUIRE(!giveMark(realDisk(), home.folder).empty());
            REQUIRE(BringOver(realDisk(), home, user).bringAll(older).isComplete);
            REQUIRE(textIn(imported) == damaged);
            const fs::path exported = home.at("Exports/Existing.rib");
            fs::create_directories(exported.parent_path());
            put(exported, songToText(*songNamed("Existing"), synthRules()).value());

            const fs::path relocated = base / "Relocated";
            fs::rename(home.at("Songs"), relocated);
            REQUIRE(linkFolder(relocated, home.at("Songs")));
            if (!hasNote)
                fs::remove(noteIn(home.folder));

            RealApp app(base / "Private" / "Recovery", 1, home.folder, user);
            const ReadSong song = app.read(original);
            REQUIRE(song.origin.keepOriginal);
            app.keeper->songOpened(std::make_shared<const Song>(song.song), song.origin);
            for (const fs::path& target : {exported, imported}) {
                CAPTURE(target);
                const std::string before = textIn(target);
                const Agreed agreed = contentNow(realDisk(), target);
                const SaveEnd end = isExport ? app.saveCopy(target, agreed) : app.save(target, agreed);
                CHECK(end.error.kind == ErrorKind::refused);
                CHECK(textIn(target) == before);
            }
            CHECK(textIn(original) == damaged);
            const fs::path freeInSongs = home.at("Songs/Free.rib");
            CHECK(app.save(freeInSongs).saved);
            app.keeper->songChanged(songNamed("More work"));
            CHECK(app.save(freeInSongs).saved); // It is the song's own file now.
            CHECK(app.saveCopy(home.at("Exports/Free.rib")).saved);
        }
}

TEST_CASE("real files: a partly read song stays through linked Songs or Exports by any spelling")
{
    bool linkedProject = false;
    SUBCASE("only the root is linked") {}
    SUBCASE("the root and a project beneath it are linked") { linkedProject = true; }

    const TemporaryFolder folder;
    const std::string damaged = test::with(songToText(*songNamed("Lake"), synthRules()).value(), "\"tempo\": 120",
                                           "\"tempo\": 9999");
    const std::string existing = songToText(*songNamed("Existing"), synthRules()).value();
    for (const std::string_view root : {songsInHome, exportsInHome})
        for (const bool physical : {false, true})
            for (const bool hasNote : {true, false})
                for (const bool isExport : {false, true}) {
                    CAPTURE(root);
                    CAPTURE(physical);
                    CAPTURE(hasNote);
                    CAPTURE(isExport);
                    const std::string name = std::string(root) + (physical ? " physical " : " facing ")
                                             + (hasNote ? "with note " : "without note ")
                                             + (isExport ? "export" : "save");
                    const fs::path base = folder.path / name;
                    const HomeOfSongs older{base / "Documents" / "Old", true};
                    const HomeOfSongs home{base / "RibBit"};
                    const UserFolders user{base, base / "Documents", base / "Private" / "Places"};
                    const std::string project = linkedProject ? "/Project/" : "/";
                    const fs::path original = older.at("Songs" + project + "Lake.rib");
                    fs::create_directories(original.parent_path());
                    fs::create_directories(home.at("Songs"));
                    put(original, damaged);
                    REQUIRE(!giveMark(realDisk(), home.folder).empty());
                    REQUIRE(BringOver(realDisk(), home, user).bringAll(older).isComplete);
                    const fs::path imported = home.at("Songs" + project + "Lake.rib");
                    REQUIRE(textIn(imported) == damaged);
                    const fs::path inRoot =
                        root == songsInHome ? imported : home.at("Exports" + project + "Existing.rib");
                    if (root == exportsInHome) {
                        fs::create_directories(inRoot.parent_path());
                        put(inRoot, existing);
                    }
                    const fs::path relocated = base / ("Relocated " + std::string(root));
                    fs::rename(home.at(std::string(root)), relocated);
                    REQUIRE(linkFolder(relocated, home.at(std::string(root))));
                    fs::path realProject = relocated;
                    if (linkedProject) {
                        realProject = base / "Relocated project";
                        fs::rename(relocated / "Project", realProject);
                        REQUIRE(linkFolder(realProject, relocated / "Project"));
                        REQUIRE(linkFolder(home.folder, relocated / "Back"));
                    }
                    if (!hasNote)
                        REQUIRE(fs::remove(noteIn(home.folder)));
                    const fs::path realFile = realProject / inRoot.filename();
                    REQUIRE(realDisk().isSameFile(inRoot, realFile) == true);
                    const fs::path target = physical ? realFile : inRoot;
                    RealApp app(base / "Private" / "Recovery", 1, home.folder, user);
                    const ReadSong song = app.read(original);
                    REQUIRE(song.origin.keepOriginal);
                    app.keeper->songOpened(std::make_shared<const Song>(song.song), song.origin);
                    const std::string before = textIn(target);
                    const Agreed agreed = contentNow(realDisk(), target);
                    const SaveEnd end = isExport ? app.saveCopy(target, agreed) : app.save(target, agreed);
                    CHECK(end.error.kind == ErrorKind::refused);
                    CHECK(textIn(target) == before);
                    CHECK(textIn(original) == damaged);
                    if (linkedProject) {
                        const fs::path outside = base / "Outside.rib";
                        put(outside, existing);
                        CHECK(app.saveCopy(outside, contentNow(realDisk(), outside)).saved);
                    }
                    const fs::path chosenFolder = target.parent_path();
                    const fs::path free = chosenFolder / "Free.rib";
                    if (isExport)
                        CHECK(app.saveCopy(free).saved);
                    else
                        CHECK(app.save(free).saved);
                    const fs::path owned = chosenFolder / "Owned.rib";
                    CHECK(app.save(owned).saved);
                    app.keeper->songChanged(songNamed("More work"));
                    const fs::path otherSpelling = (physical ? inRoot.parent_path() : realProject) / owned.filename();
                    CHECK(app.save(otherSpelling).saved);
                    CHECK(textIn(owned).find("More work") != std::string::npos);
                }
}

TEST_CASE("real files: a song from a later version, with four oscillators and drawn waves, is changed and saved")
{
    const TemporaryFolder folder;
    const fs::path original = folder.path / "Later.rib";
    const std::string later = test::laterFile("FourOscillators.rib");
    put(original, later);
    Instrument expected = songFromText(later, synthRules()).value().song.instruments[0];
    expected.controls["cutoff"] = 987.5;
    const fs::path copy = folder.path / "Copy.rib";
    {
        RealApp app(folder.path / "private");
        const ReadSong song = app.read(original);
        CHECK(song.report.newer);
        app.keeper->songOpened(std::make_shared<const Song>(song.song), song.origin);
        CHECK(app.keeper->nextSave() == NextSave::asksForName);
        Editor editor(song.song);
        REQUIRE(editor.apply(setInstrumentControl(InstrumentNumber{1}, "cutoff", 987.5)).ok());
        app.keeper->songChanged(std::make_shared<const Song>(editor.song()));
        CHECK(app.save(original, contentNow(realDisk(), original)).error.kind == ErrorKind::refused);
        CHECK(app.save(copy).saved);
    }
    CHECK(textIn(original) == later);

    RealApp nextStart(folder.path / "private");
    const ReadSong again = nextStart.read(copy);
    CHECK(again.report.newer);
    CHECK(again.song.instruments[0] == expected);
}

TEST_CASE("real files: a sound from a later version, with four oscillators and drawn waves, is changed and saved")
{
    const TemporaryFolder folder;
    const fs::path sounds = folder.path / "Sounds";
    fs::create_directories(sounds);
    const std::string later = test::laterFile("FourOscillators.bit");
    put(sounds / "Four drawn waves.bit", later);
    WatchedDisk disk;
    FileSaver saver(disk, folder.path / "private");
    const OwnSound opened = readOwnSounds(disk, sounds, synthRules()).value().sounds.at(0);
    CHECK(opened.report.newer);
    Instrument changed = opened.sound;
    changed.controls["cutoff"] = 987.5;
    const SavedSound saved = saveOwnSound(disk, saver, sounds, changed, synthRules(), &opened);
    REQUIRE(saved.sound);
    CHECK(saved.sound->file != opened.file);
    CHECK(textIn(opened.file) == later);

    const auto found = readOwnSounds(disk, sounds, synthRules()).value().sounds;
    const auto again = std::ranges::find(found, saved.sound->file, &OwnSound::file);
    REQUIRE(again != found.end());
    CHECK(again->report.newer);
    CHECK(again->sound.synthVersion == changed.synthVersion);
    CHECK(again->sound.controls == changed.controls);
}

TEST_CASE("real files: the original of a repaired song is deleted, and the song goes on in its new file")
{
    const TemporaryFolder folder;
    const fs::path original = folder.path / "Song.rib";
    const fs::path newFile = folder.path / "New.rib";
    put(original, test::with(songToText(*songNamed("Damaged"), synthRules()).value(), "\"tempo\": 120",
                             "\"tempo\": 9999"));
    RealApp app(folder.path / "private");
    const ReadSong song = app.read(original);
    app.keeper->songOpened(std::make_shared<const Song>(song.song), song.origin);
    CHECK(app.save(newFile).saved);
    fs::remove(original);
    app.keeper->songChanged(songNamed("B"));
    CHECK(app.save(newFile).saved);
    CHECK(openSongFile(realDisk(), newFile, synthRules()).value().song.name == "B");
}

TEST_CASE("real files: the folder of an earlier run whose lock may not be opened is told, and stays")
{
    const TemporaryFolder folder;
    const fs::path run = folder.path / "private" / "app-1-2";
    const fs::path lock = run / "in-use";
    const fs::path copy = run / "copy-1.song";
    const std::string text = songToText(*songNamed("Left"), synthRules()).value();
    fs::create_directories(run);
    put(lock, "");
    put(copy, text);
    fs::permissions(lock, fs::perms::owner_read);
    {
        RealApp app(folder.path / "private");
        std::vector<KeeperTrouble> troubles;
        app.keeper->onTrouble = [&](const KeeperTrouble& trouble) { troubles.push_back(trouble); };
        CHECK(app.leftCopies().empty());
        app.work();
        REQUIRE(troubles.size() == 1);
        CHECK(troubles[0].kind == KeeperTrouble::Kind::workNotReadable);
        CHECK(troubles[0].save.leftThere == std::vector{run});
        CHECK(textIn(copy) == text);
    }
    fs::permissions(lock, fs::perms::owner_all);
    RealApp next(folder.path / "private");
    CHECK(next.leftCopies().size() == 1);
}

TEST_CASE("real files: a name is listed even when the system does not say what it is")
{
    const TemporaryFolder folder;
    const fs::path listed = folder.path / "Listed";
    const fs::path link = listed / "Link.txt";
    fs::create_directories(listed);
    std::error_code error;
    fs::create_symlink(folder.path / "nothing", listed / "Leads nowhere.txt", error);
    if (error) {
        MESSAGE("Left out, because this person may not make links here: ", error.message());
        return;
    }
    fs::create_symlink(link, link); // It leads to itself, so there is nothing that the system could say.
    std::error_code unknown;
    static_cast<void>(fs::status(link, unknown));
    REQUIRE(unknown);
    std::vector<FileInFolder> files;
    std::vector<std::string> folders;
    CHECK(realDisk().list(listed, files) == DiskResult::done);
    CHECK(realDisk().listFolders(listed, folders) == DiskResult::done);
    REQUIRE(files.size() == 1);
    CHECK(files[0].name == "Link.txt");
    CHECK(!files[0].changed);
    CHECK(folders == Names{"Link.txt"});
}

TEST_CASE("real files: a song that is only a link says which file it leads to")
{
    const TemporaryFolder folder;
    const fs::path songs = folder.path / "Songs";
    const fs::path elsewhere = folder.path / "Elsewhere";
    fs::create_directories(songs);
    fs::create_directories(elsewhere);
    std::ofstream(songs / "Bus.rib") << "Bus";
    std::ofstream(elsewhere / "Tram.rib") << "Tram";
    std::error_code error;
    fs::create_symlink(elsewhere / "Tram.rib", songs / "Link.rib", error);
    if (error) {
        MESSAGE("Left out, because this person may not make links here: ", error.message());
        return;
    }
    const auto found = listSongs(realDisk(), songs).value();
    REQUIRE(found.size() == 2);
    for (const SongInFolder& song : found)
        CHECK(song.leadsTo == (song.file == songs / "Link.rib" ? fs::canonical(elsewhere / "Tram.rib") : fs::path()));
}

TEST_CASE("real files: own sounds in a folder that a link leads to")
{
    const TemporaryFolder folder;
    fs::create_directories(folder.path / "Real");
    const fs::path sounds = folder.path / "Sounds";
    std::error_code error;
    fs::create_directory_symlink(folder.path / "Real", sounds, error);
    if (error)
        return; // Windows allows that only to some people.
    WatchedDisk disk;
    FileSaver saver(disk, folder.path / "private");
    Instrument sound = makeNewSong().instruments[0];
    sound.name = "Air";
    REQUIRE(saveOwnSound(disk, saver, sounds, sound, synthRules()).sound);
    const auto rename = [&](const std::string& name) {
        const auto found = readOwnSounds(disk, sounds, synthRules());
        return renameOwnSound(disk, saver, sounds, found.value().sounds.at(0), name, synthRules());
    };
    CHECK(!rename("AIR").oldOneStays);
    CHECK(namesIn(sounds) == Names{"Air.bit"});
    CHECK(!rename("Water").oldOneStays);
    CHECK(namesIn(sounds) == Names{"Water.bit"});
    CHECK(readOwnSounds(disk, sounds, synthRules()).value().sounds.at(0).sound.name == "Water");
}

TEST_CASE("real files: a sound that is a link can be used, but not renamed or deleted")
{
    const TemporaryFolder folder;
    const fs::path sounds = folder.path / "Sounds";
    const fs::path elsewhere = folder.path / "Elsewhere.bit";
    fs::create_directories(sounds);
    Instrument sound = makeNewSong().instruments[0];
    sound.name = "Air";
    const std::string text = soundToText(sound, synthRules()).value();
    put(elsewhere, text);
    std::error_code error;
    fs::create_symlink(elsewhere, sounds / "Air.bit", error);
    if (error)
        return; // Windows allows that only to some people.
    WatchedDisk disk;
    FileSaver saver(disk, folder.path / "private");
    const auto found = readOwnSounds(disk, sounds, synthRules()).value().sounds;
    REQUIRE(found.size() == 1);
    CHECK(found[0].sound.name == "Air");

    Instrument changed = sound;
    changed.isDrum = true;
    const SavedSound replaced = saveOwnSound(disk, saver, sounds, changed, synthRules(), &found[0]);
    REQUIRE(replaced.sound);
    CHECK(replaced.sound->file == sounds / "Air.bit");

    const Status removed = removeOwnSound(disk, *replaced.sound);
    REQUIRE(!removed);
    CHECK(removed.error().message.find("link") != std::string::npos);
    for (const char* const name : {"Water", "AIR"}) {
        CAPTURE(name);
        const SavedSound renamed = renameOwnSound(disk, saver, sounds, *replaced.sound, name, synthRules());
        CHECK(!renamed.sound);
        CHECK(renamed.end.error.message.find("link") != std::string::npos);
    }
    CHECK(namesIn(sounds) == Names{"Air.bit"});
    CHECK(fs::is_symlink(sounds / "Air.bit"));
    CHECK(textIn(elsewhere) == soundToText(changed, synthRules()).value());
}

TEST_CASE("real files: many saves and edits with real threads end with the last song")
{
    const TemporaryFolder folder;
    const fs::path file = folder.path / "Song.rib";
    {
        RealApp app(folder.path / "private", 1'000);
        int ended = 0;
        constexpr int saves = 10; // They all wait in line, and closing the app finishes them.
        for (int number = 1; number <= saves; ++number) {
            app.keeper->songChanged(songNamed(std::to_string(number)));
            app.work();
            app.keeper->save(file, {}, [&](const SaveEnd& end) {
                CHECK(end.saved);
                ++ended;
            });
        }
        CHECK(app.workUntil([&] { return ended == saves && !app.keeper->hasUnsavedChanges(); }));
    }
    CHECK(openSongFile(realDisk(), file, synthRules()).value().song.name == "10");
    CHECK(namesIn(folder.path) == Names{"Song.rib", "private"});
    CHECK(namesIn(folder.path / "private").empty());
}

TEST_CASE("real files: the largest song is saved and opened in a few seconds" * doctest::test_suite("slow") *
          doctest::skip())
{
    const TemporaryFolder folder;
    const auto song = std::make_shared<const Song>(test::largestSong(true));
    RealApp app(folder.path / "private");
    app.keeper->songChanged(song);
    const fs::path file = folder.path / "Large.rib";
    using Seconds = std::chrono::duration<double>;
    const auto start = std::chrono::steady_clock::now();
    CHECK(app.save(file).saved);
    const auto saved = std::chrono::steady_clock::now();
    CHECK(openSongFile(realDisk(), file, synthRules()).ok());
    const auto opened = std::chrono::steady_clock::now();
    MESSAGE("saved ", fs::file_size(file), " bytes in ", Seconds(saved - start).count(), " s and opened them in ",
            Seconds(opened - saved).count(), " s");
}

#ifdef __APPLE__

namespace {

/// What a person sees in Finder.
Names shownIn(const fs::path& folder)
{
    Names names = namesIn(folder);
    std::erase_if(names, [](const std::string& name) { return name.starts_with("."); });
    return names;
}

std::string nameOfSongIn(const fs::path& file)
{
    const auto opened = openSongFile(realDisk(), file, synthRules());
    return opened ? opened.value().song.name : "(no song)";
}

/// A small disk image in place of a USB stick. It does not show in Finder, and can be taken out at any moment.
class StickOfImage {
public:
    StickOfImage(const fs::path& folder, const std::string& format)
        : image(folder / "Stick.dmg"), place(folder / "Stick")
    {
        fs::create_directory(place);
        // Or else a save would go on in the folder below when the stick is out.
        fs::permissions(place, fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                        fs::perm_options::remove);
        REQUIRE(tell("create -size 40m -volname RIBTEST -fs '" + format + "' " + quoted(image)));
    }
    ~StickOfImage()
    {
        takeOut();
        std::error_code error;
        fs::permissions(place, fs::perms::owner_all, error);
    }
    StickOfImage(const StickOfImage&) = delete;
    StickOfImage& operator=(const StickOfImage&) = delete;

    void putIn()
    {
        isIn = tell("attach -nobrowse -noverify -mountpoint " + quoted(place) + " " + quoted(image));
        REQUIRE(isIn);
    }
    void takeOut()
    {
        for (int tries = 1; isIn && tries <= 5; ++tries)
            isIn = !tell("detach -force " + quoted(place));
        CHECK(!isIn);
    }

private:
    static std::string quoted(const fs::path& path) { return "'" + textOf(path) + "'"; }
    static bool tell(const std::string& what)
    {
        return std::system(("/usr/bin/hdiutil " + what + " > /dev/null 2>&1").c_str()) == 0;
    }

    const fs::path image;
    bool isIn = false;

public:
    const fs::path place;
};

/// Saves one song after the other until the stick is out. Returns the last one that was saved.
int saveUntilOut(const fs::path& privateFolder, const fs::path& file, int first)
{
    RealApp app(privateFolder);
    for (int number = first;; ++number) {
        app.keeper->songChanged(songNamed(std::to_string(number)));
        const SaveEnd end = app.save(file, contentNow(realDisk(), file));
        if (!end.saved || !end.finished) {
            CHECK(!end.error.message.empty());
            return end.saved ? number : number - 1;
        }
    }
}

} // namespace

TEST_CASE("real files: a drive that cannot rename safely")
{
    // Give it an empty folder on a small disk image in ExFAT or FAT32 format. See songfile/README.md.
    const std::string where = test::environmentText("ICONSEQUENCE_EXFAT_FOLDER");
    if (where.empty())
        return;
    const TemporaryFolder folder;
    const fs::path drive = pathOf(where);
    REQUIRE(shownIn(drive).empty());
    const fs::path song = drive / "Song.rib";
    const fs::path sound = drive / "Song.wav";
    CHECK(!realDisk().canRenameSafely(drive));
    CHECK(realDisk().canSaveSafely(drive));

    RealApp app(folder.path / "private");
    for (const char* name : {"A", "B", "C"}) {
        app.keeper->songChanged(songNamed(name));
        const SaveEnd end = app.save(song);
        CHECK(end.saved);
        CHECK(end.finished);
        CHECK(nameOfSongIn(song) == name);
        CHECK(shownIn(drive) == Names{"Song.rib"});
    }
    CHECK(app.workUntil([&] { return !app.keeper->hasUnsavedChanges(); }));
    const RenameEnd renamed = app.rename(drive / "Other.rib");
    CHECK(!renamed.renamed);
    CHECK(renamed.trouble == SaveTrouble::driveIsNotSafe);

    FileSaver exports(realDisk(), folder.path / "exports");
    CHECK(!exports.whyNot(sound, 1));
    for (const std::string& contents : {std::string("sound"), std::string("another sound")}) {
        const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(contents))); };
        const MayReplace mayReplace{.agreed = contentNow(realDisk(), sound)};
        CHECK(exports.save({.target = sound, .mayReplace = mayReplace, .write = write}).saved);
        CHECK(textIn(sound) == contents);
    }
    CHECK(shownIn(drive) == Names{"Song.rib", "Song.wav"});
    // The drive lists such a name in one of these two ways, however it was written.
    const fs::path accent = drive / pathOf("Caf\xc3\xa9.wav");
    for (const fs::path& name : {accent, drive / pathOf("Cafe\xcc\x81.wav"), accent}) {
        const std::string contents = textOf(name);
        const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(contents))); };
        const SaveEnd end =
            exports.save({.target = name, .mayReplace = {.agreed = contentNow(realDisk(), name)}, .write = write});
        CHECK(end.saved);
        CHECK(end.finished);
        CHECK(end.leftThere.empty());
        CHECK(textIn(accent) == contents);
        CHECK(shownIn(drive).size() == 3);
    }
    CHECK(realDisk().remove(accent) == DiskResult::done);

    CHECK(realDisk().rename(sound, song) == DiskResult::taken);
    CHECK(realDisk().rename(sound, drive / "song.RIB") == DiskResult::taken);
    CHECK(nameOfSongIn(song) == "C");
    CHECK(realDisk().rename(drive / "None.wav", drive / "New.wav") == DiskResult::missing);
    fs::create_directory(drive / "Drums");
    CHECK(!renameSoundFolder(realDisk(), drive / "Drums", drive / "Beats"));
    CHECK(fs::remove(drive / "Drums"));
    CHECK(realDisk().remove(song) == DiskResult::done);
    CHECK(realDisk().remove(sound) == DiskResult::done);
}

TEST_CASE("real files: a stick is taken out right before a rename of an export, and the app goes on with it when it is "
          "back")
{
    if (test::fromEnvironment("ICONSEQUENCE_STICK_ROUNDS", 0) == 0) // It makes disk images.
        return;
    for (const char* format : {"ExFAT", "MS-DOS FAT32", "APFS"}) {
        const TemporaryFolder folder;
        StickOfImage stick(folder.path, format);
        const fs::path sound = stick.place / "Song.wav";
        const std::string older = "the export from before";
        const std::string contents = "the new export";
        const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(contents))); };
        stick.putIn();
        put(sound, older);
        const int renames = std::string(format) == "APFS" ? 2 : 3;
        for (int last = 1; last <= renames; ++last) {
            CAPTURE(format);
            CAPTURE(last);
            WatchedDisk disk;
            int begun = 0;
            disk.beforeRename = [&] {
                if (++begun == last)
                    stick.takeOut(); // The folder of the image is still there, and empty.
            };
            FileSaver saver(disk, folder.path / "exports");
            const MayReplace mayReplace{.agreed = contentNow(realDisk(), sound)};
            const SaveEnd end = saver.save({.target = sound, .mayReplace = mayReplace, .write = write});
            CHECK(begun == last);
            CHECK(!end.saved);
            CHECK(!end.finished);
            CHECK(end.trouble == SaveTrouble::other);
            CHECK(end.error.message.find("taken out") != std::string::npos);
            CHECK(saver.settle().empty()); // Nothing new, and it goes on trying.
            CHECK(namesIn(stick.place).empty());

            stick.putIn();
            const auto told = saver.settle();
            REQUIRE(told.size() == 1);
            CHECK(told.front().finished);
            CHECK(textIn(sound) == older);
            CHECK(shownIn(stick.place) == Names{"Song.wav"});
        }
    }
}

TEST_CASE("real files: a stick is taken out in the middle of a save, and the next start finds a whole song on it")
{
    // How often, for each of the two formats. It makes disk images and takes a few seconds each time.
    const int rounds = static_cast<int>(test::fromEnvironment("ICONSEQUENCE_STICK_ROUNDS", 0));
    std::mt19937 random(std::random_device{}());
    for (const char* format : {"ExFAT", "MS-DOS FAT32"}) {
        if (rounds == 0)
            return;
        const TemporaryFolder folder;
        StickOfImage stick(folder.path, format);
        const fs::path song = stick.place / "Song.rib";
        stick.putIn();
        int newest = 1;
        {
            RealApp app(folder.path / "private");
            app.keeper->songChanged(songNamed("1"));
            REQUIRE(app.save(song).finished);
        }
        int withoutName = 0;
        int withRest = 0;
        for (int round = 1; round <= rounds; ++round) {
            CAPTURE(format);
            CAPTURE(round);
            const fs::path privateFolder = folder.path / ("private-" + std::to_string(round));
            const milliseconds untilOut(100 + static_cast<int>(random() % 900));
            const auto hand = std::async(std::launch::async, [&] {
                std::this_thread::sleep_for(untilOut);
                stick.takeOut();
            });
            newest = saveUntilOut(privateFolder, song, newest + 1);
            hand.wait();
            CHECK(namesIn(stick.place).empty());

            stick.putIn();
            const Names before = shownIn(stick.place);
            withoutName += std::ranges::find(before, "Song.rib") == before.end();
            withRest += before.size() > 1;
            for (const std::string& name : before)
                CHECK((!name.ends_with(".rib") || nameOfSongIn(stick.place / pathOf(name)) != "(no song)"));

            RealApp next(privateFolder);
            std::vector<fs::path> told;
            next.keeper->onTrouble = [&](const KeeperTrouble& trouble) {
                told.insert(told.end(), trouble.save.leftThere.begin(), trouble.save.leftThere.end());
            };
            static_cast<void>(next.leftCopies());
            next.work();
            REQUIRE(fs::exists(song));
            const int there = std::atoi(nameOfSongIn(song).c_str());
            CHECK((there == newest || there == newest + 1));
            newest = there;
            for (const std::string& name : shownIn(stick.place)) {
                const fs::path file = stick.place / pathOf(name);
                if (file == song)
                    continue;
                CHECK(name.ends_with(".saving")); // Half of a song, which nobody opens by mistake.
                CHECK(std::ranges::find(told, file) != told.end());
                fs::remove(file);
            }
        }
        MESSAGE(format, ": ", rounds, " times, ", withoutName, " without a file of that name before the next start, ",
                withRest, " with something beside it, and ", newest, " saves");
    }
}

#endif

namespace {

/// Starts the app and saves this often to Songs/Song.rib. Its fast clock also makes a recovery copy all the time.
void saveOften(const fs::path& folder, int times)
{
    RealApp app(folder / "private", 1'000);
    for (int number = 1; number <= times; ++number) {
        app.keeper->songChanged(songNamed(std::to_string(number)));
        app.work();
        app.save(folder / "Songs" / "Song.rib");
    }
}

std::chrono::microseconds timeToSave(int times)
{
    const TemporaryFolder folder;
    fs::create_directories(folder.path / "Songs");
    const auto start = std::chrono::steady_clock::now();
    saveOften(folder.path, times);
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
}

/// ICONSEQUENCE_CRASH_SPEED=1 takes the real 11 seconds.
int crashSpeed()
{
    return static_cast<int>(test::fromEnvironment("ICONSEQUENCE_CRASH_SPEED", 5));
}

} // namespace

TEST_CASE("to be killed: a change that is not saved" * doctest::skip())
{
    if (!test::willBeKilled())
        return;
    RealApp app(fs::current_path() / "private", crashSpeed());
    app.keeper->songChanged(songNamed("Changed"));
    test::timeStartsNow();
    app.workUntil([] { return false; });
}

TEST_CASE("to be killed: many saves" * doctest::skip())
{
    if (!test::willBeKilled())
        return;
    test::timeStartsNow();
    saveOften(fs::current_path(), 1'000);
}

TEST_CASE("crash: a real process is killed after 11 seconds, and the next start offers its change" * doctest::skip())
{
    const TemporaryFolder folder;
    test::killTestCase("to be killed: a change that is not saved", folder.path, milliseconds(11'000 / crashSpeed()));
    RealApp next(folder.path / "private");
    const auto copies = next.leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "Changed");
    CHECK(openSongFile(realDisk(), copies[0].copy, synthRules()).value().song.name == "Changed");
}

TEST_CASE("crash: a real process is killed at random moments of its saves" * doctest::skip())
{
    std::mt19937 random(std::random_device{}());
    const int wanted = static_cast<int>(test::fromEnvironment("ICONSEQUENCE_CRASH_RUNS", 0));
    const auto start = std::chrono::steady_clock::now();
    // A slow computer does fewer of them, unless somebody asks for a number.
    const auto isEnough = [&](int done) {
        return wanted > 0 ? done >= wanted
                          : done >= 40 || std::chrono::steady_clock::now() - start > std::chrono::seconds(12);
    };
    const auto longest = timeToSave(4);
    int runs = 0;
    int withoutOwnFile = 0;
    int unfinished = 0;
    for (; !isEnough(runs); ++runs) {
        const TemporaryFolder folder;
        const fs::path songs = folder.path / "Songs";
        fs::create_directories(songs);
        const fs::path file = songs / "Song.rib";
        put(songs / "Letter.txt", "theirs");
        const int part = static_cast<int>(random() % 1'000);
        test::killTestCase("to be killed: many saves", folder.path, longest * part / 1'000);
        const Names left = namesIn(songs);
        unfinished += std::ranges::any_of(left, [](const std::string& name) { return name.ends_with(".saving"); });

        RealApp next(folder.path / "private");
        std::vector<KeeperTrouble> troubles;
        next.keeper->onTrouble = [&](const KeeperTrouble& trouble) { troubles.push_back(trouble); };
        const auto copies = next.leftCopies();
        next.work();
        CHECK(copies.size() <= 1);
        CHECK(textIn(songs / "Letter.txt") == "theirs");
        if (fs::exists(file))
            CHECK(openSongFile(realDisk(), file, synthRules()));
        else
            ++withoutOwnFile;
        for (const std::string& name : namesIn(songs)) {
            if (name == "Letter.txt" || name == "Song.rib")
                continue;
            CHECK(name.ends_with(".saving"));
            REQUIRE(troubles.size() == 1);
            CHECK(troubles[0].save.leftThere == std::vector{songs / pathOf(name)});
        }
    }
    MESSAGE(runs, " runs within ", longest.count() / 1'000, " ms, ", withoutOwnFile,
            " killed before the first save was done, ", unfinished, " with an unfinished file");
}

namespace {

/// The home folders of an older and a newer copy of the app, and a private folder for both.
struct TwoHomes {
    explicit TwoHomes(const fs::path& folder)
        : older{folder / "Older"}, newer{folder / "Newer"},
          app(disk, newer, {folder, folder / "Documents", folder / "private"})
    {
        fs::create_directories(newer.folder);
    }

    void put(const std::string& name, const std::string& text) const
    {
        fs::create_directories(older.at(name).parent_path());
        ::put(older.at(name), text);
    }

    WatchedDisk disk;
    const HomeOfSongs older;
    const HomeOfSongs newer;
    BringOver app;
};

/// A folder on a drive that is out.
fs::path awayOnDrive()
{
#ifdef _WIN32
    std::error_code error;
    fs::path drive = "Z:\\";
    for (char letter = 'Z'; letter > 'C' && fs::exists(drive, error); --letter)
        drive = std::string(1, letter) + ":\\";
#else
    const fs::path drive = "/Volumes/" + randomLetters();
#endif
    return drive / "Away";
}

constexpr int songsToBring = 12;

std::string songToBring(int number)
{
    return std::string(static_cast<std::size_t>(number) * 3'000, static_cast<char>('a' + number));
}

} // namespace

TEST_CASE("real files: songs and sounds are brought over with their dates")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    homes.put("Songs/Bänd/2024/Tour ♫.rib", "tour");
    homes.put("Songs/Car.rib", "old car");
    homes.put("Sounds/Horn.bit", "horn");
    fs::create_directories(homes.newer.at("Songs"));
    put(homes.newer.at("Songs/CAR.rib"), "new car");
    const auto date = fs::last_write_time(homes.older.at("Songs/Bus.rib")) - std::chrono::hours(1'000);
    fs::last_write_time(homes.older.at("Songs/Bus.rib"), date);

    CHECK(homes.app.lookAt(homes.older, false).next == SongsElsewhere::Next::ask);
    {
        std::unique_ptr<FolderLock> lock;
        fs::create_directories(folder.path / "private");
        REQUIRE(realDisk().lock(folder.path / "private" / "bringing", lock) == DiskResult::done);
        CHECK(homes.app.bringAll(homes.older).anotherIsAtIt);
    }
    const BroughtOver end = homes.app.bringAll(homes.older);
    CHECK(end.isComplete);
    CHECK(end.files == 4);
    CHECK(textIn(homes.newer.at("Songs/Bus.rib")) == "bus");
    CHECK(textIn(homes.newer.at("Songs/Bänd/2024/Tour ♫.rib")) == "tour");
    CHECK(textIn(homes.newer.at("Sounds/Horn.bit")) == "horn");
    CHECK(textIn(homes.newer.at("Songs/CAR.rib")) == "new car");
    if (fs::exists(homes.older.at("Songs/CAR.rib"))) { // On a drive where both names are the same.
        CHECK(end.newNames == std::vector<NewName>{{"Songs/Car.rib", "Songs/Car 2.rib"}});
        CHECK(textIn(homes.newer.at("Songs/Car 2.rib")) == "old car");
    }
    const auto difference = fs::last_write_time(homes.newer.at("Songs/Bus.rib")) - date;
    CHECK((std::chrono::abs(difference) < std::chrono::seconds(3))); // The test library cannot print these.
    CHECK(textIn(homes.older.at("Songs/Bus.rib")) == "bus");
    CHECK((fs::last_write_time(homes.older.at("Songs/Bus.rib")) == date));
    CHECK(homes.app.lookAt(homes.older, false).next == SongsElsewhere::Next::nothing);
}

TEST_CASE("real files: a file has the name of the folder for lost songs, and the app does not try forever")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    const fs::path spare = folder.path / "private" / "Spare";
    const auto appIn = [&](const HomeOfSongs& home) {
        return SpareCopies(homes.disk, spare, home, {folder.path, folder.path / "Documents", folder.path / "private"});
    };
    REQUIRE(appIn(homes.older).keep(homes.older.at("Songs/Bus.rib"), {}));
    fs::remove_all(homes.older.folder);
    put(spare / "lost", "a file");
    CHECK(!appIn(homes.newer).nextToBringBack());
    appIn(homes.newer).tidy();
    fs::remove(spare / "lost");
    CHECK(appIn(homes.newer).nextToBringBack()); // The copy is still there.
}

TEST_CASE("real files: songs are brought over from folders with links that lead out of them and back into them")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    homes.put("Songs/Band/Tour.rib", "tour");
    homes.put("Somebody's film.rib", "not a song");
    fs::create_directories(folder.path / "Shared" / "Choir");
    put(folder.path / "Shared" / "Choir" / "Mass.rib", "mass");
    REQUIRE(linkFolder(folder.path / "Shared", homes.older.at("Songs/Shared")));
    REQUIRE(linkFolder(homes.older.folder, homes.older.at("Songs/Home")));
    REQUIRE(linkFolder(homes.older.at("Songs"), homes.older.at("Songs/Band/Around")));
    REQUIRE(linkFolder(homes.older.at("Songs/Band"), homes.older.at("Songs/Tours")));
    REQUIRE(linkFolder(homes.newer.folder, homes.older.at("Songs/Newer")));
    REQUIRE(linkFolder(folder.path / "Shared", folder.path / "Shared" / "Choir" / "Around"));
    REQUIRE(realDisk().isLink(homes.older.at("Songs/Shared")));

    const SongsElsewhere found = homes.app.lookAt(homes.older, false);
    CHECK(found.notReadable.empty());
    const auto has = [&](const std::string& name) { return std::ranges::count(found.files, name) == 1; };
    CHECK(found.files.size() == 3);
    CHECK(has("Songs/Bus.rib"));
    CHECK(has("Songs/Shared/Choir/Mass.rib"));
    CHECK((has("Songs/Band/Tour.rib") || has("Songs/Tours/Tour.rib"))); // The system says which one it lists first.
    CHECK(homes.app.bringAll(homes.older).isComplete);
    CHECK(textIn(homes.newer.at("Songs/Shared/Choir/Mass.rib")) == "mass");
    CHECK(!realDisk().isLink(homes.newer.at("Songs/Shared")));
    CHECK(homes.app.lookAt(homes.older, false).next == SongsElsewhere::Next::nothing);
}

TEST_CASE("real files: songs may be behind a link to a drive that is out, but not behind one to something deleted")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    fs::create_directories(homes.newer.at("Songs"));
    for (const HomeOfSongs& home : {homes.older, homes.newer})
        if (!linkFolder(folder.path / "Deleted", home.at("Songs/Nothing")) ||
            !linkFolder(folder.path / "Deleted" / "Band", home.at("Songs/Nothing in there")))
            return; // Windows allows that only to some people.
    SongsElsewhere found = homes.app.lookAt(homes.older, false);
    CHECK(found.files == Names{"Songs/Bus.rib"});
    CHECK(found.notReadable.empty());

    SUBCASE("in the old folder")
    {
        if (!linkFolder(awayOnDrive(), homes.older.at("Songs/Away")))
            return;
        found = homes.app.lookAt(homes.older, false);
        CHECK(found.files == Names{"Songs/Bus.rib"});
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == homes.older.at("Songs/Away"));
    }
    SUBCASE("in the new one, so that the song can be there already")
    {
        if (!linkFolder(awayOnDrive(), homes.newer.at("Songs/Away")))
            return;
        found = homes.app.lookAt(homes.older, false);
        CHECK(found.files.empty());
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == homes.older.at("Songs/Bus.rib"));
        CHECK(found.notReadable[0].because == homes.newer.at("Songs/Away"));
    }
    SUBCASE("through another link")
    {
        if (!linkFolder(awayOnDrive(), folder.path / "Near") ||
            !linkFolder(folder.path / "Near" / "Songs", homes.older.at("Songs/Away")))
            return;
        CHECK(homes.app.lookAt(homes.older, false).notReadable.size() == 1);
    }
}

TEST_CASE("real files: a drive is out, but the system gives up before it gets there")
{
    const TemporaryFolder folder;
    fs::create_directories(folder.path / "Listed");
    fs::path target = awayOnDrive();
    for (int number = 0; number < 36; ++number) { // A Mac follows 32, and the app a few more.
        const fs::path link = folder.path / ("Link " + std::to_string(number));
        if (!linkFolder(target, link))
            return;
        target = link;
    }
    if (!linkFolder(target, folder.path / "Listed" / "Away"))
        return;
    std::vector<FileInFolder> files;
    std::vector<std::string> names;
    CHECK(realDisk().list(folder.path / "Listed", files) == DiskResult::done);
    CHECK(files.empty());
    CHECK(realDisk().listFolders(folder.path / "Listed", names) == DiskResult::done);
    CHECK(names.empty());
    CHECK(realDisk().listLinksToMissingDrives(folder.path / "Listed", names) == DiskResult::done);
    CHECK(names == Names{"Away"});
}

TEST_CASE("real files: Songs or a folder with songs is itself a link to nothing")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    REQUIRE(noteSavedIn(homes.disk, homes.newer.folder, "Band"));
    fs::path target = folder.path / "Deleted" / "Songs";
    bool isAway = false;
    SUBCASE("that somebody has deleted")
    {
    }
    SUBCASE("on a drive that is out")
    {
        target = awayOnDrive();
        isAway = true;
    }
    for (const char* name : {"Songs", "Band"}) {
        CAPTURE(name);
        const fs::path link = homes.newer.at(name);
        if (!linkFolder(target, link))
            return; // Windows allows that only to some people.
        const SongsElsewhere found = homes.app.lookAt(homes.older, false);
        CHECK(found.files.empty() == isAway);
        REQUIRE(found.notReadable.size() == (isAway ? 1U : 0U));
        if (isAway) {
            CHECK(found.notReadable[0].because == link);
            CHECK(found.notReadable[0].why == DiskResult::unreachable);
        }
        fs::remove(link);
    }
}

TEST_CASE("real files: a link to nothing is no file and no folder, whatever error the system has for it")
{
    const TemporaryFolder folder;
    const fs::path listed = folder.path / "Listed";
    const fs::path deleted = folder.path / "Deleted";
    fs::create_directories(listed / "Band");
    put(listed / "Bus.rib", "bus");
    std::error_code error;
    fs::create_symlink(deleted / "Tram.rib", listed / "Tram.rib", error);
    if (error)
        MESSAGE("Left out, because this person may not make links to files here: ", error.message());
    if (error || !linkFolder(deleted, listed / "Gone") || !linkFolder(deleted / "Tour", listed / "Gone, and more") ||
        !linkFolder(awayOnDrive(), listed / "Away"))
        return; // Windows allows that only to some people.
    // Windows has the same one for a drive that is out and for something in a folder that somebody has deleted.
    const auto likeWindows = [](int) { return DiskResult::unreachable; };
    std::vector<FileInFolder> files;
    std::vector<std::string> names;
    CHECK(listFiles(listed, files, likeWindows) == DiskResult::done);
    REQUIRE(files.size() == 1);
    CHECK(files[0].name == "Bus.rib");
    CHECK(listFolderNames(listed, names, likeWindows) == DiskResult::done);
    CHECK(names == Names{"Band"});
    CHECK(namesOfLinksToMissingDrives(listed, names, likeWindows) == DiskResult::done);
    CHECK(names == Names{"Away"});
}

#ifdef _WIN32
TEST_CASE("real files: in a network folder, a link to something deleted is not one to a drive that is out")
{
    const TemporaryFolder folder;
    // This computer can open its own drives as network folders, if the user may do that.
    const std::string drive = textOf(folder.path).substr(0, 1);
    const fs::path shared = fs::path("\\\\localhost\\" + drive + "$\\") / folder.path.relative_path();
    std::error_code error;
    const bool isOpen = fs::exists(shared, error);
    std::cout << "Found out: this computer can " << (isOpen ? "" : "not ")
              << "open its own drive as a network folder" << std::endl;
    if (!isOpen)
        return;
    fs::create_directories(folder.path / "Songs");
    REQUIRE(linkFolder(folder.path / "Deleted", folder.path / "Songs" / "Nothing"));
    REQUIRE(linkFolder(awayOnDrive(), folder.path / "Songs" / "Away"));
    std::vector<std::string> names;
    CHECK(realDisk().listLinksToMissingDrives(shared / "Songs", names) == DiskResult::done);
    CHECK(names == Names{"Away"});
    CHECK(realDisk().look(shared / "Songs" / "Nothing") == Found::folder); // The link itself.
}
#endif

TEST_CASE("real files: a note does not say what the user is called, whatever path leads to the folder")
{
    const TemporaryFolder folder;
    const fs::path user = fs::canonical(folder.path) / "Somebody";
    fs::create_directories(user / "Papers");
    REQUIRE(linkFolder(user, folder.path / "Somebody's folder"));
    REQUIRE(linkFolder(user / "Papers", folder.path / "Somebody's papers"));
    fs::create_directories(folder.path / "Other" / "App");
    REQUIRE(linkFolder(folder.path / "Other", user / "Out"));
    FolderNames names(realDisk(), {user, {}, folder.path / "Places"});
    REQUIRE(names.makeMark() == DiskResult::done);
    CHECK(names.nameOf(folder.path / "Somebody's folder" / "Gone" / "App").name == "{User}/Gone/App");
    CHECK(names.nameOf(folder.path / "Somebody's papers" / "Gone" / "App").name == "{User}/Papers/Gone/App");
    CHECK(names.nameOf(folder.path / "Somebody's folder" / "Out" / "App").name == "{User}/Out/App");
    CHECK(names.nameOf(folder.path / "Somebody's folder" / "Out" / "Gone").name == "{User}/Out/Gone");
#ifdef __APPLE__
    const fs::path same = "/System/Volumes/Data" / user.relative_path();
    if (!fs::exists(same)) // Not before macOS 10.15.
        return;
    CHECK(names.nameOf(same).name == "{User}");
    CHECK(names.nameOf(same / "Gone" / "App").name == "{User}/Gone/App");
    CHECK(names.nameOf(same / "Out" / "App").name == "{User}/Out/App");
    CHECK(names.nameOf(same / "Out" / "Gone").name == "{User}/Out/Gone");
#endif
}

TEST_CASE("real files: an ordinary file is not only in the cloud")
{
    const TemporaryFolder folder;
    const fs::path song = folder.path / pathOf("Bus.rib");
    CHECK(!realDisk().isOnlyInCloud(song));
    put(song, "bus");
    CHECK(!realDisk().isOnlyInCloud(song));
    CHECK(!realDisk().isOnlyInCloud(folder.path));
#ifdef _WIN32
    REQUIRE(::_wsystem((L"attrib +o \"" + song.wstring() + L"\"").c_str()) == 0);
    CHECK(realDisk().isOnlyInCloud(song)); // Some programs that keep files elsewhere mark them like this.
#endif
}

TEST_CASE("real files: every folder on a drive has the number of that drive")
{
    const TemporaryFolder folder;
    fs::create_directories(folder.path / "Songs" / "Band");
    const std::string number = realDisk().numberOfDrive(folder.path);
    CHECK(!number.empty());
    CHECK(realDisk().numberOfDrive(folder.path / "Songs" / "Band") == number);
    CHECK(realDisk().numberOfDrive(folder.path / "Gone").empty());
}

TEST_CASE("real files: a drive that is out is not taken for a folder that somebody has deleted")
{
    const TemporaryFolder folder;
    const TwoHomes homes(folder.path);
    Disk& disk = realDisk();
    BringOver app(disk, homes.newer, {folder.path, {}, folder.path / "private"});
    const fs::path away = awayOnDrive();
    CHECK(disk.look(folder.path / "Nothing") == Found::nothing);
    for (const fs::path& home : {away, away.parent_path()}) {
        CAPTURE(home);
        CHECK(disk.look(home) == Found::unreachable);
        const SongsElsewhere found = app.lookAt({home}, false);
        REQUIRE(found.notReadable.size() == 1);
        CHECK(found.notReadable[0].file == home);
    }
    CHECK(app.lookAt(homes.older, false).notReadable.empty());
}

/// The systems have different answers for the list. Only a look at the folder itself is certain.
TEST_CASE("real files: a folder that is not there cannot be listed, and the app knows that nothing is there")
{
    const TemporaryFolder folder;
    Disk& disk = realDisk();
    const auto isListed = [&](const fs::path& place) {
        std::vector<FileInFolder> files;
        std::vector<std::string> names;
        return disk.list(place, files) == DiskResult::done || disk.listFolders(place, names) == DiskResult::done ||
               disk.listLinksToMissingDrives(place, names) == DiskResult::done;
    };
    for (const fs::path& place : {folder.path / "Nothing", folder.path / "Nothing" / "Inside"}) {
        CAPTURE(place);
        CHECK_FALSE(isListed(place));
        CHECK(isDeleted(disk, place));
    }
    CHECK_FALSE(isListed(awayOnDrive()));
    CHECK_FALSE(isDeleted(disk, awayOnDrive()));
}

TEST_CASE("real files: a link to nothing in the app's private folder is no folder of another copy of the app")
{
    const TemporaryFolder folder;
    const auto mine = RunFolder::make(realDisk(), folder.path);
    REQUIRE(mine);
    if (!linkFolder(folder.path / "Deleted", folder.path / "Nothing"))
        return; // Windows allows that only to some people.
    static_cast<void>(linkFolder(awayOnDrive(), folder.path / "Away"));
    const auto others = mine->notesOfOthers();
    REQUIRE(others);
    CHECK(others->empty());
    std::vector<fs::path> notReadable;
    CHECK(RunFolder::leftBehind(realDisk(), folder.path, &notReadable));
    CHECK(notReadable.empty());
}

TEST_CASE("real files: closed folders and songs are told when songs are brought over, and come later")
{
    const TemporaryFolder folder;
    TwoHomes homes(folder.path);
    homes.put("Songs/Bus.rib", "bus");
    homes.put("Songs/Tram.rib", "a long tram");
    homes.put("Band/2024/Tour.rib", "tour");
    REQUIRE(noteSavedIn(homes.disk, homes.older.folder, "Band/2024"));
    const fs::path band = homes.older.at("Band");
    const fs::path here = homes.newer.at("Songs/My bus.rib");
    fs::create_directories(here.parent_path());
    put(here, "bus");
    fs::permissions(band, fs::perms::none);
    fs::permissions(here, fs::perms::none);
    std::string text;
    const bool areClosed = realDisk().look(band / "2024") == Found::unreachable &&
                           realDisk().read(here, 100, text) == DiskResult::notAllowed;
    const BroughtOver first = homes.app.bringAll(homes.older);
    fs::permissions(band, fs::perms::owner_all);
    fs::permissions(here, fs::perms::owner_all);
    if (areClosed) { // Not on Windows, where these only keep somebody from writing.
        CHECK(!first.isComplete);
        CHECK(first.files == 1);
        REQUIRE(first.missing.size() == 2);
        CHECK(first.missing[0].file == homes.older.at("Band/2024"));
        CHECK(first.missing[1].file == homes.older.at("Songs/Bus.rib"));
        CHECK(first.missing[1].because == here);
    }
    CHECK(homes.app.bringAll(homes.older).isComplete);
    CHECK(textIn(homes.newer.at("Band/2024/Tour.rib")) == "tour");
    CHECK(namesIn(homes.newer.at("Songs")) == Names{"My bus.rib", "Tram.rib"});
}

namespace {

struct NamesHere {
    Names folders;
    Names songs;

    bool operator==(const NamesHere&) const = default;
};

NamesHere namesFor(const FolderContents& contents)
{
    NamesHere names;
    for (const fs::path& folder : contents.folders)
        names.folders.push_back(textOf(folder.filename()));
    for (const auto& song : contents.songs)
        names.songs.push_back(textOf(song.file.filename()));
    return names;
}

#ifdef _WIN32
void runQuietly(const std::wstring& command)
{
    static_cast<void>(::_wsystem((command + L" > NUL").c_str()));
}
#endif

void hide(const fs::path& folder)
{
#ifdef _WIN32
    runQuietly(L"attrib +h \"" + folder.wstring() + L"\"");
#elif defined(__APPLE__)
    REQUIRE(::chflags(folder.c_str(), UF_HIDDEN) == 0);
#else
    static_cast<void>(folder);
#endif
}

/// Whether anybody may look into the folder.
void setOpen(const fs::path& folder, bool isOpen)
{
#ifdef _WIN32 // *S-1-1-0 is everyone, in every language.
    const std::wstring change = isOpen ? L" /remove:d *S-1-1-0" : L" /deny *S-1-1-0:(RD)";
    runQuietly(L"icacls \"" + folder.wstring() + L"\"" + change);
#else
    fs::permissions(folder, isOpen ? fs::perms::owner_all : fs::perms::none);
#endif
}

/// The form in which every call of Windows takes a path of more than 259 letters.
fs::path inLongForm(const fs::path& path)
{
#ifdef _WIN32
    return LR"(\\?\)" + path.wstring();
#else
    return path;
#endif
}

} // namespace

TEST_CASE("real files: a person looks into a folder")
{
    const TemporaryFolder folder;
    const fs::path music = folder.path / "Music";
    for (const char* name : {"Set 10", "band", "Set 2", "Kept back"})
        fs::create_directories(music / name);
    for (const char* name : {"Bus.rib", "Tram.RIB", "Notes.txt", "Bass.bit"})
        put(music / name, name);
    fs::last_write_time(music / "Bus.rib", fs::last_write_time(music / "Tram.RIB") + std::chrono::seconds(5));
    hide(music / "Kept back");
    if constexpr (fs::path::preferred_separator == '/')
        fs::create_directories(music / ".git");
    const NamesHere plain{{"band", "Set 2", "Set 10"}, {"Bus.rib", "Tram.RIB"}};
    FolderContents found = readFolder(realDisk(), music);
    CHECK(found.state == FolderContents::State::read);
#if defined(_WIN32) || defined(__APPLE__)
    CHECK(namesFor(found) == plain);
#endif
    REQUIRE(found.songs.size() == 2);
    CHECK(found.songs[0].file == music / "Bus.rib");
    CHECK((found.songs[0].changed == fs::last_write_time(music / "Bus.rib")));
    CHECK(found.songs[0].leadsTo.empty());

    CHECK(namesFor(readFolder(realDisk(), music / "band")) == NamesHere{});
    CHECK(readFolder(realDisk(), music / "band").state == FolderContents::State::read);
    CHECK(readFolder(realDisk(), music / "Bus.rib").state == FolderContents::State::isFile);
    CHECK(readFolder(realDisk(), music / "Gone").state == FolderContents::State::notThere);
    CHECK(readFolder(realDisk(), awayOnDrive()).state == FolderContents::State::outOfReach);

    int names = 0;
    found = readFolder(realDisk(), music, [&] { return ++names < 3; });
    CHECK(found.state == FolderContents::State::stopped);
    CHECK(names <= 5); // It did not go through all of them first.
}

#ifdef _WIN32
TEST_CASE("real files: a name that is no text is left out, and the rest of the folder shows")
{
    const TemporaryFolder folder;
    const fs::path halfSong = folder.path / fs::path(L"Half \xd800.rib");
    const fs::path halfFolder = folder.path / fs::path(L"Half \xd800");
    std::ofstream(halfSong).put('\n');
    fs::create_directory(halfFolder);
    REQUIRE(fs::exists(halfSong));
    REQUIRE(fs::exists(halfFolder));
    put(folder.path / "Bus.rib", "bus");
    fs::create_directory(folder.path / "Band");
    const FolderContents found = readFolder(realDisk(), folder.path);
    CHECK(found.state == FolderContents::State::read);
    CHECK(namesFor(found) == NamesHere{{"Band"}, {"Bus.rib"}});
}
#endif

TEST_CASE("real files: a person looks into a folder with links")
{
    const TemporaryFolder folder;
    const fs::path music = folder.path / "Music";
    fs::create_directories(music);
    fs::create_directories(folder.path / "Elsewhere");
    put(folder.path / "Elsewhere" / "Tram.rib", "tram");
    if (!linkFolder(folder.path / "Elsewhere", music / "Band") ||
        !linkFolder(folder.path / "Deleted", music / "Nothing") || !linkFolder(awayOnDrive(), music / "Away"))
        return; // Windows allows that only to some people.
    FolderContents found = readFolder(realDisk(), music);
    CHECK(namesFor(found) == NamesHere{{"Band"}, {}});
    found = readFolder(realDisk(), found.folders.at(0));
    CHECK(namesFor(found) == NamesHere{{}, {"Tram.rib"}});
    CHECK(folderAbove(music / "Band") == music); // Back to where the person came from.

    std::error_code error;
    fs::create_symlink(folder.path / "Elsewhere" / "Tram.rib", music / "Link.rib", error);
    if (error)
        return;
    fs::create_symlink(folder.path / "Deleted.rib", music / "Nothing.rib", error);
    fs::create_symlink(music / "Itself.rib", music / "Itself.rib", error);
    found = readFolder(realDisk(), music);
    CHECK(namesFor(found) == NamesHere{{"Band"}, {"Link.rib", "Itself.rib"}});
    CHECK(found.songs.at(0).leadsTo == folder.path / "Elsewhere" / "Tram.rib");
    CHECK(!found.songs.at(1).changed);
}

namespace {

/// The real disk, which gives a folder another name as soon as its names have been read.
class RenamedAfterBrowse final : public Disk {
public:
    RenamedAfterBrowse(const std::filesystem::path& to) : movedTo(to) {}
    DiskResult browse(const std::filesystem::path& folder, const std::function<bool(std::string_view)>& isWanted,
                      const GoOn& goOn, std::vector<NameToShow>& found) override
    {
        const DiskResult result = realDisk().browse(folder, isWanted, goOn, found);
        if (result == DiskResult::done) {
            std::error_code error;
            fs::rename(folder, movedTo, error);
        }
        return result;
    }
    fs::path resolved(const fs::path& path) override { return realDisk().resolved(path); }
    Found look(const fs::path& path) override { return realDisk().look(path); }
    bool canChange(const fs::path& path) override { return realDisk().canChange(path); }
    DiskResult read(const fs::path& path, std::size_t mostBytes, std::string& contents) override
    {
        return realDisk().read(path, mostBytes, contents);
    }
    DiskResult checksum(const fs::path& path, Checksum& result) override { return realDisk().checksum(path, result); }
    std::optional<std::uint64_t> sizeOf(const fs::path& file) override { return realDisk().sizeOf(file); }
    DiskResult list(const fs::path& folder, std::vector<FileInFolder>& files) override
    {
        return realDisk().list(folder, files);
    }
    DiskResult listFolders(const fs::path& folder, std::vector<std::string>& names) override
    {
        return realDisk().listFolders(folder, names);
    }
    DiskResult listLinksToMissingDrives(const fs::path& folder, std::vector<std::string>& names) override
    {
        return realDisk().listLinksToMissingDrives(folder, names);
    }
    bool canRenameSafely(const fs::path& folder) override { return realDisk().canRenameSafely(folder); }
    bool canSaveSafely(const fs::path& folder) override { return realDisk().canSaveSafely(folder); }
    std::optional<std::uint64_t> freeSpace(const fs::path& folder) override { return realDisk().freeSpace(folder); }
    std::optional<bool> isSameFile(const fs::path& one, const fs::path& other) override
    {
        return realDisk().isSameFile(one, other);
    }
    bool isLink(const fs::path& path) override { return realDisk().isLink(path); }
    DiskResult makeFile(const fs::path& path, std::unique_ptr<NewFile>& file) override
    {
        return realDisk().makeFile(path, file);
    }
    DiskResult append(const fs::path& path, std::string_view contents) override
    {
        return realDisk().append(path, contents);
    }
    DiskResult flush(const fs::path& path) override { return realDisk().flush(path); }
    DiskResult setChanged(const fs::path& path, fs::file_time_type time) override
    {
        return realDisk().setChanged(path, time);
    }
    DiskResult rename(const fs::path& from, const fs::path& to) override { return realDisk().rename(from, to); }
    DiskResult remove(const fs::path& path) override { return realDisk().remove(path); }
    DiskResult removeOurs(const fs::path& path, const Checksum& content) override
    {
        return realDisk().removeOurs(path, content);
    }
    DiskResult makeFolder(const fs::path& folder) override { return realDisk().makeFolder(folder); }
    DiskResult removeEmptyFolder(const fs::path& folder) override { return realDisk().removeEmptyFolder(folder); }
    DiskResult lock(const fs::path& file, std::unique_ptr<FolderLock>& lock) override
    {
        return realDisk().lock(file, lock);
    }

private:
    const fs::path movedTo;
};

} // namespace

TEST_CASE("real files: a folder behind a link to a link reads, and an ordinary folder is there")
{
    const TemporaryFolder folder;
    const fs::path target = folder.path / "Music";
    const fs::path first = folder.path / "First";
    const fs::path second = folder.path / "Second";
    fs::create_directories(target);
    put(target / "Bus.rib", "bus");
    if (!linkFolder(target, first) || !linkFolder(first, second))
        return;
    const FolderContents throughLink = readFolder(realDisk(), second);
    CHECK(throughLink.state == FolderContents::State::read);
    CHECK(namesFor(throughLink) == NamesHere{{}, {"Bus.rib"}});
    const FolderContents here = readFolder(realDisk(), target);
    CHECK(here.state == FolderContents::State::read);
    CHECK(namesFor(here) == NamesHere{{}, {"Bus.rib"}});
}

TEST_CASE("real files: a folder renamed after its names are read shows nothing and says it is gone")
{
    const TemporaryFolder folder;
    const fs::path music = folder.path / "Music";
    const fs::path moved = folder.path / "Moved";
    fs::create_directories(music);
    put(music / "Bus.rib", "bus");
    RenamedAfterBrowse disk(moved);
    const FolderContents found = readFolder(disk, music);
    CHECK(found.state == FolderContents::State::notThere);
    CHECK(found.folders.empty());
    CHECK(found.songs.empty());
    CHECK(fs::exists(moved / "Bus.rib"));
}

TEST_CASE("real files: a folder that is a link says whether its target was deleted or its drive is out")
{
    const TemporaryFolder folder;
    const fs::path music = folder.path / "Music";
    const fs::path target = folder.path / "Elsewhere";
    fs::create_directories(music);
    fs::create_directories(target / "Band");
    const fs::path linked = music / "Linked";
    if (!linkFolder(target, linked))
        return;
    FolderContents found = readFolder(realDisk(), linked);
    CHECK(found.state == FolderContents::State::read);
    CHECK(namesFor(found) == NamesHere{{"Band"}, {}});

    fs::remove_all(target);
    found = readFolder(realDisk(), linked);
    CHECK(found.state == FolderContents::State::notThere);

    const fs::path away = music / "Away";
    if (!linkFolder(awayOnDrive(), away))
        return;
    CHECK(readFolder(realDisk(), away).state == FolderContents::State::outOfReach);
}

TEST_CASE("real files: a person looks into a folder that is closed, or that has songs which are")
{
    const TemporaryFolder folder;
    const fs::path closed = folder.path / "Closed";
    fs::create_directories(closed);
    put(closed / "Bus.rib", "bus");
    setOpen(closed, false);
    std::error_code error;
    const bool isClosed = fs::directory_iterator(closed, error) == fs::directory_iterator() && error;
    const FolderContents found = readFolder(realDisk(), closed);
    setOpen(closed, true);
    if (isClosed) // Whoever may do everything on this computer can look into it.
        CHECK(found.state == FolderContents::State::notAllowed);
    CHECK(namesFor(readFolder(realDisk(), folder.path)) == NamesHere{{"Closed"}, {}});
    CHECK(namesFor(readFolder(realDisk(), closed)) == NamesHere{{}, {"Bus.rib"}});

    if constexpr (fs::path::preferred_separator == '/') { // Its names may be read, but nothing about them.
        fs::permissions(closed, fs::perms::owner_read);
        const FolderContents onlyNames = readFolder(realDisk(), closed);
        fs::permissions(closed, fs::perms::owner_all);
        CHECK(namesFor(onlyNames) == NamesHere{{}, {"Bus.rib"}});
        if (isClosed)
            CHECK(!onlyNames.songs.at(0).changed);
    }
}

TEST_CASE("real files: a person looks into a folder with a very long path")
{
    const TemporaryFolder folder;
    const fs::path first = folder.path / ("First " + std::string(200, 'x'));
    const fs::path second = first / ("Second " + std::string(200, 'y'));
    const fs::path song = second / "Bus.rib";
    fs::create_directory(inLongForm(first));
    fs::create_directory(inLongForm(second));
    fs::create_directory(inLongForm(second / "Band"));
    put(inLongForm(song), "bus");

    CHECK(namesFor(readFolder(realDisk(), first)).folders.size() == 1);
    const FolderContents found = readFolder(realDisk(), second);
    CHECK(found.state == FolderContents::State::read);
    CHECK(namesFor(found) == NamesHere{{"Band"}, {"Bus.rib"}});
    CHECK(textIn(song) == "bus"); // What is listed can be opened, too.
    CHECK(readFolder(realDisk(), second / "Gone").state == FolderContents::State::notThere);
    CHECK(folderAbove(second) == first);
    std::error_code error;
    fs::remove_all(inLongForm(first), error);
}

TEST_CASE("real files: the drives of this computer")
{
    const TemporaryFolder folder;
    const std::vector<fs::path> drives = realDisk().drives();
    CHECK(std::ranges::find(drives, topOfDrive(folder.path)) != drives.end());
    CHECK(std::set<fs::path>(drives.begin(), drives.end()).size() == drives.size());
    for (const fs::path& drive : drives) {
        CAPTURE(drive);
        CHECK(drive.is_absolute());
        CHECK(!textOf(drive).starts_with("/System/")); // A Mac keeps those for itself.
        CHECK(!folderAbove(drive, drives));
    }
}

TEST_CASE("real files: two copies of the app begin the note of a folder at the same moment")
{
    const TemporaryFolder folder;
    for (int round = 0; round < 20; ++round) {
        CAPTURE(round);
        const fs::path home = folder.path / std::to_string(round);
        fs::create_directories(home);
        std::atomic<int> ready = 0;
        const auto add = [&](const std::string& name) {
            for (++ready; ready < 2;)
                std::this_thread::yield();
            return addToFolderNote(realDisk(), home, savedInLine(name));
        };
        DiskResult others = DiskResult::failed;
        std::thread other([&] { others = add("Band"); });
        const DiskResult mine = add("Films");
        other.join();
        FolderNote note;
        REQUIRE(readFolderNote(realDisk(), home, note) == DiskResult::done);
        CHECK(mine == DiskResult::done); // Windows lets only one of them write, so the other one waits.
        CHECK(others == DiskResult::done);
        CHECK(note.otherFolders == std::set<std::string>{"Band", "Films"});
    }
}

TEST_CASE("real files: two copies of the app add many lines to the same note, and none is lost")
{
    constexpr int lines = 10;
    const TemporaryFolder folder;
    std::atomic<int> ready = 0;
    const auto addAll = [&](const std::string& name) {
        for (++ready; ready < 2;)
            std::this_thread::yield();
        int added = 0;
        for (int number = 0; number < lines; ++number) {
            const std::string line = savedInLine(name + std::to_string(number));
            added += addToFolderNote(realDisk(), folder.path, line) == DiskResult::done;
        }
        return added;
    };
    int others = 0;
    std::thread other([&] { others = addAll("Band "); });
    const int mine = addAll("Films ");
    other.join();
    CHECK(mine == lines);
    CHECK(others == lines);
    FolderNote note;
    REQUIRE(readFolderNote(realDisk(), folder.path, note) == DiskResult::done);
    CHECK(note.otherFolders.size() == 2 * lines);
}

TEST_CASE("to be killed: songs are brought over" * doctest::skip())
{
    if (!test::willBeKilled())
        return;
    TwoHomes homes(fs::current_path());
    test::timeStartsNow();
    homes.app.bringAll(homes.older);
    std::this_thread::sleep_for(std::chrono::minutes(1));
}

TEST_CASE("crash: a real process is killed at random moments while it brings songs over" * doctest::skip())
{
    std::mt19937 random(std::random_device{}());
    std::chrono::microseconds longest{};
    int inTheMiddle = 0;
    constexpr int runs = 12;
    for (int run = 0; run <= runs; ++run) {
        const TemporaryFolder folder;
        TwoHomes homes(folder.path);
        for (int number = 1; number <= songsToBring; ++number)
            homes.put("Songs/" + std::to_string(number) + ".rib", songToBring(number));
        const auto start = std::chrono::steady_clock::now();
        if (run > 0)
            test::killTestCase("to be killed: songs are brought over", folder.path,
                               longest * static_cast<int>(random() % 1'000) / 1'000);
        const auto isWhole = [&](const std::string& name) {
            return textIn(homes.newer.at("Songs/" + name)) == textIn(homes.older.at("Songs/" + name));
        };
        Names here;
        if (fs::exists(homes.newer.at("Songs")))
            here = namesIn(homes.newer.at("Songs"));
        for (const std::string& name : here)
            CHECK((name.ends_with(".bringing") || isWhole(name)));
        inTheMiddle += !here.empty() && here.size() < songsToBring;

        const BroughtOver end = homes.app.bringAll(homes.older);
        CHECK(end.isComplete);
        here = namesIn(homes.newer.at("Songs"));
        CHECK(here == namesIn(homes.older.at("Songs")));
        CHECK(std::ranges::all_of(here, isWhole));
        if (run == 0) // This one was not killed.
            longest = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    }
    MESSAGE(runs, " runs within ", longest.count() / 1'000, " ms, ", inTheMiddle, " killed between two songs");
}
