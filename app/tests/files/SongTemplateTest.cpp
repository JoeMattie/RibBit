#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "OtherSongRig.h"
#include "RealRig.h"
#include "files/NewProject.h"
#include "files/Paths.h"
#include "files/SharedSettings.h"
#include "files/SongWindow.h"
#include "files/SynthRules.h"
#include "shell/Picture.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/SongFile.h"

#include <future>

using namespace iconsequence;

namespace {

// A real app instance backed by real disk files and a persisted SharedSettings file.
struct TemplateSession {
    TemplateSession(const AppFolders& usedFolders, const juce::File& settingsFile, bool shipTemplate = false,
                    test::DiskWithOthers& usedDisk = test::DiskWithOthers::make(), bool waitForStart = true)
        : folders(usedFolders),
          shipDefaultTemplate(shipTemplate),
          spareDisk(usedDisk),
          model(std::make_unique<SharedSettings>(settingsFile), makeFiles())
    {
        app.settings.setValue(SongWindow::asListSetting, true);
        desk.millisecondsForSongs = 60'000;
        desk.start();
        if (waitForStart)
            REQUIRE(waitUntil([this] { return desk.canChangeSongs(); }));
    }

    SongFiles makeFiles()
    {
        auto fakeWindows = std::make_unique<test::FakeWindows>();
        windows = fakeWindows.get();
        const auto makeKeeper = [this](WhichSong openAs) {
            return makeSongKeeper(
                pathTo(folders.recovery), soundRulesOf(controlTable()),
                [](auto work) { juce::MessageManager::callAsync(std::move(work)); }, pathTo(folders.home),
                userFolders(folders), keeperDisk, openAs);
        };
        return {.folders = folders,
                .disk = spareDisk,
                .keeper = makeKeeper(WhichSong::a),
                .makeKeeperForB = [makeKeeper] { return makeKeeper(WhichSong::b); },
                .sound = std::make_unique<SoundExport>(folders.saves, exportDisk),
                .windows = std::move(fakeWindows),
                .showInFolder = [](const juce::File&) {},
                .moveToRecycleBin = [](const juce::File&) { return false; },
                .shipDefaultTemplate = shipDefaultTemplate,
                .browsed = {.millisecondsUntilNoAnswer = 500}};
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

    void openSongWindow()
    {
        test::PageRig::button(*test::partOf<FilesArea>(page), "Song").onClick();
        REQUIRE(songWindow() != nullptr);
        settle();
    }

    void settle()
    {
        const auto isAtRest = [this] {
            return !desk.isLookingAtDisk() && (songWindow() == nullptr || !songWindow()->isWorking());
        };
        test::deliverMessages();
        REQUIRE(waitUntil(isAtRest));
        test::deliverMessages();
        REQUIRE(waitUntil(isAtRest));
    }

    SongWindow* songWindow() { return test::partOf<SongWindow>(page); }
    juce::Button& button(const juce::String& text) { return test::PageRig::button(*songWindow(), text); }
    juce::ListBox& list() { return *test::partOf<juce::ListBox>(*songWindow()); }

    void selectRowNamed(const juce::String& name)
    {
        auto* listModel = list().getListBoxModel();
        REQUIRE(listModel != nullptr);
        int found = -1;
        for (int row = 0; row < listModel->getNumRows(); ++row) {
            const auto rowName = listModel->getNameForRow(row).upToFirstOccurrenceOf(",", false, false);
            if (rowName == name) {
                found = row;
                break;
            }
        }
        REQUIRE_MESSAGE(found >= 0, "Row not found: ", name);
        click(page.getLocalPoint(&list(), list().getRowPosition(found, true).getCentre()));
    }

    void click(const juce::Component& part) { click(page.getLocalPoint(&part, part.getLocalBounds().getCentre())); }

    void click(juce::Point<int> place)
    {
        time += 5000;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        settle();
    }

    void triggerNewSong()
    {
        const auto before = desk.songsOpened();
        desk.newSong();
        REQUIRE(waitUntil([this, before] { return desk.songsOpened() != before && !desk.isLookingAtDisk(); }));
        settle();
    }

    struct LastMessages {
        ~LastMessages() { test::deliverMessages(); }
    };

    LastMessages lastMessages;
    const AppFolders folders;
    const bool shipDefaultTemplate;
    test::FakeWindows* windows = nullptr;
    test::DiskWithOthers exportDisk;
    test::DiskWithOthers& spareDisk;
    test::DiskWithOthers keeperDisk;
    AppModel model;
    test::Rig::NoPanels panels;
    AppContext app = model.contextWith(panels);
    SongDesk& desk = model.songDesk();
    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};

void writeSongFile(const juce::File& file, const Song& song)
{
    REQUIRE(file.getParentDirectory().createDirectory().wasOk());
    const auto text = songToText(song, soundRulesOf(controlTable()));
    REQUIRE(text.ok());
    REQUIRE(file.replaceWithText(toText(text.value()), false, false, "\n"));
}

Song customTemplateSong(const std::string& name, const std::string& author, int tempo)
{
    Song song = makeNewProject();
    song.name = name;
    song.author = author;
    song.tempo = Tempo{tempo};
    return song;
}

} // namespace

TEST_CASE("The default template follows the song after a successful file change")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto song = folders.songs.getChildFile("Groove.rib");
    writeSongFile(song, customTemplateSong("Groove", "Bo", 148));
    test::RealRig rig{folders};
    REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs(); }));
    rig.desk.setDefaultTemplate(song);

    SUBCASE("rename")
    {
        rig.open(song);
        rig.desk.rename("Beat");
        const auto renamed = folders.songs.getChildFile("Beat.rib");
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == renamed; }));
        CHECK(rig.desk.defaultTemplate() == renamed);
    }
    SUBCASE("move")
    {
        const auto folder = folders.songs.getChildFile("Drafts");
        REQUIRE(folder.createDirectory().wasOk());
        bool moved = false;
        rig.desk.moveSongs({song}, folder, [&](const SeveralFilesEnd& end) { moved = end.isWhole(); });
        REQUIRE(rig.waitUntil([&] { return moved; }));
        CHECK(rig.desk.defaultTemplate() == folder.getChildFile("Groove.rib"));
    }
    SUBCASE("delete")
    {
        rig.recycleBin = [](const juce::File& file) { return file.deleteFile(); };
        rig.desk.deleteSong(song);
        rig.answer("Delete");
        REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs() && !song.exists(); }));
        CHECK(rig.desk.defaultTemplate() == folders.songs.getChildFile("_template.rib"));
        return;
    }

    rig.desk.newSong();
    REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs(); }));
    CHECK(rig.tempo() == Tempo{148});
}

