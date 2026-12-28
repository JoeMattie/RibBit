#include "songfile/storage/FolderReader.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;

namespace {

namespace fs = std::filesystem;
using State = FolderContents::State;
using Names = std::vector<std::string>;

// The first folder stands for a drive.
const fs::path computer = fs::path("/") / "c";
const fs::path stick = fs::path("/") / "e";
const fs::path songs = computer / "Songs";

Names foldersIn(const FolderContents& contents)
{
    Names names;
    for (const fs::path& folder : contents.folders)
        names.push_back(textOf(folder.filename()));
    return names;
}

Names songsIn(const FolderContents& contents)
{
    Names names;
    for (const auto& song : contents.songs)
        names.push_back(textOf(song.file.filename()));
    return names;
}

void prepare(FakeDisk& disk)
{
    disk.folders = {fs::path("/"), computer, songs, stick};
    disk.driveFolders = {computer, stick};
}

/// What the reader sends to the screen's thread, which is the one of the test.
class Screen {
public:
    void add(std::function<void()> work)
    {
        {
            const std::lock_guard guard(mutex);
            waiting.push_back(std::move(work));
        }
        changed.notify_one();
    }

    /// Works until something is so. False when nothing comes for far too long.
    bool workUntil(const std::function<bool()>& isSo)
    {
        while (!isSo())
            if (!workOnce())
                return false;
        return true;
    }

    bool workOnce()
    {
        std::unique_lock guard(mutex);
        if (!changed.wait_for(guard, std::chrono::seconds(20), [this] { return !waiting.empty(); }))
            return false;
        const auto work = std::move(waiting.front());
        waiting.pop_front();
        guard.unlock();
        work();
        return true;
    }

    bool isEmpty()
    {
        const std::lock_guard guard(mutex);
        return waiting.empty();
    }

private:
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::function<void()>> waiting;
};

/// A door that is shut until a test opens it.
class Door {
public:
    void open() { opened.set_value(); }
    void waitForSomebody()
    {
        REQUIRE(came.get_future().wait_for(std::chrono::seconds(20)) == std::future_status::ready);
    }
    void goThrough()
    {
        if (visitors++ == 0)
            came.set_value();
        isOpen.wait();
    }
    int count() const { return visitors; } ///< Those who are inside or have gone through.

private:
    std::promise<void> opened;
    const std::shared_future<void> isOpen = opened.get_future().share();
    std::promise<void> came;
    std::atomic<int> visitors = 0;
};

struct Rig {
    Rig() { prepare(disk); }
    ~Rig() { waitForThreads(); }

    std::unique_ptr<FolderReader> makeReader()
    {
        return std::make_unique<FolderReader>(FolderReader::Parts{
            .disk = disk,
            .screen = [this, held = inUse](std::function<void()> work) { screen.add(std::move(work)); },
            .nameOfDrive = [this](const fs::path& drive) { return nameOf(drive); },
            .isNoSong = isNoSong});
    }
    FolderReader::ShowFolder intoShown()
    {
        return [this](const FolderContents& contents) { shown.push_back(contents); };
    }

    /// Only when the reader is gone. Its threads go on using the disk, and nobody else waits for them.
    void waitForThreads()
    {
        inUse.reset();
        CHECK(areGone.wait_for(std::chrono::seconds(20)) == std::future_status::ready);
    }

    FakeDisk disk;
    Screen screen;
    Door door;
    std::function<std::string(const fs::path&)> nameOf = [](const fs::path&) { return std::string(); };
    std::function<bool(const fs::path&)> isNoSong;
    std::vector<FolderContents> shown;

private:
    std::shared_ptr<std::promise<void>> gone = std::make_shared<std::promise<void>>();
    const std::shared_future<void> areGone = gone->get_future().share();
    std::shared_ptr<void> inUse{nullptr,
                                [gone = gone](void*) { gone->set_value(); }}; ///< Each thread has a part of it.
};

} // namespace

