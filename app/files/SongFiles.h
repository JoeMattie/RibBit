#pragma once

#include "AppFolders.h"
#include "FileWindows.h"
#include "SoundExport.h"
#include "songfile/storage/SongKeeper.h"

namespace iconsequence {

// Everything outside the app that the song desk uses: the disk, the system's file windows, Finder or Explorer, and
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

    static SongFiles ofThisUser();
    // For checks and tests. Nothing is read or written, nothing opens, and there are never unsaved changes.
    static SongFiles none();
};

} // namespace iconsequence
