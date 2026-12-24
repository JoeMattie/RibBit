#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::test {

// A pattern with something of everything: many notes, soft and loud, glides, stops, several instruments
// and an early end.
Pattern busyPattern();

// A note in each of the 256 slots: scales over all octaves, repeated notes, and each instrument colour.
Pattern fullPattern();

// Notes of every length up to 15 steps, each with its stop, on all tracks. One stop has no note, one note no stop, and
// the last steps are after the end.
Pattern patternWithManyStops();

} // namespace iconsequence::test
