#pragma once

#include "core/model/Pattern.h"

#include <vector>

namespace iconsequence::grid {

// The line from a note to the stop that ends it, with what gives both their colours. It is worked out from the pattern
// each time and never saved.
struct StopLine {
    SlotPosition from, to;
    Pitch pitch;
    InstrumentNumber instrument;

    friend bool operator==(const StopLine&, const StopLine&) = default;
};

// One for each stop that ends a note. The note is the last one before the stop on its track. A stop has none when
// another stop comes first, or when END lies between them, because then the note rings on past the end.
std::vector<StopLine> stopLines(const Pattern&);

} // namespace iconsequence::grid
