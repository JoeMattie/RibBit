#pragma once

#include "AppFolders.h"
#include "FileWindows.h"
#include "SoundExport.h"
#include "songfile/storage/SongKeeper.h"

namespace iconsequence {

// The folders that a person looks through, and how long the app waits for them.
struct BrowsedDisk {
    Disk& disk = realDisk(); // Has to be there until the app ends, because nobody waits for the threads that use it.
    std::function<std::string(const std::filesystem::path& drive)> nameOfDrive = {}; // Runs on another thread.
    // Whether a file that is called like a song only belongs to a save. Runs on another thread.
    std::function<bool(const std::filesystem::path& file)> isNoSong = {};
    int millisecondsUntilReading = 200; // Then the app says that it is still reading.
    int millisecondsUntilNoAnswer = 5'000;
};

// Everything outside the app that the song desk uses: the disk, the system's file window, Finder or Explorer, and
// the Recycle Bin.
struct SongFiles {
    AppFolders folders;
    // For the spare copies, for songs that come from the folder of another copy of the app, and to find out where new
    // files can be saved and where links lead. It has to stay as long as that of `browsed`.
    Disk& disk = realDisk();
    std::unique_ptr<SongKeeper> keeper;
    // For song B, with threads and a recovery folder of its own. Nobody needs those before it is opened.
    std::function<std::unique_ptr<SongKeeper>()> makeKeeperForB;
    std::unique_ptr<SoundExport> sound;
    std::unique_ptr<FileWindows> windows;
    std::function<void(const juce::File&)> showInFolder;
    // Returns whether it is gone. If not, it is still there. Runs on another thread.
    std::function<bool(const juce::File&)> moveToRecycleBin;
    // Comes before that, because somebody can hold the file for a moment. Runs on the same thread.
    std::function<void(const juce::File&)> waitUntilFree = [](const juce::File&) {};
    // Removes what a crash has left behind beside the app. Runs on another thread, because it can take seconds.
    std::function<void()> tidyUp = [] {};
    // Ships _template.rib into the default songs folder on startup if absent and initializes its setting.
    bool shipDefaultTemplate = false;
    BrowsedDisk browsed = {};

    static SongFiles ofThisUser();
    // For checks and tests. Nothing is read or written, nothing opens, and there are never unsaved changes.
    static SongFiles none();
};

} // namespace iconsequence
