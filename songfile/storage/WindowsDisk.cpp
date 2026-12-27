#include "songfile/storage/Disk.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/Patience.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

DiskResult resultOf(int error)
{
    switch (static_cast<DWORD>(error)) {
    case ERROR_SUCCESS: return DiskResult::done;
    case ERROR_FILE_NOT_FOUND: return DiskResult::missing;
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE:
    case ERROR_NOT_READY:
    case ERROR_BAD_NETPATH:
    case ERROR_BAD_NET_NAME:
    case ERROR_DEV_NOT_EXIST:
    case ERROR_NETWORK_UNREACHABLE:
    case ERROR_DEVICE_NOT_CONNECTED: return DiskResult::unreachable;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
    case ERROR_DIR_NOT_EMPTY: return DiskResult::taken;
    case ERROR_ACCESS_DENIED:
    case ERROR_WRITE_PROTECT: return DiskResult::notAllowed;
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
    case ERROR_USER_MAPPED_FILE: return DiskResult::inUse;
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:
    case ERROR_DISK_QUOTA_EXCEEDED: return DiskResult::full;
    case ERROR_FILE_TOO_LARGE: return DiskResult::tooBig;
    case ERROR_NOT_SAME_DEVICE: return DiskResult::otherDrive;
    default: return DiskResult::failed;
    }
}

DiskResult lastResult()
{
    return resultOf(static_cast<int>(::GetLastError()));
}

DiskResult resultFrom(BOOL worked)
{
    return worked ? DiskResult::done : lastResult();
}

/// Paths of more than about 250 letters work only in this form.
fs::path longPath(const fs::path& path)
{
    const std::wstring& text = path.native();
    if (text.size() < 240 || !path.is_absolute() || text.starts_with(LR"(\\?\)"))
        return path;
    fs::path straight = path;
    const std::wstring name = straight.make_preferred().native();
    return name.starts_with(LR"(\\)") ? fs::path(LR"(\\?\UNC\)" + name.substr(2)) : fs::path(LR"(\\?\)" + name);
}

/// Such as \\server\share.
bool isTopOfShare(const fs::path& folder)
{
    const fs::path here = folder.lexically_normal();
    const std::wstring& text = here.native();
    const bool isDevice = text.starts_with(LR"(\\?\)") || text.starts_with(LR"(\\.\)");
    const bool isOnServer = text.starts_with(LR"(\\?\UNC\)") || (text.starts_with(LR"(\\)") && !isDevice);
    return isOnServer && isTopOfDrive(here);
}

/// Closes a file when it goes out of scope.
class OpenFile {
public:
    OpenFile(const fs::path& path, DWORD access, DWORD sharing, DWORD disposition, DWORD flags = FILE_ATTRIBUTE_NORMAL)
        : handle(::CreateFileW(longPath(path).c_str(), access, sharing, nullptr, disposition, flags, nullptr))
    {
    }
    OpenFile(const OpenFile&) = delete;
    OpenFile& operator=(const OpenFile&) = delete;
    ~OpenFile()
    {
        if (*this)
            ::CloseHandle(handle);
    }

    explicit operator bool() const { return handle != INVALID_HANDLE_VALUE; }
    HANDLE get() const { return handle; }

private:
    HANDLE handle;
};

constexpr DWORD everyoneMayRead = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
constexpr DWORD mostAtOnce = 1 << 20;

