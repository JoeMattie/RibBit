#pragma once

#include "core/edit/Command.h"
#include "core/model/Pattern.h"
#include "core/support/Result.h"

#include <optional>

namespace iconsequence {

// A note lasts one step, and one more for every hold mark that follows it without a gap. Those marks are
// its tail. The rules are under "How long notes last" in the feature spec.

/// The note whose tail this mark is in. Empty for a mark in a run that starts at step 1, for one that
/// follows an empty slot or a break, and for a slot that holds no mark.
std::optional<SlotPosition> noteOfMark(const Pattern& pattern, SlotPosition mark);

/// The most steps this note can last: up to the next note on its track, the next break on any track, or
/// the edge of the pattern.
int longestNoteLength(const Pattern& pattern, SlotPosition note);

/// Makes a note last this many steps, but at least 1 and no more than longestNoteLength(). Its old tail
/// goes first. For a drag, call it once, when the drag ends.
Command setNoteLength(PatternId pattern, SlotPosition note, int steps);

/// Puts a copy of a note, with its tail, in an empty slot of the same pattern. The tail is cut off where
/// longestNoteLength() ends. This is the only copy that takes the tail along by itself.
Command copyNoteWithTail(PatternId pattern, SlotPosition note, SlotPosition emptySlot);

/// Where the Hold button puts a mark when the cursor is here: in this slot if it is empty, or else after
/// the note or the marks that it is on. An Error says why there is no room.
Result<SlotPosition> placeForHold(const Pattern& pattern, SlotPosition cursor);

/// Puts a mark there.
Command addHold(PatternId pattern, SlotPosition cursor);

} // namespace iconsequence