TEST_CASE("a folder: folders come by name and songs with the newest first, and nothing else is there")
{
    FakeDisk disk;
    prepare(disk);
    for (const char* name : {"Set 10", "band", "Set 2", "Art", "Band.rib"})
        disk.folders.insert(songs / name);
    for (const char* name : {"Tram.rib", "Notes.txt", "Bus.RIB", "._Bus.rib", "Bass.bit", "Ferry.rib"})
        disk.put(songs / name, "");
    disk.put(songs / "band" / "Inside.rib", "");
    disk.restart();

    const FolderContents found = readFolder(disk, songs);
    CHECK(found.state == State::read);
    CHECK(foldersIn(found) == Names{"Art", "band", "Band.rib", "Set 2", "Set 10"});
    CHECK(songsIn(found) == Names{"Ferry.rib", "Bus.RIB", "Tram.rib"});
    CHECK(found.folders[0] == songs / "Art");
    CHECK(found.songs[0].file == songs / "Ferry.rib");
    CHECK(disk.stops().empty()); // Nothing was changed.
}

TEST_CASE("a folder: a song without a date comes last, and a link to nothing is left out")
{
    FakeDisk disk;
    prepare(disk);
    for (const char* name : {"Tram.rib", "Bus.rib", "Closed.rib", "Link.rib"})
        disk.put(songs / name, "");
    disk.links = {{songs / "Link.rib", stick / "Ferry.rib"}};
    disk.put(stick / "Ferry.rib", "");
    disk.unreadableEverywhere("Closed", FakeDisk::Unreadable::time);
    FolderContents found = readFolder(disk, songs);
    CHECK(songsIn(found) == Names{"Link.rib", "Bus.rib", "Tram.rib", "Closed.rib"});
    CHECK(!found.songs[3].changed);

    disk.removedDrives = {stick};
    found = readFolder(disk, songs);
    CHECK(songsIn(found) == Names{"Bus.rib", "Tram.rib", "Closed.rib"});
}

TEST_CASE("a folder: a name that nobody can judge is a song or a folder by its ending, and never both")
{
    FakeDisk disk;
    prepare(disk);
    disk.folders.insert(songs / "Unknown");
    disk.folders.insert(songs / "Unknown.rib");
    disk.unreadableEverywhere("Unknown", FakeDisk::Unreadable::kind);
    const FolderContents found = readFolder(disk, songs);
    CHECK(foldersIn(found) == Names{"Unknown"});
    CHECK(songsIn(found) == Names{"Unknown.rib"});
}

TEST_CASE("a folder: who goes on is asked before each song link is resolved, and a stopped one has nothing")
{
    FakeDisk disk;
    prepare(disk);
    for (const char* name : {"Link 1.rib", "Link 2.rib"})
        disk.put(songs / name, "");
    for (const char* name : {"One.rib", "Two.rib"})
        disk.put(stick / name, "");
    disk.links = {{songs / "Link 1.rib", stick / "One.rib"}, {songs / "Link 2.rib", stick / "Two.rib"}};
    int resolved = 0;
    disk.beforeResolved = [&](const fs::path&) { ++resolved; };
    const FolderContents found = readFolder(disk, songs, [&] { return resolved == 0; });
    CHECK(found.state == State::stopped);
    CHECK(found.folders.empty());
    CHECK(found.songs.empty());
    CHECK(resolved == 1);
}

TEST_CASE("a folder: one that is stopped during its only song link has nothing, and is not looked at again")
{
    FakeDisk disk;
    prepare(disk);
    disk.put(songs / "Link.rib", "");
    disk.put(stick / "One.rib", "");
    disk.links = {{songs / "Link.rib", stick / "One.rib"}};
    bool isStopped = false;
    bool wentOn = false;
    disk.beforeResolved = [&](const fs::path&) { isStopped = true; };
    disk.beforeCall = [&](const std::string&, const fs::path&) { wentOn = wentOn || isStopped; };
    const FolderContents found = readFolder(disk, songs, [&] { return !isStopped; });
    CHECK(isStopped);
    CHECK(!wentOn);
    CHECK(found.state == State::stopped);
    CHECK(found.folders.empty());
    CHECK(found.songs.empty());
}

