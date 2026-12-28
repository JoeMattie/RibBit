// Exports go to a folder that somebody has chosen in Settings.

#include "DeskRig.h"
#include "ExportRig.h"
#include "files/Paths.h"
#include "songfile/storage/FolderNote.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
const juce::String setting = "files.chosenExportFolder";
const juce::String folderIsGone = "The folder for your exports is not there.";
const juce::String cannotBeUsed = "This folder cannot be used.";

// Has to be there until the program ends, because nobody waits for the threads that use it.
test::DiskWithOthers& newDisk()
{
    static std::vector<std::unique_ptr<test::DiskWithOthers>> all;
    return *all.emplace_back(std::make_unique<test::DiskWithOthers>());
}

struct ExportsRig : DeskRig {
    explicit ExportsRig(const juce::PropertySet& settings = {}, std::optional<AppFolders> itsFolders = std::nullopt,
                        test::DiskWithOthers& usedDisk = newDisk(), int millisecondsUntilNoAnswer = 5'000)
        : DeskRig(std::make_unique<juce::PropertySet>(settings), std::move(itsFolders),
                  BrowsedDisk{.disk = usedDisk, .millisecondsUntilNoAnswer = millisecondsUntilNoAnswer}),
          chosenDisk(usedDisk)
    {
    }

    void start()
    {
        desk.start();
        settle();
    }
    juce::File make(const juce::String& name) const
    {
        const auto made = disk.folder.getChildFile(name);
        REQUIRE(made.createDirectory().wasOk());
        return made;
    }
    void openFolderWindow()
    {
        desk.chooseFolder(desk.exportFolder());
        settle();
        REQUIRE(windows->isOpen());
    }
    void choose(const juce::File& chosen)
    {
        openFolderWindow();
        windows->choose(chosen);
        settle();
    }
    // Where the window for the next export begins.
    juce::File begins()
    {
        desk.exportProjectFile();
        settle();
        REQUIRE(windows->isOpen());
        windows->cancel();
        settle();
        return windows->startedAt.getParentDirectory();
    }
    void exportTo(const juce::File& where)
    {
        desk.exportProjectFile();
        settle();
        windows->choose(where.getChildFile("Bus.rib"));
        settle();
        REQUIRE(asked().isEmpty());
    }

    test::DiskWithOthers& chosenDisk; // Only for the folder in Settings.
};
} // namespace

TEST_CASE("chosen folder: exports begin there at once and after a restart, and the usual folder comes back")
{
    ExportsRig rig;
    CHECK(rig.begins() == rig.folders.exports);
    const auto mixes = rig.make("Band/Mixes");
    rig.choose(mixes);
    CHECK(rig.windows->startedAt == rig.folders.exports); // So does the window for folders.
    CHECK(rig.asked().isEmpty());
    CHECK(rig.begins() == mixes);
    CHECK(mixes.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0); // The try has left nothing.

    ExportsRig next{rig.app.settings, rig.folders};
    next.start();
    CHECK(next.asked().isEmpty());
    CHECK(next.begins() == mixes);
    next.exportTo(mixes);
    next.desk.exportFolder().useUsual();
    CHECK(next.begins() == rig.folders.exports); // Although the last export went to the other one.
    CHECK_FALSE(next.app.settings.containsKey(setting));
}

TEST_CASE("chosen folder: WAV, MP3 and MIDI begin there as well")
{
    ExportsRig rig;
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    REQUIRE(rig.app.workspace.openSong(test::tune()));
    rig.settle();
    for (const auto format : {ExportFormat::wav, ExportFormat::mp3, ExportFormat::midi}) {
        CAPTURE(static_cast<int>(format));
        rig.desk.exportSound();
        rig.settle();
        REQUIRE(rig.desk.question() != nullptr);
        rig.desk.question()->exportOffer->choices.format = format;
        rig.answer("Export");
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->startedAt.getParentDirectory() == mixes);
        rig.windows->cancel();
        rig.settle();
    }
}

