#include "TwoCopies.h"
#include "files/Paths.h"
#include "files/SongList.h"

namespace iconsequence::test {

namespace {
// One start of the app. The songs that it saves are really there, so that the list can find them.
struct WithList : Started {
    WithList(const TwoCopies& itsCopies, const AppFolders& itsFolders)
        : Started(itsCopies, itsFolders), copies(itsCopies)
    {
        realRecycleBin = [this](const juce::File& file) {
            recycled.push_back(file);
            return file.deleteFile();
        };
        look();
    }

    void look()
    {
        desk.lookForSongs(); // As when somebody opens the window.
        settle();
    }
    void saveAs(const juce::String& path)
    {
        const auto song = file(path);
        edit();
        desk.saveAs();
        settle();
        putOnDisk(song, path);
        windows->choose(song);
        settle();
        REQUIRE(desk.file() == song);
    }
    void open(const juce::String& path)
    {
        const auto song = file(path);
        putOnDisk(song, path);
        keeper->files.insert_or_assign(pathTo(song), ReadSong{songCalled("A song"), {}, {}});
        desk.open(song);
        settle();
        REQUIRE(desk.file() == song);
    }

    void openThatIsThere(const juce::String& path)
    {
        const auto song = file(path);
        REQUIRE(song.existsAsFile());
        keeper->files.insert_or_assign(pathTo(song), ReadSong{songCalled("A song"), {}, {}});
        desk.open(song); // With Open other.
        settle();
        REQUIRE(desk.file() == song);
    }

    juce::File file(const juce::String& path) const { return copies.disk.folder.getChildFile(path + ".rib"); }
    // By their names, because all of them are new. Such as "App 2/Songs/Bus, Music/Band/Tram".
    juce::String shown()
    {
        juce::StringArray names;
        for (const auto& song : app.songFinder.songs())
            names.add(fileOf(song.file)
                          .getRelativePathFrom(copies.disk.folder)
                          .replaceCharacter('\\', '/')
                          .upToLastOccurrenceOf(".", false, false));
        names.sort(false);
        return names.joinIntoString(", ");
    }

    const TwoCopies& copies;
};
} // namespace

TEST_CASE("the list shows the songs of each folder in which somebody has saved or opened one, also after a restart")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    SUBCASE("on Windows") {}
    SUBCASE("on a Mac")
    {
        folders.home = juce::File{};
        folders.homeInDocuments = juce::File{};
    }
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "bus");
    DeskRig::putOnDisk(copies.disk.folder.getChildFile("Music/Band/Older.rib"), "older");
    DeskRig::putOnDisk(copies.disk.folder.getChildFile("Music/Never used/Car.rib"), "car");
    {
        WithList rig{copies, folders};
        CHECK(rig.shown() == "App 2/Songs/Bus");
        rig.saveAs("Music/Band/Tram");
        CHECK(rig.shown() == "App 2/Songs/Bus, Music/Band/Older, Music/Band/Tram");
        rig.open("Downloads/Ferry");
        CHECK(rig.shown() == "App 2/Songs/Bus, Downloads/Ferry, Music/Band/Older, Music/Band/Tram");
    }
    WithList rig{copies, folders};
    CHECK(rig.shown() == "App 2/Songs/Bus, Downloads/Ferry, Music/Band/Older, Music/Band/Tram");
}

TEST_CASE("an export does not bring its folder into the list")
{
    TwoCopies copies;
    WithList rig{copies, copies.in(copies.newer)};
    rig.desk.exportProjectFile();
    rig.settle();
    DeskRig::putOnDisk(rig.file("To send/Bus"), "bus");
    rig.windows->choose(rig.file("To send/Bus"));
    rig.settle();
    rig.look();
    CHECK(rig.shown().isEmpty());
}

TEST_CASE("songs that come from another copy of the app are in the list, whatever folder they were in")
{
    TwoCopies copies;
    {
        WithList rig{copies, copies.in(copies.older)};
        for (const auto* path : {"App 1/Songs/Bus", "App 1/Songs/Old/Tram", "App 1/Band/Ferry"})
            rig.saveAs(path);
    }
    WithList rig{copies, copies.in(copies.newer)};
    CHECK(rig.asked() == "Brought over 3 songs.");
    CHECK(rig.shown() == "App 2/Band/Ferry, App 2/Songs/Bus, App 2/Songs/Old/Tram");
}

TEST_CASE("when the app takes no songs beside it, the list shows those there and in Documents")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "bus");
    copies.putIntoDocuments("Songs/Tram.rib", "tram");
    WithList rig{copies, folders};
    CHECK(rig.shown() == "App 2/Songs/Bus, Documents/App/Songs/Tram");
    for (const auto& song : rig.app.songFinder.songs())
        CHECK(song.isInSongsFolder == (fileOf(song.file) == rig.file("App 2/Songs/Bus")));
}