/// Links have this mark, but files that a cloud service keeps can have it as well. Nothing when it cannot be read.
std::optional<bool> isMarkedAsLink(const fs::path& path)
{
    const DWORD facts = ::GetFileAttributesW(longPath(path).c_str()); // Of the link itself, not of what it leads to.
    if (facts == INVALID_FILE_ATTRIBUTES)
        return std::nullopt;
    return (facts & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

/// Whether two open handles are the same file, and not one a link to the other. Some network drives cannot say.
std::optional<bool> areSameFile(const OpenFile& one, const OpenFile& other)
{
    BY_HANDLE_FILE_INFORMATION first{};
    BY_HANDLE_FILE_INFORMATION second{};
    if (!::GetFileInformationByHandle(one.get(), &first) || !::GetFileInformationByHandle(other.get(), &second))
        return std::nullopt;
    return first.dwVolumeSerialNumber == second.dwVolumeSerialNumber && first.nFileIndexHigh == second.nFileIndexHigh &&
           first.nFileIndexLow == second.nFileIndexLow;
}

/// Whether the name stands for this open file itself, and not for a link to it. While the file is open without
/// FILE_SHARE_DELETE, nobody can rename or delete it. So the answer holds until it is closed.
DiskResult isItself(const OpenFile& file, const fs::path& path)
{
    const OpenFile named(path, FILE_READ_ATTRIBUTES, everyoneMayRead, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
    if (!named)
        return lastResult();
    return nameIsAnotherFile(areSameFile(file, named), isMarkedAsLink(path)) ? DiskResult::notOurs : DiskResult::done;
}

DiskResult writeAll(const OpenFile& file, std::string_view contents)
{
    while (!contents.empty()) {
        DWORD written = 0;
        const auto size = static_cast<DWORD>(std::min<std::size_t>(contents.size(), mostAtOnce));
        if (!::WriteFile(file.get(), contents.data(), size, &written, nullptr))
            return lastResult();
        contents.remove_prefix(written);
    }
    return DiskResult::done;
}

DiskResult flushToDisk(const OpenFile& file)
{
    return resultFrom(::FlushFileBuffers(file.get()));
}

template <typename Take>
DiskResult readAll(const OpenFile& file, Take take, std::size_t wantedAtOnce = mostAtOnce)
{
    std::string buffer(std::min<std::size_t>(wantedAtOnce, mostAtOnce), '\0');
    while (true) {
        DWORD count = 0;
        if (!::ReadFile(file.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr))
            return lastResult();
        if (count == 0 || !take(std::string_view(buffer.data(), count)))
            return DiskResult::done;
    }
}

template <typename Take>
DiskResult readFile(const fs::path& path, Take take, std::size_t wantedAtOnce = mostAtOnce)
{
    const OpenFile file(path, GENERIC_READ, everyoneMayRead, OPEN_EXISTING);
    return file ? readAll(file, take, wantedAtOnce) : lastResult();
}

DiskResult removeOpen(const OpenFile& file)
{
    FILE_DISPOSITION_INFO removal{TRUE}; // DeleteFile, which windows.h also has as a macro.
    return resultFrom(::SetFileInformationByHandle(file.get(), FileDispositionInfo, &removal, sizeof removal));
}

/// While this is open, no other program can write to the file or put another one in its place.
class WindowsNewFile final : public NewFile {
public:
    explicit WindowsNewFile(const fs::path& path)
        : file(path, GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ, CREATE_NEW)
    {
    }
    bool isOpen() const { return static_cast<bool>(file); }

    DiskResult write(std::string_view bytes) override { return writeAll(file, bytes); }

    DiskResult flush() override { return flushToDisk(file); }

    DiskResult readBack(Checksum& result, const GoOn& goOn) override
    {
        result = {};
        if (!::SetFilePointerEx(file.get(), LARGE_INTEGER{}, nullptr, FILE_BEGIN))
            return lastResult();
        return readAll(file, [&](std::string_view part) {
            result.add(part);
            return !goOn || goOn();
        });
    }

    DiskResult discard() override { return removeOpen(file); }

private:
    OpenFile file;
};

class WindowsLock final : public FolderLock {
public:
    explicit WindowsLock(const fs::path& path)
        : file(path, GENERIC_READ | GENERIC_WRITE, 0, OPEN_ALWAYS), opened(file ? DiskResult::done : lastResult())
    {
    }
    DiskResult state() const { return opened; }

private:
    OpenFile file;
    DiskResult opened;
};

/// The hidden folders of Windows, such as $Recycle.Bin, and those that it only keeps for old programs.
bool isHidden(const fs::directory_entry& folder)
{
    const DWORD facts = ::GetFileAttributesW(longPath(folder.path()).c_str());
    return facts != INVALID_FILE_ATTRIBUTES && (facts & FILE_ATTRIBUTE_HIDDEN) != 0;
}

/// Whether Windows can look for names in this folder, even when it has none.
bool canBeSearched(const fs::path& folder)
{
    WIN32_FIND_DATAW first{};
    const HANDLE search = ::FindFirstFileW((longPath(folder) / L"*").c_str(), &first);
    if (search == INVALID_HANDLE_VALUE)
        return lastResult() == DiskResult::missing;
    ::FindClose(search);
    return true;
}

/// While this exists, Windows shows no window of its own that asks for a disk when a drive is empty.
class NoWindowOfSystem {
public:
    NoWindowOfSystem() { ::SetThreadErrorMode(::GetThreadErrorMode() | SEM_FAILCRITICALERRORS, &before); }
    NoWindowOfSystem(const NoWindowOfSystem&) = delete;
    NoWindowOfSystem& operator=(const NoWindowOfSystem&) = delete;
    ~NoWindowOfSystem() { ::SetThreadErrorMode(before, nullptr); }

private:
    DWORD before = 0;
};

class WindowsDisk final : public Disk {
public:
    fs::path resolved(const fs::path& path) override { return withLinksFollowed(path); }

    Found look(const fs::path& path) override
    {
        const NoWindowOfSystem quiet;
        const DWORD facts = ::GetFileAttributesW(longPath(path).c_str());
        if (facts != INVALID_FILE_ATTRIBUTES)
            return facts & FILE_ATTRIBUTE_DIRECTORY ? Found::folder : Found::file;
        const DiskResult result = lastResult();
        if (result == DiskResult::missing)
            return Found::nothing;
        // There, GetFileAttributesW fails with ERROR_BAD_NETPATH, as its documentation says. Looking for names works.
        if (result == DiskResult::unreachable && isTopOfShare(path))
            return canBeSearched(path) ? Found::folder : Found::unreachable;
        return result == DiskResult::inUse ? Found::file : Found::unreachable;
    }

    bool canChange(const fs::path& path) override
    {
        const DWORD facts = ::GetFileAttributesW(longPath(path).c_str());
        if (facts != INVALID_FILE_ATTRIBUTES && (facts & FILE_ATTRIBUTE_READONLY))
            return false;
        const OpenFile file(path, GENERIC_WRITE, everyoneMayRead, OPEN_EXISTING);
        return file || lastResult() != DiskResult::notAllowed;
    }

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

    DiskResult readPatiently(const fs::path& path, std::size_t mostBytes, std::string& contents) override
    {
        return patience.tryUntilFree(path, [&] { return read(path, mostBytes, contents); });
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
        constexpr DWORD isElsewhere = FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
        const DWORD facts = ::GetFileAttributesW(longPath(path).c_str());
        return facts != INVALID_FILE_ATTRIBUTES && (facts & isElsewhere) != 0;
    }

    std::optional<std::uint64_t> sizeOf(const fs::path& path) override { return sizeOfFile(longPath(path)); }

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
        const NoWindowOfSystem quiet;
        return browseFolder(longPath(folder), isWanted, goOn, found, resultOf, isHidden);
    }

    std::vector<fs::path> drives() override
    {
        std::vector<fs::path> all;
        const DWORD letters = ::GetLogicalDrives();
        for (int number = 0; number < 26; ++number)
            if (((letters >> number) & 1U) != 0)
                all.emplace_back(std::wstring{static_cast<wchar_t>(L'A' + number)} + LR"(:\)");
        return all;
    }

    std::string numberOfDrive(const fs::path& folder) override
    {
        const OpenFile open(folder, FILE_READ_ATTRIBUTES, everyoneMayRead, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS);
        BY_HANDLE_FILE_INFORMATION facts{};
        const bool isKnown = open && ::GetFileInformationByHandle(open.get(), &facts);
        return isKnown && facts.dwVolumeSerialNumber != 0 ? std::to_string(facts.dwVolumeSerialNumber) : std::string();
    }

    bool canRenameSafely(const fs::path&) override { return true; }
    std::optional<std::uint64_t> freeSpace(const fs::path& folder) override { return freeSpaceIn(folder); }
    std::optional<bool> isSameFile(const fs::path& one, const fs::path& other) override { return leadToSameFile(one, other); }

    bool isLink(const fs::path& path) override
    {
        if (isTopOfShare(path))
            return false;
        const OpenFile named(path, FILE_READ_ATTRIBUTES, everyoneMayRead, OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS);
        if (!named)
            return look(path) != Found::nothing; // Not there is no link. There and unable to be judged is a link.
        const OpenFile followed(path, FILE_READ_ATTRIBUTES, everyoneMayRead, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS);
        if (!followed)
            return true; // A link that leads nowhere is still a link.
        return nameIsAnotherFile(areSameFile(named, followed), isMarkedAsLink(path));
    }

    DiskResult makeFile(const fs::path& path, std::unique_ptr<NewFile>& file) override
    {
        auto made = std::make_unique<WindowsNewFile>(path);
        if (!made->isOpen())
            return lastResult();
        file = std::move(made);
        return DiskResult::done;
    }

    DiskResult append(const fs::path& path, std::string_view contents) override
    {
        return patience.tryUntilFree(path, [&] {
            // Until this is closed, nobody else can write, so that no line gets into the middle of another one.
            const OpenFile file(path, GENERIC_WRITE, FILE_SHARE_READ, OPEN_EXISTING);
            if (!file || !::SetFilePointerEx(file.get(), LARGE_INTEGER{}, nullptr, FILE_END))
                return lastResult();
            const DiskResult written = writeAll(file, contents);
            return written == DiskResult::done ? flushToDisk(file) : written;
        });
    }

    DiskResult flush(const fs::path& path) override
    {
        const OpenFile file(path, GENERIC_WRITE, everyoneMayRead, OPEN_EXISTING);
        return file ? flushToDisk(file) : lastResult();
    }

    DiskResult setChanged(const fs::path& path, fs::file_time_type time) override
    {
        return setTimeOfChange(longPath(path), time, resultOf);
    }

    DiskResult rename(const fs::path& from, const fs::path& to) override
    {
        return patience.tryUntilFree(from, [&] {
            return resultFrom(::MoveFileExW(longPath(from).c_str(), longPath(to).c_str(), MOVEFILE_WRITE_THROUGH));
        });
    }

    DiskResult remove(const fs::path& path) override
    {
        return patience.tryUntilFree(path, [&] { return resultFrom(::DeleteFileW(longPath(path).c_str())); });
    }

    DiskResult removeOurs(const fs::path& path, const Checksum& content) override
    {
        return patience.tryUntilFree(path, [&] {
            // Until this is closed, no other program can write to the file or put another one in its place.
            const OpenFile file(path, GENERIC_READ | DELETE, FILE_SHARE_READ, OPEN_EXISTING);
            if (!file)
                return lastResult();
            if (const DiskResult itself = isItself(file, path); itself != DiskResult::done)
                return itself;
            Checksum there;
            const DiskResult read = readAll(file, [&](std::string_view part) {
                there.add(part);
                return there.size <= content.size;
            });
            if (read != DiskResult::done)
                return read;
            return there == content ? removeOpen(file) : DiskResult::notOurs;
        });
    }

    DiskResult makeFolder(const fs::path& folder) override { return makeFolders(folder, resultOf); }

    DiskResult removeEmptyFolder(const fs::path& folder) override
    {
        return patience.tryUntilFree(folder, [&] { return resultFrom(::RemoveDirectoryW(longPath(folder).c_str())); });
    }

    DiskResult lock(const fs::path& file, std::unique_ptr<FolderLock>& lock) override
    {
        auto mine = std::make_unique<WindowsLock>(file);
        if (mine->state() != DiskResult::done)
            return mine->state();
        lock = std::move(mine);
        return DiskResult::done;
    }

private:
    Patience patience;
};

} // namespace

bool isSameFileName(std::string_view one, std::string_view other)
{
    const auto isAscii = [](std::string_view text) {
        return std::ranges::all_of(text, [](char letter) { return static_cast<unsigned char>(letter) < 0x80; });
    };
    if (isAscii(one) && isAscii(other))
        return withSmallLetters(one) == withSmallLetters(other);
    const auto toWide = [](std::string_view text) {
        const auto convert = [&](wchar_t* letters, int room) {
            return ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                                         letters, room);
        };
        std::wstring wide(static_cast<std::size_t>(convert(nullptr, 0)), L'\0');
        if (wide.empty() || convert(wide.data(), static_cast<int>(wide.size())) == 0)
            wide.clear();
        return wide;
    };
    const std::wstring first = toWide(one);
    const std::wstring second = toWide(other);
    if (first.empty() || second.empty())
        return withSmallLetters(one) == withSmallLetters(other);
    return ::CompareStringEx(L"en-US", LINGUISTIC_IGNORECASE, first.data(), static_cast<int>(first.size()),
                             second.data(), static_cast<int>(second.size()), nullptr, nullptr, 0) == CSTR_EQUAL;
}

