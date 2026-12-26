#include "DeskRig.h"
#include "files/Paths.h"

#include <deque>

using namespace iconsequence;

namespace {
// Folders with real files, and a disk that can keep the app waiting for one of them.
class Finding {
public:
    Finding() { restart(); }
    ~Finding() { answer(); }

    juce::File folder(const juce::String& name) const { return place.folder.getChildFile(name); }

    juce::File addSong(const juce::String& path, int daysAgo) const
    {
        const auto song = folder(path + ".rib");
        REQUIRE(song.getParentDirectory().createDirectory().wasOk());
        REQUIRE(song.replaceWithText("Only the name and the time matter here."));
        REQUIRE(song.setLastModificationTime(now - juce::RelativeTime::days(daysAgo)));
        return song;
    }

    void use(std::vector<std::filesystem::path> folders)
    {
        finder->otherFolders = [folders] { return folders; };
    }

    void restart()
    {
        finder.reset();
        finder = std::make_unique<SongFinder>(disk, std::vector{pathTo(folder("Songs")), pathTo(folder("Second"))});
    }

    void look()
    {
        finder->look();
        REQUIRE(waitUntil([this] { return !finder->isLooking(); }));
    }

    template <typename Test>
    static bool waitUntil(Test test, int milliseconds = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        while (!test() && juce::Time::getMillisecondCounter() < end) {
            test::deliverMessages();
            juce::Thread::sleep(1);
        }
        return test();
    }

    // Such as "Band/Bus". Those that the list shows without their folder have a star.
    juce::StringArray shown() const
    {
        juce::StringArray names;
        for (const auto& song : finder->songs()) {
            const auto path = fileOf(song.file).getRelativePathFrom(place.folder).replaceCharacter('\\', '/');
            names.add(path.upToLastOccurrenceOf(".", false, false) + (song.isInSongsFolder ? "*" : ""));
        }
        return names;
    }

    // From now on, whoever lists this folder waits until answer(). A drive that never answers does the same.
    void keepWaitingFor(const juce::File& slow)
    {
        disk.insteadOfList = [waiting = waiting, slow = pathTo(slow)](const auto& path) -> std::optional<DiskResult> {
            if (path == slow) {
                ++waiting->times;
                waiting->mayGo.wait();
            }
            return std::nullopt;
        };
    }
    void answer() const { waiting->mayGo.signal(); }
    // As a server that has two names. While it is not so, each path leads to a folder of its own.
    void letAllBeOneFolder(bool areOne)
    {
        disk.insteadOfIsSameFile = [areOne](const auto&, const auto&) {
            return areOne ? std::optional{true} : std::nullopt;
        };
    }
    int timesListed() const { return waiting->times; }

    std::unique_ptr<SongFinder> finder;

private:
    struct Waiting {
        juce::WaitableEvent mayGo{true};
        std::atomic<int> times = 0;
    };

    // A thread that still waits when its test is over needs its disk.
    static test::DiskWithOthers& newDisk()
    {
        static std::deque<test::DiskWithOthers> disks;
        return disks.emplace_back();
    }

    const test::TemporaryFolder place;
    const juce::Time now = juce::Time::getCurrentTime();
    const std::shared_ptr<Waiting> waiting = std::make_shared<Waiting>();
    test::DiskWithOthers& disk = newDisk();
};

std::filesystem::path capitals(const juce::File& folder)
{
    return pathTo(folder.getSiblingFile(folder.getFileName().toUpperCase()));
}
} // namespace

TEST_CASE("songs from several folders come in one list, the newest first, also when two have the same name")
{
    Finding rig;
    rig.addSong("Songs/Bus", 2);
    rig.addSong("Songs/Tram", 0);
    rig.addSong("Band/Bus", 1);
    rig.addSong("Band/Ferry", 3);
    CHECK(rig.finder->songs().empty());
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Tram*", "Songs/Bus*"});

    rig.use({pathTo(rig.folder("Band"))});
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Tram*", "Band/Bus", "Songs/Bus*", "Band/Ferry"});

    rig.use({});
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Tram*", "Songs/Bus*"});
}

TEST_CASE("a folder or a drive that is gone is left out of the list of songs")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    const auto ferry = rig.addSong("Band/Ferry", 2);
    rig.use({pathTo(rig.folder("Gone")), "", pathTo(ferry), pathOf("/Volumes/No such drive/Songs"),
             pathTo(rig.folder("Band"))});
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Bus*", "Band/Ferry"});

    REQUIRE(rig.folder("Band").deleteRecursively());
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Bus*"});

    REQUIRE(rig.folder("Songs").deleteRecursively());
    rig.look();
    CHECK(rig.shown().isEmpty());
    CHECK(rig.finder->haveSongsFoldersAnswered());
    CHECK(rig.finder->unreadableSongsFolder().empty()); // Nobody has saved a song yet.
}