TEST_CASE("Set Default in Songs persists the template for New and app startup, and selecting _template restores it")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto settingsFile = disk.folder.getChildFile("test.settings");
    const auto templateFile = folders.songs.getChildFile("_template.rib");
    const auto customFile = folders.songs.getChildFile("Custom.rib");

    writeSongFile(templateFile, makeNewProject());
    writeSongFile(customFile, customTemplateSong("Custom", "Louie", 145));

    {
        TemplateSession session{folders, settingsFile};
        session.openSongWindow();

        // Set Default is disabled when a non-song row ("..") is selected.
        session.click(session.page.getLocalPoint(&session.list(), session.list().getRowPosition(0, true).getCentre()));
        auto& setDefault = session.button("Set Default");
        CHECK(setDefault.getHeight() >= look::size::touchTarget);
        CHECK_FALSE(setDefault.isEnabled());

        // Selecting a song enables Set Default and persists its path.
        session.selectRowNamed("Custom");
        CHECK(setDefault.isEnabled());
        session.click(setDefault);
        CHECK(session.app.settings.getValue("files.defaultTemplate") == customFile.getFullPathName());

        // New loads from the selected default template as a detached untitled song.
        session.triggerNewSong();
        CHECK(session.app.editor.song().tempo == Tempo{145});
        CHECK(session.app.editor.song().author == "Louie");
        CHECK(session.desk.file() == juce::File{});
        CHECK(session.desk.title() == "New song");
        CHECK_FALSE(session.desk.hasUnsavedChanges());
        CHECK_FALSE(session.app.editor.canUndo());
    }

    // Restarting loads the persisted default template and selecting _template restores the starter song.
    {
        TemplateSession restarted{folders, settingsFile};
        CHECK(restarted.app.editor.song().tempo == Tempo{145});
        CHECK(restarted.app.editor.song().author == "Louie");
        CHECK(restarted.desk.file() == juce::File{});
        CHECK_FALSE(restarted.desk.hasUnsavedChanges());

        restarted.openSongWindow();
        restarted.selectRowNamed("_template");
        restarted.click(restarted.button("Set Default"));
        CHECK(restarted.app.settings.getValue("files.defaultTemplate") == templateFile.getFullPathName());

        restarted.triggerNewSong();
        CHECK(restarted.app.editor.song().tempo == Tempo{120});
        CHECK(restarted.app.editor.song().instruments.size() == 6);
        CHECK(restarted.desk.file() == juce::File{});
    }

    {
        TemplateSession restored{folders, settingsFile};
        CHECK(restored.app.editor.song().tempo == Tempo{120});
        CHECK(restored.app.editor.song().instruments.size() == 6);
    }
}

