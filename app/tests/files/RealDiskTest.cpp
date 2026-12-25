#include "../synth/HiddenWindow.h"
#include "PageRig.h"
#include "files/Paths.h"
#include "files/SongList.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

#include <cstdlib>

using namespace iconsequence;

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

struct RealRig {
    explicit RealRig(const AppFolders& usedFolders) : folders(usedFolders), model(settings(), files())
    {
        model.songDesk().start();
    }

    static std::unique_ptr<juce::PropertySet> settings() { return std::make_unique<juce::PropertySet>(); }

    SongFiles files()
    {
        auto fakeWindows = std::make_unique<test::FakeWindows>();
        windows = fakeWindows.get();
        return {.folders = folders,
                .keeper = makeSongKeeper(pathTo(folders.recovery), soundRulesOf(controlTable()),
                                         [](auto work) { juce::MessageManager::callAsync(std::move(work)); }),
                .sound = std::make_unique<SoundExport>(folders.saves, exportDisk),
                .windows = std::move(fakeWindows),
                .showInFolder = [](const juce::File&) {},
                .moveToRecycleBin = [](const juce::File&) { return false; }};
    }

    template <typename Test>
    bool waitUntil(Test test, int milliseconds = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        while (!test() && juce::Time::getMillisecondCounter() < end) {
            test::deliverMessages();
            juce::Thread::sleep(1);
        }
        return test();
    }

    void waitForQuestion()
    {
        REQUIRE(waitUntil([this] { return desk.question() != nullptr; }));
    }

    void answer(const juce::String& label)
    {
        waitForQuestion();
        const auto& answers = desk.question()->answers;
        const auto found = std::ranges::find(answers, label, &Question::Answer::label);
        REQUIRE_MESSAGE(found != answers.end(), "No answer is called ", label, " in: ", desk.question()->title);
        desk.answer(static_cast<int>(found - answers.begin()));
    }

    void saveIn(const juce::File& file) { saveIn(file, file); }

    void saveIn(const juce::File& file, const juce::File& real)
    {
        const auto isAsked = [this] {
            desk.saveAs(); // Does nothing while the desk still looks for songs that a crash left behind.
            return windows->isOpen();
        };
        REQUIRE(waitUntil(isAsked));
        windows->choose(file);
        const auto isSaved = waitUntil([&] { return desk.file() == real && !desk.hasUnsavedChanges(); }, 5000);
        CAPTURE(desk.file().getFullPathName());
        CAPTURE(desk.hasUnsavedChanges());
        CAPTURE(desk.isSaving());
        CAPTURE((desk.question() != nullptr ? desk.question()->title + " " + desk.question()->text : juce::String{}));
        REQUIRE(isSaved);
    }

    void open(const juce::File& file)
    {
        desk.open(file);
        REQUIRE(waitUntil([&] { return desk.file() == file; }));
    }

    void edit(int tempo) { REQUIRE(app.workspace.change(setTempo(Tempo{tempo}))); }
    Tempo tempo() const { return app.editor.song().tempo; }

    const AppFolders folders;
    test::FakeWindows* windows = nullptr;
    test::DiskWithOthers exportDisk;
    test::Rig::NoPanels panels;
    AppModel model;
    AppContext app = model.contextWith(panels);
    SongDesk& desk = model.songDesk();
};

// Saved songs and recovery copies, which have an ending of their own.
juce::Array<juce::File> songFilesIn(const juce::File& folder)
{
    return folder.findChildFiles(juce::File::findFiles, true, "*" + toText(songFile.ending) + ";copy-*.song");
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

    SongList list{rig.desk};
    list.onChoose = [] {};
    rig.desk.lookForSongs();
    REQUIRE(rig.waitUntil([&] { return !rig.desk.songs().empty() && !rig.desk.isLookingAtDisk(); }));
    list.refresh();
    auto& rows = *dynamic_cast<juce::ListBox*>(list.getChildComponent(0))->getListBoxModel();
    REQUIRE(rows.getNumRows() == 1);
    CHECK(rows.getNameForRow(0).endsWith("open now"));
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
    REQUIRE(rig.app.workspace.change(setSlot(PatternId{1}, {0, 0}, Note{})));
    rig.saveIn(file);

    test::Hold hold{rig.exportDisk, pathTo(folders.exports)};
    rig.desk.exportWav();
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

namespace {
constexpr int songsInList = 12;

// The page over real song files, in a window of this size. "Bus" is open and has a change that is not saved.
struct RealPage : RealRig {
    RealPage(const AppFolders& usedFolders, juce::Point<int> size) : RealRig(usedFolders)
    {
        window.setSize(size.x, size.y);
        page.setSize(size.x, size.y);
        juce::MouseEvent::setDoubleClickTimeout(1000);
        edit(133);
        saveIn(bus);
        for (int copy = 2; copy <= songsInList; ++copy)
            REQUIRE(bus.copyFileTo(folders.songs.getChildFile("Song " + juce::String(copy) + ".rib")));
        REQUIRE(bus.loadFileAsData(saved));
        edit(150);
        click(placeOf(test::PageRig::button(page, "Song")));
        REQUIRE(waitUntil([&] { return list() != nullptr && list()->getListBoxModel()->getNumRows() == songsInList; }));
    }
    ~RealPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    juce::ListBox* list()
    {
        auto* songWindow = test::partOf<SongWindow>(page);
        return songWindow != nullptr ? test::partOf<juce::ListBox>(*songWindow) : nullptr;
    }
    QuestionBox* box() { return test::partOf<QuestionBox>(page); }
    bool isAsking() { return box() != nullptr && box()->getTitle().startsWith("Save changes"); }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }

    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        test::deliverMessages();
    }

    void press(int key)
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{key});
        test::deliverMessages();
    }
    void letGoOfKeys()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        test::deliverMessages();
    }

    // Long enough for a save, if there was one.
    bool isFileTheSame()
    {
        waitUntil([] { return false; }, 5);
        waitUntil([this] { return !desk.isSaving(); });
        juce::MemoryBlock now;
        return bus.loadFileAsData(now) && now == saved;
    }

    const juce::File bus = folders.songs.getChildFile("Bus.rib");
    juce::MemoryBlock saved; // What is in the file of the open song.
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};

