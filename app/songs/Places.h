#pragma once

#include "../controls/CellSelection.h"
#include "core/model/Column.h"

namespace iconsequence::songs {

// Where a pattern goes that is dropped: into a slot, or into a column of its own that comes in at this place.
struct DropTarget {
    OrderSlot slot;
    bool isNewColumn = false;

    friend bool operator==(const DropTarget&, const DropTarget&) = default;
};

// A box around the slots of neighbouring columns and rows. Some of them can be empty.
struct PatternBlock {
    PlaceRange places;
    int firstRow = 0, lastRow = 0;
    std::optional<CellSelection> cells{};

    OrderSlot corner() const { return {places.first, firstRow}; } // At the top left
    PatternBlock movedTo(OrderSlot newCorner) const;
    bool contains(OrderSlot) const;
    friend bool operator==(const PatternBlock&, const PatternBlock&) = default;
};
inline CellSelection::Box cellBox(const PatternBlock& block)
{
    return {block.places.first, block.firstRow, block.places.last - block.places.first + 1,
            block.lastRow - block.firstRow + 1};
}

inline PatternBlock patternBlock(CellSelection::Box box)
{
    return {{box.getX(), box.getRight() - 1}, box.getY(), box.getBottom() - 1};
}

inline PatternBlock selectedBlock(const CellSelection& cells)
{
    auto block = patternBlock(cells.bounds());
    if (cells.hasGaps())
        block.cells = cells;
    return block;
}

std::vector<Column> rotatedOrder(const std::vector<Column>&, CellSelection::Box, int steps);

PatternBlock blockBetween(OrderSlot corner, OrderSlot opposite);

// Its patterns, from the last column to the first. In this order, taking one out leaves the places of the others.
std::vector<OrderSlot> patternsIn(const std::vector<Column>& order, const PatternBlock&);

// The columns of the box with only the patterns in it, so some can be empty.
std::vector<Column> columnsOf(const std::vector<Column>& order, const PatternBlock&);

// The song after a box was dropped, and the box at its new place.
struct DroppedBlock {
    std::vector<Column> order;
    PatternBlock block;
};
// Its corner goes to the target. Each pattern replaces what it lands on, and the empty slots of the box do nothing.
// Columns that are empty then go, and the later ones move up.
DroppedBlock moveBlock(std::vector<Column> order, const PatternBlock&, const DropTarget&);
// The same for copies in the shape of the box. What is in the box stays.
DroppedBlock dropBlock(std::vector<Column> order, const PatternBlock&, const std::vector<Column>& copies,
                       const DropTarget&);

// What a right click did to the song. A column goes with its last pattern, and the later ones move up.
enum class RightClicked { nothing, copied, copiedBack, tookPattern, tookColumn };

// Whether no other pattern stands in the column of this one.
bool isAlone(const std::vector<Column>& order, OrderSlot);

// Where a position of the song is after another one, or itself, was dragged. Swap `from` and `to` to ask the
// opposite: which position now stands at this place.
int placeAfterMove(int place, int from, int to);

} // namespace iconsequence::songs
