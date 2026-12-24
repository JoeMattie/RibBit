#pragma once

#include "songfile/storage/Disk.h"

#include <atomic>
#include <chrono>

namespace iconsequence::test {

/// The disk of this computer. A test that uses it for more than 15 seconds writes its next calls to the output, each
/// before it is made. So the output shows what a test waits for that never ends.
class WatchedDisk final : public Disk {
public:
    std::filesystem::path resolved(const std::filesystem::path& path) override;
    Found look(const std::filesystem::path& path) override;
    bool canChange(const std::filesystem::path& path) override;
    DiskResult read(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) override;
    DiskResult checksum(const std::filesystem::path& path, Checksum& result) override;
    DiskResult list(const std::filesystem::path& folder, std::vector<FileInFolder>& files) override;
    DiskResult listFolders(const std::filesystem::path& folder, std::vector<std::string>& names) override;
    bool canRenameSafely(const std::filesystem::path& folder) override;
    std::optional<std::uint64_t> freeSpace(const std::filesystem::path& folder) override;
    bool isSameFile(const std::filesystem::path& one, const std::filesystem::path& other) override;
    bool isLink(const std::filesystem::path& path) override;
    DiskResult makeFile(const std::filesystem::path& path, std::unique_ptr<NewFile>& file) override;
    DiskResult append(const std::filesystem::path& path, std::string_view contents) override;
    DiskResult flush(const std::filesystem::path& path) override;
    DiskResult rename(const std::filesystem::path& from, const std::filesystem::path& to) override;
    DiskResult remove(const std::filesystem::path& path) override;
    DiskResult removeOurs(const std::filesystem::path& path, const Checksum& content) override;
    DiskResult makeFolder(const std::filesystem::path& folder) override;
    DiskResult removeEmptyFolder(const std::filesystem::path& folder) override;
    std::unique_ptr<FolderLock> lock(const std::filesystem::path& file) override;

private:
    Disk& realDiskFor(const char* call, const std::filesystem::path& path);

    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    std::atomic<int> written{0};
};

} // namespace iconsequence::test