// Presses Return once as soon as a button has the focus.
struct ReturnAtOnce final : juce::FocusChangeListener {
    ReturnAtOnce() { juce::Desktop::getInstance().addFocusChangeListener(this); }
    ~ReturnAtOnce() override { juce::Desktop::getInstance().removeFocusChangeListener(this); }

    void globalFocusChanged(juce::Component* part) override
    {
        if (isWaiting && dynamic_cast<juce::TextButton*>(part) != nullptr) {
            isWaiting = false;
            part->getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        }
    }

    bool isWaiting = false;
};
} // namespace

TEST_CASE("a triple click in the song list never saves over the file of the open song")
{
    juce::Point<int> size{1280, 800};
    SUBCASE("in a window of the usual size") {}
    SUBCASE("in a small window")
    {
        size = {768, 480};
    }
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), size};
    const auto rowsInView = rig.list()->getHeight() / rig.list()->getRowHeight();
    REQUIRE(rowsInView >= 7);
    for (int row = 0; row < rowsInView; ++row) {
        CAPTURE(row);
        // Under each of the three answers, and at the top of the row.
        for (const auto inRow : {juce::Point{60, 22}, juce::Point{200, 22}, juce::Point{340, 22}, juce::Point{60, 2}}) {
            CAPTURE(inRow.toString());
            const auto inList = rig.list()->getRowPosition(row, true).getTopLeft() + inRow;
            const auto place = rig.page.getLocalPoint(rig.list(), inList);
            rig.click(place);
            rig.click(place, 150);
            REQUIRE(rig.waitUntil([&] { return rig.isAsking(); }));
            rig.click(place, 150);
            REQUIRE(rig.isFileTheSame());
            REQUIRE(rig.isAsking());
            CHECK(rig.tempo() == Tempo{150});

            rig.press(juce::KeyPress::escapeKey);
            rig.letGoOfKeys();
            REQUIRE(rig.waitUntil([&] { return rig.box() == nullptr; }));
        }
    }
}

TEST_CASE("Return that opens a song never saves over the file of the open one, pressed twice or held")
{
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), {1280, 800}};
    const auto row = rig.list()->getRowPosition(5, true).getCentre();
    rig.click(rig.page.getLocalPoint(rig.list(), row));
    rig.press(juce::KeyPress::returnKey);
    REQUIRE(rig.waitUntil([&] { return rig.isAsking(); }));

    SUBCASE("twice")
    {
        rig.letGoOfKeys();
        rig.press(juce::KeyPress::returnKey);
        rig.letGoOfKeys();
    }
    SUBCASE("three times")
    {
        for (int more = 0; more < 2; ++more) {
            rig.letGoOfKeys();
            rig.press(juce::KeyPress::returnKey);
        }
        rig.letGoOfKeys();
    }
    SUBCASE("held")
    {
        juce::MouseEvent::setDoubleClickTimeout(100);
        for (int repeat = 0; repeat < 5; ++repeat) {
            juce::Thread::sleep(repeat == 0 ? 200 : 30); // A key waits a while before it repeats.
            rig.press(juce::KeyPress::returnKey);
        }
        rig.letGoOfKeys();
    }
    CHECK(rig.isFileTheSame());
    REQUIRE(rig.isAsking());
    CHECK(rig.tempo() == Tempo{150});

    juce::MouseEvent::setDoubleClickTimeout(0); // As if the time of a double click had gone by.
    rig.press(juce::KeyPress::returnKey);
    CHECK(rig.waitUntil([&] { return rig.box() == nullptr && !rig.desk.hasUnsavedChanges(); }));
    CHECK_FALSE(rig.isFileTheSame());
}

TEST_CASE("Return that comes in the moment in which the question appears does not answer it")
{
    ReturnAtOnce second; // Hears of the focus before the page does, because it is older.
    const test::TemporaryFolder disk;
    RealPage rig{disk.appFolders(), {1280, 800}};
    rig.click(rig.page.getLocalPoint(rig.list(), rig.list()->getRowPosition(5, true).getCentre()));
    second.isWaiting = true;
    rig.press(juce::KeyPress::returnKey);
    REQUIRE(rig.waitUntil([&] { return !second.isWaiting; }));
    CHECK(rig.isFileTheSame());
    CHECK(rig.isAsking());
}