TEST_CASE("A Documents default template stays in Documents when the next home is portable")
{
    const test::TemporaryFolder disk;
    const auto settings = disk.folder.getChildFile("test.settings");
    auto folders = disk.appFolders();
    folders.home = folders.homeInDocuments = disk.folder.getChildFile("Documents");
    folders.songs = folders.home.getChildFile("Songs");
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    {
        TemplateSession session{folders, settings};
        session.desk.setDefaultTemplate(song);
    }
    folders.home = disk.folder.getChildFile("Portable");
    folders.songs = folders.home.getChildFile("Songs");
    SUBCASE("no matching file") {}
    SUBCASE("a different song under the same name")
    {
        writeSongFile(folders.songs.getChildFile("Custom.rib"), customTemplateSong("Other", "Jo", 96));
    }
    TemplateSession restarted{folders, settings};
    CHECK(restarted.desk.defaultTemplate() == song);
    CHECK(restarted.app.editor.song().tempo == Tempo{148});
}

TEST_CASE("A portable default template follows the app folder to a new location")
{
    const test::TemporaryFolder disk;
    const auto settings = disk.folder.getChildFile("test.settings");
    auto folders = disk.appFolders();
    folders.home = disk.folder.getChildFile("Before");
    folders.songs = folders.home.getChildFile("Songs");
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    {
        TemplateSession session{folders, settings};
        session.desk.setDefaultTemplate(song);
    }
    const auto moved = disk.folder.getChildFile("After");
    REQUIRE(folders.home.moveFileTo(moved));
    folders.home = moved;
    folders.songs = moved.getChildFile("Songs");
    TemplateSession restarted{folders, settings};
    CHECK(restarted.desk.defaultTemplate() == folders.songs.getChildFile("Custom.rib"));
    CHECK(restarted.app.editor.song().tempo == Tempo{148});
}

TEST_CASE("missing or unreadable default template falls back cleanly to the built-in starter song")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto settingsFile = disk.folder.getChildFile("test.settings");
    const auto customFile = folders.songs.getChildFile("Custom.rib");
    writeSongFile(customFile, customTemplateSong("Custom", "Louie", 145));

    {
        TemplateSession session{folders, settingsFile};
        session.openSongWindow();
        session.selectRowNamed("Custom");
        session.click(session.button("Set Default"));
        session.triggerNewSong();
        REQUIRE(session.app.editor.song().tempo == Tempo{145});

        SUBCASE("missing file")
        {
            REQUIRE(customFile.deleteFile());
        }
        SUBCASE("unreadable damaged file")
        {
            REQUIRE(customFile.replaceWithText("not valid song json {{{", false, false, "\n"));
        }

        // New falls back cleanly without any error dialog.
        session.triggerNewSong();
        CHECK(session.app.editor.song() == makeNewProject());
        CHECK(session.app.editor.song().instruments.size() == 6);
        CHECK(session.desk.question() == nullptr);
        CHECK(session.desk.file() == juce::File{});
        CHECK_FALSE(session.desk.hasUnsavedChanges());
    }

    // Startup also falls back cleanly to the built-in starter song.
    TemplateSession restarted{folders, settingsFile};
    CHECK(restarted.app.editor.song() == makeNewProject());
    CHECK(restarted.app.editor.song().instruments.size() == 6);
    CHECK(restarted.desk.question() == nullptr);
    CHECK(restarted.desk.file() == juce::File{});
    CHECK_FALSE(restarted.desk.hasUnsavedChanges());
}

