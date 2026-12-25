#pragma once

#include "core/model/Song.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

/// Empty when the order has no such place.
std::optional<Identity> identityAt(const std::vector<Column>& order, std::optional<int> place);

/// Where the column with this tag stands now. What is heard is a moment old, so the number that comes with it can be from
/// before the last edit. The tag always means the same column. Empty when the order does not have it.
std::optional<int> placeOfTag(const std::vector<Column>& order, std::uint32_t tag);

} // namespace iconsequence
