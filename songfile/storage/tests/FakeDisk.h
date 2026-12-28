#pragma once

#include "songfile/storage/Disk.h"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence::test {

/// Thrown in place of the app being killed.
struct Stopped {};

struct FakeFile {
    std::string contents;
    int identity = 0; ///< Stays when the file is renamed. Another file under the same name has another one.
    int changed = 0;
};

/// A disk in memory that can stop the app at any call, or fail from there on. Other programs work on it through
/// put(), takeAway() and beforeCall.
class FakeDisk final : public Disk {
public:
    enum class Moment { before, during, after };

    /// Stops the app at the call with this number, counted from 1. After that nothing changes until restart().
    void stopAt(int call, Moment moment);
    /// From this call on, the same thing goes on failing until repair(): for a full disk whatever needs space, for a
    /// drive that is gone everything on it, and otherwise this kind of call for this file.
    void failFrom(int call, DiskResult result);
    /// Only this one fails. The next one works again, also when it is the same call.
    void failOnly(int call, DiskResult result);
    /// Lets every call of one kind fail, such as "rename", for files whose name has this in it.
    void failEvery(const std::string& kind, const std::string& partOfName, DiskResult result);
    enum class Unreadable { kind, time };
    /// Makes the kind or the time of names with this part unreadable in the next list call, or in every one.
    void unreadableOnce(const std::string& partOfName, Unreadable which);
    void unreadableEverywhere(const std::string& partOfName, Unreadable which);
    /// Makes lock() at this file fail with this result until repair().
    void refuseLock(const std::filesystem::path& file, DiskResult result);
    /// Until repair(), isSameFile() cannot tell for two different names that are both there.
    void failComparisons();
    void repair();
    void restart(); ///< The calls are counted from 0 again.
    void killApp() { locks.clear(); } ///< Nobody holds a folder any more.

    int calls() const { return callCount; }
    std::uint64_t bytesRead = 0; ///< By read(), so that a test can see whether a large file was read to its end.
    /// The kind and the name of the call with this number.
    const std::string& call(int number) const { return history.at(static_cast<std::size_t>(number) - 1); }
    /// Where the app can stop so that the next start finds something else each time: before each call that changes
    /// something, and in the middle of a write. A stop at any other call leaves the same as one of these.
    std::vector<std::pair<int, Moment>> stops() const;

    /// Called before each call takes a look or changes anything. Take it away before anything goes that it uses: an app
    /// still uses the disk while it closes.
    std::function<void(const std::string& kind, const std::filesystem::path& path)> beforeCall;
    /// Called after each call has done its work, so that a test can change the disk while another call goes on.
    std::function<void(const std::string& kind, const std::filesystem::path& path)> afterCall;
    /// Called with the names that listFolders() has found, because each drive lists them in an order of its own.
    std::function<void(std::vector<std::string>& names)> arrangeFolders;
    /// Called while readPatiently() waits for a file that another program has.
    std::function<void()> whileWaiting;

    /// The drive in this folder goes out, but the folder is still there and empty, as in /Volumes for a moment. It has
    /// the number of the computer's own drive then, and nobody can make a file in it.
    void takeOutOf(const std::filesystem::path& folder);
    void putBackIn(const std::filesystem::path& folder);

    void put(const std::filesystem::path& path, std::string contents);
    void takeAway(const std::filesystem::path& path) { files.erase(path); }
    bool has(const std::filesystem::path& path) const { return files.contains(path); }
    std::optional<std::string> at(const std::filesystem::path& path) const;
    std::vector<std::filesystem::path> filesIn(const std::filesystem::path& folder) const; ///< Also further inside.

    std::map<std::filesystem::path, FakeFile> files;
    std::set<std::filesystem::path> folders;
    std::set<std::filesystem::path> readOnly;
    std::set<std::filesystem::path> removedDrives;
    std::set<std::filesystem::path> drivesThatCannotRename;
    /// As a stick in ExFAT or FAT32 format on a Mac. A file has no name any more when the app stops during its rename.
    std::set<std::filesystem::path> drivesThatRenameInSteps;
    /// Then it has both names instead, and they lead to the same data. That is spoilt when one of them is deleted.
    bool keepsBothNames = false;
    /// What macOS does as soon as it finds that: one of the two names, in their order, keeps the data, and the other one
    /// leads to an empty file.
    void giveDataToOneName(bool toTheFirst);
    /// As some systems do it on such a stick, because an empty file has no place there. isSameFile() goes by that.
    bool emptyFilesHaveOneNumber = false;
    std::map<std::filesystem::path, std::string> driveNumbers;
    std::vector<std::filesystem::path> driveFolders; ///< What drives() says.
    std::set<std::filesystem::path> onlyInCloud; ///< The other calls work with them as with any file.
    /// Other names that lead to a file, such as a link, or other upper and lower case. With files and folders under the
    /// name of a link, everything behind it is out together with the drive that it leads to.
    std::map<std::filesystem::path, std::filesystem::path> links;
    /// As on Windows, a folder that nobody may look at counts as a link.
    std::set<std::filesystem::path> notJudged;
    /// Names for which look() gives no kind, as Windows does at the root of a network share.
    std::set<std::filesystem::path> lookSaysNothing;
    /// As on Windows and on most Macs, "bus" is the same name as "Bus" there.
    std::set<std::filesystem::path> drivesThatIgnoreCase;
    std::optional<std::uint64_t> space;

