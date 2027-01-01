#include "PageRig.h"
#include "RealRig.h"
#include "files/SongBrowser.h"
#include "songfile/format/SongText.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>

using namespace iconsequence;
using test::RealRig;

// These use the real keeper and real files, in a folder that is there for one test.

namespace {
const juce::String folderVariable = "ICONSEQUENCE_TEST_FOLDER";

void setVariable(const juce::String& name, const juce::String& value)
{
#if JUCE_WINDOWS
    _putenv_s(name.toRawUTF8(), value.toRawUTF8());
#else
    setenv(name.toRawUTF8(), value.toRawUTF8(), 1);
#endif
}

// Saved songs and recovery copies, which have an ending of their own.
juce::Array<juce::File> songFilesIn(const juce::File& folder)
{
    return folder.findChildFiles(juce::File::findFiles, true, "*" + toText(songFile.ending) + ";copy-*.song");
}

// The example of the oldest format. With its Roll it would sound a little different now, and Save would ask for a name.
juce::File songWith8Tracks(const test::TemporaryFolder& folder)
{
    const auto example = juce::File{SONGFILE_FORMAT_TESTS}.getChildFile("version1/Sample.rib").loadFileAsString();
    const juce::String roll = "\"roll\": \"3_per_step\"";
    REQUIRE(example.contains(roll));
    const auto file = folder.folder.getChildFile("Example.rib");
    REQUIRE(file.replaceWithText(example.replace(roll, "\"roll\": \"off\"")));
    return file;
}
} // namespace

TEST_CASE("a saved song is the same after the app has closed and started again")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Night bus.rib");
    auto saved = makeNewSong();
    {
        RealRig rig{folders};
        rig.edit(133);
        REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
        rig.saveIn(file);
        saved = rig.app.editor.song();

        bool hasClosed = false;
        rig.desk.close([&] { hasClosed = true; });
        REQUIRE(rig.waitUntil([&] { return hasClosed; }));
    }
    CHECK(songFilesIn(disk.folder) == juce::Array{file}); // No copy stays behind.

    RealRig next{folders};
    next.open(file);
    CHECK(next.app.editor.song() == finishedSong(saved, soundRulesOf(controlTable())));
    CHECK_FALSE(next.desk.hasUnsavedChanges());
    CHECK(next.desk.question() == nullptr);
}

TEST_CASE("a song that was saved and opened again is saved into its own file, without a question")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    {
        RealRig rig{folders};
        rig.saveIn(file);
    }
    RealRig rig{folders};
    rig.open(file);
    CHECK(rig.desk.question() == nullptr); // Nothing had to be repaired.
    rig.edit(133);
    rig.desk.save();
    REQUIRE(
        rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges() || rig.desk.question() || rig.windows->isOpen(); }));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(file.loadFileAsString().contains("133"));
}

TEST_CASE("a file that something else changed is kept until the person decides")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    RealRig rig{folders};
    rig.saveIn(file);
    REQUIRE(file.replaceWithText("Somebody else's work"));
    rig.edit(133);
    rig.desk.save();
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("was changed somewhere else"));
    CHECK(file.loadFileAsString() == "Somebody else's work");
    CHECK(rig.desk.hasUnsavedChanges());

    REQUIRE(file.replaceWithText("What they wrote after that")); // Nobody has agreed to replace this.
    rig.answer("Replace");
    rig.waitForQuestion();
    CHECK(file.loadFileAsString() == "What they wrote after that");
    rig.answer("Replace");
    REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(file.loadFileAsString().contains("133"));
}