TEST_CASE("A stalled startup template can be skipped and never replaces edits")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto settingsFile = disk.folder.getChildFile("test.settings");
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    {
        TemplateSession session{folders, settingsFile};
        session.desk.setDefaultTemplate(song);
    }

    auto& delayed = test::DiskWithOthers::make();
    std::promise<void> resume;
    const auto ready = resume.get_future().share();
    const auto entered = std::make_shared<std::atomic<bool>>(false);
    const auto onScreen = std::make_shared<std::atomic<bool>>(false);
    delayed.beforeRead = [=, path = pathTo(song)](const auto& file) -> std::optional<DiskResult> {
        if (file == path) {
            *onScreen = juce::MessageManager::getInstance()->isThisTheMessageThread();
            *entered = true;
            ready.wait_for(std::chrono::seconds{3});
        }
        return std::nullopt;
    };
    TemplateSession session{folders, settingsFile, true, delayed, false};
    REQUIRE(session.waitUntil([&] { return entered->load(); }));
    REQUIRE_FALSE(onScreen->load());
    SUBCASE("continue without the template")
    {
        REQUIRE(session.waitUntil([&] { return session.desk.question() != nullptr; }));
        REQUIRE(session.desk.question()->answers.at(1).label == "Do not open");
        session.desk.answer(1, session.desk.questionNumber());
        CHECK(session.desk.canChangeSongs());
    }
    SUBCASE("the first recorded key is still waiting for a chord")
    {
        auto& workspace = session.app.workspace;
        auto& editor = session.app.editor;
        const auto initial = editor.snapshot();
        workspace.keyClock = [now = LiveEngine::Clock::now()] { return now; };
        workspace.setWriting(true);
        workspace.setRecordOn(true);
        session.app.engine.prepare(48000, 480);
        float left[480]{}, right[480]{};
        session.app.engine.process(left, right, 480);
        workspace.togglePlay();
        session.app.engine.process(left, right, 480);
        workspace.hearSteps();
        const auto key = workspace.pressKey(Pitch{60});
        REQUIRE(workspace.isRecording());
        REQUIRE(workspace.hasWaitingKeys());
        REQUIRE_FALSE(editor.canUndo());
        REQUIRE_FALSE(session.desk.hasUnsavedChanges());

        resume.set_value();
        session.settle();
        CHECK(editor.snapshot() == initial);
        CHECK(workspace.hasWaitingKeys());
        workspace.letGo(key);
        workspace.finishRecording();
        const auto* note = std::get_if<Note>(&editor.song().patterns.front().slots[0][0]);
        REQUIRE(note != nullptr);
        CHECK(note->pitch == Pitch{60});
        REQUIRE(editor.canUndo());
        workspace.undo();
        CHECK(editor.song() == *initial);
        return;
    }
    SUBCASE("edit while the read is pending") {}
    REQUIRE(session.app.workspace.change(setTempo(Tempo{157})));
    resume.set_value();
    session.settle();
    CHECK(session.desk.question() == nullptr);
    CHECK(session.desk.defaultTemplate() == song);
    CHECK(session.app.editor.song().tempo == Tempo{157});
    CHECK(session.desk.hasUnsavedChanges());
}

TEST_CASE("The first switch to Y with a template keeps the copied position")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.desk.setDefaultTemplate(song);
    auto& workspace = session.app.workspace;
    const SlotPosition from{1, 5};
    REQUIRE(workspace.change(setSlot(0, from, Note{.pitch = Pitch{67}})));
    workspace.tapSlot(from);
    workspace.copy();
    const auto selection = workspace.selection();
    session.desk.show(WhichSong::b);
    REQUIRE(session.waitUntil([&] { return session.desk.songInView() == WhichSong::b; }));
    REQUIRE(session.app.editor.song().tempo == Tempo{148});
    CHECK(workspace.cursor() == from);
    CHECK(workspace.selection() == selection);
    workspace.paste();
    const auto& pasted = session.app.editor.song();
    CHECK_FALSE(std::holds_alternative<Note>(slotAt(pasted, pasted.order.front(), {0, 0})));
    const auto* note = std::get_if<Note>(&slotAt(pasted, pasted.order.front(), from));
    REQUIRE(note != nullptr);
    CHECK(note->pitch == Pitch{67});
}

