#pragma once

#include "core/support/Result.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/RunFolder.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// What is known about a recovery copy without opening it.
struct CopyFacts {
    std::string title;
    std::filesystem::path original;    ///< The person's own file. Empty when the song never had one.
    bool keepOriginal = false;         ///< That file is newer or was damaged, and must stay as it is.
    std::int64_t secondsSince1970 = 0; ///< When the copy was made.
};

struct RecoveryCopy {
    std::filesystem::path file;
    std::uint64_t number = 0;
    CopyFacts facts;
};

/// The recovery copies of the song in one running copy of the app, and the notes about its saves.
/// This is "Recovery copies" in docs/spec/saving-and-export.md. Any thread may use it.
///
/// Only the copy with the highest number counts.
class RecoveryFolder {
public:
    RecoveryFolder(Disk& usedDisk, std::unique_ptr<RunFolder> itsFolder);

    std::filesystem::path notes() const { return folder->notes(); }
    std::optional<std::vector<std::filesystem::path>> notesOfOthers() const { return folder->notesOfOthers(); }

    /// The highest number of a copy in this folder, also of those that are only in a note. New ones must be higher.
    std::uint64_t newestNumber() const { return newestFound; }
    /// False when the app could not look for these numbers. Then leave the folder alone until the next start.
    bool isReadable() const { return couldLook; }

    /// Writes a copy, and once it is complete removes the older ones. One that has been dropped meanwhile, or that a
    /// newer one has overtaken, never gets its name.
    Status write(std::uint64_t number, std::string_view songText, const CopyFacts& facts);

    /// Drops this copy and all older ones, also those that are still being written. Says whether they are gone. If
    /// not, the next start may offer one of them.
    bool drop(std::uint64_t newest);

    /// The song of the copies up to this number has been closed. drop() does not wait for them any more. Says whether
    /// they are gone. Call it again if not.
    bool dropClosedSong(std::uint64_t newestOfSong);

    std::optional<RecoveryCopy> newestCopy() const;

    /// Removes the folder when it holds neither a copy nor a note. Then it must not be used again.
    void removeIfEmpty();

private:
    enum class Kind { song, facts, unfinished };

    std::optional<std::set<std::uint64_t>> numbersOf(Kind kind) const;
    std::filesystem::path fileOf(Kind kind, std::uint64_t number) const;
    bool canGetItsName(std::uint64_t number) const;
    void removeUpTo(std::uint64_t number);
    bool areGone(std::uint64_t after, std::uint64_t upTo) const;
    DiskResult writeFiles(std::uint64_t number, std::string_view songText, const CopyFacts& facts);

    Disk& disk;
    std::unique_ptr<RunFolder> folder;

    std::uint64_t newestFound = 0;
    bool couldLook = true;

    mutable std::mutex mutex;
    std::uint64_t newestDropped = 0;
    std::uint64_t newestOfClosedSong = 0;
    std::uint64_t newestComplete = 0;
    std::set<std::uint64_t> beingWritten;
};

} // namespace iconsequence
