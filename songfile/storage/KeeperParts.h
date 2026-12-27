#pragma once

#include "songfile/format/SoundRules.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNames.h"
#include "songfile/storage/SongKeeper.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>

namespace iconsequence {

/// What a SongKeeper works with. Tests put their own in.
struct KeeperParts {
    /// Does what it is given later, one after the other.
    using Lane = std::function<void(std::function<void()>)>;

    Disk& disk;
    std::filesystem::path folder;
    SoundRules rules;
    Lane saves;
    Lane copies; ///< Not the same as for saves, because saving to a USB stick can be slow.
    Lane screen;
    std::function<std::chrono::milliseconds()> clock; ///< Never goes back.
    std::function<std::int64_t()> secondsSince1970;
    /// Where this copy of the app has its songs. Without one, recovery copies know their songs by the whole path only.
    std::filesystem::path home = {};
    /// To find the files that were brought over into that home folder.
    UserFolders user = {};
    /// Reads the songs that somebody opens. Nobody waits for it, so a drive that never answers holds up neither a save
    /// nor the end of the app. Without one, that is work for the thread that saves.
    Lane reads = {};
};

std::unique_ptr<SongKeeper> makeSongKeeper(KeeperParts parts);

} // namespace iconsequence