TEST_CASE("Switching to Y reads the default template off the message thread")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.desk.setDefaultTemplate(song);
    const auto readOnScreen = std::make_shared<std::atomic<bool>>(false);
    session.spareDisk.beforeRead = [path = pathTo(song), readOnScreen](const auto& file) -> std::optional<DiskResult> {
        if (file == path && juce::MessageManager::getInstance()->isThisTheMessageThread())
            *readOnScreen = true;
        return std::nullopt;
    };
    session.desk.show(WhichSong::b);
    REQUIRE(session.waitUntil([&] { return session.desk.songInView() == WhichSong::b; }));
    CHECK(session.app.editor.song().tempo == Tempo{148});
    CHECK_FALSE(readOnScreen->load());
}

TEST_CASE("New can be cancelled while the default template drive is stalled")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto song = folders.songs.getChildFile("Custom.rib");
    writeSongFile(song, customTemplateSong("Custom", "Bo", 148));
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.desk.setDefaultTemplate(song);
    std::promise<void> resume;
    const auto entered = std::make_shared<std::atomic<bool>>(false);
    const auto ready = resume.get_future().share();
    session.spareDisk.beforeRead = [path = pathTo(song), entered, ready](const auto& file) -> std::optional<DiskResult> {
        if (file == path) {
            *entered = true;
            ready.wait();
        }
        return std::nullopt;
    };
    session.desk.newSong();
    REQUIRE(session.waitUntil([&] { return entered->load(); }));
    REQUIRE(session.waitUntil([&] { return session.desk.question() != nullptr; }));
    REQUIRE(session.desk.question()->answers.at(1).label == "Do not open");
    session.desk.answer(1, session.desk.questionNumber());
    CHECK(session.desk.canChangeSongs());
    CHECK(session.app.editor.song().tempo == Tempo{120});
    resume.set_value();
}

TEST_CASE("first run ships _template.rib without overwriting user edits")
{
    CHECK(SongFiles::ofThisUser().shipDefaultTemplate);

    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto settingsFile = disk.folder.getChildFile("test.settings");
    const auto templateFile = folders.songs.getChildFile("_template.rib");
    REQUIRE_FALSE(templateFile.exists());

    // First run writes the built-in starter song and initializes the persisted default setting.
    {
        TemplateSession firstRun{folders, settingsFile, true};
        REQUIRE(templateFile.existsAsFile());
        const auto parsed = openSongFile(realDisk(), pathTo(templateFile), soundRulesOf(controlTable()));
        REQUIRE(parsed.ok());
        CHECK(parsed.value().song == finishedSong(makeNewProject(), soundRulesOf(controlTable())));
        CHECK(parsed.value().song.instruments.size() == 6);
        CHECK(firstRun.app.settings.getValue("files.defaultTemplate") == templateFile.getFullPathName());
        CHECK(firstRun.app.editor.song().instruments.size() == 6);
        CHECK(firstRun.desk.file() == juce::File{});
        CHECK_FALSE(firstRun.desk.hasUnsavedChanges());
    }

    // User replaces _template.rib in place with a custom song.
    writeSongFile(templateFile, customTemplateSong("_template", "Edited", 137));
    const auto editedBefore = test::contentOf(templateFile);

    // Subsequent startup does not overwrite _template.rib, loads it on startup and New, and Save never overwrites it.
    {
        TemplateSession nextRun{folders, settingsFile, true};
        CHECK(test::contentOf(templateFile) == editedBefore);
        CHECK(nextRun.app.editor.song().tempo == Tempo{137});
        CHECK(nextRun.app.editor.song().author == "Edited");
        CHECK(nextRun.desk.file() == juce::File{});
        CHECK(nextRun.desk.title() == "New song");
        CHECK_FALSE(nextRun.desk.hasUnsavedChanges());

        nextRun.triggerNewSong();
        CHECK(nextRun.app.editor.song().tempo == Tempo{137});
        CHECK(nextRun.app.editor.song().author == "Edited");
        CHECK(nextRun.desk.file() == juce::File{});

        // Saving asks for a new file name and leaves _template.rib untouched.
        REQUIRE(nextRun.app.workspace.change(setTempo(Tempo{155})));
        nextRun.desk.save();
        REQUIRE(nextRun.waitUntil([&] { return nextRun.windows->isOpen(); }));
        nextRun.windows->cancel();
        nextRun.settle();
        CHECK(test::contentOf(templateFile) == editedBefore);
    }
}

