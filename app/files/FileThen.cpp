#include "FileThen.h"
#include "Paths.h"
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
// the size and the date have to be known both times. A link goes alone, so it is enough that it leads to the same
// place.
IsItStillThere compare(const FileThen& now, const FileThen& then)
{
    if (now.content && then.content)
        return *now.content == *then.content ? IsItStillThere::yes : IsItStillThere::anotherOne;
    if ((now.size && then.size && *now.size != *then.size) ||
        (now.changed && then.changed && *now.changed != *then.changed))
        return IsItStillThere::anotherOne;
    if (!now.leadsTo.empty() && now.leadsTo == then.leadsTo)
        return IsItStillThere::yes;
    const auto isKnown = now.size && then.size && now.changed && then.changed;
    return isKnown ? IsItStillThere::yes : IsItStillThere::nobodyKnows;
}

std::filesystem::path placeOf(Disk& disk, const std::filesystem::path& file)
{
    return disk.resolved(file.parent_path()) / file.filename();
}

std::optional<bool> isSamePlace(Disk& disk, const std::filesystem::path& place, const FileThen& then)
{
    if (place == then.place)
        return true;
    if (!haveSameName(place, then.place))
        return false;
    // A drive that says its number is not one that has none.
    if (numberOfDriveAround(disk, place.parent_path()) != then.home.drive)
        return false;
    const auto isSameFolder = disk.isSameFile(place.parent_path(), then.place.parent_path());
    if (!isSameFolder.value_or(false))
        return isSameFolder;
    // On some drives, two names in a folder can differ only in capitals. If one is gone by now, nobody can say.
    return disk.isSameFile(place, then.place).value_or(true);
}
} // namespace

FileThen fileNow(Disk& disk, const std::vector<std::filesystem::path>& homes, const std::filesystem::path& file)
{
    FileThen now;
    now.place = placeOf(disk, file);
    const auto isAround = [&](const std::filesystem::path& home) { return nameInHome(disk, home, file).has_value(); };
    if (const auto home = std::ranges::find_if(homes, isAround); home != homes.end())
        now.homeFolder = *home;
    now.home = homeNow(disk, now.homeFolder, file);
    if (!disk.isOnlyInCloud(file))
        now.content = contentNow(disk, file);
    if (disk.isLink(file))
        if (auto there = disk.resolved(file); there != file && there != now.place)
            now.leadsTo = std::move(there);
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

std::optional<bool> takesPlaceOf(Disk& disk, const std::filesystem::path& name, const FileThen& then)
{
    const auto place = placeOf(disk, name);
    const auto is = isSamePlace(disk, place, then);
    if (is != false)
        return is;
    const auto leadsTo = disk.resolved(name);
    return leadsTo == place ? is : isSamePlace(disk, leadsTo, then);
}

} // namespace iconsequence