std::optional<NamePlace::Key> NamePlace::keyOf(std::string_view name)
{
    const auto toWide = [&](wchar_t* letters, int room) {
        return ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.data(), static_cast<int>(name.size()), letters, room);
    };
    std::wstring wide(static_cast<std::size_t>(toWide(nullptr, 0)), L'\0'); // Empty when it is no text.
    if (wide.empty() || toWide(wide.data(), static_cast<int>(wide.size())) == 0)
        return std::nullopt;

    const auto toKey = [&](char* bytes, int room) {
        return ::LCMapStringEx(L"en-US", LCMAP_SORTKEY | LINGUISTIC_IGNORECASE | SORT_DIGITSASNUMBERS, wide.data(),
                               static_cast<int>(wide.size()), reinterpret_cast<wchar_t*>(bytes), room, nullptr, nullptr, 0);
    };
    Key key(static_cast<std::size_t>(toKey(nullptr, 0)), '\0');
    if (key.empty() || toKey(key.data(), static_cast<int>(key.size())) == 0)
        return std::nullopt;
    return key;
}

int NamePlace::compare(const Key& one, const Key& other)
{
    return one.compare(other); // By their bytes, without a sign. That is what Microsoft says to do with these keys.
}

Disk& realDisk()
{
    static WindowsDisk disk;
    return disk;
}

} // namespace iconsequence
