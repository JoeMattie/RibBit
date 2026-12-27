#include "songfile/storage/Places.h"

#include <algorithm>
#include <set>
#include <utility>
#include <vector>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// So many recovery copies do without a mark before the drive is asked for one again.
constexpr int betweenTries = 10;

/// Only the computer in the network, and no folder on it yet.
bool isServer(const fs::path& path)
{
    constexpr std::size_t lettersOfDrive = 2;
    return !path.has_relative_path() && textOf(path.root_name()).size() > lettersOfDrive;
}

/// The home folder that the path had when it was noted. Empty when the name does not fit it.
fs::path homeBefore(fs::path path, const std::string& name)
{
    for (const fs::path& part : pathOf(name)) {
        static_cast<void>(part);
        path = path.parent_path();
    }
    return path;
}

} // namespace

std::optional<std::string> nameBelow(const fs::path& folder, const fs::path& path)
{
    const auto [endOfFolder, rest] = std::mismatch(folder.begin(), folder.end(), path.begin(), path.end());
    if (endOfFolder != folder.end())
        return std::nullopt;
    std::string name;
    for (auto part = rest; part != path.end(); ++part)
        name += (name.empty() ? "" : "/") + textOf(*part);
    return name;
}

std::optional<std::string> nameInHome(Disk& disk, const fs::path& home, const fs::path& path)
{
    if (home.empty() || path.empty())
        return std::nullopt;
    return nameBelow(disk.resolved(home), disk.resolved(path));
}

std::optional<fs::path> homeAround(Disk& disk, fs::path folder, int mostFoldersUp)
{
    bool isCertain = true;
    for (int up = 0; up <= mostFoldersUp && !isServer(folder); ++up) {
        const Found note = disk.look(noteIn(folder));
        if (note == Found::file)
            return folder;
        isCertain = isCertain && (note != Found::unreachable || isDeleted(disk, folder));
        if (!folder.has_relative_path())
            break;
        folder = folder.parent_path();
    }
    return isCertain ? std::optional(fs::path{}) : std::nullopt;
}

std::optional<bool> isFileInFolder(Disk& disk, const fs::path& folder, const fs::path& file)
{
    if (folder.empty() || disk.look(folder) == Found::nothing)
        return false;
    bool isCertain = true;
    const fs::path real = disk.resolved(file);
    const auto isIn = [&](const fs::path& inside) {
        if (nameInHome(disk, inside, file))
            return true;
        const auto leadsThere = [&](fs::path path) {
            for (fs::path around = path.parent_path(); !isServer(around); around = around.parent_path()) {
                const auto isIt = disk.isSameFile(around, inside);
                if (isIt.value_or(false))
                    return true;
                isCertain = isCertain && (isIt || disk.look(around) == Found::nothing);
                if (!around.has_relative_path())
                    break;
            }
            return false;
        };
        return leadsThere(file) || (real != file && leadsThere(real));
    };
    if (isIn(folder))
        return true;

    std::vector<fs::path> open{folder};
    std::set<fs::path> seen{disk.resolved(folder)};
    // A linked Songs or Exports folder can contain project links of its own.
    for (const auto name : {songsInHome, exportsInHome}) {
        const fs::path root = folder / pathOf(name);
        if (disk.isLink(root) && seen.insert(disk.resolved(root)).second)
            open.push_back(root);
    }
    while (!open.empty()) {
        const fs::path here = std::move(open.back());
        open.pop_back();
        std::vector<std::string> names;
        if (disk.listFolders(here, names) != DiskResult::done) {
            if (!isDeleted(disk, here))
                isCertain = false;
            continue;
        }
        for (const std::string& name : names) {
            const fs::path child = here / pathOf(name);
            if (isIn(child))
                return true;
            if (disk.isLink(child))
                continue;
            if (seen.insert(disk.resolved(child)).second)
                open.push_back(child);
        }
    }
    return isCertain ? std::optional(false) : std::nullopt;
}

Places::Places(Disk& usedDisk, fs::path itsHome) : disk(usedDisk), home(std::move(itsHome)) {}

std::optional<PlaceInHome> Places::placeOf(const fs::path& file)
{
    if (home.empty() || file.empty())
        return std::nullopt;
    const auto name = nameOf(file);
    if (!name || name->empty())
        return std::nullopt;
    const std::string itsMark = markOfHome();
    return itsMark.empty() ? std::nullopt : std::optional(PlaceInHome{itsMark, *name});
}

std::optional<std::string> Places::nameOf(const fs::path& file)
{
    {
        const std::lock_guard guard(mutex);
        if (const auto known = names.find(file); known != names.end())
            return known->second;
    }
    auto name = nameInHome(disk, home, file);
    const std::lock_guard guard(mutex);
    return names.emplace(file, std::move(name)).first->second;
}

std::string Places::markOfHome()
{
    {
        const std::lock_guard guard(mutex);
        if (!mark.empty() || asked++ % betweenTries != 0)
            return mark;
    }
    std::string given = giveMark(disk, home);
    const std::lock_guard guard(mutex);
    if (mark.empty())
        mark = std::move(given);
    return mark;
}

std::optional<fs::path> Places::find(const fs::path& path, const PlaceInHome& place)
{
    const fs::path before = homeBefore(path, place.name);
    if (markOf(disk, before) == place.mark)
        return path;
    if (!home.empty() && markOf(disk, home) == place.mark)
        return home / pathOf(place.name);
    return disk.look(before) == Found::folder ? std::nullopt : std::optional(path);
}

} // namespace iconsequence
