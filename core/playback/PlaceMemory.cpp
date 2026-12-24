#include "core/playback/PlaceMemory.h"

#include <algorithm>
#include <iterator>
#include <optional>

namespace iconsequence {

namespace {

std::optional<int> indexOf(Identity identity, const std::vector<SongPlace>& order)
{
    const auto found = std::ranges::find(order, identity, &SongPlace::identity);
    if (found == order.end())
        return std::nullopt;
    return static_cast<int>(std::distance(order.begin(), found));
}

} // namespace

bool PlaceMemory::isUpToDate(const std::vector<SongPlace>& order) const
{
    return std::ranges::equal(known, order, {}, {}, &SongPlace::identity);
}

FollowedPlace PlaceMemory::follow(const FollowedPlace& place, const std::vector<SongPlace>& order) const
{
    if (const auto index = indexOf(place.identity, order))
        return {place.identity, *index};
    for (int next = std::max(place.index, 0); next < static_cast<int>(known.size()); ++next)
        if (const auto index = indexOf(known[next], order))
            return {place.identity, *index, true};
    return {place.identity, static_cast<int>(order.size()), true};
}

void PlaceMemory::follow(PlaceRange& range, const std::vector<SongPlace>& order) const
{
    std::optional<PlaceRange> found;
    const int last = std::min(range.last, static_cast<int>(known.size()) - 1);
    for (int place = std::max(range.first, 0); place <= last; ++place)
        if (const auto index = indexOf(known[place], order))
            found = found ? PlaceRange{std::min(found->first, *index), std::max(found->last, *index)}
                          : PlaceRange{*index, *index};
    range = found.value_or(range);
}

void PlaceMemory::remember(const std::vector<SongPlace>& order)
{
    known.clear();
    std::ranges::transform(order, std::back_inserter(known), &SongPlace::identity);
}

} // namespace iconsequence
