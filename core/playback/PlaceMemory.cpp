#include "core/playback/PlaceMemory.h"

#include "core/playback/SongNames.h"

#include <algorithm>
#include <iterator>

namespace iconsequence {

bool PlaceMemory::isUpToDate(const std::vector<SongPlace>& order) const
{
    return std::ranges::equal(known, order, {}, {}, &SongPlace::identity);
}

FollowedPlace PlaceMemory::follow(const FollowedPlace& place, const std::vector<SongPlace>& order) const
{
    if (const auto index = findPlace(order, place.identity))
        return {place.identity, *index};
    for (int next = std::max(place.index, 0); next < static_cast<int>(known.size()); ++next)
        if (const auto index = findPlace(order, known[next]))
            return {place.identity, *index, true};
    return {place.identity, static_cast<int>(order.size()), true};
}

std::optional<PlaceRange> PlaceMemory::follow(const PlaceRange& group, const std::vector<SongPlace>& order) const
{
    std::optional<PlaceRange> found;
    const int last = std::min(group.last, static_cast<int>(known.size()) - 1);
    for (int place = std::max(group.first, 0); place <= last; ++place)
        if (const auto index = findPlace(order, known[place]))
            found = found ? PlaceRange{std::min(found->first, *index), std::max(found->last, *index)}
                          : PlaceRange{*index, *index};
    return found;
}

void PlaceMemory::remember(const std::vector<SongPlace>& order)
{
    known.clear();
    std::ranges::transform(order, std::back_inserter(known), &SongPlace::identity);
}

} // namespace iconsequence
