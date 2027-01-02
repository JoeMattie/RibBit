#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/HomeFolder.h"
#include "files/Paths.h"
#include "files/SongTemplate.h"

#include <map>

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

constexpr std::array licences{"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"};

// Whoever has one of these beside the app has songs, own sounds or presets there.
constexpr std::array theirFiles{"Songs/Bus.rib",         "Songs/2026/Bus.RIB",       "Sounds/Alfa.bit",
                                "Sounds/Leads/Alfa.bit", "Effects/Delay/Deep.pedal", "Effects/Delay/Live/Far.pedal"};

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
        for (const auto* name : licences)
            REQUIRE(folder.getChildFile(name).replaceWithText("a licence"));
    }

    HomeFolder home() { return homeOf(app); }

    HomeFolder homeOf(const juce::File& folder)
    {
        passed = {};
        return homeFolderFor(disk, placeOf(folder),
                             {.now = [this] { return std::chrono::steady_clock::time_point{passed}; },
                              .wait =
                                  [this](std::chrono::milliseconds time) {
                                      passed += time;
                                      duringWait();
                                  }});
    }

    PlaceOfApp placeOf(const juce::File& folder) const
    {
        return {.isOnWindows = isOnWindows,
                .app = pathTo(folder),
                .temporary = pathTo(temporary),
                .programs = {pathTo(programs), pathTo(olderPrograms)},
                .documents = pathTo(documents),
                .rights = rights,
                .isOtherAdministrator = [this] {
                    ++timesAskedForAccount;
                    return isOtherAdministrator;
                }};
    }

    // From now on, these folders take no new files.
    void lock(const std::vector<juce::File>& folders)
    {
        disk.insteadOfMakeFile = [folders](const std::filesystem::path& file) {
            const auto isLocked = std::ranges::find(folders, fileOf(file.parent_path())) != folders.end();
            return isLocked ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
    }

    void putFile(const juce::String& name) const
    {
        const auto file = app.getChildFile(name);
        REQUIRE(file.getParentDirectory().createDirectory());
        REQUIRE(file.replaceWithText("something"));
    }

    void removeLicences() const
    {
        for (const auto* name : licences)
            REQUIRE(app.getChildFile(name).deleteFile());
    }

    void checkThatItIsBesideTheApp()
    {
        const auto found = home();
        CHECK(found.folder == pathTo(app));
        CHECK_FALSE(found.whyDocuments);
        CHECK(found.canWrite);
    }

    void checkThatItIsBesideTheAppButTakesNoFiles()
    {
        const auto found = home();
        CHECK(found.folder == pathTo(app));
        CHECK_FALSE(found.whyDocuments);
        CHECK_FALSE(found.canWrite);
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
    juce::File programs = root.folder.getChildFile("Program Files");
    juce::File olderPrograms = root.folder.getChildFile("Program Files (x86)");
    juce::File documents = root.folder.getChildFile("Documents/RibBit");
    test::DiskWithOthers disk;
    bool isOnWindows = true;
    Rights rights = Rights::smaller;
    bool isOtherAdministrator = false;
    mutable int timesAskedForAccount = 0;
    std::chrono::milliseconds passed{}; // On the clock of the test.
    std::function<void()> duringWait = [] {};
};
} // namespace

