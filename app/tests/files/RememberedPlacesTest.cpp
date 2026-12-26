#include "ExportRig.h"
#include "SoundsRig.h"
#include "files/LastFolders.h"
#include "files/Paths.h"
#include "files/SavedPlaces.h"
#include "songfile/storage/UsedFolders.h"

#include <utility>

namespace iconsequence::test {

namespace {
const juce::String setting = "files.songFolder";

std::vector<UsedFolder> usedFoldersIn(const juce::File& list)
{
    return UsedFolders{realDisk(), pathTo(list)}.newestFirst().value_or(std::vector<UsedFolder>{});
}

// Several copies of the app on this computer, and Documents.
struct Homes {
    AppFolders in(const juce::File& home) const
    {
        return {.songs = home.getChildFile("Songs"),
                .exports = home.getChildFile("Exports"),
                .sounds = home.getChildFile("Sounds"),
                .recovery = disk.folder.getChildFile("Recovery"),
                .saves = disk.folder.getChildFile("Saves"),
                .home = home,
                .homeInDocuments = documents,
                .usedHomes = disk.folder.getChildFile("Places/used-homes")};
    }
    juce::File make(const juce::File& folder) const
    {
        REQUIRE(folder.createDirectory().wasOk());
        return folder;
    }
    void giveMarkTo(const juce::File& home) const { REQUIRE(!giveMark(realDisk(), pathTo(make(home))).empty()); }
    // None while something else is in the place of the list.
    std::vector<UsedFolder> used() const { return usedFoldersIn(in(newer).usedHomes); }

