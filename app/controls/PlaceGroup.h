#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"

#include <optional>
#include <vector>

namespace iconsequence {

inline bool contains(const PlaceRange& range, int place)
{
    return place >= range.first && place <= range.last;
}

/// Whether these are the same places in the same order, whatever they play.
bool areSamePlaces(const std::vector<SongPlace>&, const std::vector<SongPlace>&);

/// Where a selected group is after an edit of the playing order. Empty when none of its places are left.
///
/// It grows when a place is added or dropped between its own, and shrinks when some are taken out. A place that
/// is dragged out leaves the group, but a group of one goes with its place. When two neighbours have swapped and
/// only one was in the group, nobody can tell which of them was dragged. The group then grows.
std::optional<PlaceRange> groupAfterEdit(const PlaceRange& group, const std::vector<SongPlace>& before,
                                         const std::vector<SongPlace>& after);

} // namespace iconsequence
