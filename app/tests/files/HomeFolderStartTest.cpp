#include "DeskRig.h"
#include "files/HomeFolder.h"
#include "files/Paths.h"

#include <cstdlib>

// Only for Windows. These start a copy of this program from places where a person can put RibBit.exe, and the copy
// answers where its home folder is. What each place means is tested on every system in HomeFolderTest.cpp.

using namespace iconsequence;

namespace {
const juce::String answerVariable = "ICONSEQUENCE_TEST_ANSWER";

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
    case WhyDocuments::withoutItsFiles:
        return "without its files";
    case WhyDocuments::pathTooLong:
        return "path too long";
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
    REQUIRE(process.getExitCode() == 0);
}

// Not among the temporary files, as this program itself.
struct Folder {
    Folder() { REQUIRE(place.createDirectory()); }
    ~Folder() { place.deleteRecursively(); }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    const juce::File place = thisProgram().getSiblingFile("home-" + juce::Uuid{}.toString().substring(0, 8));
};

void unpackInto(const juce::File& folder)
{
    REQUIRE(folder.createDirectory());
    REQUIRE(thisProgram().copyFileTo(folder.getChildFile("RibBit.exe")));
    REQUIRE(folder.getChildFile("LICENSE.txt").replaceWithText("a licence"));
}

struct Answer {
    juce::String folder;
    juce::String why;
};

Answer startFrom(const juce::File& folder)
{
    const test::TemporaryFolder notes;
    const auto file = notes.folder.getChildFile("answer.txt");
    REQUIRE(_putenv_s(answerVariable.toRawUTF8(), file.getFullPathName().toRawUTF8()) == 0);
    run({folder.getChildFile("RibBit.exe").getFullPathName(), "--no-skip",
         "--test-case=this copy answers where its home folder is"});
    juce::StringArray lines;
    file.readLines(lines);
    REQUIRE(lines.size() >= 2);
    return {.folder = lines[0], .why = lines[1]};
}

void checkThatItIsBesideTheApp(const juce::File& folder)
{
    const auto answer = startFrom(folder);
    CHECK(answer.why == "beside the app");
    CHECK(answer.folder == folder.getFullPathName());
}

void checkThatItIsInDocuments(const juce::File& folder, const juce::String& why)
{
    const auto answer = startFrom(folder);
    CHECK(answer.why == why);
    CHECK(answer.folder == fileOf(HomeFolder::inDocuments()).getFullPathName());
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
    static juce::String freeLetter()
    {
        for (const auto* each : {"R:", "S:", "T:", "U:", "V:", "W:"})
            if (!juce::File{juce::String{each} + "\\"}.exists())
                return each;
        FAIL("no letter is free");
        return {};
    }

    const juce::String letter = freeLetter();
};
} // namespace

TEST_CASE("this copy answers where its home folder is" * doctest::skip())
{
    const juce::File answer{juce::SystemStats::getEnvironmentVariable(answerVariable, {})};
    const auto home = HomeFolder::ofThisApp();
    REQUIRE(answer.replaceWithText(fileOf(home.folder).getFullPathName() + "\n" + inWords(home.whyDocuments) + "\n"));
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

TEST_CASE("an app in the folder for temporary files has its home folder in Documents")
{
    const test::TemporaryFolder temporary; // With its long name. On the computers of GitHub, Windows gives a short one.
    const auto unpacked = temporary.folder.getChildFile("RibBit");
    unpackInto(unpacked);
    checkThatItIsInDocuments(unpacked, "inside the zip");

    const OtherLetter letter{temporary.folder};
    checkThatItIsInDocuments(letter.drive().getChildFile("RibBit"), "inside the zip");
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
    checkThatItIsBesideTheApp(app);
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
