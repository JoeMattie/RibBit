#include "PatternGlass.h"
#include "GlassNumbers.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::patterns {

float PatternGlass::amount() const
{
    const auto way = static_cast<float>(automationNotes - 1) / static_cast<float>(glass::fullWith - 1);
    return std::pow(std::clamp(way, 0.0f, 1.0f), glass::exponentOfAmount);
}

float PatternGlass::share() const
{
    if (!isThere())
        return 0;
    return isAlone ? 1 : glass::share.with(amount());
}

PatternGlass glassWith(int automationNotes, bool hasNotes)
{
    if (automationNotes <= 0)
        return {};
    return {std::min(automationNotes, glass::fullWith), !hasNotes};
}

PatternGlass glassOf(const Pattern& pattern, const ColouredPattern& colours)
{
    return glassWith(static_cast<int>(pattern.automation.size()), filledSlots(colours) > 0);
}

} // namespace iconsequence::patterns
