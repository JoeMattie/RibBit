#pragma once

#include "core/model/Column.h"

namespace iconsequence::songs {

// Where a pattern goes that is dropped: into a slot, or into a column of its own that comes in at this place.
struct DropTarget {
    OrderSlot slot;
    bool isNewColumn = false;

    friend bool operator==(const DropTarget&, const DropTarget&) = default;
};

// What a right click did to the song. A column goes with its last pattern, and the later ones move up.
enum class RightClicked { nothing, copied, tookPattern, tookColumn };

// Whether no other pattern stands in the column of this one.
bool isAlone(const std::vector<Column>& order, OrderSlot);

// Where a position of the song is after another one, or itself, was dragged. Swap `from` and `to` to ask the
// opposite: which position now stands at this place.
int placeAfterMove(int place, int from, int to);

} // namespace iconsequence::songs