    TemporaryFolder disk;
    juce::File older = disk.folder.getChildFile("App 1");
    juce::File newer = disk.folder.getChildFile("App 2");
    juce::File documents = disk.folder.getChildFile("Documents/App");
    juce::PropertySet settings;
};
} // namespace

TEST_CASE("remembered places: a folder beside the app is remembered from there")
{
    Homes homes;
    LastFolders last{homes.settings, homes.in(homes.older)};
    CHECK(last.find(setting)() == juce::File{});
    last.remember(setting, homes.older.getChildFile("Songs/Band/Bus.rib"));
    CHECK(last.find(setting)() == homes.older.getChildFile("Songs/Band"));
    // The folder has been moved, or its stick has another letter, or this is the next copy of the app.
    CHECK(LastFolders{homes.settings, homes.in(homes.newer)}.find(setting)() == homes.newer.getChildFile("Songs/Band"));
    last.remember(setting, homes.older.getChildFile("Beside the app.rib"));
    CHECK(LastFolders{homes.settings, homes.in(homes.newer)}.find(setting)() == homes.newer);
}

TEST_CASE("remembered places: a folder elsewhere counts only for the copy of the app in which somebody chose it")
{
    Homes homes;
    LastFolders older{homes.settings, homes.in(homes.older)};
    LastFolders newer{homes.settings, homes.in(homes.newer)};
    const auto music = homes.disk.folder.getChildFile("Music");
    older.remember(setting, music.getChildFile("Bus.rib"));
    CHECK(older.find(setting)() == music);
    CHECK(newer.find(setting)() == juce::File{}); // It begins in its own Songs folder.
    newer.remember(setting, music.getChildFile("Bus.rib"));
    CHECK(newer.find(setting)() == music);
    newer.remember(setting, homes.newer.getChildFile("Songs/Bus.rib"));
    CHECK(newer.find(setting)() == homes.newer.getChildFile("Songs"));

    // A copy from before there were such folders, and one of today that goes on beside the new one.
    AppFolders without = homes.in(homes.documents);
    without.home = juce::File{};
    LastFolders before{homes.settings, without};
    before.remember(setting, music.getChildFile("Bus.rib"));
    CHECK(before.find(setting)() == music);
    CHECK(newer.find(setting)() == homes.newer.getChildFile("Songs"));
    CHECK(LastFolders{homes.settings, homes.in(homes.disk.folder.getChildFile("App 3"))}.find(setting)() ==
          homes.disk.folder.getChildFile("App 3/Songs"));
}

TEST_CASE("remembered places: with two open copies, the folder of the one that wrote last counts")
{
    Homes homes;
    const SettingsFile file;
    const auto exports = homes.newer.getChildFile("Exports"), stick = homes.disk.folder.getChildFile("Stick");
    const auto afterExportsTo = [&](const juce::File& first, const juce::File& last) {
        auto one = file.open(), other = file.open(); // Neither knows what the other one does.
        LastFolders{*one, homes.in(homes.newer)}.remember(setting, first.getChildFile("Bus.wav"));
        LastFolders{*other, homes.in(homes.newer)}.remember(setting, last.getChildFile("Bus.wav"));
        one.reset(); // It writes when it closes.
        other.reset();
        return LastFolders{*file.open(), homes.in(homes.newer)}.find(setting)();
    };
    CHECK(afterExportsTo(exports, stick) == stick);
    CHECK(afterExportsTo(stick.getChildFile("Band"), exports) == exports);
    CHECK(afterExportsTo(exports.getChildFile("Band"), stick) == stick);
}

TEST_CASE("remembered places: a new copy of the app does not start in the folder of an old one")
{
    Homes homes;
    homes.giveMarkTo(homes.older);
    LastFolders last{homes.settings, homes.in(homes.newer)};
    const auto placeAfterOpening = [&](const juce::File& song) {
        last.remember(setting, song);
        return last.find(setting)();
    };
    CHECK(placeAfterOpening(homes.older.getChildFile("Songs/Band/Bus.rib")) == homes.newer.getChildFile("Songs/Band"));
    CHECK(placeAfterOpening(homes.older.getChildFile("Bus.rib")) == homes.newer);
    CHECK(placeAfterOpening(homes.documents.getChildFile("Songs/Bus.rib")) == homes.newer.getChildFile("Songs"));

    CHECK(last.besides(homes.older.getChildFile("Songs/Bus.rib")) == homes.newer.getChildFile("Songs/Bus.rib"));
    CHECK(last.besides(homes.newer.getChildFile("Songs/Bus.rib")) == homes.newer.getChildFile("Songs/Bus.rib"));
}

TEST_CASE("remembered places: after the switch, Open, Save and exports begin beside the app")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    // What the releases until now have written down, and both folders are still there.
    auto settings = std::make_unique<juce::PropertySet>();
    settings->setValue(setting, homes.make(homes.documents.getChildFile("Songs")).getFullPathName());
    settings->setValue("files.exportFolder", homes.make(homes.disk.folder.getChildFile("Music")).getFullPathName());
    DeskRig rig{std::move(settings), homes.in(homes.newer)};
    rig.desk.chooseAndOpen();
    rig.settle();
    CHECK(rig.windows->startedAt == homes.newer.getChildFile("Songs"));
    rig.windows->cancel();
    rig.desk.saveAs();
    rig.settle();
    CHECK(rig.windows->startedAt.getParentDirectory() == homes.newer.getChildFile("Songs"));
    rig.windows->cancel();
    rig.desk.exportProjectFile();
    rig.settle();
    CHECK(rig.windows->startedAt.getParentDirectory() == homes.newer.getChildFile("Exports"));
    rig.windows->cancel();
}

TEST_CASE("remembered places: Save as for a song from an old copy of the app goes beside the new one")
{
    Homes homes;
    homes.giveMarkTo(homes.older);
    homes.make(homes.newer.getChildFile("Songs"));
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    const auto old = homes.older.getChildFile("Songs/Bus.rib");
    rig.keeper->files.insert_or_assign(pathTo(old), ReadSong{songCalled("Bus"), {}, {}});
    rig.desk.open(old);
    rig.settle();
    REQUIRE(rig.desk.file() == old);
    rig.desk.saveAs();
    rig.settle();
    CHECK(rig.windows->startedAt == homes.newer.getChildFile("Songs/Bus.rib"));
    rig.windows->cancel();
    rig.desk.chooseAndOpen();
    rig.settle();
    CHECK(rig.windows->startedAt == homes.newer.getChildFile("Songs"));
    rig.windows->cancel();
}

