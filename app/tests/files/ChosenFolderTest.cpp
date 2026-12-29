// Exports go to a folder that somebody has chosen in Settings.

#include "ChosenFolderRig.h"
#include "ExportRig.h"
#include "files/Paths.h"
#include "songfile/storage/FolderNote.h"

using namespace iconsequence;

namespace {
const juce::String setting = "files.chosenExportFolder";
const juce::String folderIsGone = "The folder for your exports is not there.";
const juce::String cannotBeUsed = "This folder cannot be used.";

struct ExportsRig : test::ChosenFolderRig {
    using ChosenFolderRig::ChosenFolderRig;

    void openFolderWindow() { openWindowFor(exports()); }
    void choose(const juce::File& chosen) { ChosenFolderRig::choose(exports(), chosen); }
    // Where the window for the next export begins.
    juce::File begins()
    {
        desk.exportProjectFile();
        settle();
        return itBegan();
    }
    juce::File itBegan()
    {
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
};
} // namespace

TEST_CASE("chosen folder: exports begin there at once and after a restart, and the usual folder comes back")
{
    ExportsRig rig;
    CHECK(rig.begins() == rig.folders.exports);
    const auto mixes = rig.make(juce::String::fromUTF8("Band/M\xc3\xa9langes"));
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
    next.exports().useUsual();
    CHECK(next.begins() == rig.folders.exports); // Although the last export went to the other one.
    CHECK_FALSE(next.app.settings.containsKey(setting));

    ExportsRig last{next.app.settings, rig.folders};
    last.start();
    CHECK(last.begins() == rig.folders.exports);
}

TEST_CASE("chosen folder: to choose one does not make the usual one, which would stay empty")
{
    ExportsRig rig;
    const auto usual = rig.folders.exports;
    REQUIRE_FALSE(usual.exists());
    const auto mixes = rig.make("Mixes");
    rig.openFolderWindow();
    CHECK(rig.windows->startedAt == usual.getParentDirectory());
    rig.windows->choose(mixes);
    rig.settle();
    CHECK(rig.begins() == mixes);
    CHECK_FALSE(usual.exists());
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

TEST_CASE("chosen folder: a picture that cannot go beside its song begins there as well")
{
    ExportsRig rig;
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    rig.desk.savePicture(rig.disk.folder.getChildFile("Gone/Tram.rib"),
                         [] { return juce::Image{juce::Image::RGB, 8, 8, true}; });
    rig.settle();
    rig.answer("Other place");
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt == mixes.getChildFile("Tram.png"));
    rig.windows->choose(rig.windows->startedAt);
    rig.settle();
    CHECK(mixes.getChildFile("Tram.png").existsAsFile());
}

TEST_CASE("chosen folder: when it goes while the window for the name is open, the app says so and does not make it")
{
    ExportsRig rig;
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    REQUIRE(rig.app.workspace.openSong(test::tune()));
    rig.settle();
    rig.desk.exportSound();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    rig.desk.question()->exportOffer->choices.format = ExportFormat::midi;
    rig.answer("Export");
    REQUIRE(mixes.deleteRecursively());
    rig.windows->choose(mixes.getChildFile("Tram.mid"));
    rig.settle();
    CHECK(rig.asked().isNotEmpty());
    CHECK_FALSE(mixes.exists());
    rig.answer("Other place");
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.exports);
}

TEST_CASE("chosen folder: a setting that makes no sense holds nothing up")
{
    juce::PropertySet settings;
    const test::TemporaryFolder other;
    juce::String asked;
    SUBCASE("no full path")
    {
        settings.setValue(setting, "Mixes");
    }
    SUBCASE("a file")
    {
        const auto file = other.folder.getChildFile("Mixes");
        REQUIRE(file.replaceWithText("no folder"));
        settings.setValue(setting, file.getFullPathName());
        asked = folderIsGone;
    }
    ExportsRig rig{settings};
    rig.start();
    CHECK(rig.asked() == asked);
    if (asked.isNotEmpty())
        rig.answer("OK");
    CHECK(rig.begins() == rig.folders.exports);
}

