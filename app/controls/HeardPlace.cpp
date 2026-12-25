#include "HeardPlace.h"

#include <algorithm>

namespace iconsequence {

std::optional<Identity> identityAt(const std::vector<Column>& order, std::optional<int> place)
{
    if (!place || *place < 0 || *place >= static_cast<int>(order.size()))
        return std::nullopt;
    return order[static_cast<std::size_t>(*place)].identity;
}

std::optional<int> placeOfTag(const std::vector<Column>& order, std::uint32_t tag)
{
    const auto found = std::ranges::find(order, tag, [](const Column& column) { return column.identity.tag(); });
    return found == order.end() ? std::nullopt : std::optional(static_cast<int>(found - order.begin()));
}

} // namespace iconsequence
