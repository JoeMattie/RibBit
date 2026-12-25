#pragma once

#include "core/edit/SlotCommands.h"
#include "core/model/Song.h"

#include <array>
#include <string>

namespace iconsequence {

/// The twelve tracks of a column written down by hand, with every edit done in the plainest way the spec allows. It shares
/// no code with the real commands, so a mistake there shows up as a difference.
///
/// The rules come from sections 2, 4 and 7 of docs/spec/feature-spec.md.
class PaperGrid {
public:
    static PaperGrid from(const SlotGrid& slots);

    void write(SlotPosition position, const Slot& slot);
    void clear(const SlotRect& rect);
    /// Whether the block is exactly what a copy of this rectangle must hold, slot by slot.
    bool isCopiedBy(const SlotBlock& block, const SlotRect& rect) const;
    void paste(SlotPosition topLeft, const SlotBlock& block, bool gapsErase);
    /// The block goes one slot at a time and stops at the edges. A copy leaves the originals.
    void drag(const SlotRect& rect, int tracksDown, int stepsRight, bool copies);
    /// False, with nothing changed, when a note would leave C-0 to C-7.
    bool transpose(const SlotRect& rect, int semitones, int instrumentToLeaveAlone = 0);
    void rotateRight(const SlotRect& rect);
    void rotateLeft(const SlotRect& rect);
    void setVelocity(const SlotRect& rect, int velocity);
    void setGlide(const SlotRect& rect, bool glide);
    void setInstrument(const SlotRect& rect, int instrument);

    friend bool operator==(const PaperGrid&, const PaperGrid&) = default;

private:
    struct Cell {
        char kind = ' '; ///< ' ' empty, 'n' note, 's' stop, 'b' break
        int pitch = 0;
        int instrument = 0;
        int velocity = 0;
        bool glide = false;

        friend bool operator==(const Cell&, const Cell&) = default;
    };

    static Cell cellOf(const Slot& slot);

    template <typename Change>
    void eachNote(const SlotRect& rect, Change change);

    std::array<std::array<Cell, 32>, 12> cells;
};

/// One track of a column, written as "C2 . stop break G2~". A tilde marks a glide note. It is filled from step 1. The
/// column must have a pattern in that row.
void writeTrack(Song& song, int place, int track, const std::string& text);

/// The same, read back from the first `steps` steps.
std::string readTrack(const SlotGrid& slots, int track, int steps);

} // namespace iconsequence