TEST_CASE("chosen folder: the last folder counts only inside it")
{
    ExportsRig rig;
    const auto elsewhere = rig.make("Desktop"), mixes = rig.make("Mixes"), live = rig.make("Mixes/Live");
    rig.exportTo(elsewhere);
    CHECK(rig.begins() == elsewhere);
    rig.choose(mixes);
    CHECK(rig.begins() == mixes);
    rig.exportTo(live);
    CHECK(rig.begins() == live);
    rig.exportTo(elsewhere);
    CHECK(rig.begins() == mixes);
    rig.exportTo(live);
    rig.choose(mixes);
    CHECK(rig.begins() == mixes); // Somebody who chooses it again wants exactly this one.
}

TEST_CASE("chosen folder: one in which the app cannot save is refused, and the choice before stays")
{
    ExportsRig rig;
    const auto before = rig.make("Before"), other = rig.make("Other");
    rig.choose(before);
    juce::String why;
    SUBCASE("it is not there")
    {
        REQUIRE(other.deleteRecursively());
        why = "The app cannot reach it.";
    }
    SUBCASE("its drive cannot save safely")
    {
        rig.chosenDisk.isSafe = false;
        why = "Files cannot be saved safely on this drive.";
    }
    SUBCASE("the app has no right to")
    {
        rig.chosenDisk.insteadOfMakeFile = [](const auto&) { return std::optional{DiskResult::notAllowed}; };
        why = "The app may not save files in it.";
    }
    rig.choose(other);
    CHECK(rig.asked() == cannotBeUsed);
    CHECK(rig.askedText().contains(other.getFullPathName()));
    CHECK(rig.askedText().contains(why));
    rig.answer("Other folder");
    CHECK(rig.windows->isOpen());
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.begins() == before);
}

TEST_CASE("chosen folder: the usual one, by any of its names, is no choice")
{
    ExportsRig rig;
    rig.choose(rig.make("Mixes"));
    REQUIRE(rig.folders.exports.createDirectory().wasOk());
    SUBCASE("its own name")
    {
        rig.choose(rig.folders.exports);
    }
    SUBCASE("a link to it")
    {
        const auto link = rig.disk.folder.getChildFile("Link");
        std::error_code error;
        std::filesystem::create_directory_symlink(pathTo(rig.folders.exports), pathTo(link), error);
        if (error) // Windows needs a right for this.
            return;
        rig.choose(link);
    }
    CHECK_FALSE(rig.app.settings.containsKey(setting));
    CHECK(rig.begins() == rig.folders.exports);
}

TEST_CASE("chosen folder: while it is gone the app says so once, uses the usual folder and makes no new one")
{
    juce::PropertySet settings;
    const test::TemporaryFolder stick;
    const auto mixes = stick.folder.getChildFile("Mixes");
    settings.setValue(setting, mixes.getFullPathName());
    ExportsRig rig{settings};
    rig.start();
    CHECK(rig.asked() == folderIsGone);
    CHECK(rig.askedText().contains(mixes.getFullPathName()));
    CHECK(rig.askedText().contains(rig.folders.exports.getFullPathName()));
    rig.answer("Try again");
    CHECK(rig.asked() == folderIsGone);

    SUBCASE("it stays away")
    {
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.begins() == rig.folders.exports);
        CHECK_FALSE(mixes.exists());
        CHECK(rig.app.settings.getValue(setting) == mixes.getFullPathName());
    }
    SUBCASE("it is back before somebody tries again")
    {
        REQUIRE(mixes.createDirectory().wasOk());
        rig.answer("Try again");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.begins() == mixes);
    }
}

TEST_CASE("chosen folder: one that goes while the app runs is not made again, and counts when it is back")
{
    ExportsRig rig;
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    REQUIRE(mixes.deleteRecursively());
    CHECK(rig.begins() == rig.folders.exports);
    CHECK_FALSE(mixes.exists());
    rig.make("Mixes");
    CHECK(rig.begins() == mixes);
}