TEST_CASE("a folder: whoever cannot see into it learns why")
{
    FakeDisk disk;
    prepare(disk);
    disk.put(songs / "Bus.rib", "");
    const auto stateOf = [&](const fs::path& folder) {
        const FolderContents found = readFolder(disk, folder);
        CHECK(found.folders.empty());
        CHECK(found.songs.empty());
        return found.state;
    };
    CHECK(stateOf(stick) == State::read); // It is empty.
    CHECK(stateOf(songs / "Gone") == State::notThere);
    CHECK(stateOf(songs / "Gone" / "Band") == State::notThere);
    CHECK(stateOf(songs / "Bus.rib") == State::isFile);

    disk.failEvery("list folders", "", DiskResult::notAllowed);
    CHECK(stateOf(songs) == State::notAllowed);
    disk.repair();
    disk.failEvery("list", "", DiskResult::failed); // In the middle. Half a folder would look like all of it.
    CHECK(stateOf(songs) == State::failed);
    disk.repair();
    disk.failEvery("list folders", "e", DiskResult::missing); // Windows says that for a drive with nothing on it.
    CHECK(stateOf(stick) == State::read);
    disk.repair();
    disk.removedDrives = {stick};
    CHECK(stateOf(stick) == State::outOfReach);
    CHECK(stateOf(stick / "Songs") == State::outOfReach);
    disk.notJudged = {stick / "Songs"}; // On Windows, what cannot be opened also counts as a link.
    CHECK(stateOf(stick / "Songs") == State::outOfReach);
}

TEST_CASE("a folder: a link to a deleted folder is gone, and a link to a drive that is out is out of reach")
{
    FakeDisk disk;
    prepare(disk);
    disk.folders.insert(songs / "Elsewhere");
    disk.links[songs / "Linked"] = songs / "Elsewhere";
    disk.folders.erase(songs / "Elsewhere");
    CHECK(readFolder(disk, songs / "Linked").state == State::notThere);

    disk.links[songs / "Away"] = stick / "Away";
    disk.removedDrives = {stick};
    CHECK(readFolder(disk, songs / "Away").state == State::outOfReach);
}

TEST_CASE("a folder: a deleted link is gone in a folder that cannot be listed")
{
    FakeDisk disk;
    prepare(disk);
    disk.folders.insert(songs / "Elsewhere");
    disk.links[songs / "Linked"] = songs / "Elsewhere";
    disk.folders.erase(songs / "Elsewhere");
    disk.failEvery("list links", "", DiskResult::notAllowed);
    CHECK(readFolder(disk, songs / "Linked").state == State::notThere);
}

