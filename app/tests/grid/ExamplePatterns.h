#pragma once

#include "core/model/Pattern.h"

namespace iconsequence::test {

// A pattern with something of everything: many notes, soft and loud, glides, stops, several instruments
// and an early end.
Pattern busyPattern();

// A note in each of the 256 slots: scales over all octaves, repeated notes, and each instrument colour.
Pattern fullPattern();

} // namespace iconsequence::test
