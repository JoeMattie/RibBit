#pragma once

#include <algorithm>

namespace iconsequence {

struct MidpointSpan {
    int first = 0;
    int count = 0;
};

// The indices whose 50% midpoint lies between two positions, or `fallback` if none do.
template <typename MiddleOf>
MidpointSpan middlesBetween(float oneEnd, float otherEnd, int howMany, MiddleOf middleOf, int fallback)
{
    const auto [low, high] = std::minmax({oneEnd, otherEnd});
    MidpointSpan found{fallback, 0};
    for (int index = 0; index < howMany; ++index)
        if (const auto middle = middleOf(index); middle >= low && middle <= high)
            found = {found.count == 0 ? index : found.first, found.count + 1};
    return {found.first, std::max(found.count, 1)};
}

} // namespace iconsequence
