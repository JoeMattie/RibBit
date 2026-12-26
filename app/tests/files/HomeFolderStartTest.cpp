#include "FileToDelete.h"
#include "files/HomeFolder.h"
#include "files/Paths.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/SongFile.h"

#include <array>
#include <cstdlib>
#include <iostream>

// Only for Windows. These start a copy of this program from places where a person can put RibBit.exe, and the copy
// answers where its home folder is. What each place means is tested on every system in HomeFolderTest.cpp.

using namespace iconsequence;

namespace {
const juce::String answerVariable = "ICONSEQUENCE_TEST_ANSWER";
const juce::String rightsVariable = "ICONSEQUENCE_TEST_RIGHTS"; // Empty for the real ones.

juce::File thisProgram()
{
    return juce::File::getSpecialLocation(juce::File::currentExecutableFile);
}

juce::String inWords(std::optional<WhyDocuments> why)
{
    if (!why)
        return "beside the app";
    switch (*why) {
    case WhyDocuments::notOnWindows:
        return "not on Windows";
    case WhyDocuments::insideZip:
        return "inside the zip";
    case WhyDocuments::maybeInsideZip:
        return "maybe inside the zip";
    case WhyDocuments::withoutItsFiles:
        return "without its files";
    case WhyDocuments::amongPrograms:
        return "among the programs";
    case WhyDocuments::pathTooLong:
        return "path too long";
    case WhyDocuments::asAdministrator:
        return "as administrator";
    case WhyDocuments::cannotWrite:
        return "cannot write";
    }
    return {};
}

void run(const juce::StringArray& command)
{
    juce::ChildProcess process;
    REQUIRE(process.start(command));
    const auto said = process.readAllProcessOutput();
    INFO(command.joinIntoString(" ") << ": " << said);
    REQUIRE(process.waitForProcessToFinish(30'000)); // It can say its last word a moment before it ends.
    REQUIRE(process.getExitCode() == 0);
}

// Not among the temporary files, as this program itself.
struct Folder {
    explicit Folder(const juce::File& around = thisProgram().getParentDirectory())
        : place(around.getChildFile("home-" + juce::Uuid{}.toString().substring(0, 8)))
    {
        REQUIRE(place.createDirectory());
    }
    ~Folder() { place.deleteRecursively(); }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    const juce::File place;
};

void unpackInto(const juce::File& folder)
{
    REQUIRE(folder.createDirectory());
    REQUIRE(thisProgram().copyFileTo(folder.getChildFile("RibBit.exe")));
    for (const auto* licence : {"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"})
        REQUIRE(folder.getChildFile(licence).replaceWithText("a licence"));
}

struct Answer {
    juce::String folder;
    juce::String why;
    juce::String songs; // Where the app keeps them.
};

// By default as in a usual start, whatever rights the computer gives to the tests.
Answer startFrom(const juce::File& folder, const juce::String& rights = "smaller")
{
    const test::TemporaryFolder notes;
    const auto file = notes.folder.getChildFile("answer.txt");
    REQUIRE(_putenv_s(answerVariable.toRawUTF8(), file.getFullPathName().toRawUTF8()) == 0);
    REQUIRE(_putenv_s(rightsVariable.toRawUTF8(), rights.toRawUTF8()) == 0);
    run({folder.getChildFile("RibBit.exe").getFullPathName(), "--no-skip",
         "--test-case=this copy answers where its home folder is"});
    juce::StringArray lines;
    file.readLines(lines);
    REQUIRE(lines.size() >= 3);
    return {.folder = lines[0], .why = lines[1], .songs = lines[2]};
}

juce::String homeInDocuments()
{
    return fileOf(HomeFolder::inDocuments()).getFullPathName();
}

void checkThatItIsBesideTheApp(const juce::File& folder, const juce::String& why = "beside the app")
{
    const auto answer = startFrom(folder);
    CHECK(answer.why == why);
    CHECK(answer.folder == folder.getFullPathName());
    CHECK(answer.songs == folder.getChildFile("Songs").getFullPathName());
}

void checkThatItIsInDocuments(const juce::File& folder, const juce::String& why)
{
    const auto answer = startFrom(folder);
    CHECK(answer.why == why);
    CHECK(answer.folder == homeInDocuments());
    CHECK(answer.songs == homeInDocuments() + "\\Songs");
}

juce::String freeLetter()
{
    for (const auto* each : {"R:", "S:", "T:", "U:", "V:", "W:"})
        if (!juce::File{juce::String{each} + "\\"}.exists())
            return each;
    FAIL("no letter is free");
    return {};
}

// Another letter for the drive, as when a stick is put in again. For Windows it is a drive of its own.
class OtherLetter {
public:
    explicit OtherLetter(const juce::File& folder) { run({"subst", letter, folder.getFullPathName()}); }
    ~OtherLetter()
    {
        juce::ChildProcess process;
        process.start(juce::StringArray{"subst", letter, "/D"});
        process.waitForProcessToFinish(10'000);
    }
    OtherLetter(const OtherLetter&) = delete;
    OtherLetter& operator=(const OtherLetter&) = delete;

    juce::File drive() const { return juce::File{letter + "\\"}; }

private:
    const juce::String letter = freeLetter();
};

// A drive of its own, with the file system of most sticks. Only an administrator can make one.
class Stick {
public:
    // In two parts, so that the drive goes again also when making it fails halfway.
    Stick() : Stick(freeLetter())
    {
        diskpart({"create vdisk file=\"" + image() + "\" maximum=300 type=expandable", select(), "attach vdisk",
                  "create partition primary", "format fs=fat32 quick", "assign letter=" + letter.substring(0, 1)});
        REQUIRE(drive.isDirectory());
    }
    ~Stick()
    {
        juce::ChildProcess process;
        process.start(juce::StringArray{"diskpart", "/s", script({select(), "detach vdisk"})});
        process.waitForProcessToFinish(20'000);
    }
    Stick(const Stick&) = delete;
    Stick& operator=(const Stick&) = delete;

private:
    explicit Stick(const juce::String& usedLetter) : letter(usedLetter) {}

    juce::String image() const { return folder.place.getChildFile("stick.vhd").getFullPathName(); }
    juce::String select() const { return "select vdisk file=\"" + image() + "\""; }

    juce::String script(const juce::StringArray& lines) const
    {
        const auto file = folder.place.getChildFile("script.txt");
        file.replaceWithText(lines.joinIntoString("\r\n"));
        return file.getFullPathName();
    }
    void diskpart(const juce::StringArray& lines) const { run({"diskpart", "/s", script(lines)}); }

    const Folder folder;
    const juce::String letter;

public:
    const juce::File drive{letter + "\\"};
};
} // namespace

TEST_CASE("this copy answers where its home folder is" * doctest::skip())
{
    const juce::File answer{juce::SystemStats::getEnvironmentVariable(answerVariable, {})};
    const auto rights = juce::SystemStats::getEnvironmentVariable(rightsVariable, {});
    auto place = PlaceOfApp::ofThisApp();
    place.rights = rights == "raised" ? Rights::raised : Rights::smaller;
    place.isOtherAdministrator = [] { return false; };
    const auto folders = rights.isEmpty() ? AppFolders::ofThisUser() : AppFolders::forApp(realDisk(), place);
    const auto& home = folders.found;
    juce::StringArray lines{fileOf(home.folder).getFullPathName(),
                            inWords(home.whyDocuments) + (home.canWrite ? "" : ", but it takes no files"),
                            folders.songs.getFullPathName()};
    REQUIRE(answer.replaceWithText(lines.joinIntoString("\n")));
}

TEST_CASE("an unpacked app has its home folder beside it, also after the folder has moved")
{
    const Folder folder;
    const auto before = folder.place.getChildFile("RibBit");
    const auto after = folder.place.getChildFile(juce::CharPointer_UTF8{"Moved \xc3\xa9"});
    unpackInto(before);
    checkThatItIsBesideTheApp(before);
    REQUIRE(before.moveFileTo(after));
    checkThatItIsBesideTheApp(after);
}

TEST_CASE("an app that was started with Run as administrator has its home folder in Documents")
{
    const Folder folder;
    unpackInto(folder.place);
    CHECK(startFrom(folder.place, "raised").why == "as administrator");

    // Nobody can press that here. But the log can tell what Windows answers.
    const auto rights = rightsOfThisApp();
    const std::array names{"unknown", "only one set", "the smaller set", "the raised set"};
    std::cout << "Found out: the rights of this program are " << names[static_cast<std::size_t>(rights)] << std::endl;
    CHECK(rights != Rights::unknown);
    // Never the names of the accounts.
    const auto isSame = isAccountOfSession();
    std::cout << "Found out: the accounts of this program and of the session are: "
              << (!isSame   ? "no answer"
                  : *isSame ? "same"
                            : "different")
              << std::endl;
    const auto isUsual = rights != Rights::raised && !isRunByOtherAdministrator();
    CHECK(startFrom(folder.place, {}).why == (isUsual ? "beside the app" : "as administrator"));
}

TEST_CASE("an app in the folder for temporary files has its home folder in Documents")
{
    const test::TemporaryFolder temporary; // With its long name. On the computers of GitHub, Windows gives a short one.
    const auto unpacked = temporary.folder.getChildFile("RibBit");
    unpackInto(unpacked);
    checkThatItIsInDocuments(unpacked, "inside the zip");

    const OtherLetter letter{temporary.folder};
    checkThatItIsInDocuments(letter.drive().getChildFile("RibBit"), "inside the zip");
}

TEST_CASE("a whole drive for temporary files is no zip, but a letter for the folder with them is that folder")
{
    const auto why = [](const juce::File& app, const juce::File& temporary) {
        const PlaceOfApp place{.isOnWindows = true,
                               .app = pathTo(app),
                               .temporary = pathTo(temporary),
                               .documents = HomeFolder::inDocuments()};
        return inWords(homeFolderFor(realDisk(), place).whyDocuments);
    };
    const Folder folder;
    const auto unpacked = folder.place.getChildFile("RibBit");
    unpackInto(unpacked);
    const OtherLetter letter{folder.place};
    CHECK(why(unpacked, letter.drive()) == "inside the zip");
    CHECK(why(letter.drive().getChildFile("RibBit"), letter.drive()) == "inside the zip");
    if (!test::isAtGitHub()) {
        MESSAGE("A drive of its own is not tested, because only an administrator can make one");
        return;
    }
    const Stick stick;
    unpackInto(stick.drive.getChildFile("RibBit"));
    CHECK(why(stick.drive.getChildFile("RibBit"), stick.drive) == "beside the app");
    CHECK(why(unpacked, stick.drive) == "beside the app");
}

TEST_CASE("the home folder comes along when its drive gets another letter")
{
    const Folder folder;
    unpackInto(folder.place.getChildFile("RibBit"));
    const OtherLetter letter{folder.place};
    checkThatItIsBesideTheApp(letter.drive().getChildFile("RibBit"));
}

TEST_CASE("an app in a folder where nobody may write has its home folder in Documents")
{
    const Folder folder;
    const auto app = folder.place.getChildFile("RibBit");
    unpackInto(app);
    const juce::String everyone = "*S-1-1-0";
    run({"icacls", app.getFullPathName(), "/deny", everyone + ":(WD,AD)"});
    checkThatItIsInDocuments(app, "cannot write");
    run({"icacls", app.getFullPathName(), "/remove:d", everyone});

    const auto songs = app.getChildFile("Songs");
    REQUIRE(songs.createDirectory());
    REQUIRE(songs.getChildFile("Bus.rib").replaceWithText("a song"));
    run({"icacls", app.getFullPathName(), "/deny", everyone + ":(OI)(CI)(WD,AD)"});
    checkThatItIsBesideTheApp(app, "beside the app, but it takes no files");
    run({"icacls", app.getFullPathName(), "/remove:d", everyone});
    checkThatItIsBesideTheApp(app);
}

TEST_CASE("an app among the programs of Windows has its home folder in Documents, also when it can write there")
{
    if (!test::isAtGitHub()) {
        MESSAGE("Not tested, because only an administrator can put files there");
        return;
    }
    for (const auto where : {juce::File::globalApplicationsDirectory, juce::File::globalApplicationsDirectoryX86}) {
        const Folder folder{juce::File::getSpecialLocation(where)};
        const auto app = folder.place.getChildFile("RibBit");
        unpackInto(app);
        checkThatItIsInDocuments(app, "among the programs");
        const auto songs = app.getChildFile("Songs");
        REQUIRE(songs.createDirectory());
        REQUIRE(songs.getChildFile("Bus.rib").replaceWithText("a song"));
        checkThatItIsBesideTheApp(app);
    }
}

TEST_CASE("an app with a very long path has its home folder in Documents")
{
    const Folder folder;
    const auto letters = 150 - folder.place.getFullPathName().length();
    REQUIRE(letters > 0);
    const auto app = folder.place.getChildFile(juce::String::repeatedString("a", letters));
    unpackInto(app);
    checkThatItIsInDocuments(app, "path too long");
}

TEST_CASE("the longest home folder takes a song with the longest name")
{
    const Folder folder;
    const auto letters = 141 - folder.place.getFullPathName().length() - 1;
    REQUIRE(letters > 0);
    const auto app = folder.place.getChildFile(juce::String::repeatedString("a", letters));
    unpackInto(app);
    checkThatItIsBesideTheApp(app);

    // Each of these characters counts twice in Windows, so the path has more than 260.
    const auto name =
        fileNameFor(juce::String::repeatedString(juce::CharPointer_UTF8{"\xf0\x9f\x90\xb8"}, 100).toStdString());
    const auto songs = pathTo(AppFolders::in(pathTo(app)).songs);
    const auto song = songs / pathOf(name + ".rib");
    REQUIRE(song.native().size() > 300);
    REQUIRE(realDisk().makeFolder(songs) == DiskResult::done);
    CHECK(writeNewFile(realDisk(), song, "a song") == DiskResult::done);
    const auto listed = listSongs(realDisk(), songs);
    REQUIRE(listed);
    REQUIRE(listed.value().size() == 1);
    CHECK(listed.value().front().file == song);
    std::string content;
    CHECK(realDisk().read(song, 100, content) == DiskResult::done);
    CHECK(content == "a song");
    CHECK(realDisk().remove(song) == DiskResult::done); // JUCE cannot delete such a long name.
}

TEST_CASE("a stick has the home folder beside the app, also when the app is not in a folder")
{
    if (!test::isAtGitHub()) {
        MESSAGE("Not tested, because only an administrator can make a drive");
        return;
    }
    const Stick stick;
    unpackInto(stick.drive.getChildFile("RibBit"));
    checkThatItIsBesideTheApp(stick.drive.getChildFile("RibBit"));

    // For Windows, "R:" is not the drive but the folder there that somebody was in last.
    const auto elsewhere = stick.drive.getChildFile("elsewhere");
    REQUIRE(elsewhere.createDirectory());
    unpackInto(stick.drive);
    const auto before = juce::File::getCurrentWorkingDirectory();
    REQUIRE(elsewhere.setAsCurrentWorkingDirectory());
    checkThatItIsBesideTheApp(stick.drive);
    REQUIRE(before.setAsCurrentWorkingDirectory());
}