TEST_CASE("remembered places: when the folder beside the app takes no files, new ones go to Documents")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    auto folders = homes.in(homes.newer);
    folders.homeTakesFiles = false;
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
    const auto placeFor = [&](const auto& action) {
        action();
        rig.settle();
        rig.windows->cancel();
        return rig.windows->startedAt;
    };
    const auto opening = [&] { return placeFor([&] { rig.desk.chooseAndOpen(); }); };
    const auto saving = [&] { return placeFor([&] { rig.desk.saveAs(); }); };
    CHECK(opening() == homes.newer.getChildFile("Songs"));
    CHECK(saving().getParentDirectory() == homes.documents.getChildFile("Songs"));
    CHECK(placeFor([&] { rig.desk.exportProjectFile(); }).getParentDirectory() ==
          homes.documents.getChildFile("Exports"));

    rig.desk.open(rig.addSong("Bus"));
    rig.settle();
    CHECK(opening() == homes.newer.getChildFile("Songs"));
    CHECK(saving() == homes.documents.getChildFile("Songs/Bus.rib"));

    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(homes.documents.getChildFile("Songs/Bus.rib"));
    rig.settle();
    CHECK(opening() == homes.documents.getChildFile("Songs"));
    CHECK(saving().getParentDirectory() == homes.documents.getChildFile("Songs"));
    const auto used = homes.used(); // The next copy of the app looks there.
    REQUIRE(used.size() == 1);
    CHECK(fileOf(used[0].home.folder) == homes.documents);
    CHECK(used[0].home.isOnlyOurs);
}

TEST_CASE("remembered places: two open copies in a folder that takes no files keep each other's folders in Documents")
{
    Homes homes;
    const SettingsFile file;
    homes.make(homes.newer.getChildFile("Songs"));
    auto folders = homes.in(homes.newer);
    folders.homeTakesFiles = false;
    const auto choose = [](DeskRig& rig, const juce::File& place) {
        rig.settle();
        rig.windows->choose(place);
        rig.settle();
    };
    const auto songs = homes.make(homes.documents.getChildFile("Songs/Band"));
    const auto exports = homes.make(homes.documents.getChildFile("Exports/Band"));
    {
        DeskRig one{file.open(), folders};
        DeskRig other{file.open(), folders};
        one.desk.saveAs();
        choose(one, songs.getChildFile("Bus.rib"));
        other.desk.exportProjectFile();
        choose(other, exports.getChildFile("Tram.rib"));
    }
    DeskRig next{file.open(), folders};
    next.desk.saveAs();
    next.settle();
    CHECK(next.windows->startedAt.getParentDirectory() == songs);
    next.windows->cancel();
    next.desk.exportProjectFile();
    next.settle();
    CHECK(next.windows->startedAt.getParentDirectory() == exports);
    next.windows->cancel();
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
TEST_CASE("remembered places: the folder in Documents stays the same one when a link leads to the app")
{
    Homes homes;
    homes.make(homes.documents.getChildFile("Band"));
    const auto link = homes.disk.folder.getChildFile("link");
    REQUIRE(homes.documents.createSymbolicLink(link, false));
    CHECK(SavedPlaces{realDisk(), homes.in(link)}.saved(pathTo(link.getChildFile("Band/Bus.rib"))));
    REQUIRE(homes.used().size() == 1);
    CHECK(homes.used()[0].home.isOnlyOurs); // Or else the next copy of the app would not look into every folder there.
}
#endif

TEST_CASE("remembered places: the app notes where a song was saved, but not where one was opened or exported")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    rig.desk.open(rig.addSong("Bus"));
    rig.settle();
    rig.desk.exportProjectFile();
    rig.settle();
    rig.windows->choose(homes.newer.getChildFile("Exports/Bus.rib"));
    rig.settle();
    CHECK(homes.used().empty());

    rig.edit();
    rig.saveOpenSongAs("Bus 2");
    rig.settle();
    const auto used = homes.used();
    REQUIRE(used.size() == 1);
    CHECK(fileOf(used[0].home.folder) == homes.newer);
    CHECK(used[0].isThere);
    CHECK_FALSE(used[0].home.isOnlyOurs);
}

