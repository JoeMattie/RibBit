#pragma once

#include "../Messages.h"
#include "../controls/Rig.h"
#include "DiskWithOthers.h"
#include "FakeKeeper.h"
#include "files/SongBrowser.h"

namespace iconsequence::test {

// Stands in for the system's windows for files and folders. The test chooses.
class FakeWindows final : public FileWindows {
public:
    void chooseWhereToSave(const juce::String& heading, const juce::File& suggestion,
                           std::function<void(std::optional<FileToWrite>)> then) override;
    void chooseFolder(const juce::String& heading, const juce::File& startsIn,
                      std::function<void(std::optional<juce::File>)> then) override;

    bool isOpen() const { return toSave != nullptr || toChooseFolder != nullptr; }
    void choose(const juce::File&, bool mayReplace = true);
    void cancel();

    juce::String heading; // Of the last one that opened.
    juce::File startedAt; // The suggested file, or the folder in which it began.

private:
    std::function<void(std::optional<FileToWrite>)> toSave;
    std::function<void(std::optional<juce::File>)> toChooseFolder;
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

    AppFolders appFolders() const;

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
    virtual SongBrowser* songBrowser() { return browser.get(); } // If one is there, this waits for it too.
    virtual bool isWindowWorking() { return songBrowser() != nullptr && songBrowser()->isWorking(); }

    // What the SONG window would show, by name, such as "Bus, Old/, Tram". It goes on following the desk.
    void browse();
    juce::String shown();

    void edit(int tempo = 97) { REQUIRE(model.contextWith(panels).workspace.change(setTempo(Tempo(tempo)))); }
    juce::String asked() const { return desk.question() != nullptr ? desk.question()->title : juce::String{}; }
    juce::String askedText() const { return desk.question() != nullptr ? desk.question()->text : juce::String{}; }
    void answer(const juce::String& label);
    void askToDelete(const juce::File&); // The question comes when the app has looked at the file.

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
    FakeKeeper* keeperB = nullptr; // Null until song B was shown.
    FakeWindows* windows = nullptr;
    std::vector<juce::File> recycled;
    DiskWithOthers exportDisk; // For exports as sound only.
    // For the spare copies, for songs from other folders, and to find out where links lead.
    DiskWithOthers& spareDisk = DiskWithOthers::make();
    Mp3EncoderMaker mp3EncoderMaker = [](int) -> Result<std::unique_ptr<Mp3Encoder>> {
        return std::unique_ptr<Mp3Encoder>{std::make_unique<FakeMp3Encoder>()};
    };
    CoverMaker coverMaker = songCover;
    std::vector<juce::File> shownInFolder;
    bool recycleBinWorks = true;
    std::function<bool(const juce::File&)> realRecycleBin; // If given, it gets the files instead.
    std::function<void()> whileFileIsHeld = [] {};         // Before a file goes there.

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