TEST_CASE("New from File in Y survives a round trip to X before the first edit")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    writeSongFile(folders.songs.getChildFile("Groove.rib"), customTemplateSong("Groove", "Bo", 148));
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.desk.show(WhichSong::b);
    session.openSongWindow();
    session.selectRowNamed("Groove");
    session.click(session.button("New from File"));
    REQUIRE(session.waitUntil([&] { return session.songWindow() == nullptr && !session.desk.isLookingAtDisk(); }));
    REQUIRE(session.app.editor.song().tempo == Tempo{148});

    session.desk.show(WhichSong::a);
    REQUIRE(session.desk.songInView() == WhichSong::a);
    session.desk.show(WhichSong::b);
    CHECK(session.app.editor.song().tempo == Tempo{148});
    CHECK(session.desk.file() == juce::File{});
    CHECK_FALSE(session.desk.hasUnsavedChanges());
}

TEST_CASE("New skips a cloud-only default template")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto song = folders.songs.getChildFile("Cloud.rib");
    writeSongFile(song, customTemplateSong("Cloud", "Bo", 148));
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.spareDisk.isInCloud = [path = pathTo(song)](const auto& file) { return file == path; };
    session.desk.setDefaultTemplate(song);
    session.triggerNewSong();
    CHECK(session.app.editor.song().tempo == Tempo{120});
}

TEST_CASE("New from File starts a detached untitled song whose Save never overwrites the source file")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto settingsFile = disk.folder.getChildFile("test.settings");
    const auto sourceFile = folders.songs.getChildFile("Groove.rib");

    Song groove = customTemplateSong("Groove", "Bo", 148);
    groove.patterns.front().at({0, 0}) = Note{Pitch{64}, InstrumentNumber{1}, Velocity{100}};
    writeSongFile(sourceFile, groove);
    const auto sourceBefore = test::contentOf(sourceFile);

    TemplateSession session{folders, settingsFile};
    session.openSongWindow();

    // New from File is disabled on non-song rows ("..") and enabled when a song is selected.
    session.click(session.page.getLocalPoint(&session.list(), session.list().getRowPosition(0, true).getCentre()));
    auto& newFromFile = session.button("New from File");
    CHECK(newFromFile.getHeight() >= look::size::touchTarget);
    CHECK_FALSE(newFromFile.isEnabled());

    session.selectRowNamed("Groove");
    CHECK(newFromFile.isEnabled());
    session.click(newFromFile);
    REQUIRE(session.waitUntil([&] { return session.songWindow() == nullptr && !session.desk.isLookingAtDisk(); }));

    CHECK(session.app.editor.song().tempo == Tempo{148});
    CHECK(session.app.editor.song().author == "Bo");
    CHECK(std::holds_alternative<Note>(slotAt(session.app.editor.song(), session.app.editor.song().order.front(), {0, 0})));
    CHECK(session.desk.file() == juce::File{});
    CHECK(session.desk.title() == "New song");
    CHECK_FALSE(session.desk.hasUnsavedChanges());
    CHECK_FALSE(session.app.editor.canUndo());

    // Editing and saving opens Save As instead of overwriting Groove.rib.
    REQUIRE(session.app.workspace.change(setTempo(Tempo{160})));
    CHECK(session.desk.hasUnsavedChanges());
    session.desk.save();
    REQUIRE(session.waitUntil([&] { return session.windows->isOpen(); }));
    const auto freshFile = folders.songs.getChildFile("Fresh.rib");
    session.windows->choose(freshFile);
    REQUIRE(session.waitUntil([&] { return session.desk.file() == freshFile && !session.desk.hasUnsavedChanges(); }));
    CHECK(test::contentOf(sourceFile) == sourceBefore);
    CHECK(freshFile.loadFileAsString().contains("160"));

    // Works even when the source file itself is currently open, and still guards unsaved changes.
    test::letTimeGoBy(1000);
    session.desk.open(sourceFile);
    REQUIRE(session.waitUntil([&] { return session.desk.file() == sourceFile && !session.desk.isLookingAtDisk(); }));
    REQUIRE(session.app.workspace.change(setTempo(Tempo{170})));
    REQUIRE(session.desk.hasUnsavedChanges());
    session.openSongWindow();
    session.selectRowNamed("Groove");
    CHECK(session.button("New from File").isEnabled());
    session.click(session.button("New from File"));
    REQUIRE(session.waitUntil([&] { return session.desk.question() != nullptr; }));
    const auto& answers = session.desk.question()->answers;
    const auto loseIt = std::ranges::find(answers, juce::String{"Lose changes"}, &Question::Answer::label);
    REQUIRE(loseIt != answers.end());
    session.desk.answer(static_cast<int>(loseIt - answers.begin()), session.desk.questionNumber());
    REQUIRE(session.waitUntil([&] { return session.songWindow() == nullptr && !session.desk.isLookingAtDisk(); }));
    CHECK(session.app.editor.song().tempo == Tempo{148});
    CHECK(session.desk.file() == juce::File{});
    CHECK(session.desk.title() == "New song");
    CHECK(test::contentOf(sourceFile) == sourceBefore);
}