TEST_CASE("A portable home with only the original starter still counts as a new copy")
{
    Computer computer;
    computer.checkThatItIsBesideTheApp();
    const auto folders = AppFolders::in(pathTo(computer.app));
    ensureShippedTemplate(computer.disk, folders);
    const auto file = shippedTemplateFile(folders);
    REQUIRE(file.existsAsFile());
    computer.removeLicences();

    SUBCASE("unchanged")
    {
        computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
        return;
    }
    SUBCASE("changed")
    {
        REQUIRE(file.replaceWithText("custom"));
    }
    SUBCASE("unreadable")
    {
        computer.disk.beforeRead = [](const auto&) { return std::optional{DiskResult::notAllowed}; };
    }
    SUBCASE("only in the cloud")
    {
        computer.disk.isInCloud = [](const auto&) { return true; };
    }
    SUBCASE("a second copy inside a subfolder")
    {
        const auto sub = file.getSiblingFile("Band");
        REQUIRE(sub.createDirectory());
        REQUIRE(file.copyFileTo(sub.getChildFile("_template.rib")));
    }
    computer.checkThatItIsBesideTheApp();
}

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

    SUBCASE("also if songs are there, because somebody can zip the whole folder, and this one does not last")
    {
        computer.app = computer.temporary.getChildFile("RibBit");
        CHECK_FALSE(computer.home().leavesSongs);
        computer.putFile("Songs/Bus.rib");
        computer.checkThatItIsInDocuments(WhyDocuments::insideZip);
        CHECK(computer.home().leavesSongs); // The person has to be told.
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

TEST_CASE("when nobody can tell where temporary files are, a new copy has its home folder in Documents")
{
    Computer computer;
    computer.disk.cannotCompare = [&](const auto& path) { return path == pathTo(computer.temporary); };
    computer.checkThatItIsInDocuments(WhyDocuments::maybeInsideZip);

    SUBCASE("but songs beside the app count, because no zip brings any")
    {
        computer.putFile("Songs/Bus.rib");
        computer.checkThatItIsBesideTheApp();
    }
}

TEST_CASE("when the system names no folder for temporary files, nobody can tell either")
{
    Computer computer;
    computer.temporary = juce::File{};
    computer.checkThatItIsInDocuments(WhyDocuments::maybeInsideZip);
}

TEST_CASE("a whole drive for temporary files is no zip, because it has other things on it, too")
{
    Computer computer;
    computer.temporary = fileOf(pathTo(computer.app).root_path());
    computer.checkThatItIsBesideTheApp();
#if !JUCE_WINDOWS // There it needs a drive of its own, as in HomeFolderStartTest.cpp.
    const auto link = computer.root.folder.getChildFile("Drive");
    REQUIRE(computer.temporary.createSymbolicLink(link, false));
    computer.temporary = link;
    computer.checkThatItIsBesideTheApp();
#endif
}

TEST_CASE("a drive whose folders cannot be compared is not the one for temporary files")
{
    Computer computer;
    // Some network drives are like that, whichever name a folder has.
    const auto drive = textOf(computer.disk.resolved(pathTo(computer.root.folder.getChildFile("Music"))));
    computer.disk.cannotCompare = [&](const auto& path) {
        return textOf(computer.disk.resolved(path)).starts_with(drive);
    };
    computer.checkThatItIsBesideTheApp();
}

TEST_CASE("without a folder for temporary files, the app is not in it")
{
    Computer computer;
    REQUIRE(computer.temporary.deleteRecursively());
    computer.checkThatItIsBesideTheApp();
}

TEST_CASE("a new copy without one of the licence texts of its zip has its home folder in Documents")
{
    Computer computer;
    for (const auto* name : licences) {
        CAPTURE(name);
        REQUIRE(computer.app.getChildFile(name).deleteFile());
        computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
        Computer::putLicences(computer.app);
    }
}

TEST_CASE("files of others beside a program that was dragged out of its zip do not make that its home folder")
{
    Computer computer;
    computer.removeLicences();
    for (const auto* name : {"LICENSE.txt", "Songs/Bus.mp3", "Sounds/Horn.wav", "Exports/Bus.wav"})
        computer.putFile(name);
    computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
}

TEST_CASE("a new copy among the programs of Windows has its home folder in Documents, also when it can write there")
{
    Computer computer;
    for (const auto& programs : {computer.programs, computer.olderPrograms})
        for (const auto* place : {"RibBit", "Music/RibBit"}) {
            CAPTURE(place);
            computer.app = programs.getChildFile(place);
            REQUIRE(computer.app.createDirectory());
            Computer::putLicences(computer.app);
            computer.checkThatItIsInDocuments(WhyDocuments::amongPrograms);
            for (const auto* folder : {"Songs", "Exports", "Sounds"}) // As somebody can make them by hand.
                REQUIRE(computer.app.getChildFile(folder).createDirectory());
            computer.checkThatItIsInDocuments(WhyDocuments::amongPrograms);
        }

    SUBCASE("but songs that are there count")
    {
        computer.putFile("Songs/Bus.rib");
        computer.checkThatItIsBesideTheApp();
    }
    SUBCASE("a folder with a name like that is not one of them")
    {
        computer.app = computer.root.folder.getChildFile("Program Files of mine/RibBit");
        REQUIRE(computer.app.createDirectory());
        Computer::putLicences(computer.app);
        computer.checkThatItIsBesideTheApp();
    }
    SUBCASE("nothing is among them when the system does not name them")
    {
        computer.programs = computer.olderPrograms = juce::File{};
        computer.checkThatItIsBesideTheApp();
    }
}

TEST_CASE("a path that leaves no room for the names of songs sends the home folder of a new copy to Documents")
{
    Computer computer;
    constexpr int longestHome = 141;
    const auto root = fileOf(computer.disk.resolved(pathTo(computer.root.folder)));
    const auto lettersLeft = longestHome - root.getFullPathName().length() - 1;
    REQUIRE(lettersLeft > 0);
    for (const auto isTooLong : {false, true}) {
        computer.app = root.getChildFile(juce::String::repeatedString("a", lettersLeft + (isTooLong ? 1 : 0)));
        REQUIRE(computer.app.createDirectory());
        Computer::putLicences(computer.app);
        isTooLong ? computer.checkThatItIsInDocuments(WhyDocuments::pathTooLong) : computer.checkThatItIsBesideTheApp();
    }

#if !JUCE_WINDOWS // Only an administrator can make links there.
    SUBCASE("also when the app was started by a shorter name of the same folder")
    {
        const auto link = root.getChildFile("link");
        REQUIRE(computer.app.createSymbolicLink(link, false));
        computer.app = link;
        computer.checkThatItIsInDocuments(WhyDocuments::pathTooLong);
    }

    SUBCASE("also when the app was started by a longer name of a folder that leaves room")
    {
        const auto shorter = root.getChildFile("a");
        REQUIRE(shorter.createDirectory());
        Computer::putLicences(shorter);
        const auto link = root.getChildFile(juce::String::repeatedString("l", lettersLeft + 1));
        REQUIRE(shorter.createSymbolicLink(link, false));
        computer.app = shorter;
        computer.checkThatItIsBesideTheApp();
        computer.app = link;
        computer.checkThatItIsInDocuments(WhyDocuments::pathTooLong);
    }
#endif
}

TEST_CASE("a start with Run as administrator makes no new home folder beside the app and does not try to write there")
{
    Computer computer;
    computer.rights = Rights::raised;
    computer.disk.beforeMakeFile = [](const auto&) { FAIL("it tried"); };
    computer.checkThatItIsInDocuments(WhyDocuments::asAdministrator);
    computer.disk.beforeMakeFile = {};

    SUBCASE("but one that is there counts")
    {
        computer.putFile("Songs/Bus.rib");
        computer.checkThatItIsBesideTheApp();
    }
    SUBCASE("a reason that also counts for usual starts comes first")
    {
        computer.removeLicences();
        computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
    }
}

TEST_CASE("whoever has only one set of rights, or rights that Windows does not tell, starts as usual")
{
    Computer computer;
    for (const auto rights : {Rights::onlyOneSet, Rights::unknown}) {
        computer.rights = rights;
        computer.checkThatItIsBesideTheApp();
    }
}

TEST_CASE(
    "the app of another administrator makes no new home folder, and the person has to know whose Documents it uses")
{
    Computer computer;
    CHECK_FALSE(computer.home().isOfOtherPerson);
    computer.rights = Rights::raised;
    computer.checkThatItIsInDocuments(WhyDocuments::asAdministrator);
    CHECK_FALSE(computer.home().isOfOtherPerson); // Whoever types no other password stays in their own Documents.
    computer.isOtherAdministrator = true;
    for (const auto rights : {Rights::raised, Rights::onlyOneSet}) { // The second one after the built-in Administrator.
        computer.rights = rights;
        computer.checkThatItIsInDocuments(WhyDocuments::asAdministrator);
        CHECK(computer.home().isOfOtherPerson);
        CHECK(computer.home().isOnOtherAccount);
    }
    SUBCASE("also for another reason")
    {
        computer.removeLicences();
        computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
        CHECK(computer.home().isOfOtherPerson);
    }
    SUBCASE("but songs beside the app are there for everybody")
    {
        computer.putFile("Songs/Bus.rib");
        computer.checkThatItIsBesideTheApp();
        CHECK_FALSE(computer.home().isOfOtherPerson);
        CHECK(computer.home().isOnOtherAccount); // The spare copies are not for everybody.
        CHECK_FALSE(computer.home().isLasting());
        computer.lock({computer.app});
        computer.checkThatItIsBesideTheAppButTakesNoFiles();
        CHECK(computer.home().isOfOtherPerson); // New songs go into these Documents.
        CHECK(computer.home().isOnOtherAccount);
    }
}

TEST_CASE("the app asks for the account only when it matters, because another computer may have to answer")
{
    Computer computer;
    computer.home();
    CHECK(computer.timesAskedForAccount == 1);
    computer.removeLicences();
    computer.home();
    CHECK(computer.timesAskedForAccount == 2);
    computer.putFile("Songs/Bus.rib");
    computer.home();
    CHECK(computer.timesAskedForAccount == 3);
    computer.isOnWindows = false;
    computer.home();
    CHECK(computer.timesAskedForAccount == 3);

    Computer ofOtherPerson;
    ofOtherPerson.isOtherAdministrator = true;
    CHECK(ofOtherPerson.home().isOfOtherPerson);
    CHECK(ofOtherPerson.timesAskedForAccount == 1); // Although the answer is needed twice.
}

TEST_CASE("songs of other copies of the app may only come to a home folder that the next start finds as well")
{
    using Why = WhyDocuments;
    CHECK(HomeFolder{}.isLasting());
    CHECK_FALSE(HomeFolder{.canWrite = false}.isLasting());
    for (const auto why : {Why::maybeInsideZip, Why::withoutItsFiles, Why::amongPrograms, Why::pathTooLong,
                           Why::cannotWrite, Why::notOnWindows}) {
        CHECK(HomeFolder{.whyDocuments = why}.isLasting());
        CHECK_FALSE(HomeFolder{.whyDocuments = why, .isOnOtherAccount = true}.isLasting());
    }
    CHECK_FALSE(HomeFolder{.whyDocuments = Why::insideZip}.isLasting());
    CHECK_FALSE(HomeFolder{.whyDocuments = Why::asAdministrator}.isLasting());
}

TEST_CASE("the person is told the reason that has to go first")
{
    Computer computer;
    const auto shortName = computer.app;
    computer.app = computer.temporary.getChildFile("Programs").getChildFile(juce::String::repeatedString("a", 150));
    REQUIRE(computer.app.createDirectory());
    computer.programs = computer.app.getParentDirectory();
    computer.rights = Rights::raised;
    computer.lock({computer.app, shortName});

    computer.checkThatItIsInDocuments(WhyDocuments::insideZip);
    computer.temporary = juce::File{};
    computer.checkThatItIsInDocuments(WhyDocuments::maybeInsideZip);
    computer.temporary = computer.root.folder.getChildFile("not there");
    computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
    Computer::putLicences(computer.app);
    computer.checkThatItIsInDocuments(WhyDocuments::amongPrograms);
    computer.programs = computer.olderPrograms;
    computer.checkThatItIsInDocuments(WhyDocuments::pathTooLong);
    computer.app = shortName;
    computer.checkThatItIsInDocuments(WhyDocuments::asAdministrator);
    computer.rights = Rights::smaller;
    computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    computer.lock({});
    computer.checkThatItIsBesideTheApp();
}

TEST_CASE("usual starts and those with Run as administrator find the songs of each other, whichever comes first")
{
    for (const auto isEmptyFolderThere : {false, true})
        for (const auto everybodyCanWrite : {true, false})
            for (const auto first : {Rights::raised, Rights::smaller}) {
                CAPTURE(isEmptyFolderThere);
                CAPTURE(everybodyCanWrite);
                CAPTURE(first == Rights::raised);
                Computer computer;
                if (isEmptyFolderThere) // As a cancelled window for a file name leaves it.
                    REQUIRE(computer.app.getChildFile("Songs").createDirectory());
                juce::StringArray saved;
                for (const auto* song : {"First", "Second", "Third"}) {
                    const auto isRaised = (saved.size() % 2 == 0) == (first == Rights::raised);
                    computer.rights = isRaised ? Rights::raised : Rights::smaller;
                    computer.lock(isRaised || everybodyCanWrite
                                      ? std::vector<juce::File>{}
                                      : std::vector{computer.app, computer.app.getChildFile("Songs")});
                    const auto home = computer.home();
                    CHECK(home.canWrite);

                    // In place of BringOver, which brings the songs from Documents when there is no Songs folder here,
                    // or an empty one.
                    const auto songs = fileOf(home.folder).getChildFile("Songs");
                    const auto inDocuments = computer.documents.getChildFile("Songs");
                    const auto isEmpty = songs.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0;
                    if (isEmpty && inDocuments.exists())
                        REQUIRE(inDocuments.copyDirectoryTo(songs));

                    for (const auto& each : saved)
                        CHECK(songs.getChildFile(each + ".rib").existsAsFile());
                    REQUIRE(songs.createDirectory());
                    REQUIRE(songs.getChildFile(juce::String{song} + ".rib").replaceWithText("a song"));
                    saved.add(song);
                }
            }
}

TEST_CASE("a folder that refuses files sends the home folder of a new copy to Documents")
{
    Computer computer;
    const auto songs = computer.app.getChildFile("Songs");

    SUBCASE("the one of the app")
    {
        computer.lock({computer.app});
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    SUBCASE("also when an administrator started it there once, which made empty folders")
    {
        for (const auto* name : {"Songs", "Exports", "Sounds"})
            REQUIRE(computer.app.getChildFile(name).createDirectory());
        computer.lock({computer.app, songs, computer.app.getChildFile("Exports"), computer.app.getChildFile("Sounds")});
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    SUBCASE("only an empty folder for songs")
    {
        REQUIRE(songs.createDirectory());
        computer.lock({songs});
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    SUBCASE("a file has the name of a folder")
    {
        REQUIRE(songs.replaceWithText("no folder"));
        computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    }
    CHECK(computer.passed == std::chrono::seconds{1}); // It tries that long.
}

TEST_CASE("a drive that takes its time to refuse files does not make the start much longer")
{
    Computer computer;
    computer.disk.insteadOfMakeFile = [&](const auto&) {
        computer.passed += std::chrono::milliseconds{700};
        return DiskResult::unreachable;
    };
    computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    CHECK(computer.passed < std::chrono::seconds{2});
}

TEST_CASE("the folder of the app has to take files also when the person's own folders do, because the note goes there")
{
    Computer computer;
    for (const auto* name : {"Songs", "Exports", "Sounds"})
        REQUIRE(computer.app.getChildFile(name).createDirectory());
    computer.lock({computer.app});
    computer.checkThatItIsInDocuments(WhyDocuments::cannotWrite);
    computer.putFile("Songs/Bus.rib");
    computer.checkThatItIsBesideTheAppButTakesNoFiles();
}

TEST_CASE("no folder has to take a file twice, because a virus scanner can still hold the last one")
{
    Computer computer;
    std::map<std::filesystem::path, int> tries;
    auto isBusy = std::filesystem::path{};
    computer.disk.insteadOfMakeFile = [&](const auto& file) {
        const auto folder = file.parent_path();
        ++tries[folder];
        return folder == isBusy ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    const auto app = pathTo(computer.app);
    SUBCASE("the home folder for all three that are missing")
    {
        computer.checkThatItIsBesideTheApp();
        CHECK(tries == decltype(tries){{app, 1}});
    }
    SUBCASE("the others while one is busy")
    {
        isBusy = app / "Sounds";
        for (const auto* name : {"Exports", "Sounds"})
            REQUIRE(computer.app.getChildFile(name).createDirectory());
        computer.duringWait = [&] { isBusy.clear(); };
        computer.checkThatItIsBesideTheApp();
        CHECK(tries == decltype(tries){{app, 1}, {app / "Exports", 1}, {app / "Sounds", 2}});
    }
}

TEST_CASE("a folder that is only busy for a moment is tried again")
{
    Computer computer;
    using enum DiskResult;
    for (const auto trouble : {missing, notAllowed, inUse, unreachable, failed}) {
        CAPTURE(static_cast<int>(trouble));
        auto isBusy = true;
        computer.disk.insteadOfMakeFile = [&](const auto&) { return isBusy ? std::optional{trouble} : std::nullopt; };
        computer.duringWait = [&] { isBusy = computer.passed < std::chrono::milliseconds{700}; };
        computer.checkThatItIsBesideTheApp();
        CHECK(computer.passed < std::chrono::seconds{1});
    }
}

TEST_CASE("songs, own sounds and presets beside the app always count, so that they never seem to be gone")
{
    for (const auto* name : theirFiles) {
        CAPTURE(name);
        Computer computer;
        computer.putFile(name);

        const auto folder = juce::String{name}.upToFirstOccurrenceOf("/", false, false);
        computer.lock({computer.app, computer.app.getChildFile(folder)});
        computer.checkThatItIsBesideTheAppButTakesNoFiles();
        CHECK(computer.passed == std::chrono::seconds{1});
        computer.lock({});

        const auto deeper = computer.app.getSiblingFile(juce::String::repeatedString("a", 150));
        REQUIRE(computer.app.copyDirectoryTo(deeper));
        computer.app = deeper;
        computer.checkThatItIsBesideTheApp();

        computer.removeLicences();
        computer.checkThatItIsBesideTheApp();
    }
}

TEST_CASE("a folder for songs that cannot be read counts as one with songs")
{
    Computer computer;
    const auto songs = computer.app.getChildFile("Songs");
    REQUIRE(songs.createDirectory());
    computer.lock({computer.app, songs});
    const auto refuse = [&](const auto& folder) {
        return folder == pathTo(songs) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    SUBCASE("its files")
    {
        computer.disk.insteadOfList = refuse;
    }
    SUBCASE("only the folders in it")
    {
        computer.disk.insteadOfListFolders = refuse;
    }
    SUBCASE("only the links in it")
    {
        computer.disk.insteadOfListLinks = [&](const auto& folder, auto&) { return refuse(folder); };
    }
    computer.checkThatItIsBesideTheAppButTakesNoFiles();
}

TEST_CASE("links to a drive that is out count as songs, because nobody can tell what is behind them")
{
    struct Link {
        const char* folder;
        const char* name;
        bool counts = true;
    };
    for (const auto& link :
         {Link{"Songs", "Bus.rib"}, Link{"Songs", "Band"}, Link{"Songs/2026", "Bus.rib"}, Link{"Sounds", "Alfa.bit"},
          Link{"Sounds", "Leads"}, Link{"Sounds/Leads", "Alfa.bit"}, Link{"Songs/2026", "Band", false},
          Link{"Exports", "Bus.rib", false}, Link{"Effects/Delay", "Live"}, Link{"Effects/Delay/Live", "Far.pedal"},
          Link{"Effects/Delay/Live", "Band", false}}) {
        CAPTURE(link.folder);
        CAPTURE(link.name);
        Computer computer;
        computer.removeLicences(); // Only work of a person keeps the home folder of this copy beside it.
        const auto folder = computer.app.getChildFile(link.folder);
        REQUIRE(folder.createDirectory());
        computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);

        computer.disk.insteadOfListLinks = [&](const auto& listed, auto& names) {
            if (listed != pathTo(folder))
                return std::optional<DiskResult>{};
            names = {link.name};
            return std::optional{DiskResult::done};
        };
        if (link.counts)
            computer.checkThatItIsBesideTheApp();
        else
            computer.checkThatItIsInDocuments(WhyDocuments::withoutItsFiles);
    }
}

TEST_CASE("a file with the name of the test file does not keep the app from trying")
{
    Computer computer;
    const auto left = computer.app.getChildFile("RibBit write test.tmp");
    SUBCASE("one that a crash left behind, also if another program holds it, which takes long to find out")
    {
        REQUIRE(left.create());
        computer.disk.beforeRemoveOurs = [&](const auto&) {
            computer.passed += std::chrono::seconds{2};
            return DiskResult::inUse;
        };
    }
    SUBCASE("one of a person")
    {
        REQUIRE(left.replaceWithText("notes of a person"));
    }
    computer.checkThatItIsBesideTheApp();
    CHECK(computer.passed == std::chrono::seconds{0});
    CHECK(left.exists());
}

TEST_CASE("what crashes left behind while the app tried to write goes later, but never a file with something in it")
{
    Computer computer;
    juce::StringArray names; // All that it can try.
    computer.disk.insteadOfMakeFile = [&](const auto& file) {
        names.addIfNotAlreadyThere(fileOf(file).getFileName());
        return DiskResult::taken;
    };
    computer.home();
    REQUIRE(names.size() > 1);
    for (const auto* folder : {"", "Songs", "Exports", "Sounds", "Effects"})
        for (const auto& name : names) {
            REQUIRE(computer.app.getChildFile(folder).createDirectory());
            REQUIRE(computer.app.getChildFile(folder).getChildFile(name).create());
        }
    const auto notes = computer.app.getChildFile("Songs").getChildFile(names[0]);
    REQUIRE(notes.replaceWithText("notes of a person"));

    removeLeftTries(computer.disk, computer.placeOf(computer.app));
    const auto files = computer.app.findChildFiles(juce::File::findFiles, true, "*.tmp");
    REQUIRE(files.size() == 1);
    CHECK(files[0] == notes);
    CHECK(notes.loadFileAsString() == "notes of a person");
}

TEST_CASE("nobody looks for files left behind where the app has not tried to write")
{
    Computer computer;
    computer.disk.beforeRemoveOurs = [](const auto&) -> std::optional<DiskResult> {
        FAIL("it looked");
        return {};
    };
    SUBCASE("on a Mac, also in the folder of the app")
    {
        computer.isOnWindows = false;
    }
    SUBCASE("when the system does not tell the folder of the app")
    {
        computer.app = juce::File{};
    }
    removeLeftTries(computer.disk, computer.placeOf(computer.app));
}

TEST_CASE("a full drive stays the home of its songs")
{
    Computer computer;
    computer.disk.insteadOfMakeFile = [](const auto&) { return DiskResult::full; };
    computer.checkThatItIsBesideTheApp();
}

TEST_CASE("songs, exports and sounds are in the home folder")
{
    Computer computer;
    const auto folders = [&] { return AppFolders::forApp(computer.disk, computer.placeOf(computer.app)); };
    const auto checkThatTheyAreIn = [](const AppFolders& found, const juce::File& home) {
        CHECK(found.songs == home.getChildFile("Songs"));
        CHECK(found.exports == home.getChildFile("Exports"));
        CHECK(found.sounds == home.getChildFile("Sounds"));
    };
    SUBCASE("beside the app")
    {
        const auto found = folders();
        checkThatTheyAreIn(found, computer.app);
        CHECK(found.home == computer.app);
        CHECK(found.homeInDocuments == computer.documents);
        CHECK(found.homeTakesFiles);
        for (const auto& ours : {found.recovery, found.saves, found.usedHomes, found.spareSongs})
            CHECK_FALSE(ours.isAChildOf(computer.root.folder));
        CHECK(found.usedHomes.getParentDirectory() != found.spareSongs);
    }
    SUBCASE("beside an app that takes no new files")
    {
        computer.putFile("Songs/Bus.rib");
        computer.lock({computer.app});
        const auto found = folders();
        checkThatTheyAreIn(found, computer.app);
        CHECK_FALSE(found.homeTakesFiles);
    }
    SUBCASE("in Documents for another reason, which the person hears")
    {
        computer.removeLicences();
        const auto found = folders();
        checkThatTheyAreIn(found, computer.documents);
        CHECK(found.home == computer.documents);
        CHECK(found.found.whyDocuments == WhyDocuments::withoutItsFiles);
        CHECK(found.found.app == pathTo(computer.app));
    }
    SUBCASE("in Documents on a Mac, where nothing else is new")
    {
        computer.isOnWindows = false;
        const auto found = folders();
        checkThatTheyAreIn(found, computer.documents);
        CHECK(found.home == juce::File{});
        CHECK(found.homeTakesFiles);
    }
#if !JUCE_WINDOWS
    // A Mac makes a folder there as soon as somebody asks, and only Windows needs to know.
    CHECK(PlaceOfApp::ofThisApp().temporary.empty());
    CHECK(AppFolders::ofThisUser().songs == fileOf(HomeFolder::inDocuments()).getChildFile("Songs"));
#endif
}