TEST_CASE("a folder: one that goes away after its names are read shows nothing and says why")
{
    const auto check = [](const FolderContents& found, State expected) {
        CHECK(found.state == expected);
        CHECK(found.folders.empty());
        CHECK(found.songs.empty());
    };
    SUBCASE("renamed")
    {
        FakeDisk disk;
        prepare(disk);
        disk.put(songs / "Bus.rib", "");
        disk.put(songs / "Tram.rib", "");
        disk.afterCall = [&](const std::string& kind, const fs::path& folder) {
            if (kind == "list" && folder == songs)
                disk.folders.erase(songs);
        };
        check(readFolder(disk, songs), State::notThere);
    }
    SUBCASE("on a drive that goes out")
    {
        FakeDisk disk;
        prepare(disk);
        disk.put(songs / "Bus.rib", "");
        disk.put(songs / "Tram.rib", "");
        disk.afterCall = [&](const std::string& kind, const fs::path& folder) {
            if (kind == "list" && folder == songs)
                disk.removedDrives.insert(computer);
        };
        check(readFolder(disk, songs), State::outOfReach);
    }
    SUBCASE("one song deleted meanwhile is only left out")
    {
        FakeDisk disk;
        prepare(disk);
        disk.put(songs / "Bus.rib", "");
        disk.put(songs / "Tram.rib", "");
        disk.afterCall = [&](const std::string& kind, const fs::path& folder) {
            if (kind == "list folders" && folder == songs)
                disk.takeAway(songs / "Tram.rib");
        };
        const FolderContents found = readFolder(disk, songs);
        CHECK(found.state == State::read);
        CHECK(songsIn(found) == Names{"Bus.rib"});
    }
    const auto addLinks = [](FakeDisk& disk) {
        for (const char* name : {"Link 1.rib", "Link 2.rib", "Link 3.rib"})
            disk.put(songs / name, "");
        for (const char* name : {"One.rib", "Two.rib", "Three.rib"})
            disk.put(stick / name, "");
        disk.links = {{songs / "Link 1.rib", stick / "One.rib"},
                      {songs / "Link 2.rib", stick / "Two.rib"},
                      {songs / "Link 3.rib", stick / "Three.rib"}};
    };
    SUBCASE("removed while the last song link is resolved")
    {
        FakeDisk disk;
        prepare(disk);
        addLinks(disk);
        int resolved = 0;
        disk.beforeResolved = [&](const fs::path&) {
            if (++resolved == 3)
                disk.folders.erase(songs);
        };
        check(readFolder(disk, songs), State::notThere);
    }
    SUBCASE("removed while the first of three song links is resolved")
    {
        FakeDisk disk;
        prepare(disk);
        addLinks(disk);
        int resolved = 0;
        disk.beforeResolved = [&](const fs::path&) {
            if (++resolved == 1)
                disk.folders.erase(songs);
        };
        check(readFolder(disk, songs), State::notThere);
    }
    SUBCASE("nothing happens and all rows are there")
    {
        FakeDisk disk;
        prepare(disk);
        addLinks(disk);
        const FolderContents found = readFolder(disk, songs);
        CHECK(found.state == State::read);
        CHECK(songsIn(found) == Names{"Link 3.rib", "Link 2.rib", "Link 1.rib"});
        CHECK(found.songs[0].leadsTo == stick / "Three.rib");
        CHECK(found.songs[1].leadsTo == stick / "Two.rib");
        CHECK(found.songs[2].leadsTo == stick / "One.rib");
    }
}

/// Every way to write the top of a drive or of a share. Both forms of a share are the same folder, with and without the
/// last separator, and a file in it only ever says the shorter one as its parent_path().
std::vector<fs::path> waysToWriteTops()
{
#ifdef _WIN32
    return {LR"(\\server\share)", LR"(\\server\share\)", LR"(\\?\UNC\server\share)",
            LR"(\\?\UNC\server\share\)", LR"(C:\)", LR"(\\?\C:\)"};
#else
    return {"/Volumes/Share", "/Volumes/Share/", "/"};
#endif
}

TEST_CASE("a folder: a song directly at the top of a drive or share shows, whichever way the top is written")
{
    for (const fs::path& top : waysToWriteTops())
        for (const bool canSayWhatItIs : {true, false}) { // Not every system can, although it lists the top.
            CAPTURE(textOf(top));
            CAPTURE(canSayWhatItIs);
            const fs::path real = withoutSeparatorAtEnd(top);
            FakeDisk disk;
            disk.folders = {real, real / "Band"};
            disk.put(real / "Bus.rib", "");
            disk.put(real / "Band" / "Tram.rib", "");
            if (!canSayWhatItIs)
                disk.lookSaysNothing.insert(real);

            const FolderContents found = readFolder(disk, top);
            CHECK(found.state == State::read);
            CHECK(songsIn(found) == Names{"Bus.rib"});
            CHECK(foldersIn(found) == Names{"Band"});
            CHECK(!folderAbove(top));
            REQUIRE(found.songs.size() == 1);
            CHECK(songsIn(readFolder(disk, found.songs.front().file.parent_path())) == Names{"Bus.rib"});

            const auto above = folderAbove(top / "Band"); // The way up leads to the same rows.
            REQUIRE(above);
            CHECK(songsIn(readFolder(disk, *above)) == Names{"Bus.rib"});
            CHECK(readFolder(disk, *above).folders == std::vector{*above / "Band"});
        }
}