TEST_CASE("remembered places: WAV and MP3 begin beside the app and share the last folder, which is not noted")
{
    Homes homes;
    auto settings = std::make_unique<juce::PropertySet>();
    settings->setValue("files.exportFolder", homes.make(homes.disk.folder.getChildFile("Music")).getFullPathName());
    DeskRig rig{std::move(settings), homes.in(homes.newer)};
    REQUIRE(rig.app.workspace.openSong(tune()));
    rig.settle();
    const auto askForName = [&rig](SoundFormat format) {
        rig.desk.exportSound();
        offeredBy(rig).format = format;
        rig.answer("Export");
        REQUIRE(rig.windows->isOpen());
        return rig.windows->startedAt;
    };
    CHECK(askForName(SoundFormat::wav) == homes.newer.getChildFile("Exports/Night bus.wav"));
    const auto forSam = homes.make(homes.newer.getChildFile("Exports/For Sam"));
    rig.windows->choose(forSam.getChildFile("Night bus.wav"));
    rig.settle();
    REQUIRE(rig.asked().contains("Exported"));
    rig.answer("OK");
    CHECK(askForName(SoundFormat::mp3) == forSam.getChildFile("Night bus.mp3"));
    rig.windows->cancel();
    CHECK(homes.used().empty());
}

TEST_CASE("remembered places: the app tries again when it could not note where a song was saved")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    const auto inPlaceOfTheList = homes.make(homes.in(homes.newer).usedHomes);
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    rig.desk.start(); // From now on it tries once a second.
    rig.settle();
    rig.saveOpenSongAs("Bus");
    CHECK(homes.used().empty());
    REQUIRE(inPlaceOfTheList.deleteFile());
    const auto end = juce::Time::getMillisecondCounter() + 5000;
    while (homes.used().empty() && juce::Time::getMillisecondCounter() < end) {
        juce::Thread::sleep(10);
        deliverMessages();
    }
    CHECK(homes.used().size() == 1);
}

TEST_CASE("remembered places: the app tries again before it closes when it could not note where a song was saved")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    const auto inPlaceOfTheList = homes.make(homes.in(homes.newer).usedHomes);
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    auto isClosed = false;
    const auto close = [&] {
        rig.desk.close([&] { isClosed = true; });
        rig.settle();
    };
    rig.saveOpenSongAs("Bus");
    REQUIRE(homes.used().empty());

    SUBCASE("and that works")
    {
        REQUIRE(inPlaceOfTheList.deleteFile());
        close();
        CHECK(homes.used().size() == 1);
    }
    SUBCASE("also when it saves the song only then")
    {
        rig.edit();
        close();
        REQUIRE(inPlaceOfTheList.deleteFile());
        rig.answer("Save");
        CHECK(homes.used().size() == 1);
    }
    SUBCASE("and closes also when that fails")
    {
        close();
        CHECK(homes.used().empty());
    }
    CHECK(isClosed);
}

TEST_CASE("remembered places: the app closes only after it has noted where the last song was saved")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    rig.desk.open(rig.addSong("Bus"));
    rig.settle();
    rig.edit();
    auto isClosed = false;
    std::size_t notedThen = 0;
    rig.desk.close([&] {
        isClosed = true;
        notedThen = homes.used().size();
    });
    rig.settle();
    rig.answer("Save");
    rig.settle();
    CHECK(isClosed);
    CHECK(notedThen == 1);
}

