#include "songfile/storage/FolderWork.h"

#include <string_view>
#include <system_error>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

template <typename Take>
DiskResult visit(const fs::path& folder, ResultOfError resultOf, Take take, const GoOn& goOn = {})
{
    std::error_code error;
    fs::directory_iterator entry(folder, error);
    while (!error && entry != fs::directory_iterator() && (!goOn || goOn())) {
        take(*entry);
        entry.increment(error);
    }
    return error ? resultOf(error.value()) : DiskResult::done;
}

bool isLinkToNothing(const fs::directory_entry& entry)
{
    std::error_code ignored;
    return fs::exists(entry.symlink_status(ignored)) && !fs::exists(entry.status(ignored));
}

/// Nothing is there. Whether that is because a drive is out, and not because somebody has deleted it. The system does
/// not say where a link to nothing leads, so this follows them itself.
bool isOnMissingDrive(const fs::path& path, int mostLinks = 40)
{
    if (isDriveOut(path))
        return true;
    std::error_code error;
    fs::path at = topOfDrive(path);
    const fs::path inside = path.lexically_relative(at);
    for (auto part = inside.begin(); part != inside.end(); ++part) {
        at /= *part;
        if (fs::exists(at, error))
            continue;
        fs::path target = at.parent_path() / fs::read_symlink(at, error);
        if (error || mostLinks == 0)
            return false;
        while (++part != inside.end())
            target /= *part;
        return isOnMissingDrive(target.lexically_normal(), mostLinks - 1);
    }
    return false;
}

/// Not even a file or folder that cannot be read. Windows can have the same error for a link to something deleted, for
/// one to a drive that is out and for a folder that nobody can reach, so the error alone does not tell.
bool leadsToNothing(const fs::directory_entry& entry, DiskResult whyUnknown)
{
    std::error_code ignored;
    return whyUnknown == DiskResult::missing || entry.status(ignored).type() == fs::file_type::not_found ||
           (isLinkToNothing(entry) && isOnMissingDrive(entry.path()));
}

} // namespace

bool leadsToNothing(const fs::path& path, DiskResult whyUnknown)
{
    std::error_code ignored;
    return whyUnknown == DiskResult::missing || fs::status(path, ignored).type() == fs::file_type::not_found ||
           (isLinkToNothing(fs::directory_entry(path, ignored)) && isOnMissingDrive(path));
}

fs::path topOfDrive(const fs::path& path)
{
#ifdef _WIN32
    const std::wstring& text = path.native();
    constexpr std::wstring_view uncPrefix = LR"(\\?\UNC\)";
    if (text.starts_with(uncPrefix)) {
        const std::size_t serverEnd = text.find_first_of(L"\\/", uncPrefix.size());
        if (serverEnd != std::wstring::npos) {
            const std::size_t shareEnd = text.find_first_of(L"\\/", serverEnd + 1);
            if (shareEnd != std::wstring::npos)
                return fs::path(text.substr(0, shareEnd + 1));
            return fs::path(text + fs::path::preferred_separator);
        }
    }
    constexpr std::wstring_view longPrefix = LR"(\\?\)";
    if (text.starts_with(longPrefix) && text.size() > longPrefix.size() + 1 &&
        text[longPrefix.size() + 1] == L':') {
        std::size_t end = longPrefix.size() + 2;
        if (end < text.size() && (text[end] == L'\\' || text[end] == L'/'))
            ++end;
        return fs::path(text.substr(0, end));
    }
#endif
    const fs::path inside = path.relative_path();
    // On Windows, "\\Server\" alone is no folder. Each shared folder on it counts as a drive.
    if (path.root_name().native().size() > 2 && !inside.empty())
        return path.root_path() / *inside.begin() / "";
    auto name = inside.begin();
    // On a Mac, each drive but its own has a folder in this one.
    const bool isInVolumes = !path.has_root_name() && name != inside.end() && *name == fs::path("Volumes");
    return isInVolumes && ++name != inside.end() ? path.root_path() / "Volumes" / *name : path.root_path();
}

fs::path withoutSeparatorAtEnd(const fs::path& folder)
{
    return folder.has_relative_path() && !folder.has_filename() ? folder.parent_path() : folder;
}

bool isTopOfDrive(const fs::path& folder)
{
    const fs::path here = folder.lexically_normal();
    return withoutSeparatorAtEnd(here) == withoutSeparatorAtEnd(topOfDrive(here));
}

bool isDriveOut(const fs::path& path)
{
    std::error_code error;
    return path.is_absolute() && !fs::exists(topOfDrive(path), error);
}

