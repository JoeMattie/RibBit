#pragma once

#include "../Messages.h"
#include "../controls/Rig.h"
#include "DiskWithOthers.h"
#include "FakeKeeper.h"
#include "files/SongBrowser.h"

namespace iconsequence::test {

// Stands in for the system's file window. The test chooses.
class FakeWindows final : public FileWindows {
public:
    void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                           std::function<void(std::optional<FileToWrite>)> then) override;

    bool isOpen() const { return toSave != nullptr; }
    void choose(const juce::File&, bool mayReplace = true);
    void cancel();

    juce::String heading; // Of the last one that opened.
    juce::File startedAt; // The suggested file.

private:
    std::function<void(std::optional<FileToWrite>)> toSave;
};

// Stands in for the computer's MP3 encoder. The "MP3" holds the 16-bit samples as they came.
class FakeMp3Encoder final : public Mp3Encoder {
public:
    Status encode(std::span<const std::int16_t> samples, const ByteReceiver& receive) override
    {
        return receive(std::as_bytes(samples));
    }
    Status finish(const ByteReceiver&) override { return Done{}; }
};

// A folder that is there for one test.
struct TemporaryFolder {
    TemporaryFolder();
    ~TemporaryFolder() { folder.deleteRecursively(); }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    AppFolders appFolders() const { return appFoldersIn(folder); }
    static AppFolders appFoldersIn(const juce::File&);

    juce::File folder;
};

Song songCalled(const std::string& title);

// The app with a song desk whose keeper, file windows and Recycle Bin do what the test says.
struct DeskRig {
    explicit DeskRig(std::unique_ptr<juce::PropertySet> = std::make_unique<juce::PropertySet>(),
                     std::optional<AppFolders> = std::nullopt, // Its own temporary ones if not given.
                     const BrowsedDisk& = {});
    virtual ~DeskRig() = default;

    // Does all that waits, on every thread.
    void settle();
    bool isDriveSilent = false; // Then this never settles, and it only goes on for a moment.
    virtual SongBrowser* songBrowser() { return browser.get(); } // If one is there, this waits for it too.
    // For what a drive that does not answer keeps from settling.
    template <typename Test>
    bool waitUntil(Test test, int milliseconds = 5'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        do {
            keeper->deliver();
            deliverMessages();
            juce::Thread::sleep(1);
        } while (!test() && juce::Time::getMillisecondCounter() < end);
        return test();
    }
    void goOnFor(int milliseconds)
    {
        waitUntil([] { return false; }, milliseconds);
    }

    // What the SONG window would show, by name, such as "Bus, Old/, Tram". It goes on following the desk.
    void browse();
    juce::String shown();

    void edit(int tempo = 97) { REQUIRE(model.contextWith(panels).workspace.change(setTempo(Tempo(tempo)))); }
    juce::String asked() const { return desk.question() != nullptr ? desk.question()->title : juce::String{}; }
    juce::String askedText() const { return desk.question() != nullptr ? desk.question()->text : juce::String{}; }
    void answer(const juce::String& label);
    void askToDelete(const juce::File&); // The question comes when the app has looked at the file.

    // Does what the program does when somebody closes it. The window goes when there is nothing left to ask, and the app
    // ends when its files are done.
    void quit();

    // Lets this much sound go by. Returns the highest sample.
    float hear(double seconds);

    juce::File song(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    // Puts a file on the real disk, where the desk looks before anything is replaced. Says what is in it.
    static Checksum putOnDisk(const juce::File&, const juce::String& text);
    // Puts a song file on the keeper's disk.
    juce::File addSong(const juce::String& name, ReadReport = {});
    // The open song gets this file and has no unsaved changes.
    void saveOpenSongAs(const juce::String& name);

    TemporaryFolder disk;
    AppFolders folders;
    FakeKeeper* keeper = nullptr;
    FakeWindows* windows = nullptr;
    std::vector<juce::File> recycled;
    DiskWithOthers exportDisk; // For exports as sound only.
    DiskWithOthers spareDisk;  // For the spare copies and the songs from other folders only.
    DriveThatHangs drive;      // With the files that somebody chooses or deletes.
    Mp3EncoderMaker mp3EncoderMaker = [](int) -> Result<std::unique_ptr<Mp3Encoder>> {
        return std::unique_ptr<Mp3Encoder>{std::make_unique<FakeMp3Encoder>()};
    };
    std::vector<juce::File> shownInFolder;
    bool recycleBinWorks = true;
    std::function<bool(const juce::File&)> realRecycleBin; // If given, it gets the files instead.
    bool hasWindowGone = false;
    bool hasEnded = false;

    Rig::NoPanels panels;
    // Not in the rig itself: a test with several rigs would need more than the 1 MB of stack that Windows gives it.
    const std::unique_ptr<AppModel> ownModel;
    AppModel& model = *ownModel;
    AppContext app = model.contextWith(panels);
    SongDesk& desk = model.songDesk();
    Ear ear{app.workspace};

private:
    SongFiles files(const BrowsedDisk&);

    std::unique_ptr<SongBrowser> browser;
    bool isSoundReady = false;
};

} // namespace iconsequence::test