TEST_CASE("a folder: only the top of a share counts as there when the disk cannot say what it is")
{
    for (const fs::path& top : waysToWriteTops()) {
        CAPTURE(textOf(top));
        const fs::path real = withoutSeparatorAtEnd(top);
        const auto isNotRead = [](const FolderContents& found, State why) {
            CHECK(found.state == why);
            CHECK(found.songs.empty());
            CHECK(found.folders.empty());
        };
        FakeDisk disk;
        disk.folders = {real, real / "Songs"};
        disk.put(real / "Songs" / "Bus.rib", "");
        disk.lookSaysNothing.insert(real / "Songs");
        isNotRead(readFolder(disk, top / "Songs"), State::notThere);
        // And a drive that went away meanwhile still says so.
        disk.failEvery("look", "", DiskResult::unreachable);
        isNotRead(readFolder(disk, top), State::outOfReach);
    }
}

TEST_CASE("a folder: which ones are the top of a drive or of a shared folder")
{
    const auto isTop = [](const char* folder) { return isTopOfDrive(pathOf(folder)); };
#ifdef _WIN32
    for (const char* top : {"C:\\", "\\\\studio\\music", "\\\\studio\\music\\", "//studio/music",
                            "\\\\?\\UNC\\studio\\music", "\\\\?\\UNC\\studio\\music\\", "\\\\?\\C:\\"})
        CHECK_MESSAGE(isTop(top), top);
    for (const char* below : {"C:\\Songs", "\\\\studio\\music\\Songs",
                              "\\\\?\\UNC\\studio\\music\\Songs", "\\\\?\\C:\\Songs"})
        CHECK_MESSAGE(!isTop(below), below);
#else
    for (const char* top : {"/", "/Volumes/Stick", "/Volumes/Stick/"})
        CHECK_MESSAGE(isTop(top), top);
    for (const char* below : {"/Volumes", "/Volumes/Stick/Songs", "/Users"})
        CHECK_MESSAGE(!isTop(below), below);
#endif
}

TEST_CASE("a folder: the way up ends at the top of a drive, and no disk is asked")
{
    const auto above = [](const char* folder) {
        const auto found = folderAbove(pathOf(folder));
        return found ? textOf(*found) : std::string("the drives");
    };
#ifdef _WIN32
    CHECK(above("C:\\Users\\Music\\Songs") == "C:\\Users\\Music");
    CHECK(above("C:\\Users\\Music\\Songs\\") == "C:\\Users\\Music");
    CHECK(above("C:\\Users\\..\\Songs\\Band") == "C:\\Songs");
    CHECK(above("C:/Users/Music") == "C:\\Users");
    CHECK(above("C:\\Songs") == "C:\\");
    CHECK(above("C:\\Music") == "C:\\");
    CHECK(above("C:\\") == "the drives");
    CHECK(above("Z:\\No such drive\\Songs") == "Z:\\No such drive");
    CHECK(above("\\\\studio\\music\\Songs") == "\\\\studio\\music\\");
    CHECK(above("\\\\studio\\music\\") == "the drives");
    CHECK(above("\\\\studio\\music") == "the drives");
    CHECK(above("\\\\studio") == "the drives");
    CHECK(above("\\\\Server\\Share\\") == "the drives");
    CHECK(above("\\\\Server\\Share\\Music") == "\\\\Server\\Share\\");
    CHECK(above("\\\\?\\UNC\\studio\\music\\Songs") == "\\\\?\\UNC\\studio\\music\\");
    CHECK(above("\\\\?\\UNC\\studio\\music\\") == "the drives");
    CHECK(above("\\\\?\\UNC\\studio\\music") == "the drives");
    CHECK(above("\\\\?\\UNC\\Server\\Share\\") == "the drives");
    CHECK(above("\\\\?\\UNC\\Server\\Share\\Music") == "\\\\?\\UNC\\Server\\Share\\");
    CHECK(above("\\\\?\\C:\\Users\\Music") == "\\\\?\\C:\\Users");
    CHECK(above("\\\\?\\C:\\Songs") == "\\\\?\\C:\\");
    CHECK(above("\\\\?\\C:\\Music") == "\\\\?\\C:\\");
    CHECK(above("\\\\?\\C:\\") == "the drives");
    CHECK(textOf(topOfDrive(pathOf("\\\\?\\UNC\\studio\\music\\Songs"))) == "\\\\?\\UNC\\studio\\music\\");
    CHECK(textOf(topOfDrive(pathOf("\\\\?\\C:\\Songs"))) == "\\\\?\\C:\\");
    CHECK(above("Songs\\Band") == "the drives");
#else
    CHECK(above("/Users/me/Songs") == "/Users/me");
    CHECK(above("/Users/me/Songs/") == "/Users/me");
    CHECK(above("/Users/../Songs/Band") == "/Songs");
    CHECK(above("/Users") == "/");
    CHECK(above("/") == "the drives");
    CHECK(above("/Volumes/Blue stick/Songs") == "/Volumes/Blue stick");
    CHECK(above("/Volumes/Blue stick") == "the drives");
    CHECK(above("/Volumes/Blue stick/") == "the drives");
    CHECK(above("/Volumes") == "/");
    CHECK(above("Songs/Band") == "the drives");
    const std::vector<fs::path> drives{pathOf("/"), pathOf("/private/tmp/x/drive")};
    const auto aboveOn = [&drives](const char* folder) {
        const auto found = folderAbove(pathOf(folder), drives);
        return found ? textOf(*found) : std::string("the drives");
    };
    CHECK(aboveOn("/private/tmp/x/drive/Songs") == "/private/tmp/x/drive");
    CHECK(aboveOn("/private/tmp/x/drive") == "the drives");
    CHECK(aboveOn("/private/tmp/x/drive/Songs/Band") == "/private/tmp/x/drive/Songs");
#endif
    CHECK(above("") == "the drives");
}


