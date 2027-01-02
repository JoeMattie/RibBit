#pragma once

#include "core/model/Pattern.h"

#include <bitset>

namespace iconsequence {

/// Coordinates relative to the top left. A hole never erases a destination, even when an empty slot would.
using SlotHoles = std::bitset<trackCount * stepCount>;

constexpr std::size_t indexInBlock(int track, int step)
{
    return static_cast<std::size_t>(track * stepCount + step);
}

/// A rectangle of slots that lies inside the grid and holds at least one slot.
struct SlotRect {
    int track = 0; ///< The top row.
    int step = 0;  ///< The first column.
    int tracks = 1;
    int steps = 1;
    SlotHoles holes{};

    static SlotRect single(SlotPosition position);
    /// The rectangle between two corners, dragged in any direction. Corners outside the grid move to its edge.
    static SlotRect spanning(SlotPosition from, SlotPosition to);
    static SlotRect wholeTrack(int track);
    static SlotRect wholeGrid();

    bool contains(SlotPosition position) const;

    friend bool operator==(const SlotRect&, const SlotRect&) = default;
};

bool isInGrid(const SlotRect& rect);

/// How far a block is dragged. Positive is down and to the right.
struct SlotDistance {
    int tracks = 0;
    int steps = 0;

    friend bool operator==(const SlotDistance&, const SlotDistance&) = default;
};

/// The part of a drag that keeps the whole block on the grid.
SlotDistance limitToGrid(const SlotRect& block, SlotDistance wanted);

/// Moves a cursor along its track. It wraps at both ends.
SlotPosition stepCursor(SlotPosition cursor, int steps);

} // namespace iconsequence