TEST_CASE("the original of a song that could not be read as a whole is never replaced")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    RealRig rig{folders};
    rig.edit(133);
    rig.saveIn(file);
    REQUIRE(file.replaceWithText(file.loadFileAsString().replace("133", "\"fast\"")));
    const auto damaged = file.loadFileAsString();
    rig.desk.newSong();
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
    rig.open(file);
    rig.answer("OK"); // Not everything is as it was.

    rig.edit(150);
    SUBCASE("Save")
    {
        rig.desk.save();
    }
    SUBCASE("Export")
    {
        rig.desk.exportProjectFile();
    }
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(file); // And yes to replacing it, in the system's window.
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Nothing was saved.");
    CHECK(file.loadFileAsString() == damaged);
    CHECK(rig.desk.hasUnsavedChanges());
    rig.answer("Other place");
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(folders.songs.getChildFile("Bus 2.rib"));
    REQUIRE(rig.waitUntil([&] { return folders.songs.getChildFile("Bus 2.rib").existsAsFile(); }));
    CHECK(file.loadFileAsString() == damaged);
}

TEST_CASE("a read-only file is not written")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    RealRig rig{folders};
    rig.saveIn(file);
    REQUIRE(file.setReadOnly(true));
    const auto before = file.loadFileAsString();
    rig.edit(133);
    rig.desk.save();
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("is read-only"));
    CHECK(file.loadFileAsString() == before);
    rig.answer("Cancel");
    CHECK(rig.desk.hasUnsavedChanges());
    REQUIRE(file.setReadOnly(false));
}

TEST_CASE("a file that is gone is written again")
{
    const test::TemporaryFolder disk;
    const auto file = disk.appFolders().songs.getChildFile("Bus.rib");
    RealRig rig{disk.appFolders()};
    rig.saveIn(file);
    REQUIRE(file.deleteFile());
    rig.edit(133);
    rig.desk.save();
    REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(file.existsAsFile());
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a file that is no song does not open, and an export cannot replace the song's own file")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    RealRig rig{folders};
    rig.saveIn(file);
    const auto other = folders.songs.getChildFile("Other.rib");
    REQUIRE(other.replaceWithText("This is a shopping list."));
    rig.desk.open(other);
    rig.answer("OK");
    CHECK(rig.desk.file() == file);

    const auto before = file.loadFileAsString();
    rig.edit(133);
    rig.desk.exportProjectFile();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(file);
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Nothing was saved.");
    CHECK(file.loadFileAsString() == before);
    rig.answer("Cancel");
}

#if !JUCE_WINDOWS // There, making a link needs special rights.
TEST_CASE("the open song is marked in the list, also when the Songs folder is really somewhere else")
{
    const test::TemporaryFolder disk;
    auto folders = disk.appFolders();
    const auto real = disk.folder.getChildFile("Other drive");
    REQUIRE(real.createDirectory().wasOk());
    REQUIRE(real.createSymbolicLink(folders.songs, false));
    RealRig rig{folders};
    rig.saveIn(folders.songs.getChildFile("Bus.rib"), real.getChildFile("Bus.rib"));

    SongBrowser browser{rig.desk};
    const auto showsOpenSong = [&] {
        return std::ranges::any_of(browser.rows(), [&](const auto& row) { return browser.isOpenSong(row); });
    };
    SUBCASE("in its real folder, where Save as has led") { browser.goHome(); }
    SUBCASE("by the way through the link") { browser.goTo(pathTo(folders.songs)); }
    CHECK(rig.waitUntil(showsOpenSong));
}
#endif

#if !JUCE_WINDOWS
TEST_CASE("the app says where unsaved work may be that it cannot read, and says it again at the next start")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    REQUIRE(folders.recovery.createDirectory());
    const auto allow = [&](std::filesystem::perms who) { std::filesystem::permissions(pathTo(folders.recovery), who); };
    allow(std::filesystem::perms::none);
    for (int start = 0; start < 2; ++start) {
        RealRig rig{folders};
        rig.waitForQuestion();
        CHECK(rig.desk.question()->lines == juce::StringArray{folders.recovery.getFullPathName()});
        rig.answer("OK");
    }
    allow(std::filesystem::perms::owner_all);
    RealRig rig{folders};
    rig.waitUntil([] { return false; }, 300);
    CHECK(rig.desk.question() == nullptr);
}
#endif