TEST_CASE("reading folders: a disk that throws during a read answers failed, and the folder can be read again")
{
    Rig rig;
    rig.disk.folders.insert(songs / "Band");
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
        if (kind == "list folders" && folder == songs)
            throw std::runtime_error("the disk went away");
    };
    const auto reader = rig.makeReader();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(rig.shown[0].state == State::failed);
    CHECK(rig.shown[0].folders.empty());
    CHECK(rig.shown[0].songs.empty());

    rig.disk.beforeCall = {};
    rig.shown.clear();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(rig.shown[0].state == State::read);
    CHECK(foldersIn(rig.shown[0]) == Names{"Band"});
}

TEST_CASE("reading folders: a disk that throws while it resolves a link answers failed, and the folder can be read again")
{
    Rig rig;
    rig.disk.put(songs / "Song.rib", "");
    rig.disk.put(stick / "Song.rib", "");
    rig.disk.links = {{songs / "Song.rib", stick / "Song.rib"}};
    rig.disk.beforeResolved = [&](const fs::path&) { throw std::runtime_error("the drive went away"); };
    const auto reader = rig.makeReader();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(rig.shown[0].state == State::failed);
    CHECK(rig.shown[0].folders.empty());
    CHECK(rig.shown[0].songs.empty());

    rig.disk.beforeResolved = {};
    rig.shown.clear();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(rig.shown[0].state == State::read);
    CHECK(songsIn(rig.shown[0]) == Names{"Song.rib"});
    CHECK(rig.shown[0].songs[0].leadsTo == stick / "Song.rib");
}

TEST_CASE("reading folders: the same folders show in the same order, however the drive lists them")
{
    Rig rig;
    Names listed{"Край", "Краина", "Країна", "Ol", "öl", "øl", "Gross A", "Grossball", "Groß 2", "Set 10", "Set 2"};
    rig.disk.arrangeFolders = [&](Names& found) { found = listed; };
    const auto reader = rig.makeReader();
    for (std::size_t turn = 0; turn < listed.size(); ++turn) {
        std::ranges::rotate(listed, listed.begin() + 1);
        reader->read(songs, rig.intoShown());
        REQUIRE(rig.screen.workUntil([&] { return rig.shown.size() == turn + 1; }));
        CHECK(foldersIn(rig.shown[turn]).size() == listed.size());
        CHECK(foldersIn(rig.shown[turn]) == foldersIn(rig.shown[0]));
    }
}

