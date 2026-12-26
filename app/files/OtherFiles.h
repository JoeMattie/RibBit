#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <functional>
#include <optional>

namespace iconsequence {

// Files that have to be on the disk before the app closes, besides the song: the person's own sounds.
//
// SongDesk also keeps spare copies of them, as it does for songs.
class OtherFiles {
public:
    virtual ~OtherFiles() = default;

    // Finishes every file, and asks about what would be lost. Then says whether the app may close.
    virtual void finish(std::function<void(bool mayClose)> then) = 0;
    // Whether nothing new has come since then.
    virtual bool areFinished() const = 0;

    // SongDesk sets these, to hear about every change. What was in a file that is gone is only known when the person
    // has deleted it, and not when it only has another name now.
    std::function<void(const std::filesystem::path&)> fileWasSaved = [](auto&&...) {};
    std::function<void(const std::filesystem::path&, const std::optional<Checksum>&)> fileIsGone = [](auto&&...) {};
    // Files have come into their folder, such as from the spare copies.
    virtual void lookForNew() {}
};

} // namespace iconsequence