TEST_CASE("closing waits on the real disk until an export that needs an answer has ended")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto busFile = folders.songs.getChildFile("Bus.rib");
    RealRig rig{folders};
    rig.saveIn(busFile);
    rig.edit(133);
    rig.desk.save();
    REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    const auto wanted = folders.exports.getChildFile("For the band.rib");
    REQUIRE(wanted.getParentDirectory().createDirectory().wasOk());
    REQUIRE(wanted.replaceWithText("An older export"));

    rig.desk.exportProjectFile();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(wanted, false);
    bool hasClosed = false;
    rig.desk.close([&] { hasClosed = true; });
    rig.waitForQuestion();
    CHECK_FALSE(hasClosed);
    CHECK(rig.desk.question()->title.contains("There already is a file"));

    rig.answer("Other name");
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    CHECK_FALSE(hasClosed);
    const auto other = folders.exports.getChildFile("Another.rib");
    rig.windows->choose(other);
    REQUIRE(rig.waitUntil([&] { return hasClosed; }));
    REQUIRE(other.existsAsFile());
    CHECK(other.loadFileAsString().contains("133"));
    CHECK(wanted.loadFileAsString() == "An older export");
}

TEST_CASE("a recovered song replaces no file while nobody knows which one it came from")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    const auto facts = [&] { return folders.recovery.findChildFiles(juce::File::findFiles, true, "copy-*.json"); };
    {
        RealRig rig{folders};
        rig.saveIn(file);
        rig.edit(133);
        REQUIRE(rig.waitUntil([&] { return !songFilesIn(folders.recovery).isEmpty() && !facts().isEmpty(); }));
    } // Without closing, as in a crash.
    for (const auto& one : facts())
        REQUIRE(one.deleteFile());
    const auto before = file.loadFileAsString();

    RealRig rig{folders};
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Recover an unsaved song?");
    CHECK(rig.desk.question()->text.contains("It is not known where it was saved."));
    rig.answer("Recover");
    REQUIRE(rig.waitUntil([&] { return rig.tempo() == Tempo{133}; }));

    rig.desk.save();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(file); // And yes to replacing it, in the system's window.
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Nothing was saved.");
    CHECK(rig.desk.question()->text.contains("which file this song came from"));
    CHECK(file.loadFileAsString() == before);

    rig.answer("Other place");
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    const auto other = folders.songs.getChildFile("Bus 2.rib");
    rig.windows->choose(other);
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == other && !rig.desk.hasUnsavedChanges(); }));
    rig.edit(150);
    rig.desk.save(); // Straight into the new file, which is the song's own now.
    REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(other.loadFileAsString().contains("150"));
    CHECK(file.loadFileAsString() == before);
}

TEST_CASE("closing waits on the real disk until a Save as that needs an answer has ended")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto busFile = folders.songs.getChildFile("Bus.rib");
    const auto wanted = folders.songs.getChildFile("B.rib");
    RealRig rig{folders};
    rig.saveIn(busFile);
    const auto busBefore = busFile.loadFileAsString();
    REQUIRE(wanted.replaceWithText("An older song"));

    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(wanted, false);
    bool hasClosed = false;
    rig.desk.close([&] { hasClosed = true; });
    rig.waitForQuestion();
    CHECK_FALSE(hasClosed);
    CHECK(rig.desk.question()->title.contains("There already is a file called"));
    CHECK(busFile.loadFileAsString() == busBefore);
    CHECK(wanted.loadFileAsString() == "An older song");

    rig.answer("Cancel");
    REQUIRE(rig.waitUntil([&] { return hasClosed; }));
    CHECK(busFile.loadFileAsString() == busBefore);
    CHECK(wanted.loadFileAsString() == "An older song");
}

TEST_CASE("saving and the recovery copies go on while a song is exported")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Bus.rib");
    const auto wav = folders.exports.getChildFile("Bus.wav");
    RealRig rig{folders};
    REQUIRE(rig.app.workspace.change(setSlot(0, {0, 0}, Note{})));
    rig.saveIn(file);

    test::Hold hold{rig.exportDisk, pathTo(folders.exports)};
    rig.desk.exportSound();
    rig.answer("Export");
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(wav);
    REQUIRE(rig.waitUntil([&] { return hold.isHeld(); }));

    rig.edit(151);
    CHECK(rig.waitUntil([&] { return !songFilesIn(folders.recovery).isEmpty(); }, 20'000));
    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(file.loadFileAsString().contains("151"));
    CHECK_FALSE(wav.exists());

    hold.letGo();
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("Exported"));
    CHECK(wav.existsAsFile());
}

