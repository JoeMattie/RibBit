#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/HomeFolder.h"
#include "files/Paths.h"

using namespace iconsequence;

namespace {
// With a short name, because the length of a path matters here.
struct ShortFolder {
    ShortFolder() { REQUIRE(folder.createDirectory()); }
    ~ShortFolder() { folder.deleteRecursively(); }
    ShortFolder(const ShortFolder&) = delete;
    ShortFolder& operator=(const ShortFolder&) = delete;

    const juce::File folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("home-" + juce::Uuid{}.toString().substring(0, 8));
};

// RibBit on Windows, as if all of it were in one folder. The real temporary folder is somewhere else in the system.
struct Computer {
    Computer()
    {
        for (const auto& folder : {app, temporary})
            REQUIRE(folder.createDirectory());
        putLicences(app);
    }

    static void putLicences(const juce::File& folder)
    {
        for (const auto* name : {"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"})
            REQUIRE(folder.getChildFile(name).replaceWithText("a licence"));
    }

    HomeFolder home() { return homeOf(app); }

    HomeFolder homeOf(const juce::File& folder)
    {
        return homeFolderFor(disk, {.isOnWindows = isOnWindows,
                                    .app = pathTo(folder),
                                    .temporary = pathTo(temporary),
                                    .documents = pathTo(documents)});
    }

    void checkThatItIsBesideTheApp()
    {
        const auto found = home();
        CHECK(found.folder == pathTo(app));
        CHECK_FALSE(found.whyDocuments);
    }

    void checkThatItIsInDocuments(WhyDocuments why) { checkThatItIsInDocuments(home(), why); }

    void checkThatItIsInDocuments(const HomeFolder& found, WhyDocuments why)
    {
        CHECK(found.folder == pathTo(documents));
        CHECK(found.whyDocuments == why);
    }

    ShortFolder root;
    juce::File app = root.folder.getChildFile("Music/RibBit");
    juce::File temporary = root.folder.getChildFile("Local/Temp");
    juce::File documents = root.folder.getChildFile("Documents/RibBit");
    test::DiskWithOthers disk;
    bool isOnWindows = true;
};
} // namespace

TEST_CASE("the home folder is the one of the unpacked app, and looking for it leaves nothing there")
{
    Computer computer;
    const auto before = computer.root.folder.findChildFiles(juce::File::findFilesAndDirectories, true);
    computer.checkThatItIsBesideTheApp();
    CHECK(computer.root.folder.findChildFiles(juce::File::findFilesAndDirectories, true) == before);
}

TEST_CASE("an app that was unpacked straight into Documents has the songs beside it that are there already")
{
    Computer computer;
    computer.app = computer.documents;
    REQUIRE(computer.documents.getChildFile("Songs").createDirectory());
    Computer::putLicences(computer.app);
    computer.checkThatItIsBesideTheApp();
    // Whoever brings songs over from Documents has to see that this is the same folder, however its name is written.
    CHECK(computer.disk.isSameFile(computer.home().folder, pathTo(computer.documents) / ".." / "RibBit") == true);
}

TEST_CASE("only Windows has the home folder beside the app")
{
    Computer computer;
    computer.isOnWindows = false;
    computer.checkThatItIsInDocuments(WhyDocuments::notOnWindows);
}

