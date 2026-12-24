#include "HeardPlace.h"

#include "core/playback/SongNames.h"

namespace iconsequence {

std::optional<Identity> identityAt(const std::vector<SongPlace>& order, std::optional<int> place)
{
    if (!place || *place < 0 || *place >= static_cast<int>(order.size()))
        return std::nullopt;
    return order[static_cast<std::size_t>(*place)].identity;
}

HeardPlace::HeardPlace(const PlayPosition& heard, const std::vector<SongPlace>& order)
    : pattern(heard.pattern), identity(identityAt(order, heard.orderIndex)), numbers{{heard.orderIndex}}
{
}

void HeardPlace::moveTo(const std::vector<SongPlace>& order, std::uint64_t commandsSent)
{
    if (identity)
        numbers.push_back({findPlace(order, *identity), commandsSent + 1});
}

bool HeardPlace::isStillAt(const Playhead& heard) const
{
    if (heard.position.pattern != pattern)
        return false;
    // From the newest one back, because an edit can show a moment before the command that was sent after it.
    for (auto number = numbers.rbegin(); number != numbers.rend(); ++number) {
        if (number->index == heard.position.orderIndex)
            return true;
        if (number->command <= heard.command)
            return false;
    }
    return false;
}

bool HeardPlace::isGone() const
{
    return identity && !numbers.back().index;
}

bool HeardPlace::isNowAt(const PlayPosition& position) const
{
    return !numbers.empty() && position.pattern == pattern && position.orderIndex == numbers.back().index;
}

PlayPosition HeardPlace::withNumberNow(const Playhead& heard) const
{
    PlayPosition position = heard.position;
    if (isStillAt(heard))
        position.orderIndex = numbers.back().index;
    return position;
}

} // namespace iconsequence
