#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"

#include <optional>

namespace iconsequence {

/// Puts a pattern into a slot of the playing order, under the lowest number that is free, with an identity of its own.
/// A number is free when no pattern has it, or an empty one that is not played.
Status putCopy(Song& song, std::optional<PatternId>& slot, Pattern pattern);

/// The same with an empty pattern, for a slot that has none.
Status putEmptyPattern(Song& song, std::optional<PatternId>& slot);

} // namespace iconsequence