TEST_CASE("The Songs window exposes the active default template to screen readers")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    for (const auto& name : {"Groove", "Beat"})
        writeSongFile(folders.songs.getChildFile(juce::String{name} + ".rib"), customTemplateSong(name, "Bo", 148));
    // JUCE only creates accessibility handlers for components with a native window handle.
    juce::Component nativeWindow;
    nativeWindow.addToDesktop(juce::ComponentPeer::windowIgnoresKeyPresses);
    TemplateSession session{folders, disk.folder.getChildFile("test.settings")};
    session.window.nativeHandle = nativeWindow.getWindowHandle();
    session.openSongWindow();
    auto& setDefault = session.button("Set Default");
    auto* button = setDefault.getAccessibilityHandler();
    REQUIRE(button != nullptr);
    auto* container = button->getParent();
    REQUIRE(container != nullptr);
    const auto announces = [container](const juce::String& name) {
        return std::ranges::any_of(container->getChildren(), [&](const auto* child) {
            return child->getTitle() == "Default template: " + name;
        });
    };

    session.selectRowNamed("Groove");
    session.click(setDefault);
    session.settle();
    CHECK(announces("Groove"));
    session.selectRowNamed("Beat");
    session.click(setDefault);
    session.settle();
    CHECK(announces("Beat"));
    CHECK_FALSE(announces("Groove"));
}

// Draws the Songs window with Set Default and New from File when ICONSEQUENCE_PICTURES names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of template actions in SongWindow"
TEST_CASE("pictures of template actions in SongWindow")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        const test::TemporaryFolder disk;
        const auto folders = disk.appFolders();
        const auto settingsFile = disk.folder.getChildFile("test.settings");
        writeSongFile(folders.songs.getChildFile("_template.rib"), makeNewProject());
        Song groove = customTemplateSong("Groove", "Bo", 148);
        groove.patterns.front().at({0, 0}) = Note{Pitch{64}, InstrumentNumber{1}, Velocity{100}};
        groove.patterns.front().at({1, 4}) = Note{Pitch{67}, InstrumentNumber{2}, Velocity{95}};
        writeSongFile(folders.songs.getChildFile("Groove.rib"), groove);
        writeSongFile(folders.songs.getChildFile("Synth Sketch.rib"), customTemplateSong("Synth Sketch", "Louie", 128));

        TemplateSession session{folders, settingsFile, true};
        session.openSongWindow();
        session.selectRowNamed("Groove");
        for (const juce::Point size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
            session.window.setSize(size.x, size.y);
            session.page.setSize(size.x, size.y);
            for (int pass = 0; pass < 2; ++pass) {
                session.settle();
                const auto file = juce::File{folder}.getChildFile("songs-template-actions-" + juce::String{size.x} +
                                                                  "x" + juce::String{size.y} + ".png");
                CHECK(savePicture(session.page, file).wasOk());
            }
        }
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
