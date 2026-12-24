#pragma once

#include "core/edit/Command.h"

#include <vector>

namespace iconsequence {

/// New patterns get an id in this range, so two digits are enough to show any of them.
inline constexpr PatternId lowestPatternId{1};
inline constexpr PatternId highestPatternId{100};

/// How many places the playing order can grow to. A song file may hold more, and then it cannot grow.
inline constexpr int mostPositions = 500;

/// The number that the person sees for a pattern: 00 for the first.
constexpr int shownNumber(PatternId pattern)
{
    return static_cast<int>(pattern) - static_cast<int>(lowestPatternId);
}

Command renameSong(std::string name);
Command setTempo(Tempo tempo);
Command setShuffle(Shuffle shuffle);
Command setTrackVolume(int track, Volume volume);

/// Adds an empty pattern and plays it at this place in the order. It gets the lowest id that is not
/// played and holds nothing. Afterwards song().order[orderIndex] is that id.
Command addPattern(int orderIndex);

/// Adds a copy of a pattern, with an id chosen in the same way, and plays it at this place in the order.
Command copyPattern(PatternId pattern, int orderIndex);

/// Removes a pattern and every place it plays. Refused when nothing would be left to play.
Command removePattern(PatternId pattern);

/// These change only the playing order. The first place is 0. A pattern that no longer plays keeps its notes.
/// The last place that plays cannot be removed.
Command insertInOrder(int orderIndex, PatternId pattern);
Command removeFromOrder(int orderIndex, int count = 1);
/// The others shift, so that afterwards the moved one stands at toIndex.
Command moveInOrder(int fromIndex, int toIndex);
/// Plays another pattern at this place. An id in the range above that is not in the song yet becomes an empty pattern.
Command setInOrder(int orderIndex, PatternId pattern);

/// These paste a group, which is a copied stretch of the order, from this place on.
Command insertGroupInOrder(int orderIndex, std::vector<PatternId> group);
/// Copies each pattern once, even when the group plays it twice.
Command copyGroup(std::vector<PatternId> group, int orderIndex);

} // namespace iconsequence
