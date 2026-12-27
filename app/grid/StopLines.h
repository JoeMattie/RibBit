#pragma once

#include "core/model/Column.h"

#include <vector>

namespace iconsequence::grid {

// A note and the stop that ends it. Worked out from the notes each time and never saved.
struct StopLine {
    SlotPosition from, to;
    Pitch pitch;
    InstrumentNumber instrument;

    friend bool operator==(const StopLine&, const StopLine&) = default;
};

// One for each stop that ends a note. The note is the last one before the stop on its track. A stop has none when
// another stop comes first, or when an END on any track lies between them.
std::vector<StopLine> stopLines(const SlotGrid&);

} // namespace iconsequence::grid
