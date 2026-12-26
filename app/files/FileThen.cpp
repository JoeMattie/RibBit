#include "FileThen.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/SongFile.h"

#include <algorithm>

namespace iconsequence {

namespace {
std::optional<std::filesystem::file_time_type> dateOf(Disk& disk, const std::filesystem::path& file)
{
    std::vector<FileInFolder> files;
    static_cast<void>(disk.list(file.parent_path(), files));
    const auto found = std::ranges::find(files, textOf(file.filename()), &FileInFolder::name);
    return found == files.end() ? std::nullopt : found->changed;
}

// That it could not be read both times is no yes: another file of the same size may be there now. Without the content,
// the size and the date have to be known both times.
IsItStillThere compare(const FileThen& now, const FileThen& then)
{
    if (now.content && then.content)
        return *now.content == *then.content ? IsItStillThere::yes : IsItStillThere::anotherOne;
    if ((now.size && then.size && *now.size != *then.size) ||
        (now.changed && then.changed && *now.changed != *then.changed))
        return IsItStillThere::anotherOne;
    const auto isKnown = now.size && then.size && now.changed && then.changed;
    return isKnown ? IsItStillThere::yes : IsItStillThere::nobodyKnows;
}
} // namespace

FileThen fileNow(Disk& disk, const std::vector<std::filesystem::path>& homes, const std::filesystem::path& file)
{
    FileThen now;
    const auto isAround = [&](const std::filesystem::path& home) { return nameInHome(disk, home, file).has_value(); };
    if (const auto home = std::ranges::find_if(homes, isAround); home != homes.end())
        now.homeFolder = *home;
    now.home = homeNow(disk, now.homeFolder, file);
    if (!disk.isOnlyInCloud(file))
        now.content = contentNow(disk, file);
    if (!now.content) { // Its size and date have to do.
        now.size = disk.sizeOf(file);
        now.changed = dateOf(disk, file);
    }
    return now;
}

IsItStillThere isItStillThere(Disk& disk, const std::filesystem::path& file, const FileThen& then)
{
    if (isStillIn(disk, then.homeFolder, file, then.home) != IsSame::yes)
        return IsItStillThere::inAnotherHome;
    if (isFileDeleted(disk, file))
        return IsItStillThere::gone;
    return compare(fileNow(disk, {}, file), then);
}

} // namespace iconsequence