TEST_CASE("chosen folder: a drive that does not answer holds nobody up, and counts when it does")
{
    struct Gate {
        juce::WaitableEvent mayGo{true};
        std::atomic<int> isAsked = 0;
    };
    const auto gate = std::make_shared<Gate>(); // The thread can need it for longer than this.
    auto& slow = newDisk();
    const test::TemporaryFolder stick;
    const auto mixes = stick.folder.getChildFile("Mixes");
    REQUIRE(mixes.createDirectory().wasOk());
    slow.isOut = [gate](const auto&) {
        ++gate->isAsked;
        gate->mayGo.wait();
        return false;
    };
    constexpr int millisecondsUntilNoAnswer = 50;
    const auto waitFor = [](ExportsRig& rig, const auto& isDone) {
        const auto start = juce::Time::getMillisecondCounter();
        while (!isDone() && juce::Time::getMillisecondCounter() - start < 5000) {
            rig.settle();
            juce::Thread::sleep(1);
        }
        CHECK(isDone());
    };

    SUBCASE("at the start")
    {
        juce::PropertySet settings;
        settings.setValue(setting, mixes.getFullPathName());
        ExportsRig rig{settings, std::nullopt, slow, millisecondsUntilNoAnswer};
        rig.start();
        CHECK(rig.asked() == folderIsGone);
        rig.answer("OK");
        CHECK(rig.begins() == rig.folders.exports);
        gate->mayGo.signal();
        waitFor(rig, [&] { return !rig.desk.exportFolder().places().isGone; });
        CHECK(rig.begins() == mixes);
    }
    SUBCASE("when somebody chooses it")
    {
        ExportsRig rig{{}, std::nullopt, slow, millisecondsUntilNoAnswer};
        rig.choose(mixes);
        CHECK(rig.asked() == cannotBeUsed);
        CHECK(rig.askedText().contains("The drive does not answer."));
        rig.answer("Cancel");
        gate->mayGo.signal();
        juce::Thread::sleep(20);
        rig.settle();
        CHECK(rig.begins() == rig.folders.exports); // Too late, because the app has said that nothing has changed.
    }
    CHECK(gate->isAsked > 0);
}

TEST_CASE("chosen folder: inside the folder of the app, it moves along with that")
{
    const test::TemporaryFolder disk;
    const auto homeAt = [&](const juce::String& name) {
        auto folders = AppFolders::in(pathTo(disk.folder.getChildFile(name)));
        folders.recovery = disk.folder.getChildFile("Recovery");
        folders.saves = disk.folder.getChildFile("Saves");
        folders.usedHomes = disk.folder.getChildFile("Places/used-homes");
        folders.spareSongs = juce::File{};
        folders.home = disk.folder.getChildFile(name);
        folders.homeInDocuments = disk.folder.getChildFile("Documents/App");
        return folders;
    };
    const auto older = homeAt("App 1"), newer = homeAt("App 2");
    for (const auto& home : {older.home, newer.home})
        REQUIRE(home.getChildFile("Band/Mixes").createDirectory().wasOk());

    ExportsRig rig{{}, older};
    rig.choose(older.home.getChildFile("Band/Mixes"));
    CHECK(rig.app.settings.getValue(setting) == "Band/Mixes");
    ExportsRig moved{rig.app.settings, newer};
    moved.start();
    CHECK(moved.begins() == newer.home.getChildFile("Band/Mixes"));
    moved.choose(newer.home);
    CHECK(moved.begins() == newer.home);
    CHECK(ExportsRig{moved.app.settings, older}.begins() == older.home);

    // Somebody can also choose a folder that belongs to an older copy of the app, and then it is that one.
    REQUIRE(!giveMark(realDisk(), pathTo(older.home)).empty());
    const auto live = older.home.getChildFile("Band/Mixes/Live");
    REQUIRE(live.createDirectory().wasOk());
    moved.choose(live.getParentDirectory());
    CHECK(moved.begins() == live.getParentDirectory());
    moved.exportTo(live);
    CHECK(moved.begins() == live);
}