TEST_CASE("chosen folder: the last folder counts only inside it")
{
    ExportsRig rig;
    const auto elsewhere = rig.make("Mixes 2"), mixes = rig.make("Mixes"), live = rig.make("Mixes/Live");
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

TEST_CASE("chosen folder: one on a stick, where a rename is not one step, is taken like any other")
{
    ExportsRig rig;
    const auto stick = rig.make("Stick");
    rig.chosenDisk.renamesInSteps = [](const auto&) { return true; };
    rig.choose(stick);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.begins() == stick);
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
    SUBCASE("it is back later, and nobody tells the app")
    {
        rig.answer("OK");
        REQUIRE(rig.begins() == rig.folders.exports);
        REQUIRE(mixes.createDirectory().wasOk());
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
    const test::TemporaryFolder stick;
    const auto mixes = stick.folder.getChildFile("Mixes");
    REQUIRE(mixes.createDirectory().wasOk());
    auto& disk = test::newDisk();
    test::SlowFolder slow{disk, mixes};
    const auto countsWhenItAnswers = [&](ExportsRig& rig) {
        slow.answer();
        rig.waitFor([&] { return !rig.exports().places().isGone; });
        CHECK(rig.begins() == mixes);
    };

    SUBCASE("at the start")
    {
        slow.stop();
        juce::PropertySet settings;
        settings.setValue(setting, mixes.getFullPathName());
        ExportsRig rig{settings, std::nullopt, disk};
        rig.desk.start();
        rig.waitInVain();
        CHECK(rig.asked() == folderIsGone);
        rig.answer("OK");
        CHECK(rig.begins() == rig.folders.exports);
        countsWhenItAnswers(rig);
    }
    SUBCASE("while the app runs, and only the first export waits for it")
    {
        ExportsRig rig{{}, std::nullopt, disk};
        rig.choose(mixes);
        CHECK(rig.begins() == mixes);
        const auto timesBefore = slow.timesAsked();
        slow.stop();
        rig.desk.exportProjectFile();
        rig.waitFor([&] { return slow.timesAsked() > timesBefore; });
        CHECK_FALSE(rig.windows->isOpen());
        rig.waitInVain();
        CHECK(rig.itBegan() == rig.folders.exports);
        CHECK(rig.begins() == rig.folders.exports);
        CHECK(slow.timesAsked() == timesBefore + 1);
        countsWhenItAnswers(rig);
    }
    SUBCASE("when somebody chooses it")
    {
        const auto isTried = std::make_shared<std::atomic<bool>>(false);
        disk.insteadOfMakeFile = [isTried](const auto&) {
            *isTried = true; // Nothing else is asked after this, and saving into a full folder counts as allowed.
            return std::optional{DiskResult::full};
        };
        ExportsRig rig{{}, std::nullopt, disk};
        rig.openFolderWindow();
        slow.stop();
        rig.windows->choose(mixes);
        rig.waitInVain();
        CHECK(rig.asked() == cannotBeUsed);
        CHECK(rig.askedText().contains("The drive does not answer."));
        rig.answer("Cancel");
        CHECK_FALSE(*isTried);
        slow.answer();
        rig.waitFor([&] { return isTried->load(); });
        juce::Thread::sleep(20); // The other thread only has to hand over its answer now.
        rig.settle();
        CHECK(rig.begins() == rig.folders.exports); // Too late, because the app has said that nothing has changed.
    }
}

TEST_CASE("chosen folder: an export that waits for a slow folder goes on, whatever happens in Settings meanwhile")
{
    ExportsRig rig;
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    test::SlowFolder slow{rig.chosenDisk, mixes};
    slow.stop();
    rig.desk.exportProjectFile();
    CHECK_FALSE(rig.windows->isOpen());
    SUBCASE("somebody opens the page")
    {
        rig.exports().look();
        slow.answer();
        rig.settle();
        CHECK(rig.itBegan() == mixes);
    }
    SUBCASE("somebody goes back to the usual folder")
    {
        rig.exports().useUsual();
        rig.settle();
        CHECK(rig.itBegan() == rig.folders.exports);
    }
}

TEST_CASE("chosen folder: Save while an export waits for a slow folder comes after the export")
{
    ExportsRig rig;
    rig.saveOpenSongAs("Tram");
    const auto mixes = rig.make("Mixes");
    rig.choose(mixes);
    rig.edit();
    test::SlowFolder slow{rig.chosenDisk, mixes};
    slow.stop();
    rig.desk.exportProjectFile();
    rig.desk.save();
    CHECK(rig.ear.message == "Waiting for the chosen folder. Save goes on after that.");
    slow.answer();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.keeper->allSaves.empty());
    SUBCASE("which goes on")
    {
        rig.windows->choose(mixes.getChildFile("Bus.rib"));
    }
    SUBCASE("which somebody cancels")
    {
        rig.windows->cancel();
    }
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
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


TEST_CASE("chosen folder: an export folder that cannot be listed still counts as there")
{
    auto& disk = test::newDisk();
    const test::TemporaryFolder stick;
    const auto mixes = stick.folder.getChildFile("Mixes");
    REQUIRE(mixes.createDirectory().wasOk());
    juce::PropertySet settings;
    settings.setValue(setting, mixes.getFullPathName());
    disk.insteadOfList = [&](const auto& folder) {
        return folder == pathTo(mixes) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    ExportsRig rig{settings, std::nullopt, disk};
    rig.start();
    CHECK(rig.asked().isEmpty());
    CHECK(rig.begins() == mixes);
}
