#include "core/playback/SongNames.h"

#include <algorithm>

namespace iconsequence {

StepName nameStep(const Song& seen, const PlayPosition& position)
{
    StepName name{.place = std::nullopt, .pattern = Identity(), .step = position.step};
    if (position.orderIndex)
        name.place = namePlace(seen, *position.orderIndex);
    if (const Pattern* pattern = seen.findPattern(position.pattern))
        name.pattern = pattern->identity;
    return name;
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
    const auto pattern = std::ranges::find(song.patterns, name.pattern, &Pattern::identity);
    if (pattern == song.patterns.end())
        return std::nullopt;
    PlayPosition position{pattern->id, std::nullopt, name.step};
    if (name.place) {
        position.orderIndex = findPlace(song.order, *name.place);
        if (!position.orderIndex)
            return std::nullopt;
    }
    return position;
}

std::optional<int> findPlace(const std::vector<SongPlace>& order, Identity place)
{
    const auto found = std::ranges::find(order, place, &SongPlace::identity);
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
