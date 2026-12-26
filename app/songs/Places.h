#pragma once

#include "core/model/Column.h"

namespace iconsequence::songs {

// Where a copy of a pattern goes: into a slot, or into a column of its own that comes in at this place.
struct CopyTarget {
    OrderSlot slot;
    bool isNewColumn = false;

    friend bool operator==(const CopyTarget&, const CopyTarget&) = default;
};

// Where a position of the song is after another one, or itself, was dragged. Swap `from` and `to` to ask the
// opposite: which position now stands at this place.
int placeAfterMove(int place, int from, int to);

} // namespace iconsequence::songs
