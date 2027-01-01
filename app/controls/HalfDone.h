#pragma once

#include "core/edit/Selection.h"
#include "core/model/Column.h"

#include <variant>

namespace iconsequence {

/// Clone has been pressed: a copy of the selected slots waits for the place where it lands.
struct CopyOnPointer {};

/// Select has been pressed: its next press selects everything between these two slots. Until then, the old selection
/// stays as it was.
struct OpenSelection {
    SlotPosition from, to;
    bool isSecondCornerSet = false; // By a click or a step. Before that, the grid shows the box up to the pointer.

    SlotRect box() const { return SlotRect::spanning(from, to); }
};

struct OpenPatternSelection {
    OrderSlot from, to;

    friend bool operator==(const OpenPatternSelection&, const OpenPatternSelection&) = default;
};

/// What a button has begun and something else has to end. There is never more than one of them.
using HalfDone = std::variant<CopyOnPointer, OpenSelection, OpenPatternSelection>;

} // namespace iconsequence