TEST_CASE("an app that was started inside its zip has its home folder in Documents")
{
    Computer computer;
    for (const auto* place : {"", "RibBit", "Temp1_RibBit-0.1.0-Windows.zip/RibBit", "7zO0123/RibBit/deeper"}) {
        CAPTURE(place);
        const auto unpacked = computer.temporary.getChildFile(place);
        REQUIRE(unpacked.createDirectory());
        Computer::putLicences(unpacked); // Some unpackers bring all files.
        computer.checkThatItIsInDocuments(computer.homeOf(unpacked), WhyDocuments::insideZip);
    }

    SUBCASE("also if songs are there")
    {
        const auto unpacked = computer.temporary.getChildFile("RibBit");
        REQUIRE(unpacked.getChildFile("Songs").createDirectory());
        computer.checkThatItIsInDocuments(computer.homeOf(unpacked), WhyDocuments::insideZip);
    }
    SUBCASE("but a folder beside the temporary one is no zip, however its name begins")
    {
        computer.app = computer.temporary.getSiblingFile("Temporary/RibBit");
        REQUIRE(computer.app.createDirectory());
        Computer::putLicences(computer.app);
        computer.checkThatItIsBesideTheApp();
    }
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
TEST_CASE("a link does not hide that the app was started inside its zip")
{
    Computer computer;
    const auto unpacked = computer.temporary.getChildFile("RibBit");
    REQUIRE(unpacked.createDirectory());
    Computer::putLicences(unpacked);

    const auto link = computer.root.folder.getChildFile("link");
    SUBCASE("to the app")
    {
        REQUIRE(unpacked.createSymbolicLink(link, false));
        computer.checkThatItIsInDocuments(computer.homeOf(link), WhyDocuments::insideZip);
    }
    SUBCASE("to the folder for temporary files")
    {
        REQUIRE(computer.temporary.createSymbolicLink(link, false));
        computer.temporary = link;
        computer.checkThatItIsInDocuments(computer.homeOf(unpacked), WhyDocuments::insideZip);
    }
}
#endif

TEST_CASE("a program without the other files of its zip has its home folder in Documents")
{
    Computer computer;
    for (const auto* name : {"LICENSE.txt", "NOTICE.txt"}) {
        REQUIRE(computer.app.getChildFile(name).deleteFile());
        computer.checkThatItIsBesideTheApp(); // One of them is enough.
    }
    REQUIRE(computer.app.getChildFile("THIRD-PARTY-NOTICES.txt").deleteFile());
    computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);

    SUBCASE("unless the person's folders are there, because then somebody has only tidied up")
    {
        for (const auto* name : {"Songs", "Exports", "Sounds"}) {
            CAPTURE(name);
            const auto theirs = computer.app.getChildFile(name);
            REQUIRE(theirs.createDirectory());
            computer.checkThatItIsBesideTheApp();
            REQUIRE(theirs.deleteFile());
        }
    }
}

TEST_CASE("a path that leaves no room for the names of songs sends the home folder to Documents")
{
    Computer computer;
    constexpr int longestHome = 141;
    const auto lettersLeft = longestHome - computer.root.folder.getFullPathName().length() - 1;
    REQUIRE(lettersLeft > 0);
    for (const auto isTooLong : {false, true}) {
        computer.app =
            computer.root.folder.getChildFile(juce::String::repeatedString("a", lettersLeft + (isTooLong ? 1 : 0)));
        REQUIRE(computer.app.createDirectory());
        Computer::putLicences(computer.app);
        isTooLong ? computer.checkThatItIsInDocuments(WhyDocuments::pathTooLong) : computer.checkThatItIsBesideTheApp();
    }
}

TEST_CASE("a folder that refuses files sends the home folder to Documents")
{
    Computer computer;
    const auto songs = computer.app.getChildFile("Songs");
    std::vector<juce::File> locked;
    computer.disk.insteadOfMakeFile = [&](const std::filesystem::path& file) -> std::optional<DiskResult> {
        const auto isLocked = std::ranges::find(locked, fileOf(file.parent_path())) != locked.end();
        return isLocked ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };

    SUBCASE("the one of the app")
    {
        locked = {computer.app};
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    SUBCASE("only the songs, such as those that an administrator has made")
    {
        REQUIRE(songs.createDirectory());
        locked = {songs};
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    SUBCASE("but not when all the person's own folders are there and take files")
    {
        for (const auto* name : {"Songs", "Exports", "Sounds"})
            REQUIRE(computer.app.getChildFile(name).createDirectory());
        locked = {computer.app};
        computer.checkThatItIsBesideTheApp();
    }
    SUBCASE("a file has the name of a folder")
    {
        REQUIRE(songs.replaceWithText("no folder"));
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
}

TEST_CASE("a full drive stays the home of its songs")
{
    Computer computer;
    computer.disk.insteadOfMakeFile = [](const auto&) { return DiskResult::full; };
    computer.checkThatItIsBesideTheApp();
}

TEST_CASE("the home folder is not switched on yet: songs, exports and sounds stay in Documents")
{
    const auto now = AppFolders::ofThisUser();
    const auto inDocuments = AppFolders::in(HomeFolder::inDocuments());
    CHECK(now.songs == inDocuments.songs);
    CHECK(now.exports == inDocuments.exports);
    CHECK(now.sounds == inDocuments.sounds);
    CHECK(now.recovery == inDocuments.recovery);
    CHECK(now.saves == inDocuments.saves);
}
