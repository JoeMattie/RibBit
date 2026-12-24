#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/Environment.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FileSaver.h"
#include "songfile/storage/KeeperParts.h"
#include "songfile/storage/OwnSounds.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/SongKeeper.h"
#include "songfile/storage/WorkQueue.h"
#include "songfile/storage/tests/KilledProcess.h"
#include "songfile/storage/tests/WatchedDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <deque>
#include <fstream>
#include <mutex>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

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
    auto song = std::make_shared<Song>(makeNewSong());
    song->name = name;
    return song;
}

/// A SongKeeper with its real threads. This thread is the screen's.
class RealApp {
public:
    /// A clock that runs faster makes a test shorter.
    explicit RealApp(const fs::path& folder, int speed = 1)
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
                                 .secondsSince1970 = [] { return std::int64_t{1'000}; }});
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
        const auto start = std::chrono::steady_clock::now();
        while (!isDone()) {
            if (std::chrono::steady_clock::now() - start > std::chrono::seconds(20))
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
    const fs::path file = songs / pathOf("Größe 😀.iconseq");
    {
        RealApp app(folder.path / "private");
        app.keeper->songChanged(songNamed("A"));
        CHECK(app.save(file).saved);
        app.keeper->songChanged(songNamed("B"));
        CHECK(app.save(file).saved);
        CHECK(app.workUntil([&] { return !app.keeper->hasUnsavedChanges(); }));
        std::error_code error;
        const fs::path link = folder.path / "Link.iconseq";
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

TEST_CASE("real files: the original of a repaired song stays, whatever name leads to it")
{
    const TemporaryFolder folder;
    const fs::path original = folder.path / "Song.iconseq";
    const std::string damaged = test::with(songToText(*songNamed("Damaged"), synthRules()).value(), "\"tempo\": 120",
                                           "\"tempo\": 9999");
    put(original, damaged);
    std::vector<fs::path> names{original, folder.path / "." / "Song.iconseq"};
    std::error_code error;
    const fs::path link = folder.path / "Link.iconseq";
    fs::create_symlink(original, link, error); // Windows allows that only to some people.
    if (!error)
        names.push_back(link);
    const fs::path otherCase = folder.path / "SONG.iconseq";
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

TEST_CASE("real files: the original of a repaired song is deleted, and the song goes on in its new file")
{
    const TemporaryFolder folder;
    const fs::path original = folder.path / "Song.iconseq";
    const fs::path newFile = folder.path / "New.iconseq";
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
    const fs::path copy = run / "copy-1.iconseq";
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
    const fs::path closed = folder.path / "Closed";
    const fs::path listed = folder.path / "Listed";
    const fs::path link = listed / "Link.txt";
    fs::create_directories(closed);
    fs::create_directories(listed);
    put(closed / "One.txt", "one");
    std::error_code error;
    fs::create_symlink(closed / "One.txt", link, error); // Windows allows that only to some people.
    fs::create_symlink(folder.path / "nothing", listed / "Leads nowhere.txt", error);
    if (error)
        return;
    fs::permissions(closed, fs::perms::none);
    std::error_code unknown;
    static_cast<void>(fs::status(link, unknown));
    std::vector<FileInFolder> files;
    std::vector<std::string> folders;
    CHECK(realDisk().list(listed, files) == DiskResult::done);
    CHECK(realDisk().listFolders(listed, folders) == DiskResult::done);
    fs::permissions(closed, fs::perms::owner_all);
    if (!unknown)
        return; // This person may look into every folder.
    REQUIRE(files.size() == 1);
    CHECK(files[0].name == "Link.txt");
    CHECK(!files[0].changed);
    CHECK(folders == Names{"Link.txt"});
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
    CHECK(namesIn(sounds) == Names{"Air.iconsound"});
    CHECK(!rename("Water").oldOneStays);
    CHECK(namesIn(sounds) == Names{"Water.iconsound"});
    CHECK(readOwnSounds(disk, sounds, synthRules()).value().sounds.at(0).sound.name == "Water");
}

TEST_CASE("real files: a sound that is a link can be used, but not renamed or deleted")
{
    const TemporaryFolder folder;
    const fs::path sounds = folder.path / "Sounds";
    const fs::path elsewhere = folder.path / "Elsewhere.iconsound";
    fs::create_directories(sounds);
    Instrument sound = makeNewSong().instruments[0];
    sound.name = "Air";
    const std::string text = soundToText(sound, synthRules()).value();
    put(elsewhere, text);
    std::error_code error;
    fs::create_symlink(elsewhere, sounds / "Air.iconsound", error);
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
    CHECK(replaced.sound->file == sounds / "Air.iconsound");

    const Status removed = removeOwnSound(disk, *replaced.sound);
    REQUIRE(!removed);
    CHECK(removed.error().message.find("link") != std::string::npos);
    for (const char* const name : {"Water", "AIR"}) {
        CAPTURE(name);
        const SavedSound renamed = renameOwnSound(disk, saver, sounds, *replaced.sound, name, synthRules());
        CHECK(!renamed.sound);
        CHECK(renamed.end.error.message.find("link") != std::string::npos);
    }
    CHECK(namesIn(sounds) == Names{"Air.iconsound"});
    CHECK(fs::is_symlink(sounds / "Air.iconsound"));
    CHECK(textIn(elsewhere) == soundToText(changed, synthRules()).value());
}

TEST_CASE("real files: many saves and edits with real threads end with the last song")
{
    const TemporaryFolder folder;
    const fs::path file = folder.path / "Song.iconseq";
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
    CHECK(namesIn(folder.path) == Names{"Song.iconseq", "private"});
    CHECK(namesIn(folder.path / "private").empty());
}

TEST_CASE("real files: the largest song is saved in a few seconds")
{
    const TemporaryFolder folder;
    const auto song = std::make_shared<const Song>(test::largestSong(true));
    RealApp app(folder.path / "private");
    app.keeper->songChanged(song);
    const auto start = std::chrono::steady_clock::now();
    CHECK(app.save(folder.path / "Large.iconseq").saved);
    const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;
    MESSAGE("saved ", fs::file_size(folder.path / "Large.iconseq"), " bytes in ", time.count(), " s");
}

TEST_CASE("real files: a drive that cannot rename safely")
{
    // Give it a folder on a small disk image in ExFAT format. See songfile/README.md.
    const std::string where = test::environmentText("ICONSEQUENCE_EXFAT_FOLDER");
    if (where.empty())
        return;
    const TemporaryFolder folder;
    const fs::path drive = pathOf(where);
    const Names before = namesIn(drive);
    RealApp app(folder.path / "private");
    app.keeper->songChanged(songNamed("A"));
    CHECK(app.save(drive / "Song.iconseq").trouble == SaveTrouble::driveIsNotSafe);
    FileSaver exports(realDisk(), folder.path / "exports");
    CHECK(exports.whyNot(drive / "Song.wav", 1)->trouble == SaveTrouble::driveIsNotSafe);
    const std::string sound = "sound";
    const auto write = [&](const WriteBytes& bytes) { return bytes(std::as_bytes(std::span(sound))); };
    CHECK(exports.save({.target = drive / "Song.wav", .mayReplace = {}, .write = write}).trouble ==
          SaveTrouble::driveIsNotSafe);
    CHECK(namesIn(drive) == before);
    CHECK(app.keeper->hasUnsavedChanges());
}

namespace {

/// Starts the app and saves this often to Songs/Song.iconseq. Its fast clock also makes a recovery copy all the time.
void saveOften(const fs::path& folder, int times)
{
    RealApp app(folder / "private", 1'000);
    for (int number = 1; number <= times; ++number) {
        app.keeper->songChanged(songNamed(std::to_string(number)));
        app.work();
        app.save(folder / "Songs" / "Song.iconseq");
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

TEST_CASE("crash: a real process is killed after 11 seconds, and the next start offers its change")
{
    const TemporaryFolder folder;
    test::killTestCase("to be killed: a change that is not saved", folder.path, milliseconds(11'000 / crashSpeed()));
    RealApp next(folder.path / "private");
    const auto copies = next.leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "Changed");
    CHECK(openSongFile(realDisk(), copies[0].copy, synthRules()).value().song.name == "Changed");
}

TEST_CASE("crash: a real process is killed at random moments of its saves")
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
        const fs::path file = songs / "Song.iconseq";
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
            if (name == "Letter.txt" || name == "Song.iconseq")
                continue;
            CHECK(name.ends_with(".saving"));
            REQUIRE(troubles.size() == 1);
            CHECK(troubles[0].save.leftThere == std::vector{songs / pathOf(name)});
        }
    }
    MESSAGE(runs, " runs within ", longest.count() / 1'000, " ms, ", withoutOwnFile,
            " killed before the first save was done, ", unfinished, " with an unfinished file");
}
