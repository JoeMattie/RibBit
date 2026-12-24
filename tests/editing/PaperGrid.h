#pragma once

#include "core/edit/SlotCommands.h"
#include "core/model/Pattern.h"

#include <array>
#include <string>

namespace iconsequence {

/// A pattern written down by hand, with every edit done in the plainest way the spec allows. It shares
/// no code with the real commands, so a mistake there shows up as a difference.
///
/// The rules come from sections 2, 4 and 7 of docs/spec/feature-spec.md. The one for hold marks is under
/// "What an edit does to tails": a mark that the edit did not write stays only if it still follows the
/// same thing as before.
class PaperGrid {
public:
    static PaperGrid from(const Pattern& pattern);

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
    /// The Hold button. False, with nothing changed, when there is no room for a mark.
    bool hold(SlotPosition cursor);
    /// Makes a note last this many steps, but at least one, and no more than there is room for.
    void setLength(SlotPosition note, int steps);
    /// A right click on an empty slot: a copy of the note with as much of its tail as there is room for.
    void copyWithTail(SlotPosition note, SlotPosition emptySlot);
    /// Counts the slot itself and the marks right after it.
    int lengthOf(SlotPosition slot) const;

    friend bool operator==(const PaperGrid&, const PaperGrid&) = default;

private:
    struct Cell {
        char kind = ' '; ///< ' ' empty, 'n' note, 'h' hold mark, 'b' break
        int pitch = 0;
        int instrument = 0;
        int velocity = 0;
        bool glide = false;

        friend bool operator==(const Cell&, const Cell&) = default;
    };

    /// What a mark goes on with: a note, whatever the pattern before ends with, or nothing.
    struct Followed {
        enum class Kind { nothing, patternBefore, note } kind;
        int step = 0;       ///< Of the note.
        bool isNew = false; ///< The edit put the note there.

        friend bool operator==(const Followed&, const Followed&) = default;
    };

    using Slots = std::array<std::array<bool, 32>, 8>;

    static Cell cellOf(const Slot& slot);

    void empty(const SlotRect& rect);
    /// Ends before the next note on the track, the next break on any track, or the edge.
    int roomFor(SlotPosition note) const;
    bool hasBreak(int step) const; ///< On any track.
    Followed followedBy(int track, int step, const Slots& written) const;
    /// Takes away the marks that no longer follow what they followed before the edit. Marks of a note that was
    /// in the `moved` rectangle may stay behind, but only while they follow nothing.
    void settleTails(const PaperGrid& before, const Slots& written, const SlotRect* moved = nullptr);

    template <typename Change>
    void eachNote(const SlotRect& rect, Change change);

    std::array<std::array<Cell, 32>, 8> cells;
};

/// One track, written as "C2 . stop break G2~". A tilde marks a glide note, and "stop" or "=" a hold mark.
/// Tracks are filled from step 1.
void writeTrack(Pattern& pattern, int track, const std::string& text);

/// The same, read back from the first `steps` steps.
std::string readTrack(const Pattern& pattern, int track, int steps);

} // namespace iconsequence
