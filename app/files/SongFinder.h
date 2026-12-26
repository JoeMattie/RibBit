#pragma once

#include "songfile/storage/SongFile.h"

#include <map>

namespace iconsequence {

struct FoundSong {
    std::filesystem::path file; // With its folder, because songs in two folders can have the same name.
    std::filesystem::file_time_type changed;
    bool isInSongsFolder = false; // Or else the list shows its folder, too.

    bool operator==(const FoundSong&) const = default;
};

// Finds the songs for the list in the SONG window: those in the Songs folder and in other folders that the person has
// used. It does not look into the folders inside them.
//
// Each folder is read on a thread of its own. So a drive that is slow or never answers holds up only its own songs, and
// neither the window nor the end of the app waits for it. Until it answers, its songs from the last time stay.
//
// Use it on the screen's thread.
class SongFinder {
public:
    // The app keeps songs in all of the Songs folders. The list shows no folder for those in the first one. The disk
    // has to be there until the app ends, because a thread can still wait for it when this is gone.
    SongFinder(Disk&, std::vector<std::filesystem::path> songsFolders);
    ~SongFinder();

    // The other folders. Those that are gone, or come twice, do no harm. Each look calls it on the screen's
    // thread, so it must not ask the disk itself.
    std::function<std::vector<std::filesystem::path>()> otherFolders;

    // Reads every folder again. Call it when a song may have come or gone.
    void look();
    bool isLooking() const;
    // False until each of the Songs folders has answered once.
    bool haveSongsFoldersAnswered() const;
    // The first of the Songs folders that cannot be read. Empty when there is none. One that is not there yet can be
    // read, and has no songs.
    std::filesystem::path unreadableSongsFolder() const;

    // The newest first. Each file comes once, however many of the folders lead to it.
    const std::vector<FoundSong>& songs();
    juce::ChangeBroadcaster changes; // Of everything above.

private:
    using Path = std::filesystem::path;
    struct FolderRead {
        Path folder; // The real one: links are followed, and it is spelt as on the disk.
        bool canBeRead = false;
        std::vector<SongInFolder> songs;
    };
    struct Reading {
        std::optional<FolderRead> last;
        bool isRunning = false;
        bool isWantedAgain = false;
    };
    struct Comparison {
        bool isSame = false; // Until the disk has answered, it is what the last answer was.
        bool isRunning = false;
        int atLook = 0;
    };
    struct Life;

    template <typename Work, typename Then>
    void inBackground(Work, Then);
    void read(const Path& folder);
    bool isSameFolder(const FolderRead&, const FolderRead&);
    void compare(const std::pair<Path, Path>&);
    void merge();

    Disk& disk;
    const std::vector<Path> songsFolders;
    std::vector<Path> folders; // Of the last look. If two of them are the same, the first one counts.
    std::map<Path, Reading> readings;
    std::map<std::pair<Path, Path>, Comparison> comparisons;
    int looks = 0;
    std::vector<FoundSong> merged;
    bool isMerged = true;
    const std::shared_ptr<Life> life;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongFinder)
};

} // namespace iconsequence
