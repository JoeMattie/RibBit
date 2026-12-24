#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <functional>
#include <optional>

namespace iconsequence::test {

// The real disk, on which another program can do something right before one of the app's renames, or on which
// renaming fails.
class DiskWithOthers final : public Disk {
    using Path = std::filesystem::path;

public:
    // Called on the thread that saves. An answer takes the place of what the app wanted to do.
    std::function<std::optional<DiskResult>(const Path& from, const Path& to)> beforeRename;
    std::function<std::optional<DiskResult>(const Path&)> beforeRead;
    std::function<std::optional<DiskResult>(const Path&)> beforeChecksum;
    std::function<std::optional<DiskResult>(const Path&)> beforeRemoveOurs;
    bool isSafe = true; // Or else it is a drive that cannot rename safely.
    bool canSeeLinks = true;

    Path resolved(const Path& path) override { return real.resolved(path); }
    Found look(const Path& path) override { return real.look(path); }
    bool isLink(const Path& path) override { return canSeeLinks && real.isLink(path); }
    bool canChange(const Path& path) override { return real.canChange(path); }
    DiskResult read(const Path& path, std::size_t mostBytes, std::string& contents) override
    {
        const auto answer = beforeRead ? beforeRead(path) : std::nullopt;
        return answer ? *answer : real.read(path, mostBytes, contents);
    }
    DiskResult checksum(const Path& path, Checksum& result) override
    {
        const auto answer = beforeChecksum ? beforeChecksum(path) : std::nullopt;
        return answer ? *answer : real.checksum(path, result);
    }
    DiskResult list(const Path& folder, std::vector<FileInFolder>& files) override { return real.list(folder, files); }
    DiskResult listFolders(const Path& folder, std::vector<std::string>& names) override
    {
        return real.listFolders(folder, names);
    }
    bool canRenameSafely(const Path& folder) override { return isSafe && real.canRenameSafely(folder); }
    std::optional<std::uint64_t> freeSpace(const Path& folder) override { return real.freeSpace(folder); }
    std::optional<bool> isSameFile(const Path& one, const Path& other) override { return real.isSameFile(one, other); }
    DiskResult makeFile(const Path& path, std::unique_ptr<NewFile>& file) override { return real.makeFile(path, file); }
    DiskResult append(const Path& path, std::string_view contents) override { return real.append(path, contents); }
    DiskResult flush(const Path& path) override { return real.flush(path); }
    DiskResult rename(const Path& from, const Path& to) override
    {
        const auto answer = beforeRename ? beforeRename(from, to) : std::nullopt;
        return answer ? *answer : real.rename(from, to);
    }
    DiskResult remove(const Path& path) override { return real.remove(path); }
    DiskResult removeOurs(const Path& path, const Checksum& content) override
    {
        const auto answer = beforeRemoveOurs ? beforeRemoveOurs(path) : std::nullopt;
        return answer ? *answer : real.removeOurs(path, content);
    }
    DiskResult makeFolder(const Path& folder) override { return real.makeFolder(folder); }
    DiskResult removeEmptyFolder(const Path& folder) override { return real.removeEmptyFolder(folder); }
    DiskResult lock(const Path& file, std::unique_ptr<FolderLock>& lock) override { return real.lock(file, lock); }

private:
    Disk& real = realDisk();
};

} // namespace iconsequence::test
