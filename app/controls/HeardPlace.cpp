#include "HeardPlace.h"

#include "core/playback/SongNames.h"

#include <algorithm>

namespace iconsequence {

HeardPlace::HeardPlace(const PlayPosition& heard, const std::vector<SongPlace>& order)
    : pattern(heard.pattern), numbers{heard.orderIndex}
{
    if (heard.orderIndex && *heard.orderIndex < static_cast<int>(order.size()))
        identity = order[static_cast<std::size_t>(*heard.orderIndex)].identity;
}

void HeardPlace::moveTo(const std::vector<SongPlace>& order)
{
    if (!identity)
        return;
    const std::optional<int> number = findPlace(order, *identity);
    // Back at an earlier number, as after undo, the ones in between are most likely another place by now.
    numbers.erase(std::ranges::find(numbers, number), numbers.end());
    numbers.push_back(number);
}

bool HeardPlace::isStillAt(const PlayPosition& heard)
{
    const auto known = std::ranges::find(numbers, heard.orderIndex);
    if (heard.pattern != pattern || known == numbers.end())
        return false;
    numbers.erase(numbers.begin(), known);
    return true;
}

bool HeardPlace::isNowAt(const PlayPosition& position) const
{
    return !numbers.empty() && position.pattern == pattern && position.orderIndex == numbers.back();
}

PlayPosition HeardPlace::withNumberNow(PlayPosition heard) const
{
    if (heard.pattern == pattern && std::ranges::find(numbers, heard.orderIndex) != numbers.end())
        heard.orderIndex = numbers.back();
    return heard;
}

} // namespace iconsequence
