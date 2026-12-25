#include "songfile/storage/Places.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

/// So many recovery copies do without a mark before the drive is asked for one again.
constexpr int betweenTries = 10;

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

std::optional<std::string> nameInHome(Disk& disk, const fs::path& home, const fs::path& path)
{
    if (home.empty() || path.empty())
        return std::nullopt;
    const fs::path realHome = disk.resolved(home);
    const fs::path realPath = disk.resolved(path);
    const auto [endOfHome, rest] = std::mismatch(realHome.begin(), realHome.end(), realPath.begin(), realPath.end());
    if (endOfHome != realHome.end())
        return std::nullopt;
    std::string name;
    for (auto part = rest; part != realPath.end(); ++part)
        name += (name.empty() ? "" : "/") + textOf(*part);
    return name;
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