TEST_CASE("songs show without waiting for a folder that does not answer")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.addSong("Band/Ferry", 2);
    rig.addSong("Slow/Tram", 0);
    rig.use({pathTo(rig.folder("Slow")), pathTo(rig.folder("Band"))});
    const auto isAllThere = [&] { return rig.finder->songs().size() == 3; };

    SUBCASE("for some seconds, at the first look")
    {
        rig.keepWaitingFor(rig.folder("Slow"));
        rig.finder->look();
        CHECK(rig.waitUntil([&] { return rig.finder->songs().size() == 2; }));
        CHECK_FALSE(rig.waitUntil(isAllThere, 2000));
        CHECK(rig.shown() == juce::StringArray{"Songs/Bus*", "Band/Ferry"});
        CHECK(rig.finder->isLooking());

        rig.answer();
        CHECK(rig.waitUntil(isAllThere));
        CHECK(rig.shown() == juce::StringArray{"Slow/Tram", "Songs/Bus*", "Band/Ferry"});
        CHECK(rig.waitUntil([&] { return !rig.finder->isLooking(); }));
    }
    SUBCASE("at a later look, and its songs from the last one stay")
    {
        rig.look();
        rig.keepWaitingFor(rig.folder("Slow"));
        rig.addSong("Songs/New", -1);
        rig.finder->look();
        CHECK(rig.waitUntil([&] { return rig.finder->songs().size() == 4; }));
        CHECK(rig.shown() == juce::StringArray{"Songs/New*", "Slow/Tram", "Songs/Bus*", "Band/Ferry"});
        rig.answer();
        CHECK(rig.waitUntil([&] { return !rig.finder->isLooking(); }));
    }
    SUBCASE("and the app can close meanwhile")
    {
        rig.keepWaitingFor(rig.folder("Slow"));
        rig.finder->look();
        REQUIRE(rig.waitUntil([&] { return rig.timesListed() == 1; }));
        const auto start = juce::Time::getMillisecondCounter();
        rig.finder.reset();
        CHECK(juce::Time::getMillisecondCounter() - start < 1000);
        rig.answer();
        rig.waitUntil([] { return false; }, 100); // Its answer comes for nobody.
    }
}

TEST_CASE("the list does not know whether there are songs until each Songs folder has answered")
{
    std::string slow;
    SUBCASE("the first one is slow")
    {
        slow = "Songs";
    }
    SUBCASE("the second one is slow")
    {
        slow = "Second";
    }
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.addSong("Second/Ferry", 2);
    CHECK_FALSE(rig.finder->haveSongsFoldersAnswered());
    rig.keepWaitingFor(rig.folder(slow));
    rig.finder->look();
    REQUIRE(rig.waitUntil([&] { return rig.timesListed() == 1 && rig.finder->songs().size() == 1; }));
    CHECK_FALSE(rig.finder->haveSongsFoldersAnswered());
    rig.answer();
    CHECK(rig.waitUntil([&] { return rig.finder->haveSongsFoldersAnswered(); }));
    CHECK(rig.shown() == juce::StringArray{"Songs/Bus*", "Second/Ferry"});
}

TEST_CASE("a look that comes while a folder is read makes the app read it once more")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.keepWaitingFor(rig.folder("Songs"));
    rig.finder->look();
    REQUIRE(rig.waitUntil([&] { return rig.timesListed() == 1; }));
    for (int more = 0; more < 3; ++more)
        rig.finder->look();
    rig.waitUntil([] { return false; }, 50);
    CHECK(rig.timesListed() == 1); // Never two threads that wait for the same drive.
    rig.answer();
    CHECK(rig.waitUntil([&] { return !rig.finder->isLooking(); }));
    CHECK(rig.timesListed() == 2);
}

TEST_CASE("a folder inside another one shows only when it is used itself, and each song comes once")
{
    Finding rig;
    rig.addSong("Songs/Bus", 0);
    rig.addSong("Songs/Old/Bus", 1);
    rig.addSong("Tram", 2);
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Bus*"});

    rig.use({pathTo(rig.folder("Songs/Old")), pathTo(rig.folder("Songs").getParentDirectory())});
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Songs/Bus*", "Songs/Old/Bus", "Tram"});
}

TEST_CASE("a folder that is written in several ways shows each of its songs once")
{
    Finding rig;
    rig.addSong("Songs/Bus", 0);
    rig.addSong("Band/Bus", 1);
    const auto songs = pathTo(rig.folder("Songs"));
    const auto band = pathTo(rig.folder("Band"));
    const juce::StringArray each{"Songs/Bus*", "Band/Bus"};

    SUBCASE("twice the same, and with dots in it")
    {
        rig.use({band, songs, band, band / ".." / "Band", songs / "."});
    }
    SUBCASE("in capitals")
    {
        rig.use({capitals(rig.folder("Band")), band, capitals(rig.folder("Songs"))});
    }
#if !JUCE_WINDOWS // There, making a link needs special rights.
    SUBCASE("through a link")
    {
        REQUIRE(rig.folder("Band").createSymbolicLink(rig.folder("Link"), false));
        rig.use({pathTo(rig.folder("Link")), band});
    }
#endif
    rig.look();
    CHECK(rig.shown() == each);
}