    /// Called before resolved() looks at a link, so that a test can make it wait or fail.
    std::function<void(const std::filesystem::path&)> beforeResolved;
    std::filesystem::path resolved(const std::filesystem::path& path) override
    {
        if (beforeResolved)
            beforeResolved(path);
        const auto link = links.find(path);
        return link == links.end() || leadsToMissingDrive(path) ? path : link->second;
    }
    Found look(const std::filesystem::path& path) override;
    bool canChange(const std::filesystem::path& path) override { return !readOnly.contains(path); }
    DiskResult read(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) override;
    DiskResult readPatiently(const std::filesystem::path& path, std::size_t mostBytes, std::string& contents) override;
    DiskResult checksum(const std::filesystem::path& path, Checksum& result) override;
    bool isOnlyInCloud(const std::filesystem::path& path) override { return onlyInCloud.contains(path); }
    std::optional<std::uint64_t> sizeOf(const std::filesystem::path& path) override;
    DiskResult list(const std::filesystem::path& folder, std::vector<FileInFolder>& found) override;
    DiskResult listFolders(const std::filesystem::path& folder, std::vector<std::string>& found) override;
    DiskResult listLinksToMissingDrives(const std::filesystem::path& folder, std::vector<std::string>& found) override;
    std::vector<std::filesystem::path> drives() override { return driveFolders; }
    std::string numberOfDrive(const std::filesystem::path& folder) override;
    bool canRenameSafely(const std::filesystem::path& folder) override
    {
        return canSaveSafely(folder) && !drivesThatRenameInSteps.contains(folder);
    }
    bool canSaveSafely(const std::filesystem::path& folder) override
    {
        return !drivesThatCannotRename.contains(folder);
    }
    std::optional<std::uint64_t> freeSpace(const std::filesystem::path&) override { return space; }
    std::optional<bool> isSameFile(const std::filesystem::path& one, const std::filesystem::path& other) override;
    bool isLink(const std::filesystem::path& path) override { return links.contains(path) || notJudged.contains(path); }
    DiskResult makeFile(const std::filesystem::path& path, std::unique_ptr<NewFile>& file) override;
    DiskResult append(const std::filesystem::path& path, std::string_view contents) override;
    DiskResult flush(const std::filesystem::path& path) override;
    DiskResult setChanged(const std::filesystem::path& path, std::filesystem::file_time_type changed) override;
    DiskResult rename(const std::filesystem::path& from, const std::filesystem::path& to) override;
    DiskResult remove(const std::filesystem::path& path) override;
    DiskResult removeOurs(const std::filesystem::path& path, const Checksum& content) override;
    DiskResult makeFolder(const std::filesystem::path& folder) override;
    DiskResult removeEmptyFolder(const std::filesystem::path& folder) override;
    DiskResult lock(const std::filesystem::path& file, std::unique_ptr<FolderLock>& lock) override;

private:
    friend class FakeNewFile;
    friend class FakeLock;
    using Work = std::function<void()>;

    void moveFolder(const std::filesystem::path& from, const std::filesystem::path& to);
    void deleteFile(const std::filesystem::path& path);

    struct Failing {
        std::string kind;       ///< Empty for every kind.
        std::string partOfName; ///< Empty for every file.
        DiskResult result;
    };

    struct UnreadableName {
        std::string partOfName;
        Unreadable which;
        bool once = false;
    };

    bool isUnreadable(const std::string& name, Unreadable which) const;

    /// Counts a call. work says what it does, once nothing fails or stops it. firstHalf is what it leaves when the
    /// app is stopped while it runs.
    DiskResult call(const std::string& kind, const std::filesystem::path& path, const std::function<DiskResult()>& work,
                    const Work& firstHalf = {});
    bool leadsToMissingDrive(const std::filesystem::path& path) const;
    std::optional<DiskResult> failureOf(const std::string& kind, const std::filesystem::path& path) const;
    bool isReachable(const std::filesystem::path& folder) const;
    std::filesystem::path nameOf(int identity) const;
    /// The path as it is spelled on the disk, if something is there.
    std::filesystem::path there(const std::filesystem::path& asked) const;

    std::set<std::filesystem::path> emptyPlaces; ///< See takeOutOf().
    std::map<std::filesystem::path, FakeFile> filesOut;
    int callCount = 0;
    std::vector<std::string> history;
    int stopCall = 0;
    Moment stopMoment = Moment::before;
    bool isStopped = false;
    int failCall = 0;
    int onlyFailCall = 0;
    DiskResult failResult = DiskResult::failed;
    std::vector<Failing> failing;
    std::vector<UnreadableName> unreadable;
    std::map<std::filesystem::path, DiskResult> lockRefusals;
    bool comparisonsFail = false;
    std::set<std::filesystem::path> gone; ///< Drives that failFrom() has taken away.
    std::set<std::filesystem::path> locks;
    int newestIdentity = 0;
    int time = 0;
};

} // namespace iconsequence::test
