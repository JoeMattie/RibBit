#include "HeardPlace.h"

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
    const auto found = std::ranges::find(order, *identity, &SongPlace::identity);
    std::optional<int> number;
    if (found != order.end())
        number = static_cast<int>(found - order.begin());
    if (number != numbers.back())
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

bool HeardPlace::isSeenAt(const PlayPosition& position) const
{
    return !numbers.empty() && position.pattern == pattern && position.orderIndex == numbers.front();
}

} // namespace iconsequence
