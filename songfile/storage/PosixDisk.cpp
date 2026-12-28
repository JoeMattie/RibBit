#include "songfile/storage/Disk.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderWork.h"

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <CoreServices/CoreServices.h>
#include <sys/attr.h>
#include <sys/mount.h>
#endif
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

DiskResult resultOf(int error)
{
    if (error == EAGAIN || error == EWOULDBLOCK)
        return DiskResult::inUse;
    switch (error) {
    case ENOENT: return DiskResult::missing;
    case ENOTDIR:
    case ENXIO:
    case ENODEV: return DiskResult::unreachable;
    case EEXIST:
    case ENOTEMPTY: return DiskResult::taken;
    case EACCES:
    case EPERM:
    case EROFS: return DiskResult::notAllowed;
    case EBUSY:
    case ETXTBSY: return DiskResult::inUse;
    case ENOSPC:
    case EDQUOT: return DiskResult::full;
    case EFBIG: return DiskResult::tooBig;
    case EXDEV: return DiskResult::otherDrive;
    default: return DiskResult::failed;
    }
}

/// Closes a file when it goes out of scope.
class OpenFile {
public:
    explicit OpenFile(int opened) : number(opened) {}
    OpenFile(const OpenFile&) = delete;
    OpenFile& operator=(const OpenFile&) = delete;
    ~OpenFile()
    {
        if (number >= 0)
            ::close(number);
    }

    explicit operator bool() const { return number >= 0; }
    int get() const { return number; }

private:
    int number;
};

bool isFolder(const fs::path& path)
{
    struct stat facts {};
    return ::stat(path.c_str(), &facts) == 0 && S_ISDIR(facts.st_mode);
}

bool isHidden(const fs::directory_entry& folder)
{
#ifdef __APPLE__
    struct stat facts {};
    if (::lstat(folder.path().c_str(), &facts) == 0 && (facts.st_flags & UF_HIDDEN) != 0)
        return true;
#endif
    return folder.path().filename().native().starts_with('.');
}

#ifdef __APPLE__
/// Not those that the system keeps for itself. With MNT_NOWAIT, no drive is asked.
std::vector<fs::path> drivesInFinder()
{
    std::vector<struct statfs> drives(static_cast<std::size_t>(std::max(0, ::getfsstat(nullptr, 0, MNT_NOWAIT))));
    const int count = ::getfsstat(drives.data(), static_cast<int>(drives.size() * sizeof(struct statfs)), MNT_NOWAIT);
    drives.resize(static_cast<std::size_t>(std::max(0, count)));
    std::vector<fs::path> folders;
    for (const auto& drive : drives)
        if ((drive.f_flags & MNT_DONTBROWSE) == 0)
            folders.emplace_back(drive.f_mntonname);
    std::ranges::sort(folders);
    return folders;
}
#endif

/// Without the folder around it, a missing file says nothing: the drive may have been taken out.
DiskResult resultFor(const fs::path& path, int error)
{
    const DiskResult result = resultOf(error);
    return result == DiskResult::missing && !isFolder(path.parent_path()) ? DiskResult::unreachable : result;
}

DiskResult flushToDisk(int file)
{
#ifdef F_FULLFSYNC
    // On a Mac, fsync leaves the data in the drive's own memory. Some network drives know only fsync.
    if (::fcntl(file, F_FULLFSYNC) == 0)
        return DiskResult::done;
#endif
    return ::fsync(file) == 0 ? DiskResult::done : resultOf(errno);
}

/// Puts the names in a folder on the disk. Where a drive cannot do that, the change itself still counts.
void flushFolderOf(const fs::path& path)
{
    const OpenFile folder(::open(path.parent_path().c_str(), O_RDONLY | O_CLOEXEC));
    if (folder)
        static_cast<void>(flushToDisk(folder.get()));
}

DiskResult writeAll(int file, std::string_view contents)
{
    while (!contents.empty()) {
        const ssize_t written = ::write(file, contents.data(), contents.size());
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0)
            return resultOf(errno);
        contents.remove_prefix(static_cast<std::size_t>(written));
    }
    return DiskResult::done;
}

constexpr std::size_t mostAtOnce = 65'536;

template <typename Take>
DiskResult readAll(int file, Take take, std::size_t wantedAtOnce = mostAtOnce)
{
    std::array<char, mostAtOnce> buffer{};
    while (true) {
        const ssize_t count = ::read(file, buffer.data(), std::min(buffer.size(), wantedAtOnce));
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0)
            return resultOf(errno);
        if (count == 0 || !take(std::string_view(buffer.data(), static_cast<std::size_t>(count))))
            return DiskResult::done;
    }
}

