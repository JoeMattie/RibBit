#pragma once

#include "core/edit/Command.h"

#include <string>
#include <vector>

namespace iconsequence {

/// New patterns get an id from lowestPatternId to this one, so two digits are enough to show any of them.
inline constexpr PatternId highestPatternId = patternWithNumber(99);

/// How many patterns and positions a song can grow to. A song file may hold more, and all of it still plays.
inline constexpr int patternLimit = 100;
inline constexpr int mostPositions = 500;

Command renameSong(std::string name);
Command setTempo(Tempo tempo);
Command setShuffle(Shuffle shuffle);
Command setTrackVolume(int track, Volume volume);
Command setMuted(int track, bool isMuted);
/// More than one track can be on solo.
Command setSolo(int track, bool isSolo);

/// Adds an empty pattern and plays it at this position in the order. It gets the lowest id that is not
/// played and holds nothing. Afterwards song().order[orderIndex] is that id.
Command addPattern(int orderIndex);

/// Adds a copy of a pattern, with an id chosen in the same way, and plays it at this position in the order.
Command copyPattern(PatternId pattern, int orderIndex);

/// Removes a pattern and every position that plays it. Refused when nothing would be left to play.
Command removePattern(PatternId pattern);

/// These change only the playing order. The first position is 0. A pattern that no longer plays keeps its notes.
/// The only position that is left cannot be removed.
Command insertInOrder(int orderIndex, PatternId pattern);
Command removeFromOrder(int orderIndex, int count = 1);
/// The others shift, so that afterwards the moved one stands at toIndex.
Command moveInOrder(int fromIndex, int toIndex);
/// Plays another pattern at this position. An id in the range above that is not in the song yet becomes
/// an empty pattern.
Command setInOrder(int orderIndex, PatternId pattern);

/// Copies a stretch of the order, with the patterns as they are now. Later edits do not change the copy.
/// Empty when there are no such positions.
std::vector<Pattern> copyPositions(const Song& song, int orderIndex, int count);

/// Pastes what copyPositions() gave as new patterns, from this position on. A pattern that the group
/// plays twice becomes one new pattern.
Command pasteAsCopies(std::vector<Pattern> group, int orderIndex);

/// Plays the same pattern numbers again, from this position on. A number plays what it holds by then,
/// also when it was edited or reused after it was copied.
Command insertGroupInOrder(int orderIndex, std::vector<PatternId> group);

} // namespace iconsequence
