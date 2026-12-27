#include "TwoCopies.h"
#include "files/Paths.h"
#include "files/SongFolders.h"

namespace iconsequence::test {

namespace {
// What one copy of the app knows about the folders of songs. Each new one is a start.
struct Remembering {
    Remembering(const TwoCopies& itsCopies, const AppFolders& folders) : copies(itsCopies), list(realDisk(), folders)
    {
        look();
    }
    Remembering(const TwoCopies& itsCopies, const juce::File& home) : Remembering(itsCopies, itsCopies.in(home)) {}

    void look()
    {
        list.lookAgain();
        wait();
    }
    void use(const juce::String& folder)
    {
        const auto place = copies.disk.folder.getChildFile(folder);
        REQUIRE(place.createDirectory().wasOk());
        list.used(place.getChildFile("Bus.rib"));
        wait();
    }
    void wait() const
    {
        while (list.isWorking()) {
            deliverMessages();
            juce::Thread::sleep(1);
        }
    }

    // Such as "Music/Band, App 2/Old".
    juce::String shown() const
    {
        juce::StringArray names;
        for (const auto& folder : list.newestFirst())
            names.add(fileOf(folder).getRelativePathFrom(copies.disk.folder).replaceCharacter('\\', '/'));
        return names.joinIntoString(", ");
    }

    const TwoCopies& copies;
    SongFolders list;
};

AppFolders asOnMac(const TwoCopies& copies)
{
    auto folders = copies.in(copies.newer);
    folders.home = juce::File{};
    folders.homeInDocuments = juce::File{};
    return folders;
}
} // namespace

TEST_CASE("folders of songs: under the account of another person, its list is neither shown nor changed")
{
    const TwoCopies copies;
    auto folders = copies.in(copies.newer);
    Remembering{copies, folders}.use("Private");
    const auto noted = folders.usedHomes.loadFileAsString();
    REQUIRE(noted.isNotEmpty());
    folders.found.isOnOtherAccount = true;
    Remembering app{copies, folders};
    CHECK(app.shown().isEmpty());
    app.use("Music/Band");
    app.look();
    CHECK(app.shown() == "Music/Band");
    CHECK(folders.usedHomes.loadFileAsString() == noted);
}

TEST_CASE("folders of songs: those that were used are there at the next start, the last one first")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    SUBCASE("on Windows") {}
    SUBCASE("on a Mac")
    {
        folders = asOnMac(copies);
    }
    int changes = 0;
    {
        Remembering app{copies, folders};
        CHECK(app.shown().isEmpty());
        app.list.changed = [&] { ++changes; };
        app.use("Music/Band");
        app.use("Music/Old");
        CHECK(changes == 2);
        app.use("Music/Old");
        CHECK(changes == 2);    // Nobody has to look again.
        app.use("App 2/Songs"); // This one is in the list anyway.
        CHECK(app.shown() == "Music/Old, Music/Band");
        app.use("Music/Band");
        CHECK(app.shown() == "Music/Band, Music/Old");
    }
    CHECK(Remembering{copies, folders}.shown() == "Music/Band, Music/Old");
}

TEST_CASE("folders of songs: one in the home folder counts from there, also when that is another one by now")
{
    TwoCopies copies;
    {
        Remembering app{copies, copies.older};
        app.use("App 1/Songs/Old");
        app.use("App 1/Band");
        app.use("App 1");
        CHECK(app.shown() == "App 1, App 1/Band, App 1/Songs/Old");
    }
    // It was moved, or this is the next copy of the app. What the old one has stays out of the list.
    CHECK(Remembering{copies, copies.newer}.shown() == "App 2, App 2/Band, App 2/Songs/Old");
}

TEST_CASE("folders of songs: one in the home folder of another copy counts only for the copy that used it")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus"); // Leaves a note there.
    {
        Remembering app{copies, copies.newer};
        CHECK(app.shown().isEmpty());
        app.use("App 1/Songs");
        app.use("Documents/App/Songs"); // Has no note.
        app.use("Music/Band");
    }
    CHECK(Remembering{copies, copies.newer}.shown() == "Music/Band, Documents/App/Songs, App 1/Songs");
    CHECK(Remembering{copies, copies.disk.folder.getChildFile("App 3")}.shown() == "Music/Band");
}

