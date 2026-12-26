#include "SavedPlaces.h"

#include "LastFolders.h"
#include "Paths.h"
#include "songfile/storage/UsedFolders.h"

#include <algorithm>
#include <set>

namespace iconsequence {

SavedPlaces::SavedPlaces(Disk& usedDisk, AppFolders appFolders, std::chrono::milliseconds itsLongTry)
    : disk(usedDisk), folders(std::move(appFolders)), longTry(itsLongTry)
{
}

bool SavedPlaces::saved(const std::filesystem::path& file)
{
    if (std::ranges::find(notNoted, file) == notNoted.end())
        notNoted.push_back(file);
    return tryThem(true);
}

bool SavedPlaces::tryThem(bool onlyOnePerFolder)
{
    using Clock = std::chrono::steady_clock;
    constexpr int mostCallsBetween = 64;
    std::vector<std::filesystem::path> failed;
    std::vector<std::filesystem::path> notTried;
    std::set<std::filesystem::path> foldersThatFail;
    auto next = notNoted.begin();
    for (auto isSlow = false; next != notNoted.end() && !isSlow; ++next) {
        if (onlyOnePerFolder && foldersThatFail.contains(next->parent_path())) {
            notTried.push_back(*next);
            continue;
        }
        const auto begin = Clock::now();
        if (note(*next))
            continue;
        failed.push_back(*next);
        foldersThatFail.insert(next->parent_path());
        isSlow = Clock::now() - begin >= longTry;
    }
    notNoted.erase(notNoted.begin(), next);
    for (const auto& files : {notTried, failed}) // A link that always fails must not hide a song beside it for ever.
        notNoted.insert(notNoted.end(), files.begin(), files.end());
    callsBetween = notNoted.empty() ? 1 : std::min(2 * callsBetween, mostCallsBetween);
    callsToGo = callsBetween;
    return notNoted.empty();
}

bool SavedPlaces::tryWhenDue()
{
    if (notNoted.empty())
        return true;
    --callsToGo;
    return callsToGo <= 0 && tryThem(true);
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