#if !JUCE_WINDOWS
TEST_CASE("the list says that the Songs folder cannot be read, also when it shows songs of other folders")
{
    TwoCopies copies;
    WithList rig{copies, copies.in(copies.newer)};
    rig.saveAs("Music/Band/Tram");
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    SongList list{rig.desk, rig.app.songFinder};
    list.onChoose = [] {};
    list.setSize(400, 300);
    const auto heightOfRows = [&] {
        rig.look();
        list.refresh();
        return list.getChildComponent(0)->getHeight();
    };
    CHECK(heightOfRows() == 300);
    CHECK(list.textAboutUnreadable().isEmpty());

    std::filesystem::permissions(pathTo(rig.folders.songs), std::filesystem::perms::none);
    CHECK(heightOfRows() < 300);
    CHECK(rig.shown() == "Music/Band/Tram");
    CHECK(list.textAboutUnreadable().endsWith(rig.folders.songs.getFullPathName()));
    CHECK(list.getChildComponent(0)->getDescription() == list.textAboutUnreadable()); // For a screen reader.
    std::filesystem::permissions(pathTo(rig.folders.songs), std::filesystem::perms::owner_all);
    CHECK(heightOfRows() == 300);
}
#endif

TEST_CASE("a song that was deleted in the folder of another copy is in no later question, and its copy stays")
{
    TwoCopies copies;
    for (const auto* name : {"Bus", "Tram"})
        copies.saveInOlder(name, name);
    const auto folders = copies.in(copies.newer);
    auto wasBrought = true;
    SUBCASE("when the songs were brought over") {}
    SUBCASE("when they were left there")
    {
        wasBrought = false;
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Car.rib"), "car");
    }
    {
        WithList rig{copies, folders};
        rig.answer(wasBrought ? "OK" : "Leave them there");
        if (!wasBrought)
            rig.answer("OK"); // The app has said where they are.
        CHECK_FALSE(rig.shown().contains("App 1"));
        rig.openThatIsThere("App 1/Songs/Bus");
        CHECK(rig.shown().startsWith("App 1/Songs/Bus, App 1/Songs/Tram, App 2/Songs/"));

        const auto kept = copies.kept();
        const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
        const auto tram = rig.file("App 1/Songs/Tram");
        rig.askToDelete(tram);
        CHECK(rig.askedText().contains("spare copy"));
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{tram});
        CHECK_FALSE(rig.shown().contains("App 1/Songs/Tram"));
        CHECK(rig.shown().contains("App 2/Songs/Tram") == wasBrought);
        CHECK(copies.kept() == kept);
        CHECK(copies.songsPutAside() == juce::StringArray{"Tram"});
        CHECK(copies.row() == row); // Nobody has gone back to that copy.
        CHECK(copies.rowOfCopies() == rowOfCopies);
    }
    const WithList rig{copies, folders};
    CAPTURE(rig.askedText());
    CHECK(rig.asked().isEmpty());
    CHECK(copies.kept().contains("Tram"));
}

TEST_CASE("a song that was deleted in the folder of another copy is still offered from the folder of this one")
{
    TwoCopies copies;
    for (const auto* name : {"Bus", "Tram"})
        copies.saveInNewer(name, name);
    for (const auto* name : {"Bus", "Tram"}) // Somebody has gone back to the older one since then.
        copies.saveInOlder(name, name);
    {
        WithList rig{copies, copies.in(copies.newer)};
        REQUIRE(rig.asked().isEmpty());
        rig.openThatIsThere("App 1/Songs/Bus");
        rig.askToDelete(rig.file("App 1/Songs/Tram"));
        rig.answer("Delete");
        CHECK(rig.shown() == "App 1/Songs/Bus, App 2/Songs/Bus, App 2/Songs/Tram");
    }
    REQUIRE(copies.newer.deleteRecursively());
    WithList rig{copies, copies.in(copies.disk.folder.getChildFile("App 3"))};
    if (rig.asked().startsWith("Brought over"))
        rig.answer("OK"); // Bus has come from the older one.
    CHECK(rig.asked() == "Bring back " + questions::quoted("Tram") + "?");
    CHECK(rig.askedText().contains("App 2"));
    rig.answer("Bring back");
    CHECK(rig.file("App 3/Songs/Tram").loadFileAsString() == "Tram");
}

TEST_CASE("to delete a song in the folder of a copy that is not noted here does not note that folder")
{
    TwoCopies copies;
    copies.saveInNewer("Tram", "tram");
    const auto unused = copies.disk.folder.getChildFile("App 3");
    for (const auto* name : {"Bus", "Car"})
        DeskRig::putOnDisk(unused.getChildFile("Songs").getChildFile(name).withFileExtension("rib"), name);
    REQUIRE_FALSE(giveMark(realDisk(), pathTo(unused)).empty());
    const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
    {
        WithList rig{copies, copies.in(copies.newer)};
        rig.openThatIsThere("App 3/Songs/Bus");
        rig.askToDelete(rig.file("App 3/Songs/Car"));
        rig.answer("Delete");
        CHECK(rig.shown() == "App 2/Songs/Tram, App 3/Songs/Bus");
    }
    CHECK(copies.row() == row);
    CHECK(copies.rowOfCopies() == rowOfCopies);
    CHECK(copies.kept() == juce::StringArray{"tram"});
    WithList rig{copies, copies.in(copies.newer)};
    CHECK(rig.asked().isEmpty());
    CHECK(rig.shown() == "App 2/Songs/Tram, App 3/Songs/Bus");
}

} // namespace iconsequence::test
