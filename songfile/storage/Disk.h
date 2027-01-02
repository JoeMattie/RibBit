#pragma once

#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// How a call to the disk ended.
enum class DiskResult {
    done,
    missing,     ///< The folder is there, but no such file is in it.
    taken,       ///< Something else has the name. Nothing was changed.
    notAllowed,
    locked,      ///< Somebody has locked this file in Finder, so it keeps its name and its place.
    inUse,       ///< Another program has the file open.
    full,
    unreachable, ///< The folder or its drive is not there.
    tooBig,
    notOurs,     ///< The file is not the one that was to be removed. It stays as it is.
    otherDrive,  ///< The new name is on another drive than the file. Nothing was changed, and nothing copies it there.
    failed       ///< Any other reason.
};

/// After a removal: whether the file is not there any more.
inline bool isGone(DiskResult result)
{
    return result == DiskResult::done || result == DiskResult::missing;
}

/// What a name stands for.
enum class Found { nothing, file, folder, unreachable };

struct FileInFolder {
    std::string name;
    std::optional<std::filesystem::file_time_type> changed; ///< Empty when it cannot be read.
    bool isLink = false; ///< The name only leads to a file in another place, and changed is about that one.
};

/// One name in a folder that a person looks through.
struct NameToShow {
    std::string name;
    bool isFolder = false; ///< Also when nobody can say what it is.
    std::optional<std::filesystem::file_time_type> changed; ///< Of a file. Empty when it cannot be read.
    bool isLink = false; ///< The name only leads to a file in another place, and changed is about that one.
};

/// Tells one content from another. It is no protection against somebody who wants to deceive us.
struct Checksum {
    std::uint64_t size = 0;
    std::uint64_t hash = 14'695'981'039'346'656'037U;

    void add(std::string_view bytes);
    std::string toText() const;
    static std::optional<Checksum> fromText(std::string_view text);

    friend auto operator<=>(const Checksum&, const Checksum&) = default;
};

Checksum checksumOf(std::string_view bytes);

/// Says whether to go on with what comes next.
using GoOn = std::function<bool()>;

/// While this exists, no other running copy of the app gets the same lock. The system lets go of it when the
/// app stops, however that happens.
class FolderLock {
public:
    virtual ~FolderLock() = default;
};

/// A new file while it is still open. Until it is closed, the app knows that it is its own, whatever its name.
class NewFile {
public:
    virtual ~NewFile() = default; ///< Closes the file and leaves it there.

    virtual DiskResult write(std::string_view bytes) = 0;
    /// Puts everything so far on the disk.
    virtual DiskResult flush() = 0;
    /// Reads the file from its beginning, and stops early when goOn says no. After this, only discard() is allowed.
    virtual DiskResult readBack(Checksum& result, const GoOn& goOn) = 0;
    /// Deletes the file, whatever is in it. When its name leads to another file by now, that one stays, as notOurs.
    virtual DiskResult discard() = 0;
};

/// The few things that saving needs from a disk. Tests put another one in its place that fails or stops
/// where they want.
///
/// Unless a call says otherwise, whatever returns done is on the disk, and still there after a power cut. No call
/// ever replaces or removes a file that its caller did not name.
class Disk {
public:
    virtual ~Disk() = default;

    /// Follows links, so that saving changes the file that a link points to and not the link.
    virtual std::filesystem::path resolved(const std::filesystem::path& path) = 0;
    /// While a drive is out, everything on it is unreachable, and so is the folder that the drive itself is.
    virtual Found look(const std::filesystem::path& path) = 0;
    /// Whether an existing file may be changed.
    virtual bool canChange(const std::filesystem::path& path) = 0;

    /// Of a longer file only the beginning, which is a little more than mostBytes, and tooBig.
    virtual DiskResult read(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) = 0;
    /// The same for the app's own lists, without which it would forget something. When another program has the file, such
    /// as one that looks for viruses, this waits, but not for ever.
    virtual DiskResult readPatiently(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents)
    {
        return read(path, mostBytes, contents);
    }
    virtual DiskResult checksum(const std::filesystem::path& path, Checksum& result) = 0;
    /// Whether somebody who reads this file has to wait until the system has fetched it from the cloud.
    virtual bool isOnlyInCloud(const std::filesystem::path&) { return false; }
    /// Works for many files that cannot be read, too. Empty when the app cannot tell.
    virtual std::optional<std::uint64_t> sizeOf(const std::filesystem::path& file) = 0;
    /// This and the next two: when there is no such folder, Windows says the same as for a drive that is out, and a Mac
    /// says `missing` for both. Only isDeleted() tells them apart.
    virtual DiskResult list(const std::filesystem::path& folder, std::vector<FileInFolder>& files) = 0;
    virtual DiskResult listFolders(const std::filesystem::path& folder, std::vector<std::string>& names) = 0;
    /// Links in this folder that lead to a drive that is out. Nobody can say what is there. The other calls that list
    /// leave out every link to nothing, and this one leaves out those to something that somebody has deleted.
    virtual DiskResult listLinksToMissingDrives(const std::filesystem::path& folder,
                                                std::vector<std::string>& names) = 0;

