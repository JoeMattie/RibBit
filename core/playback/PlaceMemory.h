#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"

#include <optional>
#include <vector>

namespace iconsequence {

/// A place in the playing order that is followed through edits.
struct FollowedPlace {
    Identity identity;
    int index;           ///< Where it is now, or when it is gone, the place that took its place.
    bool isGone = false; ///< It may come back with undo.
};

/// Remembers the playing order of the last block, to find places again after an edit.
/// After the constructor, every function is safe on the sound thread.
class PlaceMemory {
public:
    PlaceMemory() { known.reserve(mostOrderEntries); }

    bool isUpToDate(const std::vector<SongPlace>& order) const;

    /// Finds a place in the new order. If it is gone, the next one that is still there took its place.
    /// The index is then the size of the order when none is left after it.
    FollowedPlace follow(const FollowedPlace& place, const std::vector<SongPlace>& order) const;

    /// Follows both ends of a group. A place that was added in between belongs to it, and one that was
    /// deleted no longer does. Empty when none is left.
    std::optional<PlaceRange> follow(const PlaceRange& group, const std::vector<SongPlace>& order) const;

    void remember(const std::vector<SongPlace>& order);

private:
    std::vector<Identity> known;
};

} // namespace iconsequence
