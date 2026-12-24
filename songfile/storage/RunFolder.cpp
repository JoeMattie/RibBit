#include "songfile/storage/RunFolder.h"

#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <random>
#include <string>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view lockName = "in-use";

std::string randomName()
{
    std::random_device random;
    return "app-" + std::to_string(random()) + "-" + std::to_string(random());
}

/// Whether the folder may hold unsaved work: a song file, or a note of a save. When a list cannot be read it
/// counts as there.
bool mayHoldWork(Disk& disk, const fs::path& folder)
{
    std::vector<FileInFolder> files;
    const DiskResult listed = disk.list(folder, files);
    if (listed == DiskResult::missing)
        return false;
    if (listed != DiskResult::done)
        return true;
    if (std::ranges::any_of(files, [](const FileInFolder& file) { return isNamedLike(songFile, file.name); }))
        return true;
    std::vector<FileInFolder> notes;
    const DiskResult noted = disk.list(folder / "saves", notes);
    if (noted == DiskResult::missing)
        return false;
    if (noted != DiskResult::done)
        return true;
    return !notes.empty();
}

} // namespace

std::unique_ptr<RunFolder> RunFolder::make(Disk& disk, const fs::path& allFolders)
{
    // Another copy of the app that starts right now may take a new folder for one that was left behind.
    for (int tries = 0; tries < 10; ++tries) {
        const fs::path folder = allFolders / randomName();
        if (disk.look(folder) == Found::folder || disk.makeFolder(folder) != DiskResult::done)
            continue;
        if (auto taken = take(disk, folder))
            return taken;
    }
    return nullptr;
}

std::optional<std::vector<std::unique_ptr<RunFolder>>> RunFolder::leftBehind(
    Disk& disk, const fs::path& allFolders, std::vector<fs::path>* notReadable)
{
    std::vector<std::string> names;
    std::vector<std::unique_ptr<RunFolder>> folders;
    if (disk.listFolders(allFolders, names) != DiskResult::done && disk.look(allFolders) != Found::nothing)
        return std::nullopt;
    std::ranges::sort(names);
    for (const std::string& name : names) {
        const fs::path folder = allFolders / pathOf(name);
        DiskResult result = DiskResult::done;
        if (auto taken = take(disk, folder, &result))
            folders.push_back(std::move(taken));
        else if (notReadable && result != DiskResult::inUse && result != DiskResult::missing &&
                 disk.look(folder) != Found::nothing && mayHoldWork(disk, folder))
            notReadable->push_back(folder);
    }
    return folders;
}

std::unique_ptr<RunFolder> RunFolder::take(Disk& disk, const fs::path& folder, DiskResult* result)
{
    std::unique_ptr<FolderLock> lock;
    const DiskResult locked = disk.lock(folder / lockName, lock);
    if (result)
        *result = locked;
    if (locked != DiskResult::done || !lock)
        return nullptr;
    return std::unique_ptr<RunFolder>(new RunFolder(disk, folder, std::move(lock)));
}

RunFolder::RunFolder(Disk& usedDisk, fs::path itsPath, std::unique_ptr<FolderLock> itsLock)
    : disk(usedDisk), folder(std::move(itsPath)), lock(std::move(itsLock))
{
}

std::optional<std::vector<fs::path>> RunFolder::notesOfOthers() const
{
    const fs::path allFolders = folder.parent_path();
    std::vector<std::string> names;
    if (disk.listFolders(allFolders, names) != DiskResult::done)
        return std::nullopt;
    std::vector<fs::path> others;
    for (const std::string& name : names)
        if (const fs::path other = allFolders / pathOf(name); other != folder)
            others.push_back(notesIn(other));
    return others;
}

void RunFolder::removeIfEmpty()
{
    static_cast<void>(disk.removeEmptyFolder(notes()));
    std::vector<FileInFolder> files;
    std::vector<std::string> folders;
    const bool isEmpty = disk.list(folder, files) == DiskResult::done &&
                         disk.listFolders(folder, folders) == DiskResult::done && folders.empty() &&
                         std::ranges::all_of(files, [](const FileInFolder& file) { return file.name == lockName; });
    if (!lock || !isEmpty)
        return;
    lock.reset();
    static_cast<void>(disk.remove(folder / lockName));
    static_cast<void>(disk.removeEmptyFolder(folder));
}

} // namespace iconsequence
