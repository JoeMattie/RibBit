#include "SavedPlaces.h"

#include "LastFolders.h"
#include "Paths.h"
#include "songfile/storage/UsedFolders.h"

namespace iconsequence {

SavedPlaces::SavedPlaces(Disk& usedDisk, AppFolders appFolders) : disk(usedDisk), folders(std::move(appFolders)) {}

bool SavedPlaces::saved(const std::filesystem::path& file)
{
    notNoted.insert(file);
    return tryNow();
}

bool SavedPlaces::tryNow()
{
    constexpr int mostCallsBetween = 64;
    while (!notNoted.empty() && note(*notNoted.begin())) // When one fails, the others would, too, and take as long.
        notNoted.erase(notNoted.begin());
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
    UsedFolders used{disk, pathTo(folders.usedHomes)};
    const auto home = homeOf(disk, folders);
    return used.savedIn(home, file) &&
           (home.isOnlyOurs || folders.homeTakesFiles || used.savedIn({pathTo(folders.homeInDocuments), true}, file));
}

} // namespace iconsequence
