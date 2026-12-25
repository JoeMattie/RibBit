#pragma once

#include "core/model/Song.h"

#include <array>
#include <map>
#include <vector>

namespace iconsequence {

// Version 1 of the song file has patterns of 8 tracks, and one of them plays at a time.

/// Whether they open. Otherwise they are refused, and the file stays as it is.
inline constexpr bool opensOldSongs = true;

inline constexpr int oldTrackCount = 8;
inline constexpr int highestOldPatternNumber = 99;

using OldPattern = std::array<TrackSlots, oldTrackCount>;

/// Fills in the patterns and the order of a song. The tracks of each old pattern are cut into the
/// rows of today, from the top, so every note stays on its track. A part without anything in it leaves its slot empty, but each old
/// pattern gives at least one. They are numbered in this order. `order` may name patterns that are missing.
void takeOldPatterns(Song& song, std::map<int, OldPattern> patterns, const std::vector<int>& order);

} // namespace iconsequence