TEST_CASE("remembered places: the app says where the 8 tracks are, and notes where the song was saved before it closes")
{
    Homes homes;
    homes.make(homes.newer.getChildFile("Songs"));
    const auto inPlaceOfTheList = homes.make(homes.in(homes.newer).usedHomes);
    DeskRig rig{std::make_unique<juce::PropertySet>(), homes.in(homes.newer)};
    rig.saveOpenSongAs("Bus");
    rig.edit();
    rig.keeper->holdsSavesBack = true;
    auto isClosed = false;
    std::size_t notedThen = 0;
    rig.desk.close([&] {
        isClosed = true;
        notedThen = homes.used().size();
    });
    rig.settle();
    rig.answer("Save");
    rig.settle();
    SaveEnd end;
    end.saved = true;
    end.file = pathTo(rig.song("Bus"));
    end.oldSong = pathTo(rig.song("Bus (8 tracks)"));
    rig.keeper->endSave(end);
    rig.settle();
    CHECK(rig.askedText().contains("Bus (8 tracks).rib"));
    CHECK_FALSE(isClosed);
    CHECK(homes.used().empty());
    REQUIRE(inPlaceOfTheList.deleteFile()); // While the person reads that.
    rig.answer("OK");
    rig.settle();
    CHECK(isClosed);
    CHECK(notedThen == 1);
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
TEST_CASE("remembered places: a link that leads out of the home folder does not hide a song in the same folder")
{
    Homes homes;
    const auto songs = homes.make(homes.newer.getChildFile("Songs"));
    const auto outside = homes.disk.folder.getChildFile("Outside.rib");
    REQUIRE(outside.replaceWithText("a song"));
    const auto link = songs.getChildFile("Link.rib");
    REQUIRE(outside.createSymbolicLink(link, false));
    const auto inPlaceOfTheList = homes.make(homes.in(homes.newer).usedHomes);
    SavedPlaces places{realDisk(), homes.in(homes.newer)};
    CHECK_FALSE(places.saved(pathTo(songs.getChildFile("Bus.rib"))));
    places.saved(pathTo(link));
    REQUIRE(inPlaceOfTheList.deleteFile());
    CHECK(places.tryNow());
    CHECK(homes.used().size() == 1);
}

TEST_CASE("remembered places: a link that can never be noted does not keep the app from noting a song beside it")
{
    Homes homes;
    homes.giveMarkTo(homes.newer);
    const auto tram = homes.make(homes.newer.getChildFile("Band")).getChildFile("Tram.rib");
    REQUIRE(tram.replaceWithText("a song"));
    const auto songs = homes.make(homes.newer.getChildFile("Songs"));
    const auto link = songs.getChildFile("Link.rib");
    const auto anotherLink = songs.getChildFile("Another link.rib");
    REQUIRE(tram.createSymbolicLink(link, false));
    REQUIRE(tram.createSymbolicLink(anotherLink, false));
    DiskWithOthers disk;
    disk.insteadOfAppend = [&](const std::filesystem::path& file) { // The links need lines of their own there.
        return file.parent_path() == pathTo(homes.newer) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    SavedPlaces places{disk, homes.in(homes.newer)};
    CHECK_FALSE(places.saved(pathTo(link)));
    CHECK_FALSE(places.saved(pathTo(anotherLink)));
    CHECK_FALSE(places.saved(pathTo(songs.getChildFile("Bus.rib"))));
    CHECK_FALSE(places.tryNow());
    CHECK(homes.used().size() == 1);
}
#endif

TEST_CASE("remembered places: a place that cannot be noted does not keep the app from noting others")
{
    Homes homes;
    homes.giveMarkTo(homes.newer);
    auto folders = homes.in(homes.newer);
    const auto tram = homes.make(homes.newer.getChildFile("Band")).getChildFile("Tram.rib");
    auto bus = homes.make(homes.newer.getChildFile("Songs")).getChildFile("Bus.rib"); // It needs no line of its own.
    DiskWithOthers disk;
    const auto isIn = [](const juce::File& home, const std::filesystem::path& file) {
        return file.parent_path() == pathTo(home) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    disk.insteadOfAppend = [&](const std::filesystem::path& file) { return isIn(homes.newer, file); };
    std::chrono::milliseconds longTry = std::chrono::minutes{1};
    SUBCASE("in the same home folder") {}
    SUBCASE("in the same home folder, and its drive is slow")
    {
        longTry = std::chrono::milliseconds{0};
    }
    SUBCASE("in Documents")
    {
        folders.homeTakesFiles = false;
        bus = homes.make(homes.documents.getChildFile("Songs")).getChildFile("Bus.rib");
    }
    SavedPlaces places{disk, folders, longTry};
    CHECK_FALSE(places.saved(pathTo(tram)));
    CHECK_FALSE(places.saved(pathTo(bus)));
    const auto isSlow = longTry == std::chrono::milliseconds{0};
    CHECK(homes.used().size() == (isSlow ? 0 : 1)); // Another one on a slow drive waits for the next try.
    CHECK_FALSE(places.tryNow());                   // As when the app closes.
    CHECK(homes.used().size() == 1);
    disk.insteadOfAppend = {};
    CHECK(places.tryNow());
    CHECK(places.tryWhenDue());
}

TEST_CASE("remembered places: after each failure, the app waits longer before it tries again to note a place")
{
    Homes homes;
    const auto song = homes.make(homes.newer.getChildFile("Songs")).getChildFile("Bus.rib");
    const auto inPlaceOfTheList = homes.make(homes.in(homes.newer).usedHomes);
    DiskWithOthers disk;
    auto reads = 0;
    disk.beforeRead = [&](const std::filesystem::path& file) -> std::optional<DiskResult> {
        reads += file == pathTo(inPlaceOfTheList) ? 1 : 0;
        return std::nullopt;
    };
    SavedPlaces places{disk, homes.in(homes.newer)};
    std::vector<int> triedAfter;
    const auto wait = [&](int calls) {
        for (auto call = 1; call <= calls; ++call) {
            reads = 0;
            CHECK_FALSE(places.tryWhenDue());
            if (reads > 0)
                triedAfter.push_back(call);
        }
    };
    CHECK_FALSE(places.saved(pathTo(song)));
    const auto readsOfEachTry = std::exchange(reads, 0);
    REQUIRE(readsOfEachTry > 0);
    CHECK_FALSE(places.saved(pathTo(song.getSiblingFile("Tram.rib"))));
    CHECK_FALSE(places.saved(pathTo(song.getSiblingFile("Band/Tram.rib"))));
    CHECK(reads == 3 * readsOfEachTry); // One try for each folder that waits, at each call.
    wait(200);
    CHECK(triedAfter == std::vector{8, 24, 56, 120, 184});

    REQUIRE(inPlaceOfTheList.deleteFile());
    CHECK(places.tryNow());
    reads = 0;
    CHECK(places.tryWhenDue());
    CHECK(reads == 0);
    CHECK(homes.used().size() == 1);
}

TEST_CASE("remembered places: the app tries again when it could not note where a sound was saved")
{
    SoundsRig rig;
    rig.folders.home = rig.disk.folder;
    rig.folders.usedHomes = rig.disk.folder.getChildFile("Places/used-homes");
    rig.restart();
    REQUIRE(rig.folders.usedHomes.createDirectory().wasOk()); // In the place of the file.
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    const auto used = [&] { return usedFoldersIn(rig.folders.usedHomes).size(); };
    CHECK(used() == 0);
    REQUIRE(rig.folders.usedHomes.deleteFile());
    SUBCASE("while it runs")
    {
        for (auto call = 0; call < 2; ++call) { // After the first failure, it leaves out one.
            CHECK(used() == 0);
            rig.own->tryAgainNow();
            rig.settle();
        }
    }
    SUBCASE("before it closes")
    {
        auto mayClose = false;
        rig.own->finish([&](bool may) { mayClose = may; });
        rig.settle();
        CHECK(mayClose);
    }
    CHECK(used() == 1);
}

TEST_CASE("remembered places: without folders beside the app, nothing is written but the settings")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.settle();
    CHECK(rig.disk.folder.findChildFiles(juce::File::findFiles, true, "*.txt").isEmpty());
    CHECK_FALSE(rig.disk.folder.getChildFile("Places").exists());
}

} // namespace iconsequence::test
