#include "core/edit/Selection.h"

#include <algorithm>

namespace iconsequence {

namespace {

SlotPosition nearestInGrid(SlotPosition position)
{
    return {std::clamp(position.track, 0, trackCount - 1), std::clamp(position.step, 0, stepCount - 1)};
}

} // namespace

SlotRect SlotRect::single(SlotPosition position)
{
    return spanning(position, position);
}

SlotRect SlotRect::spanning(SlotPosition from, SlotPosition to)
{
    const SlotPosition a = nearestInGrid(from);
    const SlotPosition b = nearestInGrid(to);
    const auto [top, bottom] = std::minmax({a.track, b.track});
    const auto [first, last] = std::minmax({a.step, b.step});
    return {.track = top, .step = first, .tracks = bottom - top + 1, .steps = last - first + 1};
}

SlotRect SlotRect::wholeTrack(int track)
{
    return spanning({track, 0}, {track, stepCount - 1});
}

SlotRect SlotRect::wholeGrid()
{
    return spanning({0, 0}, {trackCount - 1, stepCount - 1});
}

bool SlotRect::contains(SlotPosition position) const
{
    return position.track >= track && position.track < track + tracks && position.step >= step
        && position.step < step + steps
        && !holes[indexInBlock(position.track - track, position.step - step)];
}

bool isInGrid(const SlotRect& rect)
{
    return rect.tracks >= 1 && rect.steps >= 1 && isInGrid(SlotPosition{rect.track, rect.step})
        && rect.tracks <= trackCount - rect.track && rect.steps <= stepCount - rect.step;
}

SlotDistance limitToGrid(const SlotRect& block, SlotDistance wanted)
{
    return {
        .tracks = std::clamp(wanted.tracks, -block.track, trackCount - block.track - block.tracks),
        .steps = std::clamp(wanted.steps, -block.step, stepCount - block.step - block.steps),
    };
}

SlotPosition stepCursor(SlotPosition cursor, int steps)
{
    const int moved = (cursor.step + steps % stepCount) % stepCount;
    return {cursor.track, moved < 0 ? moved + stepCount : moved};
}

} // namespace iconsequence