template <typename Take>
DiskResult readFile(const fs::path& path, Take take, std::size_t wantedAtOnce = mostAtOnce)
{
    const OpenFile file(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
    return file ? readAll(file.get(), take, wantedAtOnce) : resultFor(path, errno);
}

/// A Mac gives the same error for a locked file as for a folder in which nothing may be changed.
bool isLocked([[maybe_unused]] const fs::path& path)
{
#ifdef __APPLE__
    struct stat about {};
    return ::lstat(path.c_str(), &about) == 0 && (about.st_flags & (UF_IMMUTABLE | SF_IMMUTABLE)) != 0;
#else
    return false;
#endif
}

#ifdef __APPLE__
/// The formats of most USB sticks. macOS cannot rename there in one step that never replaces a file, but it can do
/// everything else that a save needs.
bool isStickInCommonFormat(const fs::path& folder)
{
    struct statfs drive {};
    if (::statfs(folder.c_str(), &drive) != 0 || (drive.f_flags & MNT_LOCAL) == 0)
        return false;
    const std::string_view format = drive.f_fstypename;
    return format == "exfat" || format == "msdos";
}

/// Only for a stick in one of these formats. It looks first, so a file that gets the new name right after that is
/// replaced.
DiskResult renameOnStick(const fs::path& from, const fs::path& to)
{
    struct stat facts {};
    if (::lstat(to.c_str(), &facts) == 0)
        return DiskResult::taken;
    if (errno != ENOENT)
        return resultFor(from, errno);
    return ::rename(from.c_str(), to.c_str()) == 0 ? DiskResult::done : resultFor(from, errno);
}
#endif

DiskResult renameWithoutReplacing(const fs::path& from, const fs::path& to)
{
#ifdef RENAME_EXCL
    if (::renamex_np(from.c_str(), to.c_str(), RENAME_EXCL) == 0)
        return DiskResult::done;
    const int error = errno;
    if (error == ENOTSUP && isStickInCommonFormat(to.parent_path()))
        return renameOnStick(from, to);
    return resultFor(from, error);
#else
    // A second name for the same file fails when the name is taken.
    if (::link(from.c_str(), to.c_str()) != 0)
        return resultFor(from, errno);
    return ::unlink(from.c_str()) == 0 ? DiskResult::done : resultOf(errno);
#endif
}

#ifdef __APPLE__
bool driveCanRenameSafely(const fs::path& folder)
{
    struct statfs drive {};
    if (::statfs(folder.c_str(), &drive) != 0)
        return false;
    struct attrlist wanted {};
    wanted.bitmapcount = ATTR_BIT_MAP_COUNT;
    wanted.volattr = ATTR_VOL_INFO | ATTR_VOL_CAPABILITIES;
    struct {
        std::uint32_t length;
        vol_capabilities_attr_t can;
    } __attribute__((aligned(4), packed)) answer{};
    if (::getattrlist(drive.f_mntonname, &wanted, &answer, sizeof answer, 0) != 0)
        return false;
    const auto answered = answer.can.valid[VOL_CAPABILITIES_INTERFACES];
    return (answered & answer.can.capabilities[VOL_CAPABILITIES_INTERFACES] & VOL_CAP_INT_RENAME_EXCL) != 0;
}
#endif

#ifdef __APPLE__
/// Empty for a drive without one, such as some in a network.
std::string uuidOfDrive(const fs::path& folder)
{
    struct statfs drive {};
    if (::statfs(folder.c_str(), &drive) != 0)
        return {};
    struct attrlist wanted {};
    wanted.bitmapcount = ATTR_BIT_MAP_COUNT;
    wanted.volattr = ATTR_VOL_INFO | ATTR_VOL_UUID;
    struct {
        std::uint32_t length;
        std::array<unsigned char, 16> uuid;
    } __attribute__((aligned(4), packed)) answer{};
    const bool isKnown = ::getattrlist(drive.f_mntonname, &wanted, &answer, sizeof answer, 0) == 0 &&
                         std::ranges::any_of(answer.uuid, [](unsigned char each) { return each != 0; });
    std::string text;
    if (isKnown)
        for (const unsigned char each : answer.uuid)
            for (const int digit : {each >> 4, each & 15})
                text += "0123456789abcdef"[digit];
    return text;
}
#endif

std::optional<struct stat> factsOfOpen(int file)
{
    struct stat facts {};
    return ::fstat(file, &facts) == 0 ? std::optional(facts) : std::nullopt;
}

/// Of the name itself, not of what a link leads to.
std::optional<struct stat> factsOfName(const fs::path& path)
{
    struct stat facts {};
    return ::lstat(path.c_str(), &facts) == 0 ? std::optional(facts) : std::nullopt;
}

bool areSameFile(const struct stat& one, const struct stat& other)
{
    return one.st_dev == other.st_dev && one.st_ino == other.st_ino;
}

bool isUnchanged(const struct stat& before, const struct stat& now)
{
#ifdef __APPLE__
    const timespec& then = before.st_mtimespec;
    const timespec& last = now.st_mtimespec;
#else
    const timespec& then = before.st_mtim;
    const timespec& last = now.st_mtim;
#endif
    return areSameFile(before, now) && before.st_size == now.st_size && then.tv_sec == last.tv_sec &&
           then.tv_nsec == last.tv_nsec;
}

/// Between the look at the name and this, another program can still put its file there. A Mac has no way around that.
DiskResult removeName(const fs::path& path)
{
    if (::unlink(path.c_str()) != 0)
        return resultFor(path, errno);
    flushFolderOf(path);
    return DiskResult::done;
}

class PosixNewFile final : public NewFile {
public:
    PosixNewFile(fs::path itsPath, int opened) : path(std::move(itsPath)), file(opened) {}

    DiskResult write(std::string_view bytes) override { return writeAll(file.get(), bytes); }

    DiskResult flush() override
    {
        const DiskResult flushed = flushToDisk(file.get());
        flushFolderOf(path);
        return flushed;
    }

    DiskResult readBack(Checksum& result, const GoOn& goOn) override
    {
        result = {};
        if (::lseek(file.get(), 0, SEEK_SET) != 0)
            return resultOf(errno);
        return readAll(file.get(), [&](std::string_view part) {
            result.add(part);
            return !goOn || goOn();
        });
    }

    DiskResult discard() override
    {
        const auto mine = factsOfOpen(file.get());
        const auto named = factsOfName(path);
        if (!named)
            return resultFor(path, errno);
        return mine && areSameFile(*mine, *named) ? removeName(path) : DiskResult::notOurs;
    }

private:
    fs::path path;
    OpenFile file;
};

class PosixLock final : public FolderLock {
public:
    explicit PosixLock(int opened) : file(opened) {}

private:
    OpenFile file;
};

class PosixDisk final : public Disk {
public:
    fs::path resolved(const fs::path& path) override { return withLinksFollowed(path); }

    Found look(const fs::path& path) override
    {
        struct stat facts {};
        if (::stat(path.c_str(), &facts) == 0)
            return S_ISDIR(facts.st_mode) ? Found::folder : Found::file;
        // A link that leads nowhere takes the name all the same.
        if (::lstat(path.c_str(), &facts) == 0)
            return Found::file;
        const bool isMissing = resultFor(path, errno) == DiskResult::missing && !isDriveOut(path);
        return isMissing ? Found::nothing : Found::unreachable;
    }

    bool canChange(const fs::path& path) override { return ::access(path.c_str(), W_OK) == 0; }

    DiskResult read(const fs::path& path, std::size_t mostBytes, std::string& contents) override
    {
        contents.clear();
        const auto add = [&](std::string_view part) {
            contents += part;
            return contents.size() <= mostBytes;
        };
        const DiskResult result = readFile(path, add, mostBytes + 1);
        return result == DiskResult::done && contents.size() > mostBytes ? DiskResult::tooBig : result;
    }

    DiskResult checksum(const fs::path& path, Checksum& result) override
    {
        result = {};
        return readFile(path, [&](std::string_view part) {
            result.add(part);
            return true;
        });
    }

    bool isOnlyInCloud(const fs::path& path) override
    {
#ifdef SF_DATALESS
        struct stat facts {};
        return ::stat(path.c_str(), &facts) == 0 && (facts.st_flags & SF_DATALESS) != 0;
#else
        static_cast<void>(path);
        return false;
#endif
    }

    std::optional<std::uint64_t> sizeOf(const fs::path& path) override { return sizeOfFile(path); }

    DiskResult list(const fs::path& folder, std::vector<FileInFolder>& files) override
    {
        return listFiles(folder, files, resultOf);
    }

    DiskResult listFolders(const fs::path& folder, std::vector<std::string>& names) override
    {
        return listFolderNames(folder, names, resultOf);
    }

    DiskResult listLinksToMissingDrives(const fs::path& folder, std::vector<std::string>& names) override
    {
        return namesOfLinksToMissingDrives(folder, names, resultOf);
    }

    DiskResult browse(const fs::path& folder, const std::function<bool(std::string_view)>& isWanted, const GoOn& goOn,
                      std::vector<NameToShow>& found) override
    {
        return browseFolder(folder, isWanted, goOn, found, resultOf, isHidden);
    }

    std::vector<fs::path> drives() override
    {
#ifdef __APPLE__
        return drivesInFinder();
#else
        return {fs::path("/")};
#endif
    }

#ifdef __APPLE__
    std::string numberOfDrive(const fs::path& folder) override { return uuidOfDrive(folder); }
#endif

    bool canRenameSafely(const fs::path& folder) override
    {
#ifdef __APPLE__
        return driveCanRenameSafely(folder);
#else
        return isFolder(folder);
#endif
    }

#ifdef __APPLE__
    bool canSaveSafely(const fs::path& folder) override
    {
        return driveCanRenameSafely(folder) || isStickInCommonFormat(folder);
    }
#endif

    std::optional<std::uint64_t> freeSpace(const fs::path& folder) override { return freeSpaceIn(folder); }
    std::optional<bool> isSameFile(const fs::path& one, const fs::path& other) override { return leadToSameFile(one, other); }

    bool isLink(const fs::path& path) override
    {
        const auto facts = factsOfName(path);
        return facts && S_ISLNK(facts->st_mode);
    }

    DiskResult makeFile(const fs::path& path, std::unique_ptr<NewFile>& file) override
    {
        const int opened = ::open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (opened < 0)
            return resultFor(path, errno);
        file = std::make_unique<PosixNewFile>(path, opened);
        return DiskResult::done;
    }

    DiskResult append(const fs::path& path, std::string_view contents) override
    {
        const OpenFile file(::open(path.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC));
        if (!file)
            return resultFor(path, errno);
        const DiskResult written = writeAll(file.get(), contents);
        return written == DiskResult::done ? flushToDisk(file.get()) : written;
    }

    DiskResult flush(const fs::path& path) override
    {
        const OpenFile file(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
        return file ? flushToDisk(file.get()) : resultFor(path, errno);
    }

    DiskResult setChanged(const fs::path& path, fs::file_time_type time) override
    {
        return setTimeOfChange(path, time, resultOf);
    }

    DiskResult rename(const fs::path& from, const fs::path& to) override
    {
        const DiskResult result = renameWithoutReplacing(from, to);
        if (result == DiskResult::done)
            flushFolderOf(to);
        return result == DiskResult::notAllowed && isLocked(from) ? DiskResult::locked : result;
    }

    DiskResult remove(const fs::path& path) override
    {
        if (::unlink(path.c_str()) != 0)
            return resultFor(path, errno);
        flushFolderOf(path);
        return DiskResult::done;
    }

    DiskResult removeOurs(const fs::path& path, const Checksum& content) override
    {
        const OpenFile file(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
        if (!file)
            return resultFor(path, errno);
        const auto before = factsOfOpen(file.get());
        Checksum there;
        const DiskResult read = readAll(file.get(), [&](std::string_view part) {
            there.add(part);
            return there.size <= content.size;
        });
        if (read != DiskResult::done)
            return read;
        const auto now = factsOfOpen(file.get());
        const auto named = factsOfName(path);
        if (!named)
            return resultFor(path, errno);
        const bool isOurs = there == content && before && now && isUnchanged(*before, *now) && isUnchanged(*now, *named);
        return isOurs ? removeName(path) : DiskResult::notOurs;
    }

    DiskResult makeFolder(const fs::path& folder) override { return makeFolders(folder, resultOf); }

    DiskResult removeEmptyFolder(const fs::path& folder) override
    {
        return ::rmdir(folder.c_str()) == 0 ? DiskResult::done : resultFor(folder, errno);
    }

    DiskResult lock(const fs::path& file, std::unique_ptr<FolderLock>& lock) override
    {
        const int opened = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (opened < 0)
            return resultOf(errno);
        auto mine = std::make_unique<PosixLock>(opened);
        if (::flock(opened, LOCK_EX | LOCK_NB) != 0)
            return resultOf(errno);
        lock = std::move(mine);
        return DiskResult::done;
    }
};

#ifdef __APPLE__
/// The language for the order of names. The first call of this kind in a program makes a Mac fill a list of all languages,
/// and nothing protects that list. Two threads that did so at the same moment ended the program. So this asks only once.
LocaleRef english()
{
    static const LocaleRef found = [] {
        LocaleRef language = nullptr;
        return LocaleRefFromLocaleString("en_US", &language) == noErr ? language : nullptr;
    }();
    return found;
}

/// Makes the keys for the order of names. Each thread has its own. Apple does not say whether two may share one, and
/// a thread can still be reading a folder when the program ends and frees what belongs to all.
struct NameSorter {
    NameSorter()
    {
        // The options that Apple gives for sorting like Finder.
        constexpr UCCollateOptions likeFinder = kUCCollateComposeInsensitiveMask | kUCCollateWidthInsensitiveMask |
                                                kUCCollateCaseInsensitiveMask | kUCCollateDigitsOverrideMask |
                                                kUCCollateDigitsAsNumberMask | kUCCollatePunctuationSignificantMask;
        // Without a language, Apple would take that of the user.
        if (!english() || UCCreateCollator(english(), 0, likeFinder, &collator) != noErr)
            collator = nullptr; // Then no name gets a key, and all go by their bytes.
    }
    NameSorter(const NameSorter&) = delete;
    NameSorter& operator=(const NameSorter&) = delete;
    ~NameSorter()
    {
        if (collator)
            UCDisposeCollator(&collator);
    }

    CollatorRef collator = nullptr;
};
#endif

} // namespace

#ifdef __APPLE__
std::optional<NamePlace::Key> NamePlace::keyOf(std::string_view name)
{
    std::vector<UniChar> letters(name.size()); // There are never more of them than bytes.
    const CFStringRef text =
        CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(name.data()),
                                static_cast<CFIndex>(name.size()), kCFStringEncodingUTF8, false);
    if (!text)
        return std::nullopt;
    letters.resize(static_cast<std::size_t>(CFStringGetLength(text)));
    CFStringGetCharacters(text, CFRangeMake(0, CFStringGetLength(text)), letters.data());
    CFRelease(text);

    thread_local const NameSorter sorter;
    std::vector<UCCollationValue> values(letters.size() * 16 + 32); // The largest that was seen is 12 for a letter.
    ItemCount count = 0;
    if (UCGetCollationKey(sorter.collator, letters.data(), letters.size(), values.size(), &count, values.data()) != noErr)
        return std::nullopt;
    Key key(count + 1); // The last one stays zero, because Apple's comparison reads it when two keys are the same.
    std::copy_n(values.begin(), count, key.begin());
    return key;
}

int NamePlace::compare(const Key& one, const Key& other)
{
    SInt32 order = 0;
    UCCompareCollationKeys(one.data(), one.size() - 1, other.data(), other.size() - 1, nullptr, &order);
    return order;
}
#else
std::optional<NamePlace::Key> NamePlace::keyOf(std::string_view)
{
    return std::nullopt;
}

int NamePlace::compare(const Key& one, const Key& other)
{
    return one.compare(other);
}
#endif

bool isSameFileName(std::string_view one, std::string_view other)
{
    const auto isAscii = [](std::string_view text) {
        return std::ranges::all_of(text, [](char letter) { return static_cast<unsigned char>(letter) < 0x80; });
    };
    if (isAscii(one) && isAscii(other))
        return withSmallLetters(one) == withSmallLetters(other);
#ifdef __APPLE__
    const auto asString = [](std::string_view text) {
        return CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(text.data()),
                                       static_cast<CFIndex>(text.size()), kCFStringEncodingUTF8, false);
    };
    const CFStringRef first = asString(one);
    const CFStringRef second = asString(other);
    const bool isSame = first && second ? CFStringCompare(first, second,
                                                          kCFCompareCaseInsensitive | kCFCompareNonliteral) ==
                                              kCFCompareEqualTo
                                        : withSmallLetters(one) == withSmallLetters(other);
    if (first)
        CFRelease(first);
    if (second)
        CFRelease(second);
    return isSame;
#else
    return withSmallLetters(one) == withSmallLetters(other);
#endif
}

Disk& realDisk()
{
#ifdef __APPLE__
    // An app asks for the disk on the screen's thread, before a thread of ours can read a folder. So the system's own
    // work on the screen's thread cannot ask for its first language at the same moment.
    static_cast<void>(english());
#endif
    static PosixDisk disk;
    return disk;
}

} // namespace iconsequence