    /// The folders in this one that the system does not hide, and the files whose names isWanted() takes. The system is
    /// asked nothing about any other file, because there can be very many. Links are as for the calls above, and so is
    /// the answer for a folder that is not there. It stops early when goOn says no, and then the answer means nothing.
    virtual DiskResult browse(const std::filesystem::path& folder, const std::function<bool(std::string_view)>& isWanted,
                              const GoOn& goOn, std::vector<NameToShow>& found);
    /// The top folder of each drive, also of one that does not answer. This waits for none of them.
    virtual std::vector<std::filesystem::path> drives() { return {}; }

    /// Tells the drive of this folder from another one that has the same letter at another time. Empty when the system
    /// does not say, or when there is no such folder.
    virtual std::string numberOfDrive(const std::filesystem::path&) { return {}; }
    /// Whether rename() can work in this folder. Some drives cannot do that without the risk of replacing a file.
    virtual bool canRenameSafely(const std::filesystem::path& folder) = 0;
    /// Whether a save can work in this folder. That is also so on a USB stick in ExFAT or FAT32 format on a Mac, where
    /// a rename is not one step: for a moment the file can have no name, and a file that takes the new name in just
    /// that moment is replaced. A save always has a second whole file beside the one that it renames.
    virtual bool canSaveSafely(const std::filesystem::path& folder) { return canRenameSafely(folder); }
    /// For new files in this folder, as far as the system says.
    virtual std::optional<std::uint64_t> freeSpace(const std::filesystem::path& folder) = 0;
    /// Whether the two names lead to the same file. Empty when the app cannot tell, and also when one is not there.
    virtual std::optional<bool> isSameFile(const std::filesystem::path& one, const std::filesystem::path& other) = 0;
    /// Whether the name itself only leads to a file in another place. On Windows every reparse point counts as that.
    virtual bool isLink(const std::filesystem::path& path) = 0;

    /// When the name is taken, that file stays as it is.
    virtual DiskResult makeFile(const std::filesystem::path& path, std::unique_ptr<NewFile>& file) = 0;
    /// When another copy of the app is adding to it just now, this waits, but not for ever.
    virtual DiskResult append(const std::filesystem::path& path, std::string_view contents) = 0;
    /// Puts what the system still holds in memory for this file on the disk.
    virtual DiskResult flush(const std::filesystem::path& path) = 0;
    /// Gives a file this date of its last change. After a power cut it may have the old one again.
    virtual DiskResult setChanged(const std::filesystem::path& path, std::filesystem::file_time_type time) = 0;

    /// Never replaces anything. When the new name is taken, nothing changes.
    virtual DiskResult rename(const std::filesystem::path& from, const std::filesystem::path& to) = 0;
    /// Only for the app's own private folder, where the name is enough.
    virtual DiskResult remove(const std::filesystem::path& path) = 0;
    /// For everywhere else: looks at the content directly before it removes the file. Another content is notOurs.
    virtual DiskResult removeOurs(const std::filesystem::path& path, const Checksum& content) = 0;

    virtual DiskResult makeFolder(const std::filesystem::path& folder) = 0; ///< With the folders around it.
    virtual DiskResult removeEmptyFolder(const std::filesystem::path& folder) = 0;

    /// Takes the lock at this name. done with lock; inUse when another copy of the app has it; missing when it is gone.
    virtual DiskResult lock(const std::filesystem::path& file, std::unique_ptr<FolderLock>& lock) = 0;
};

/// False for a folder that nobody can reach, because its drive is out or for lack of rights. It may still be there.
bool isDeleted(Disk& disk, std::filesystem::path folder);
/// The same for a file.
bool isFileDeleted(Disk& disk, const std::filesystem::path& file);
/// Of the drive on which this folder has its place now, also when there is no such folder.
std::string numberOfDriveAround(Disk& disk, std::filesystem::path folder);

/// Such as the file that appears when somebody only opens a folder in Finder.
bool isMadeBySystem(const FileInFolder& file);
using IgnoreFile = bool (*)(Disk&, const std::filesystem::path& folder, const FileInFolder&);
/// Only system files and explicitly ignored files. An unreadable folder is not empty.
bool isMissingOrEmpty(Disk& disk, const std::filesystem::path& folder, IgnoreFile ignore = nullptr);

/// Makes a file, reads it again and compares it. If anything fails, the file is gone.
DiskResult writeNewFile(Disk& disk, const std::filesystem::path& path, std::string_view contents);

/// The disk of this computer. A program that puts names in order has to ask for it before its first thread starts. On a
/// Mac, this also sets up the language for that order, which the system does not let two threads do at the same moment.
Disk& realDisk();

/// A path as UTF-8 text, and back, the same on every system. Empty when it cannot be written as text.
std::string textOf(const std::filesystem::path& path);
std::filesystem::path pathOf(std::string_view text);

} // namespace iconsequence
