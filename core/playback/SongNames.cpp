#include "core/playback/SongNames.h"

#include <algorithm>

namespace iconsequence {

StepName nameStep(const Song& seen, const PlayPosition& position)
{
    return {position.place ? namePlace(seen, *position.place) : Identity(), position.step};
}

Identity namePlace(const Song& seen, int orderIndex)
{
    const bool isInOrder = orderIndex >= 0 && orderIndex < static_cast<int>(seen.order.size());
    return isInOrder ? seen.order[orderIndex].identity : Identity();
}

GroupName nameGroup(const Song& seen, const PlaceRange& group)
{
    const int lastPlace = static_cast<int>(seen.order.size()) - 1;
    const auto nearestPlace = [&](int place) { return std::max(std::min(place, lastPlace), 0); };
    return {namePlace(seen, nearestPlace(group.first)), namePlace(seen, nearestPlace(group.last))};
}

std::optional<PlayPosition> findStep(const Song& song, const StepName& name)
{
    const auto place = findPlace(song.order, name.place);
    return place ? std::optional(PlayPosition{place, name.step}) : std::nullopt;
}

std::optional<int> findPlace(const std::vector<Column>& order, Identity place)
{
    const auto found = std::ranges::find(order, place, &Column::identity);
    if (found == order.end())
        return std::nullopt;
    return static_cast<int>(found - order.begin());
}

std::optional<PlaceRange> findGroup(const Song& song, const GroupName& name)
{
    const auto first = findPlace(song.order, name.first);
    const auto last = findPlace(song.order, name.last);
    if (!first && !last)
        return std::nullopt;
    const int oneEnd = first ? *first : *last;
    const int otherEnd = last ? *last : *first;
    return PlaceRange{std::min(oneEnd, otherEnd), std::max(oneEnd, otherEnd)};
}

} // namespace iconsequence
