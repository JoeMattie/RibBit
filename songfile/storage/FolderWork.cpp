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

bool leadToSameFile(const fs::path& one, const fs::path& other)
{
    std::error_code error;
    return one == other || fs::equivalent(one, other, error);
}

std::optional<std::uint64_t> freeSpaceIn(const fs::path& folder)
{
    std::error_code error;
    const fs::space_info space = fs::space(folder, error);
    return error ? std::nullopt : std::optional<std::uint64_t>(space.available);
}

DiskResult listFiles(const fs::path& folder, std::vector<FileInFolder>& files, ResultOfError resultOf)
{
    files.clear();
    return visit(folder, resultOf, [&](const fs::directory_entry& entry) {
        std::error_code error;
        if (!entry.is_regular_file(error))
            return;
        const auto changed = entry.last_write_time(error);
        std::string name = textOf(entry.path().filename());
        if (!error && !name.empty())
            files.push_back({std::move(name), changed});
    });
}

DiskResult listFolderNames(const fs::path& folder, std::vector<std::string>& names, ResultOfError resultOf)
{
    names.clear();
    return visit(folder, resultOf, [&](const fs::directory_entry& entry) {
        std::error_code error;
        std::string name = textOf(entry.path().filename());
        if (entry.is_directory(error) && !name.empty())
            names.push_back(std::move(name));
    });
}

DiskResult makeFolders(const fs::path& folder, ResultOfError resultOf)
{
    std::error_code error;
    fs::create_directories(folder, error);
    return error ? resultOf(error.value()) : DiskResult::done;
}

} // namespace iconsequence
