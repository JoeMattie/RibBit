#pragma once

#include "core/edit/Command.h"
#include "core/edit/Selection.h"

#include <vector>

namespace iconsequence {

/// A copied rectangle of slots, with its gaps, holds and breaks. It is what the clipboard holds.
struct SlotBlock {
    int tracks = 0;
    int steps = 0;
    std::vector<Slot> slots; ///< Row by row: tracks x steps of them.
};

/// What the empty slots of a pasted block do to the notes they land on.
enum class Gaps { erase, keep };

struct PasteOptions {
    Gaps gaps = Gaps::erase;
};

struct TransposeOptions {
    bool includeDrums = false; ///< When off, notes of instruments marked as drums stay as they are.
};

// Every command here except rotateSlots() settles the tails of the notes afterwards, so that no note gets
// longer than was asked for. PatternEdit.h has the rule, and NoteLengths.h sets the length of a note.

/// Fills the clipboard. It changes nothing in the song.
SlotBlock copySlots(const Pattern& pattern, const SlotRect& rect);

/// Writes one slot, replacing all that was there. A note is refused when the song does not have its instrument.
/// A note that is written over another keeps its length.
Command setSlot(PatternId pattern, SlotPosition position, Slot slot);

Command clearSlots(PatternId pattern, const SlotRect& rect);

/// Empties the rectangle. Call copySlots first to fill the clipboard.
Command cutSlots(PatternId pattern, const SlotRect& rect);

/// Puts the block's top left corner at the position. What falls off the grid is dropped.
Command pasteSlots(PatternId pattern, SlotPosition topLeft, SlotBlock block, PasteOptions options = {});

/// Moves a block as far as limitToGrid() allows, so no slot is ever lost off the edge.
/// The block then lies at the old position plus limitToGrid(rect, distance).
/// Its empty slots never erase the notes they land on.
/// Apply it once, when the drag ends. One command for each slot of the drag would wipe the notes on the way.
Command moveSlots(PatternId pattern, const SlotRect& rect, SlotDistance distance);

/// Like moveSlots, but the originals stay. Where the copy lands on its own originals, the copied notes win.
Command copySlots(PatternId pattern, const SlotRect& rect, SlotDistance distance);

/// Refused, with nothing changed, when any note would leave the range of Pitch.
Command transposeSlots(PatternId pattern, const SlotRect& rect, int semitones, TransposeOptions options = {});

/// Moves everything in the rectangle along its track, right when positive. What falls off one end comes back at the other.
Command rotateSlots(PatternId pattern, const SlotRect& rect, int steps);

/// These change every note in the rectangle. Use SlotRect::single() for one note.
Command setVelocity(PatternId pattern, const SlotRect& rect, Velocity velocity);
Command setGlide(PatternId pattern, const SlotRect& rect, bool glide);
/// Refused when the song does not have this instrument.
Command setInstrumentOfNotes(PatternId pattern, const SlotRect& rect, InstrumentNumber instrument);

} // namespace iconsequence
