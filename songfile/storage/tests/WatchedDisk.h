#pragma once

#include "songfile/storage/Disk.h"

#include <functional>

namespace iconsequence::test {

class Calls;

/// The disk of this computer. When a test uses it for more than 15 seconds, the output says every five seconds which
/// calls are under way and for how long. So it shows what a test waits for that never ends, and also when that is not
/// the disk.
class WatchedDisk final : public Disk {
public:
    WatchedDisk();
    ~WatchedDisk() override;

    /// Runs right before a rename, on the thread that asks for it.
    std::function<void()> beforeRename;

    std::filesystem::path resolved(const std::filesystem::path& path) override;
    Found look(const std::filesystem::path& path) override;
    bool canChange(const std::filesystem::path& path) override;
    DiskResult read(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) override;
    DiskResult checksum(const std::filesystem::path& path, Checksum& result) override;
    std::optional<std::uint64_t> sizeOf(const std::filesystem::path& path) override;
    DiskResult list(const std::filesystem::path& folder, std::vector<FileInFolder>& files) override;
    DiskResult listFolders(const std::filesystem::path& folder, std::vector<std::string>& names) override;
    DiskResult listLinksToMissingDrives(const std::filesystem::path& folder, std::vector<std::string>& names) override;
    std::string numberOfDrive(const std::filesystem::path& folder) override;
    bool canRenameSafely(const std::filesystem::path& folder) override;
    bool canSaveSafely(const std::filesystem::path& folder) override;
    std::optional<std::uint64_t> freeSpace(const std::filesystem::path& folder) override;
    std::optional<bool> isSameFile(const std::filesystem::path& one, const std::filesystem::path& other) override;
    bool isLink(const std::filesystem::path& path) override;
    DiskResult makeFile(const std::filesystem::path& path, std::unique_ptr<NewFile>& file) override;
    DiskResult append(const std::filesystem::path& path, std::string_view contents) override;
    DiskResult flush(const std::filesystem::path& path) override;
    DiskResult setChanged(const std::filesystem::path& path, std::filesystem::file_time_type time) override;
    DiskResult rename(const std::filesystem::path& from, const std::filesystem::path& to) override;
    DiskResult remove(const std::filesystem::path& path) override;
    DiskResult removeOurs(const std::filesystem::path& path, const Checksum& content) override;
    DiskResult makeFolder(const std::filesystem::path& folder) override;
    DiskResult removeEmptyFolder(const std::filesystem::path& folder) override;
    DiskResult lock(const std::filesystem::path& file, std::unique_ptr<FolderLock>& lock) override;

private:
    const std::unique_ptr<Calls> calls;
};

} // namespace iconsequence::test
