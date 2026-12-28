#include "core/model/Pattern.h"

#include "core/model/Column.h"

#include <algorithm>

namespace iconsequence {

namespace {

template <typename Tracks>
int stepsBeforeBreak(const Tracks& tracks)
{
    int steps = stepCount;
    for (const TrackSlots& slots : tracks) {
        const auto isBreak = [](const Slot& slot) { return std::holds_alternative<PatternBreak>(slot); };
        const auto found = std::ranges::find_if(slots, isBreak);
        steps = std::min(steps, static_cast<int>(found - slots.begin()));
    }
    return steps;
}

} // namespace

bool isEmpty(const Pattern& pattern)
{
    return pattern.automation.empty() && pattern.slots == decltype(Pattern::slots){};
}

int playedStepCount(const Pattern& pattern)
{
    return stepsBeforeBreak(pattern.slots);
}

int playedStepCount(const SlotGrid& grid)
{
    return stepsBeforeBreak(grid.slots);
}

} // namespace iconsequence