TEST_CASE("reading folders: a file that is called like a song, but is none of its own, does not show")
{
    Rig rig;
    for (const char* name : {"Bus.rib", "Bus abcdefgh new.rib", "Notes.txt"})
        rig.disk.put(songs / name, "");
    Names asked;
    rig.isNoSong = [&asked](const fs::path& file) {
        asked.push_back(textOf(file));
        return textOf(file.stem()).ends_with(" new");
    };
    const auto reader = rig.makeReader();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(songsIn(rig.shown[0]) == Names{"Bus.rib"});
    std::ranges::sort(asked);
    CHECK(asked == Names{textOf(songs / "Bus abcdefgh new.rib"), textOf(songs / "Bus.rib")});
}

TEST_CASE("reading folders: a name that is no text does not end the app, and the next folder shows")
{
    Rig rig;
    rig.disk.folders.insert(songs / "Band");
    rig.disk.arrangeFolders = [](Names& found) { found.insert(found.begin(), "Half \xed\xa0\x80"); };
    const auto reader = rig.makeReader();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return rig.shown.size() == 1; }));
    // Windows cannot make a path of it. Its real disk leaves such a name out, so that the other names show.
    constexpr bool isWindows = fs::path::preferred_separator != '/';
    CHECK(rig.shown[0].state == (isWindows ? State::failed : State::read));

    rig.disk.arrangeFolders = {};
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return rig.shown.size() == 2; }));
    CHECK(rig.shown[1].state == State::read);
    CHECK(std::ranges::count(foldersIn(rig.shown[1]), "Band") == 1);
}

TEST_CASE("reading drives: a drive whose name throws gets an empty name, and can say it on the next look")
{
    Rig rig;
    rig.nameOf = [&](const fs::path& drive) -> std::string {
        if (drive == stick)
            throw std::runtime_error("the drive went away");
        return "Computer";
    };
    const auto reader = rig.makeReader();
    std::vector<Drive> drives;
    int times = 0;
    const auto show = [&](std::vector<Drive> now) {
        drives = std::move(now);
        ++times;
    };
    reader->readDrives(show);
    REQUIRE(times == 1);
    REQUIRE(rig.screen.workUntil([&] { return times == 3; }));
    CHECK(drives[0].name == "Computer");
    CHECK(drives[1].name.empty());

    rig.nameOf = [&](const fs::path& drive) { return drive == stick ? std::string("Blue stick") : std::string("Computer"); };
    reader->readDrives(show);
    REQUIRE(rig.screen.workUntil([&] { return drives[1].name == "Blue stick"; }));
}

TEST_CASE("reading folders: one that does not answer holds up no other one, and shows nothing when it comes too late")
{
    Rig rig;
    rig.disk.folders.insert(songs / "Band");
    rig.disk.beforeCall = [&](const std::string&, const fs::path& folder) {
        if (folder == stick)
            rig.door.goThrough();
    };
    const auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(foldersIn(rig.shown[0]) == Names{"Band"});

    rig.door.open();
    bool isDone = false;
    reader->read(stick, [&](const FolderContents&) { isDone = true; }); // Waits for the first look, too.
    REQUIRE(rig.screen.workUntil([&] { return isDone; }));
    CHECK(rig.shown.size() == 1);
}

TEST_CASE("reading folders: one that comes too late does not show in place of the next one")
{
    Rig rig;
    rig.disk.folders.insert(songs / "Band");
    Door doorOfSongs;
    rig.disk.beforeCall = [&](const std::string&, const fs::path& folder) {
        (folder == stick ? rig.door : doorOfSongs).goThrough();
    };
    auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    reader->read(songs, rig.intoShown());
    doorOfSongs.waitForSomebody();

    rig.door.open();
    REQUIRE(rig.screen.workOnce()); // The answer of the stick.
    CHECK(rig.shown.empty());
    doorOfSongs.open();
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(foldersIn(rig.shown[0]) == Names{"Band"});
    reader.reset();
    rig.waitForThreads();
    CHECK(rig.door.count() == 1); // Nobody read the stick again.
}

