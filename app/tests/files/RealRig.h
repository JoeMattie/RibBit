#pragma once

#include "DeskRig.h"
#include "files/LastFolders.h"
#include "files/Paths.h"
#include "files/SongWindow.h"
#include "files/SynthRules.h"

namespace iconsequence::test {

// The app with the real keeper and real files, in a folder that is there for one test.
struct RealRig {
    // Whatever goes wrong with these disks has to be set before the app starts, because they are used on other threads.
    explicit RealRig(const AppFolders& usedFolders, const std::function<void(DiskWithOthers&)>& prepareSpare = {},
                     const std::function<void(DiskWithOthers&)>& prepareKeeper = {})
        : folders(usedFolders), model(settings(), files(prepareKeeper))
    {
        if (prepareSpare)
            prepareSpare(spareDisk);
        app.settings.setValue(SongWindow::asListSetting, true); // The gallery has tests of its own.
        constexpr int longEnoughForASlowComputer = 60'000;
        desk.millisecondsForSongs = longEnoughForASlowComputer;
        model.songDesk().start();
    }

    static std::unique_ptr<juce::PropertySet> settings() { return std::make_unique<juce::PropertySet>(); }

    SongFiles files(const std::function<void(DiskWithOthers&)>& prepareKeeper)
    {
        if (prepareKeeper)
            prepareKeeper(keeperDisk);
        auto fakeWindows = std::make_unique<FakeWindows>();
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
                .moveToRecycleBin = [this](const juce::File& file) { return recycleBin(file); }};
    }

    template <typename Test>
    bool waitUntil(Test test, int milliseconds = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        while (!test() && juce::Time::getMillisecondCounter() < end) {
            deliverMessages();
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
        desk.answer(static_cast<int>(found - answers.begin()), desk.questionNumber());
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

    // A message that still waits can hold the lock of the recovery folder. When a real app goes, the system ends that
    // lock. Here the next app would find it taken, and nothing to recover.
    struct LastMessages {
        ~LastMessages() { deliverMessages(); }
    };

    LastMessages lastMessages; // First, so that it goes last, when the threads of the app have ended.
    const AppFolders folders;
    std::function<bool(const juce::File&)> recycleBin = [](const juce::File&) { return false; };
    FakeWindows* windows = nullptr;
    DiskWithOthers exportDisk;
    // For the spare copies, for songs from other folders, and to find out where links lead.
    DiskWithOthers& spareDisk = DiskWithOthers::make();
    DiskWithOthers keeperDisk;
    Rig::NoPanels panels;
    AppModel model;
    AppContext app = model.contextWith(panels);
    SongDesk& desk = model.songDesk();
};

} // namespace iconsequence::test
