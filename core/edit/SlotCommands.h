#pragma once

#include "core/edit/Command.h"
#include "core/edit/Selection.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// A copied rectangle of slots, with its gaps, stops and breaks. It is what the clipboard holds.
struct SlotBlock {
    int tracks = 0;
    int steps = 0;
    std::vector<Slot> slots; ///< Row by row: tracks x steps of them.
    SlotHoles holes{};
};

/// What the empty slots of a pasted block do to the notes they land on.
enum class Gaps { erase, keep };

struct PasteOptions {
    Gaps gaps = Gaps::erase;
    bool wrapSteps = false;

    int targetStep(int step) const { return wrapSteps ? step % stepCount : step; }
};

struct TransposeOptions {
    bool includeDrums = false; ///< When off, notes of instruments marked as drums stay as they are.
};

/// A new pitch for the note in one slot.
struct NotePitch {
    SlotPosition slot;
    Pitch pitch;

    friend bool operator==(const NotePitch&, const NotePitch&) = default;
};

/// What a slot gets in place of all that was there.
struct NewSlot {
    SlotPosition position;
    Slot slot;
};

/// Fills the clipboard. It changes nothing in the song.
SlotBlock copySlots(const SlotGrid& grid, const SlotRect& rect);

// These change the patterns of one column, counted from 0. A rectangle can cover several of them. A note, a stop or
// a break that lands in an empty slot of the column puts a new pattern there first.

enum class NoteEdit { placement, offset };

/// Check the final track after the entire edit. Only placement can block the preceding note.
void resolveNoteOffsets(TrackSlots& track, int step, NoteEdit edit);
void resolveNoteOffsets(Song& song, int place, SlotPosition position, NoteEdit edit);

/// Writes one slot, replacing all that was there. A note is refused when the song does not have its instrument.
Command setSlot(int place, SlotPosition position, Slot slot);

/// Does the same for several slots in one change, or for none of them when one is refused.
Command setSlots(int place, std::vector<NewSlot> newSlots);

Command clearSlots(int place, const SlotRect& rect);

/// Empties the rectangle. Call copySlots first to fill the clipboard.
Command cutSlots(int place, const SlotRect& rect);

/// Puts the block's top left corner at the position. Overflow is dropped unless steps wrap.
Command pasteSlots(int place, SlotPosition topLeft, SlotBlock block, PasteOptions options = {});

/// Moves a block as far as limitToGrid() allows, so no slot is ever lost off the edge.
/// The block then lies at the old position plus limitToGrid(rect, distance).
/// Its empty slots never erase the notes they land on.
/// Apply it once, when the drag ends. One command for each slot of the drag would wipe the notes on the way.
Command moveSlots(int place, const SlotRect& rect, SlotDistance distance);

/// Like moveSlots, but the originals stay. Where the copy lands on its own originals, the copied notes win.
Command copySlots(int place, const SlotRect& rect, SlotDistance distance);

/// Refused, with nothing changed, when any note would leave the range of Pitch.
Command transposeSlots(int place, const SlotRect& rect, int semitones, TransposeOptions options = {});

/// Gives each of these notes its own pitch, for a drag that knows where they all go. Slots without a note stay as
/// they are.
Command setPitches(int place, std::vector<NotePitch> pitches);

/// Rotate a valid section of one track and resolve delays at the new joins.
void rotateTrack(TrackSlots& track, int firstStep, int count, int steps);

/// Moves everything in the rectangle along its track, right when positive. What falls off one end comes back at the other.
Command rotateSlots(int place, const SlotRect& rect, int steps);

/// These change every note in the rectangle. Use SlotRect::single() for one note.
Command setVelocity(int place, const SlotRect& rect, Velocity velocity);
Command setOffset(int place, const SlotRect& rect, NoteOffset offset);
Command setGlide(int place, const SlotRect& rect, bool glide);
/// Changes one of the ArpPitches in every arp note of the rectangle. Nothing means Off. The first one is refused, because
/// that is the note itself. Plain notes stay plain, and an arp note stays one, also with all others off.
Command setArpPitch(int place, const SlotRect& rect, std::size_t which, std::optional<int> semitones);
/// Refused when the song does not have this instrument.
Command setInstrumentOfNotes(int place, const SlotRect& rect, InstrumentNumber instrument);

} // namespace iconsequence