// The next test starts this one in a process of its own, and kills it.
TEST_CASE("the app that gets killed" * doctest::skip())
{
    const auto path = juce::SystemStats::getEnvironmentVariable(folderVariable, {});
    if (path.isEmpty())
        return;
    test::TemporaryFolder unused;
    unused.folder.deleteRecursively();
    unused.folder = juce::File{path};
    RealRig rig{unused.appFolders()};
    rig.edit(133);
    REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
    rig.waitUntil([] { return false; }, 40'000); // Goes away by itself if nobody kills it.
}

TEST_CASE("a song that was never saved comes back after the app was killed")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    setVariable(folderVariable, disk.folder.getFullPathName());
    juce::ChildProcess app;
    REQUIRE(
        app.start(juce::StringArray{juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName(),
                                    "--test-case=the app that gets killed", "--no-skip"}));
    const auto end = juce::Time::getMillisecondCounter() + 30'000;
    while (songFilesIn(folders.recovery).isEmpty() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep(20);
    REQUIRE_FALSE(songFilesIn(folders.recovery).isEmpty());

    {
        // Another copy of the app that starts now leaves it alone, because the first one still runs.
        RealRig other{folders};
        other.waitUntil([] { return false; }, 300);
        CHECK(other.desk.question() == nullptr);
    }
    REQUIRE(app.kill());
    REQUIRE(app.waitForProcessToFinish(5000));

    {
        RealRig next{folders};
        next.waitForQuestion();
        CHECK(next.desk.question()->title.contains("Night bus"));
        next.answer("Later");
    }
    const auto file = folders.songs.getChildFile("Night bus.rib");
    {
        RealRig next{folders};
        next.answer("Recover");
        REQUIRE(next.waitUntil([&] { return next.app.editor.song().name == "Night bus"; }));
        CHECK(next.tempo() == Tempo{133});
        CHECK(next.desk.hasUnsavedChanges());
        CHECK_FALSE(songFilesIn(folders.recovery).isEmpty()); // It stays until the song is safe.
        next.saveIn(file);
    }
    CHECK(songFilesIn(folders.recovery).isEmpty());

    RealRig last{folders};
    last.waitUntil([] { return false; }, 300);
    CHECK(last.desk.question() == nullptr);
}

TEST_CASE("the first save of a song with 8 tracks keeps its file, and the app says once where")
{
    const test::TemporaryFolder disk, elsewhere;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Night loop.rib");
    const auto kept = folders.songs.getChildFile("Night loop (8 tracks).rib");
    const auto example = songWith8Tracks(elsewhere);
    REQUIRE(folders.songs.createDirectory().wasOk());
    REQUIRE(example.copyFileTo(file));

    RealRig rig{folders};
    rig.open(file);
    CHECK(rig.desk.question() == nullptr);
    rig.edit(140);
    bool isClosing = false;
    bool hasClosed = false;
    SUBCASE("with Save")
    {
        rig.desk.save();
    }
    SUBCASE("with Save changes? when the app closes")
    {
        isClosing = true;
        rig.desk.close([&] { hasClosed = true; });
        rig.answer("Save");
    }
    const auto isTold = [&] {
        return rig.desk.question() != nullptr && rig.desk.question()->text.contains(kept.getFileName());
    };
    REQUIRE(rig.waitUntil(isTold));
    CHECK_FALSE(hasClosed); // Not before they have read it.
    rig.answer("OK");
    CHECK(kept.hasIdenticalContentTo(example));
    CHECK_FALSE(file.hasIdenticalContentTo(example));
    if (isClosing) {
        CHECK(rig.waitUntil([&] { return hasClosed; }));
        return;
    }

    rig.edit(150);
    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(songFilesIn(folders.songs).size() == 2);
}

TEST_CASE("an export over a song with 8 tracks keeps that one, and the app says where")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto old = folders.exports.getChildFile("Night loop.rib");
    const auto kept = folders.exports.getChildFile("Night loop (8 tracks).rib");
    const auto example = juce::File{SONGFILE_FORMAT_TESTS}.getChildFile("version1/Sample.rib");
    REQUIRE(folders.exports.createDirectory().wasOk());
    REQUIRE(example.copyFileTo(old));

    RealRig rig{folders};
    rig.saveIn(folders.songs.getChildFile("Bus.rib"));
    rig.edit(133);
    rig.desk.exportProjectFile();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(old);
    rig.waitForQuestion();
    CHECK(rig.desk.question()->text.contains(kept.getFileName()));
    CHECK(kept.hasIdenticalContentTo(example));
    CHECK_FALSE(old.hasIdenticalContentTo(example));
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a link to the song with the name of the copy does not count as the copy")
{
    const test::TemporaryFolder disk, elsewhere;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Night loop.rib");
    const auto example = songWith8Tracks(elsewhere);
    REQUIRE(folders.songs.createDirectory().wasOk());
    REQUIRE(example.copyFileTo(file));
    if (!file.createSymbolicLink(folders.songs.getChildFile("Night loop (8 tracks).rib"), false))
        return; // Windows allows links only to some people.

    RealRig rig{folders};
    rig.open(file);
    rig.edit(140);
    rig.desk.save();
    rig.answer("OK");
    CHECK_FALSE(file.hasIdenticalContentTo(example));
    CHECK(folders.songs.getChildFile("Night loop (8 tracks) 2.rib").hasIdenticalContentTo(example));
}

#if JUCE_WINDOWS
TEST_CASE("the top of a network share shows its folders")
{
    const std::filesystem::path share = LR"(\\localhost\C$)";
    std::error_code error;
    const std::filesystem::directory_iterator itself{share, error};
    std::cout << "Found out: this computer can " << (error ? "not " : "") << "list the top of a network share"
              << std::endl;
    if (error)
        return;
    for (const auto& written : {share, share / ""}) {
        CAPTURE(textOf(written));
        const auto found = readFolder(realDisk(), written);
        CHECK(found.state == FolderContents::State::read);
        CHECK_FALSE(found.folders.empty());
        CHECK(realDisk().look(written) == Found::folder);
        CHECK_FALSE(realDisk().isLink(written));
        CHECK_FALSE(folderAbove(written).has_value());
    }
}
#endif

TEST_CASE("opening a song at launch and reopening it leave Write off until the player enables it")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Night bus.rib");
    {
        RealRig maker{folders};
        maker.saveIn(file);
    }
    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        for (const bool writing : {true, false}) {
            CAPTURE(size.x);
            CAPTURE(writing);
            RealRig rig{folders};
            PageView page{rig.model};
            page.setSize(size.x, size.y);
            auto& workspace = rig.app.workspace;
            workspace.setHalfSpeed(true);
            for (int opened : {1, 2}) {
                CAPTURE(opened);
                workspace.setWriting(writing);
                rig.desk.open(file);
                REQUIRE(rig.waitUntil([&] { return rig.desk.filesOpened() == opened; }));
                test::deliverMessages();
                auto& write = test::PageRig::button(page, "Write");
                CHECK_FALSE(workspace.isWriting());
                CHECK_FALSE(write.getToggleState());
                CHECK(workspace.isAtHalfSpeed());
                const auto before = rig.app.editor.snapshot();
                const auto key = workspace.pressKey(Pitch{67});
                REQUIRE(key != Press::none);
                workspace.letGo(key);
                REQUIRE(rig.app.editor.song() == *before);
                REQUIRE_FALSE(rig.desk.hasUnsavedChanges());
                write.onClick();
                REQUIRE(workspace.isWriting());
                workspace.letGo(workspace.pressKey(Pitch{67}));
                REQUIRE(std::get<Note>(workspace.shownSlot({0, 0})).pitch == Pitch{67});
                workspace.undo();
                REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
            }
        }
    }
}
