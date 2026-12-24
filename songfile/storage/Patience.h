#pragma once

#include "songfile/storage/Disk.h"

#include <chrono>
#include <filesystem>
#include <functional>

namespace iconsequence {

/// On Windows, a virus scanner or OneDrive may hold a new file for a moment. Then it cannot be renamed or deleted. So
/// what is refused is tried again for two seconds.
class Patience {
public:
    /// Tests pass a way to wait that takes no time.
    explicit Patience(std::function<void(std::chrono::milliseconds)> usedWait = {});

    /// The action renames or deletes this file or folder.
    DiskResult tryUntilFree(const std::filesystem::path& path, const std::function<DiskResult()>& action);

private:
    const std::function<void(std::chrono::milliseconds)> wait;
};

} // namespace iconsequence