#if JUCE_MAC
TEST_CASE("a folder with two real paths shows each of its songs once")
{
    Finding rig;
    rig.addSong("Songs/Bus", 0);
    // Every Mac has a second way to its own files. Here, the real path does not tell.
    const juce::File second{"/System/Volumes/Data" + rig.folder("Songs").getFullPathName()};
    REQUIRE(second.isDirectory());
    REQUIRE(realDisk().resolved(pathTo(second)) != pathTo(rig.folder("Songs")));
    rig.use({pathTo(second)});
    rig.look();
    CHECK(rig.waitUntil([&] { return rig.shown() == juce::StringArray{"Songs/Bus*"}; }));
}
#endif

TEST_CASE("copies of songs in another folder stay in the list, also when name and time are the same")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.addSong("Copies/Bus", 1);
    rig.use({pathTo(rig.folder("Copies"))});
    rig.look();
    const juce::StringArray both{"Songs/Bus*", "Copies/Bus"};
    CHECK(rig.shown() == both);
    rig.waitUntil([] { return false; }, 100); // Meanwhile, the disk says that these are two folders.
    CHECK(rig.shown() == both);
}

TEST_CASE("a path that led to the same folder shows its songs when it leads to another drive")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.addSong("Server/Bus", 1);
    rig.use({pathTo(rig.folder("Server"))});
    const juce::StringArray one{"Songs/Bus*"};
    const juce::StringArray both{"Songs/Bus*", "Server/Bus"};
    rig.letAllBeOneFolder(true);
    rig.look();
    CHECK(rig.waitUntil([&] { return rig.shown() == one; }));
    rig.look();
    CHECK(rig.shown() == one); // Nothing shows twice while the disk is asked again.
    rig.waitUntil([] { return false; }, 100);
    CHECK(rig.shown() == one);

    rig.letAllBeOneFolder(false);
    SUBCASE("the newest song there is of the same time") {}
    SUBCASE("the newest song there is another one")
    {
        rig.addSong("Server/Bus", 3);
    }
    rig.look();
    CHECK(rig.waitUntil([&] { return rig.shown() == both; }));
}

#if !JUCE_WINDOWS
TEST_CASE("a link to a song shows only when the song itself is not in the list")
{
    Finding rig;
    const auto bus = rig.addSong("Band/Bus", 0);
    rig.addSong("Songs/Tram", 1);
    REQUIRE(bus.createSymbolicLink(rig.folder("Songs/Bus.rib"), false));
    REQUIRE(bus.createSymbolicLink(rig.folder("Songs/Same bus.rib"), false));
    rig.look();
    CHECK(rig.finder->songs().size() == 2); // One of the two links, and the tram.

    rig.use({pathTo(rig.folder("Band"))});
    rig.look();
    CHECK(rig.shown() == juce::StringArray{"Band/Bus", "Songs/Tram*"});
}

TEST_CASE("a Songs folder that nobody may read has no songs, and the others show")
{
    Finding rig;
    rig.addSong("Songs/Bus", 1);
    rig.addSong("Band/Ferry", 2);
    rig.use({pathTo(rig.folder("Band"))});
    const auto allow = [&](std::filesystem::perms who) {
        std::filesystem::permissions(pathTo(rig.folder("Songs")), who);
    };
    allow(std::filesystem::perms::none);
    rig.look();
    CHECK(rig.finder->unreadableSongsFolder() == pathTo(rig.folder("Songs")));
    CHECK(rig.shown() == juce::StringArray{"Band/Ferry"});
    allow(std::filesystem::perms::owner_all);
}
#endif

TEST_CASE("a folder with 1,000 songs does not hold up the screen")
{
    constexpr int many = 1000;
    Finding rig;
    rig.addSong("Songs/Bus", 0);
    for (int song = 0; song < many; ++song)
        rig.addSong("Many/Song " + juce::String(song), song % 100);
    rig.use({pathTo(rig.folder("Many"))});

    for (int run = 0; run < 5; ++run) {
        rig.restart();
        rig.use({pathTo(rig.folder("Many"))});
        const auto start = juce::Time::getMillisecondCounterHiRes();
        rig.finder->look();
        const auto looked = juce::Time::getMillisecondCounterHiRes();
        REQUIRE(rig.waitUntil([&] { return !rig.finder->isLooking(); }));
        const auto arrived = juce::Time::getMillisecondCounterHiRes();
        CHECK(rig.finder->songs().size() == many + 1);
        const auto onScreensThread = juce::Time::getMillisecondCounterHiRes() - arrived + looked - start;
        MESSAGE("all songs after ", arrived - start, " ms, the screen's thread worked for ", onScreensThread, " ms");
        CHECK(onScreensThread < 500);
    }
}
