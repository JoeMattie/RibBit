#pragma once

#include "songfile/storage/Disk.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>

namespace iconsequence {

/// On Windows, a virus scanner or OneDrive may hold a file for a moment. Then it cannot be renamed or deleted, and
/// perhaps not even read. And while one copy of the app adds a line to a note, another one cannot. So what is refused is
/// tried again for two seconds.
///
/// A file that was held all that time gets one try from then on, until that works. Every save looks after the earlier
/// ones first that could not finish. If it waited for the files of all of them again, each save and closing the app
/// would take longer and longer.
///
/// Several threads may use it at the same time.
class Patience {
public:
    /// Tests pass a way to wait that takes no time.
    explicit Patience(std::function<void(std::chrono::milliseconds)> usedWait = {});

    /// The action renames, deletes or reads this file or folder, or adds to it.
    DiskResult tryUntilFree(const std::filesystem::path& path, const std::function<DiskResult()>& action);

private:
    bool isKnownAsHeld(const std::filesystem::path& path);
    void remember(const std::filesystem::path& path, bool isHeld);

    const std::function<void(std::chrono::milliseconds)> wait;
    std::mutex mutex;
    std::set<std::filesystem::path> held;
};

} // namespace iconsequence
