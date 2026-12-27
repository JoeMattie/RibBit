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
    int millisecondsUntilReading = 200; // Then the app says that it is still reading.
    int millisecondsUntilNoAnswer = 5'000;
};

// Everything outside the app that the song desk uses: the disk, the system's file window, Finder or Explorer, and
// the Recycle Bin.
struct SongFiles {
    AppFolders folders;
    Disk& disk =
        realDisk(); // For the spare copies, and for songs that come from the folder of another copy of the app.
    std::unique_ptr<SongKeeper> keeper;
    std::unique_ptr<SoundExport> sound;
    std::unique_ptr<FileWindows> windows;
    std::function<void(const juce::File&)> showInFolder;
    // Returns whether it is gone. If not, it is still there. Runs on another thread.
    std::function<bool(const juce::File&)> moveToRecycleBin;
    // Removes what a crash has left behind beside the app. Runs on another thread, because it can take seconds.
    std::function<void()> tidyUp = [] {};
    BrowsedDisk browsed = {};
    // For the files that somebody chooses or deletes. It has to be there until the app ends, like the one above.
    Disk& chosen = realDisk();

    static SongFiles ofThisUser();
    // For checks and tests. Nothing is read or written, nothing opens, and there are never unsaved changes.
    static SongFiles none();
};

} // namespace iconsequence
