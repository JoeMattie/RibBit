#pragma once

#include "core/edit/Command.h"

#include <string>
#include <vector>

namespace iconsequence {

// These take songs in which findProblem() finds nothing, as Editor holds them. Patterns have ids from
// lowestPatternId to this one.
inline constexpr PatternId highestPatternId = patternWithNumber(mostPatterns - 1);

Command renameSong(std::string name);
Command setAuthor(std::string author);
Command setComment(std::string comment);
Command setTempo(Tempo tempo);
Command setShuffle(Shuffle shuffle);
Command setTrackVolume(int track, Volume volume);
Command setMuted(int track, bool isMuted);
/// More than one track can be on solo.
Command setSolo(int track, bool isSolo);
Command setMasterVolume(Volume volume);
/// For four tracks together, those of the row of patterns with this number. Rows count from 0.
Command setTrackGroupVolume(int row, Volume volume);
Command setTrackGroupMuted(int row, bool isMuted);
Command setTrackGroupSolo(int row, bool isSolo);
/// Places in the rack count from 0.
Command setSend(int track, int place, Volume amount);
Command setEffect(int place, Effect effect);
/// Leaves its settings alone. There must be an effect in this place.
Command switchEffect(int place, bool isOn);
/// The same for a place of any rack, as Racks.h counts them. The effect has to be one that canStandIn() there.
Command setEffectAt(int place, Effect effect);
Command switchEffectAt(int place, bool isOn);
/// The same for the places of Song::masterEffects, from 0.
Command setMasterEffect(int place, Effect effect);
Command switchMasterEffect(int place, bool isOn);
/// Gives an effect all the settings of a preset. It stays on or off, and goes on listening to the same track. There
/// must be an effect of this kind in the place, which counts as in Racks.h.
Command chooseEffectPreset(int place, Effect settings, Identity preset);
/// Sets or clears the own curve of a pumper in this place (counted as in Racks.h). Leaves all other settings alone.
Command setPumperCurve(int place, std::optional<PumperCurve> curve);

// In the playing order, places and rows count from 0. A new pattern gets the lowest number that is not played and holds
// nothing. A column that holds no pattern any more goes away. The last pattern of a song cannot be taken out.
// A pattern that no longer plays keeps its notes.

/// Adds a column here, with an empty pattern in each row.
Command addColumn(int place);
/// Adds a column right after this one, with copies of its patterns. Empty slots stay empty, and a pattern that stands in
/// two rows gives one copy that stands in both.
Command copyColumn(int place);
/// Adds a column here that plays these patterns.
Command insertInOrder(int place, Column column);
Command removeFromOrder(int place, int count = 1);
/// The others shift, so that afterwards the moved column stands at toPlace.
Command moveInOrder(int fromPlace, int toPlace);

// For a single pattern. The first three put one in the slot to the right. When that is taken, a new column comes in
// between, which holds only this one. Either way, it then stands at the next place, in the same row.
Command addPatternAfter(OrderSlot slot);
Command copyPattern(OrderSlot slot);
Command repeatPattern(OrderSlot slot);
/// Puts an empty pattern in a slot that has none.
Command addPatternIn(OrderSlot slot);
Command removeFromColumn(OrderSlot slot);
/// Onto an empty slot, the pattern moves. Onto another pattern, the two swap. The place after the last column counts as
/// an empty one. See slotAfterMove() for where the pattern stands then.
Command movePattern(OrderSlot from, OrderSlot to);
/// Whether a pattern that is copied to another slot gets a number of its own, or plays there under the one it has.
enum class CopyOfPattern { withNewNumber, withSameNumber };
/// The original stays where it is. A pattern that was in the other slot is no longer there, but still in the song. The
/// place after the last column counts, too.
Command copyPatternTo(OrderSlot from, OrderSlot to, CopyOfPattern kind);
/// The copy gets a column of its own, which comes in at this place, between two others or at either end of the song.
Command copyPatternBetween(OrderSlot from, OrderSlot to, CopyOfPattern kind);
/// Plays another pattern in this slot. An id that is not in the song yet becomes an empty pattern.
Command setInOrder(OrderSlot slot, PatternId pattern);

/// The slot of the pattern that movePattern() moved. It is one place further left when its old column went away.
OrderSlot slotAfterMove(const Song& before, OrderSlot from, OrderSlot to);

/// Removes a pattern from the song and from every slot that plays it.
Command removePattern(PatternId pattern);

/// Copies a stretch of the order, with the patterns as they are now. Later edits do not change the copy.
struct CopiedColumns {
    std::vector<Column> columns;
    std::vector<Pattern> patterns; ///< Each one once.

    bool isEmpty() const { return columns.empty(); }
};
/// Empty when there are no such places.
CopiedColumns copyPlaces(const Song& song, int place, int count);

/// Pastes what copyPlaces() gave with new patterns, from this place on. A pattern that the group plays twice becomes
/// one new pattern.
Command pasteAsCopies(CopiedColumns group, int place);

/// Plays the same pattern numbers again, from this place on. A number plays what it holds by then,
/// also when it was edited or reused after it was copied.
Command insertGroupInOrder(int place, std::vector<Column> group);

} // namespace iconsequence