TEST_CASE("reading folders: one is left as soon as nobody wants it any more")
{
    Rig rig;
    std::atomic<bool> wentOn = false;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
        if (folder == stick && kind == "list folders")
            rig.door.goThrough();
        else if (folder == stick)
            wentOn = true;
    };
    auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    SUBCASE("because the window closed")
    {
        reader->stop();
        rig.door.open();
        REQUIRE(rig.screen.workOnce());
    }
    SUBCASE("because of another folder")
    {
        reader->read(songs, rig.intoShown());
        REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
        rig.door.open();
        REQUIRE(rig.screen.workOnce());
    }
    SUBCASE("because the app closed")
    {
        reader.reset();
        rig.door.open();
        rig.waitForThreads();
    }
    CHECK(!wentOn);
}

TEST_CASE("reading folders: only one thread waits for a folder, and who asks again sees what is there by then")
{
    Rig rig;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& folder) {
        if (folder == stick && kind == "list") // Then the folders in it were listed already.
            rig.door.goThrough();
    };
    const auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    for (int count = 0; count < 5; ++count)
        reader->read(stick, rig.intoShown());
    reader->read(songs, rig.intoShown());
    REQUIRE(rig.screen.workUntil([&] { return rig.shown.size() == 1; }));
    CHECK(rig.door.count() == 1);

    reader->read(stick, rig.intoShown());
    rig.disk.folders.insert(stick / "New");
    rig.door.open();
    REQUIRE(rig.screen.workUntil([&] { return rig.shown.size() == 2; }));
    CHECK(foldersIn(rig.shown[1]) == Names{"New"});
}

TEST_CASE("reading folders: who stops sees nothing, and a very large folder is left early")
{
    FakeDisk disk;
    prepare(disk);
    disk.folders.insert(songs / "Band");
    CHECK(readFolder(disk, songs, [] { return false; }).state == State::stopped);
    CHECK(readFolder(disk, songs, [] { return false; }).folders.empty());

    Rig rig;
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) { rig.door.goThrough(); };
    const auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    reader->stop();
    rig.door.open();
    bool isDone = false;
    reader->read(stick, [&](const FolderContents&) { isDone = true; });
    REQUIRE(rig.screen.workUntil([&] { return isDone; }));
    CHECK(rig.shown.empty());
}

TEST_CASE("reading folders: the app can close while a drive does not answer")
{
    Rig rig;
    rig.disk.beforeCall = [&](const std::string&, const fs::path&) { rig.door.goThrough(); };
    auto reader = rig.makeReader();
    reader->read(stick, rig.intoShown());
    rig.door.waitForSomebody();
    const auto began = std::chrono::steady_clock::now();
    reader.reset();
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(5));
    rig.door.open();
    rig.waitForThreads();
    CHECK(rig.screen.isEmpty()); // The screen can be gone by then, too.
}

TEST_CASE("the drives show at once, and each name when its drive has said it")
{
    Rig rig;
    rig.nameOf = [&](const fs::path& drive) {
        if (drive == stick)
            rig.door.goThrough();
        return drive == stick ? std::string("Blue stick") : std::string("Computer");
    };
    const auto reader = rig.makeReader();
    std::vector<Drive> drives;
    int times = 0;
    const auto show = [&](std::vector<Drive> now) {
        drives = std::move(now);
        ++times;
    };
    reader->readDrives(show);
    REQUIRE(times == 1);
    REQUIRE(drives.size() == 2);
    CHECK(drives[0].folder == computer);
    CHECK(drives[1].folder == stick);
    CHECK(drives[0].name.empty());

    REQUIRE(rig.screen.workUntil([&] { return times == 2; }));
    CHECK(drives[0].name == "Computer");
    CHECK(drives[1].name.empty());

    rig.door.waitForSomebody();
    reader->readDrives(show); // What is known already shows at once, and nobody asks the slow one twice.
    CHECK(times == 3);
    CHECK(drives[0].name == "Computer");
    rig.door.open();
    REQUIRE(rig.screen.workUntil([&] { return drives[1].name == "Blue stick"; }));
    CHECK(rig.door.count() == 1);

    const int before = times;
    reader->readDrives(show);
    reader->read(songs, rig.intoShown()); // Somebody has gone on, so the names of the drives come too late.
    REQUIRE(rig.screen.workUntil([&] { return !rig.shown.empty(); }));
    CHECK(times == before + 1);
}
