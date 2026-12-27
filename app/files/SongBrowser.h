#pragma once

#include "DriveQuestions.h"
#include "LatestAnswer.h"
#include "LongWait.h"
#include "OpenSong.h"
#include "Paths.h"
#include "SongDesk.h"
#include "songfile/storage/FolderReader.h"

namespace iconsequence {

// What the SONG window shows of the disk: one folder with its folders and songs, or the list of drives.
//
// It draws nothing. A drive can take as long as it likes, so the screen's thread never asks one. Until the drive has
// answered, there are no rows, and a message says why. Each request takes the place of the one before it.
class SongBrowser final : private juce::ChangeListener {
public:
    struct Row {
        enum class Kind { folder, song, drive };

        Kind kind;
        std::filesystem::path path;
        juce::String name; // As people see it, so a song has no ending.
        std::optional<std::filesystem::file_time_type> changed = {};
        std::filesystem::path leadsTo = {}; // The song in another place, if this is only a link to it.

        bool operator==(const Row&) const = default;
    };

    explicit SongBrowser(SongDesk&);
    ~SongBrowser() override;

    juce::ChangeBroadcaster changes; // Tells its listeners about everything here, a moment later.

    // To the folder of the open song, with that song chosen. A song that was never saved leads to the Songs folder.
    void goHome();
    // Give it a whole path. The path of a file leads to its folder.
    void goTo(const std::filesystem::path& folder, const std::filesystem::path& toChoose = {});
    void goToTyped(const juce::String&);
    // To the folder above, or from the top of a drive to the list of drives. Where it came from is chosen.
    void goUp();
    bool canGoUp() const { return !showsDrives; }
    void refresh(); // Reads the same folder again. Its rows stay until the new ones are there.

    // None while the message stands in their place.
    const std::vector<Row>& rows() const { return isRead && message().isEmpty() ? all : none; }
    juce::String message() const;
    juce::String pathText() const; // Empty in the list of drives.
    int visits() const { return visited; } // One more each time that somebody goes somewhere, also to the same place.
    bool isOpenSong(const Row& row) const
    {
        return std::ranges::find(openRows, row.path) != openRows.end();
    }

    void choose(const std::filesystem::path&); // Empty for none.
    const Row* chosen() const;
    // What this or the desk has been waiting for since longer than a moment, so that a song can open or go. Null when
    // there is nothing. Until it is over, songs do nothing here.
    const questions::WaitsForDrive* waitsForDrive() const
    {
        const auto* const own = waiting.toSay();
        return own != nullptr ? own : desk.waitsForDrive();
    }
    // Goes into a folder or a drive. A song opens as soon as its drive has answered, if nobody has gone on by then.
    void openChosen();
    void deleteChosen(); // Only a song. Like Open, it does nothing for the open one.

    // For tests, which have to wait for it.
    bool isWorking() const { return isReading || checking.isWaiting() || comparing.isWaiting(); }

private:
    // For a drive that takes long: after a moment it says so, and later it no longer expects an answer.
    class Wait final : private juce::Timer {
    public:
        std::function<void()> changed;

        void begin(const BrowsedDisk&, bool isQuiet = false); // A quiet one only says when it has given up.
        void end();
        bool isOn() const { return isTimerRunning() || says == Says::noAnswer; }
        juce::String text() const;

    private:
        enum class Says { nothing, reading, noAnswer };

        void timerCallback() override;

        Says says = Says::nothing;
        int millisecondsMore = 0; // Until it gives up.
    };
    // A song, right before it is opened or deleted.
    struct Checked {
        std::filesystem::path file; // With the links on the way to its folder followed.
        std::filesystem::path notThere; // To open it, a link also has to lead to a song.
        FirstLook look;
    };

    using Path = std::filesystem::path;
    using ThenWithSong = std::function<void(const juce::File&)>;

    void leave();
    void read();
    void show(const FolderContents&);
    void showDrives(const Path& toChoose);
    void check(const ThenWithSong&, bool isDelete);
    void compare(const Path& row, const Checked&, const ThenWithSong&, bool isDelete);
    void stopChecking();
    void showAsOpen(const Path& row);
    void findOpenSong();
    void markOpenSong(std::vector<Path> rows);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    SongDesk& desk;
    const BrowsedDisk disk;
    const std::vector<Row> none;

    Path folder; // Empty in the list of drives.
    bool showsDrives = false;
    bool isReading = false;
    bool isRead = false; // Since somebody has come here.
    juce::String trouble;
    std::vector<Row> all;
    Path chosenPath;
    bool followsOpenSong = false; // After Cancel, until somebody chooses another row.
    Path openFile; // Of the open song. Empty when it has none.
    std::vector<Path> openRows; // Of the same song. Links can lead to it as well.
    int visited = 0;
    int filesChanged;

    Wait forFolder;
    LongWait waiting; // For the drive of a song.
    FolderReader reader;
    DriveQuestions checking;
    LatestAnswer comparing;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongBrowser)
};

} // namespace iconsequence