fs::path withLinksFollowed(const fs::path& path)
{
    std::error_code error;
    if (const fs::path real = fs::canonical(path, error); !error)
        return real;
    // The file is not there yet, but its folder may be a link.
    const fs::path folder = fs::canonical(path.parent_path(), error);
    return error ? path : folder / path.filename();
}

std::optional<bool> leadToSameFile(const fs::path& one, const fs::path& other)
{
    if (one == other)
        return true;
    std::error_code error;
    const bool same = fs::equivalent(one, other, error);
    return error ? std::optional<bool>{} : std::optional<bool>{same};
}

bool nameIsAnotherFile(std::optional<bool> sameFile, std::optional<bool> markedAsLink)
{
    if (sameFile)
        return !*sameFile;
    return markedAsLink.value_or(true);
}

std::optional<std::uint64_t> freeSpaceIn(const fs::path& folder)
{
    std::error_code error;
    const fs::space_info space = fs::space(folder, error);
    return error ? std::nullopt : std::optional<std::uint64_t>(space.available);
}

std::optional<std::uint64_t> sizeOfFile(const fs::path& file)
{
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    return error ? std::nullopt : std::optional<std::uint64_t>(size);
}

DiskResult listFiles(const fs::path& folder, std::vector<FileInFolder>& files, ResultOfError resultOf)
{
    files.clear();
    return visit(folder, resultOf, [&](const fs::directory_entry& entry) {
        std::string name = textOf(entry.path().filename());
        if (name.empty())
            return;
        std::error_code kindError;
        const bool isFile = entry.is_regular_file(kindError);
        if (kindError) {
            if (!leadsToNothing(entry, resultOf(kindError.value())))
                files.push_back({std::move(name), std::nullopt});
            return;
        }
        if (!isFile)
            return;
        std::error_code timeError;
        const auto changed = entry.last_write_time(timeError);
        if (timeError) {
            if (resultOf(timeError.value()) != DiskResult::missing)
                files.push_back({std::move(name), std::nullopt});
            return;
        }
        std::error_code linkError;
        files.push_back({std::move(name), changed, entry.is_symlink(linkError)});
    });
}

DiskResult listFolderNames(const fs::path& folder, std::vector<std::string>& names, ResultOfError resultOf)
{
    names.clear();
    return visit(folder, resultOf, [&](const fs::directory_entry& entry) {
        std::string name = textOf(entry.path().filename());
        if (name.empty())
            return;
        std::error_code error;
        const bool isFolder = entry.is_directory(error);
        if (isFolder || (error && !leadsToNothing(entry, resultOf(error.value()))))
            names.push_back(std::move(name));
    });
}

DiskResult browseFolder(const fs::path& folder, const std::function<bool(std::string_view)>& isWanted, const GoOn& goOn,
                        std::vector<NameToShow>& found, ResultOfError resultOf, IsHidden isHidden)
{
    found.clear();
    const auto take = [&](const fs::directory_entry& entry) {
        std::string name = textOf(entry.path().filename());
        if (name.empty())
            return;
        std::error_code error;
        const bool isFolder = entry.is_directory(error);
        const bool isUnknown = static_cast<bool>(error);
        if (isUnknown && leadsToNothing(entry, resultOf(error.value())))
            return;
        if (!isFolder && isWanted(name)) {
            if (!isUnknown && !entry.is_regular_file(error))
                return;
            const auto changed = entry.last_write_time(error);
            if (error && resultOf(error.value()) == DiskResult::missing)
                return;
            const auto date = error ? std::nullopt : std::optional(changed);
            found.push_back({std::move(name), false, date, entry.is_symlink(error)});
        } else if ((isFolder || isUnknown) && !isHidden(entry)) {
            found.push_back({.name = std::move(name), .isFolder = true});
        }
    };
    return visit(folder, resultOf, take, goOn);
}

DiskResult namesOfLinksToMissingDrives(const fs::path& folder, std::vector<std::string>& names, ResultOfError resultOf)
{
    names.clear();
    return visit(folder, resultOf, [&](const fs::directory_entry& entry) {
        std::string name = textOf(entry.path().filename());
        if (!name.empty() && isLinkToNothing(entry) && isOnMissingDrive(entry.path()))
            names.push_back(std::move(name));
    });
}

DiskResult setTimeOfChange(const fs::path& file, fs::file_time_type time, ResultOfError resultOf)
{
    std::error_code error;
    fs::last_write_time(file, time, error);
    return error ? resultOf(error.value()) : DiskResult::done;
}

DiskResult makeFolders(const fs::path& folder, ResultOfError resultOf)
{
    std::error_code error;
    fs::create_directories(folder, error);
    return error ? resultOf(error.value()) : DiskResult::done;
}

} // namespace iconsequence