#if !JUCE_WINDOWS // Creating links on Windows requires extra privileges.
TEST_CASE("folders of songs: a Documents link keeps the folder private to the copy that used it")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    REQUIRE(folders.homeInDocuments.createDirectory().wasOk());
    const auto documents = fileOf(realDisk().resolved(pathTo(folders.homeInDocuments)));
    const auto link = copies.disk.folder.getChildFile("Linked Documents");
    REQUIRE(documents.createSymbolicLink(link, false));
    auto used = documents.getChildFile("Band");
    SUBCASE("Documents is known by the link and the folder is used by its real name")
    {
        folders.homeInDocuments = link;
    }
    SUBCASE("Documents is known by its real name and the folder is used through the link")
    {
        folders.homeInDocuments = documents;
        used = link.getChildFile("Band");
    }

    Remembering{copies, folders}.use(used.getFullPathName());
    CHECK(Remembering{copies, folders}.list.newestFirst() == std::vector{pathTo(used)});
    auto other = copies.in(copies.older);
    other.homeInDocuments = folders.homeInDocuments;
    CHECK(Remembering{copies, other}.list.newestFirst().empty());
}
#endif

TEST_CASE("folders of songs: when the home folder takes no files, those in Documents belong to this copy as well")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    {
        Remembering app{copies, folders};
        app.use("App 2/Old");
        app.use("Documents/App/Band");
        app.use("Documents/App/Songs"); // Both Songs folders are in the list anyway.
    }
    const auto shown = Remembering{copies, folders}.shown();
    CHECK(shown.contains("Documents/App/Band"));
    CHECK(shown.contains("App 2/Old"));
    CHECK_FALSE(shown.contains("Songs"));
}

TEST_CASE("folders of songs: only the last fifty count")
{
    TwoCopies copies;
    {
        Remembering app{copies, copies.newer};
        for (int folder = 1; folder <= 52; ++folder)
            app.use("Music/" + juce::String(folder));
        CHECK(app.list.newestFirst().size() == 50);
        CHECK(app.shown().startsWith("Music/52, Music/51, "));
    }
    Remembering next{copies, copies.newer};
    CHECK(next.list.newestFirst().size() == 50);
    CHECK(next.shown().endsWith(", Music/4, Music/3"));
}

TEST_CASE("folders of songs: one that cannot be noted counts until the app closes, and is noted as soon as it can be")
{
    TwoCopies copies;
    const auto list = copies.in(copies.newer).usedHomes;
    REQUIRE(list.createDirectory().wasOk()); // In the place of the file.
    {
        Remembering app{copies, copies.newer};
        app.use("Music/Band");
        app.use("Music/Old");
        app.look();
        CHECK(app.shown() == "Music/Old, Music/Band");
        CHECK(Remembering{copies, copies.newer}.shown().isEmpty());

        REQUIRE(list.deleteFile());
        app.look();
    }
    CHECK(Remembering{copies, copies.newer}.shown() == "Music/Old, Music/Band");
}

TEST_CASE("folders of songs: they do not say that a home folder is in use, and the home folders are not among them")
{
    TwoCopies copies;
    const auto used = [&] { return UsedFolders{realDisk(), pathTo(copies.in(copies.newer).usedHomes)}.newestFirst(); };
    Remembering{copies, copies.newer}.use("App 2/Band");
    REQUIRE(used());
    CHECK(used()->empty());
    CHECK_FALSE(copies.newer.getChildFile("about-this-folder.txt").exists()); // Nothing was saved there.

    copies.saveInOlder("Bus", "bus");
    copies.saveInNewer("Tram", "tram");
    CHECK(used()->size() == 2);
    CHECK(Remembering{copies, copies.newer}.shown() == "App 2/Band");
}

TEST_CASE("folders of songs: those that the home folder itself knows count as well")
{
    TwoCopies copies;
    const auto home = homeOf(realDisk(), copies.in(copies.newer));
    for (const auto* folder : {"Band", "Sounds/Drums"}) { // On another computer, with the home folder on a stick.
        const auto song = copies.newer.getChildFile(folder).getChildFile("Bus.rib");
        DeskRig::putOnDisk(song, "bus");
        REQUIRE(UsedFolders{realDisk(), pathTo(copies.disk.folder.getChildFile("Another computer/used-homes"))}.savedIn(
            home, pathTo(song)));
    }
    CHECK(Remembering{copies, copies.newer}.shown() == "App 2/Band");
}

} // namespace iconsequence::test
