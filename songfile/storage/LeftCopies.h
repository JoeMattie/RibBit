#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/RecoveryFolder.h"
#include "songfile/storage/SafeSave.h"
#include "songfile/storage/SongKeeper.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace iconsequence {

/// The folder of one running copy of the app, and what saves songs with it.
struct SongFolder {
    SongFolder(Disk& disk, std::unique_ptr<RunFolder> folder, const std::filesystem::path& home);
    SongFolder(const SongFolder&) = delete;
    SongFolder& operator=(const SongFolder&) = delete;

    RecoveryFolder copies;
    SafeSave saves; ///< Only for the thread that saves.
};

struct EarlierSave {
    std::shared_ptr<SongFolder> folder;
    SaveEnd end;
};

struct LeftBehind {
    std::vector<LeftCopy> copies;
    /// Files and folders that may hold unsaved work, but cannot be read just now.
    std::vector<std::filesystem::path> notReadable;
    /// Those that are not finished, and those that left files next to the song.
    std::vector<EarlierSave> saves;
};

/// Settles the saves of all runs of the app that have ended, and then looks for songs to recover. Folders with
/// nothing left in them are removed, and those that cannot be read just now stay for the next start. The home folder is
/// that of this copy of the app.
LeftBehind findLeftBehind(Disk& disk, const std::filesystem::path& allFolders,
                          const std::filesystem::path& home = {});

/// Moves a copy with otherWorkStays into a folder of its own, because the app deletes older copies where it goes on.
/// The folder before that goes when nothing else is in it.
Result<LeftCopy> moveToOwnFolder(Disk& disk, const std::filesystem::path& allFolders, LeftCopy copy,
                                 const std::filesystem::path& home = {});

} // namespace iconsequence
