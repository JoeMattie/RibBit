#pragma once

#include "core/support/Result.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/NumberedName.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/RunFolder.h"
#include "songfile/storage/WhichSong.h"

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

/// What is known about a recovery copy without opening it. The files in it are where they are now, also when the home
/// folder has been moved since the copy was made.
struct CopyFacts {
    std::string title;
    std::filesystem::path original; ///< The file the song is suggested to go to. Empty when it is not known.
    bool keepOriginal = false;      ///< Of ReadReport::keepOriginalSong(). That file must stay as it is.
    std::filesystem::path protectedFile; ///< The file that must not be replaced, when it is known.
    bool originalUnknown = false; ///< Nobody knows which file the song came from, so no file may be replaced.
    bool trackLockWasSwitched = false; ///< Instrument Track Lock Mode, since the song's own file was written.
    WhichSong openAs = WhichSong::a;   ///< Also for copies from before there were two.
    /// Only in the record of a rename: until then, the file had this name. As long as something has it, that is it. The
    /// record names the original, the protected file or both, whichever this file is for the song.
    std::filesystem::path renamedFrom = {};
    std::uint64_t songBegan = 0;  ///< The highest number so far when this song was opened.
    /// Only in the record of a rename: the song was recovered, so the copies from before it began are its own, too.
    bool isRecovered = false;
    std::int64_t secondsSince1970 = 0; ///< When the copy was made.
    /// What was written, so that a spoilt copy can be told. Filled in by write().
    std::optional<Checksum> content = {};
};

/// What a file that gets another name is for its song.
struct FileOfSong {
    std::uint64_t songBegan = 0; ///< As in CopyFacts.
    bool isRecovered = false;    ///< The song was, and nobody has saved it since then.
    bool isOriginal = true;
    bool isProtected = false;
};

struct RecoveryCopy {
    std::filesystem::path file;
    std::uint64_t number = 0; ///< To drop it with all that may go with it.
    CopyFacts facts;
    bool canBeRead = true;                               ///< False when it cannot be read just now.
    std::vector<std::filesystem::path> newerNotReadable; ///< They may hold later work, so they must stay.
};

/// What one save note says that can move a recovery copy to another file.
struct NotedSave {
    /// SaveEnd::newestCopy. Nothing for a copy, or a note that could not be read.
    std::optional<std::uint64_t> copyNumber;
    std::filesystem::path file; ///< The file the save wrote. Empty when its note could not be read.
    bool saved = false;
    bool finished = true;
    bool isRename = false; ///< It counts for the copies from before it as well.
    std::filesystem::path protectedFile = {}; ///< Only for the rename of that file. Then `file` can be empty.
};

/// The recovery copies of the song in one running copy of the app, and the notes about its saves.
/// This is "Recovery copies" in docs/spec/saving-and-export.md. Any thread may use it.
///
/// Only the copy with the highest number counts.
class RecoveryFolder {
public:
    /// The home folder is that of this copy of the app. Without one, files are known by their whole path only.
    RecoveryFolder(Disk& usedDisk, std::unique_ptr<RunFolder> itsFolder, std::filesystem::path home = {});

    const std::filesystem::path& path() const { return folder->path(); }
    std::filesystem::path notes() const { return folder->notes(); }
    std::optional<std::vector<std::filesystem::path>> notesOfOthers() const { return folder->notesOfOthers(); }

    /// The highest number of a copy or a save in this folder, also of those that are only in a note. New ones must be
    /// higher.
    std::uint64_t newestNumber() const { return newestFound; }
    /// False when the app could not look for these numbers. Then leave the folder alone until the next start.
    bool isReadable() const { return couldLook; }
    /// Looks again for the highest numbers, also in the notes. Says whether all of them could be read.
    bool look();

    /// Writes a copy, and once it has been read back under its final name removes the older ones. One that has been
    /// dropped meanwhile, or that a newer one has overtaken, never gets its name.
    Status write(std::uint64_t number, std::string_view songText, const CopyFacts& facts);

    /// Drops this copy and all older ones, also those that are still being written. Says whether they are gone. If
    /// not, the next start may offer one of them.
    bool drop(std::uint64_t newest);

    /// The song has been saved in this file. Copies and saves are counted together, so this drops all copies from before
    /// the save. Newer ones of the same song belong to this file from now on, also those that were made before anybody
    /// knew how the save would end. Says whether all of that is on the disk. Call it again if not.
    bool saved(std::uint64_t save, const std::filesystem::path& file);

    /// The song's file is about to get another name. From now on, all copies of the song belong to whichever of the two
    /// is there, also those from before. So they do even if the app is stopped right after the file has got its name.
    /// Takes a number like a save, and one more. Says whether that is on the disk. Without it, do not rename the file.
    bool willBeRenamed(std::uint64_t rename, const std::filesystem::path& from, const std::filesystem::path& to,
                       const FileOfSong& which);
    /// It has the new name, and another file may get the old one.
    void renamed(std::uint64_t rename, const std::filesystem::path& to, const FileOfSong& which);
    /// It has kept its name.
    void notRenamed(std::uint64_t rename);

    /// The song of the copies up to this number has been closed. drop() does not wait for them any more. Says whether
    /// they are gone. Call it again if not.
    bool dropClosedSong(std::uint64_t newestOfSong);

    /// The newest copy that can be read and is whole. Without one, the newest that cannot be read just now, or else the
    /// newest spoilt one. An error when the folder cannot be listed; nothing when there is no copy.
    Result<std::optional<RecoveryCopy>> newestCopy(const std::vector<NotedSave>& saves = {}) const;

    /// Moves a copy from another folder into this one, which is still empty. Says where it is now.
    Result<std::filesystem::path> take(const RecoveryCopy& copy);

    /// Removes the folder when it holds neither a copy nor a note. Then it must not be used again.
    void removeIfEmpty();

private:
    enum class Kind { song, facts, unfinished, savedFile };

    bool noteFile(std::uint64_t number, const CopyFacts& itsFile);

    static const NumberedName& nameOf(Kind kind);
    std::optional<std::set<std::uint64_t>> numbersOf(Kind kind) const;
    std::filesystem::path fileOf(Kind kind, std::uint64_t number) const;
    CopyFacts factsOf(std::uint64_t number, const std::vector<NotedSave>& saves) const;
    std::optional<CopyFacts> readFacts(Kind kind, std::uint64_t number) const;
    void removeSavedFiles(std::uint64_t before);
    bool canGetItsName(std::uint64_t number) const;
    DiskResult giveItsName(std::uint64_t number, const Checksum& written);
    void removeFiles(std::uint64_t number);
    enum class Condition { whole, spoilt, notReadable };
    Condition conditionOf(std::uint64_t number) const;
    void removeUpTo(std::uint64_t number);
    bool areGone(std::uint64_t after, std::uint64_t upTo) const;
    DiskResult writeFiles(std::uint64_t number, std::string_view songText, CopyFacts facts);

    Disk& disk;
    mutable Places places;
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
