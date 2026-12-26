#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

/// A private folder of one running copy of the app. While this exists, no other copy gets it. When the app is
/// killed, the next start finds it.
class RunFolder {
public:
    /// A new one inside this folder. Empty when it cannot be made.
    static std::unique_ptr<RunFolder> make(Disk& disk, const std::filesystem::path& allFolders);

    /// Those of copies of the app that are not running any more. Nothing when the app cannot look. A folder whose lock
    /// is refused for another reason than another copy having it is added to notReadable when it may hold work.
    static std::optional<std::vector<std::unique_ptr<RunFolder>>> leftBehind(
        Disk& disk, const std::filesystem::path& allFolders,
        std::vector<std::filesystem::path>* notReadable = nullptr);

    const std::filesystem::path& path() const { return folder; }
    std::filesystem::path notes() const { return notesIn(folder); } ///< For the notes of one SafeSave.
    /// The same of every other copy of the app, running or killed. Nothing when the app cannot look.
    std::optional<std::vector<std::filesystem::path>> notesOfOthers() const;
    static std::optional<std::vector<std::filesystem::path>> notesOfAll(Disk& disk,
                                                                        const std::filesystem::path& allFolders);

    /// Lets go of it and removes it, unless something is in it. Then it must not be used again.
    void removeIfEmpty();

private:
    RunFolder(Disk& usedDisk, std::filesystem::path itsPath, std::unique_ptr<FolderLock> itsLock);
    static std::unique_ptr<RunFolder> take(Disk& disk, const std::filesystem::path& folder, DiskResult* result = nullptr);
    static std::filesystem::path notesIn(const std::filesystem::path& folder) { return folder / "saves"; }

    Disk& disk;
    std::filesystem::path folder;
    std::unique_ptr<FolderLock> lock;
};

} // namespace iconsequence
