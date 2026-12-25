#include "songfile/storage/FolderWork.h"

#include <system_error>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

template <typename Take>
DiskResult visit(const fs::path& folder, ResultOfError resultOf, Take take)
{
    std::error_code error;
    fs::directory_iterator entry(folder, error);
    while (!error && entry != fs::directory_iterator()) {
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

} // namespace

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
            if (resultOf(kindError.value()) != DiskResult::missing)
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
        files.push_back({std::move(name), changed});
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
        const bool isFolder = entry.is_directory(error) || isLinkToNothing(entry);
        if (isFolder || (error && resultOf(error.value()) != DiskResult::missing))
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
