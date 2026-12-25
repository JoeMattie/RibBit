#include "SavedPlaces.h"

#include "Paths.h"
#include "songfile/storage/UsedFolders.h"

namespace iconsequence {

SavedPlaces::SavedPlaces(Disk& usedDisk, AppFolders appFolders) : disk(usedDisk), folders(std::move(appFolders)) {}

bool SavedPlaces::saved(const std::filesystem::path& file)
{
    notNoted.insert_or_assign(file.parent_path(), file);
    return tryNow();
}

bool SavedPlaces::tryNow()
{
    constexpr int mostCallsBetween = 64;
    std::erase_if(notNoted, [this](const auto& each) { return note(each.second); });
    callsBetween = notNoted.empty() ? 1 : std::min(2 * callsBetween, mostCallsBetween);
    callsToGo = callsBetween;
    return notNoted.empty();
}

bool SavedPlaces::tryWhenDue()
{
    if (notNoted.empty())
        return true;
    --callsToGo;
    return callsToGo <= 0 && tryNow();
}

bool SavedPlaces::note(const std::filesystem::path& file) const
{
    if (folders.home == juce::File{})
        return true;
    const HomeOfSongs home{pathTo(folders.home), folders.home == folders.homeInDocuments};
    return UsedFolders{disk, pathTo(folders.usedHomes)}.savedIn(home, file);
}

} // namespace iconsequence
