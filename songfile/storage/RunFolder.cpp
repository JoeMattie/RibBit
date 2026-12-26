#include "songfile/storage/RunFolder.h"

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

/// Whether anything but its lock is in the folder of a run, or may be.
bool mayHoldWork(Disk& disk, const fs::path& folder, const fs::path& notes)
{
    const auto hasFiles = [&](const fs::path& place) {
        std::vector<FileInFolder> files;
        const DiskResult listed = disk.list(place, files);
        if (listed != DiskResult::done)
            return listed != DiskResult::missing;
        return std::ranges::any_of(files, [](const FileInFolder& file) { return file.name != lockName; });
    };
    return hasFiles(folder) || hasFiles(notes);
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
                 disk.look(folder) != Found::nothing && mayHoldWork(disk, folder, notesIn(folder)))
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
    auto others = notesOfAll(disk, folder.parent_path());
    if (others)
        std::erase(*others, notes());
    return others;
}

std::optional<std::vector<fs::path>> RunFolder::notesOfAll(Disk& disk, const fs::path& allFolders)
{
    std::vector<std::string> names;
    if (disk.listFolders(allFolders, names) != DiskResult::done)
        return std::nullopt;
    std::vector<fs::path> all;
    for (const std::string& name : names)
        all.push_back(notesIn(allFolders / pathOf(name)));
    return all;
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
