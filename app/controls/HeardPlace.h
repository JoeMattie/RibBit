#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"

#include <optional>
#include <vector>

namespace iconsequence {

/// The place in the playing order that is heard. It stays the same place when an edit gives it another number.
///
/// What is heard is a moment old, so after an edit the place still comes in under its old number for a while.
/// Another place can play the same pattern, so the pattern alone does not tell the two apart.
class HeardPlace {
public:
    HeardPlace() = default; ///< Nothing is heard yet.
    HeardPlace(const PlayPosition& heard, const std::vector<SongPlace>& order);

    /// Call it after every edit of the playing order.
    void moveTo(const std::vector<SongPlace>& order);

    /// Whether this is still the same place. Its numbers from before this one are not heard again.
    bool isStillAt(const PlayPosition& heard);

    /// Whether the place has this pattern and number after the last edit.
    bool isNowAt(const PlayPosition&) const;

    /// What is heard, with the number that the place has after the last edit. Another place stays as it is.
    PlayPosition withNumberNow(PlayPosition heard) const;

private:
    PatternId pattern{};
    std::optional<Identity> identity;        // Empty when the order did not have it.
    std::vector<std::optional<int>> numbers; // The one it was heard under last, then what edits have made of it.
};

} // namespace iconsequence
