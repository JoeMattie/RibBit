#pragma once

#include "core/model/Song.h"

#include <array>

namespace iconsequence {

/// The tracks that have an amount for this place of FX 1 to 8 at some time in the song, by their own setting or by an
/// automation note. `place` counts from 0.
std::array<bool, trackCount> tracksThatUse(const Song& song, int place);

} // namespace iconsequence
