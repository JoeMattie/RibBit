#pragma once

#include "core/model/Pattern.h"

#include <array>
#include <bitset>

namespace iconsequence {

/// An edit of the slots of one pattern. Every command writes through it, so that finish() can settle all
/// tails by one rule, whatever the edit was:
///
///   A hold mark that the edit did not write stays only if it still follows the same thing as before.
///
/// A mark follows the note whose tail it is in, the pattern before if its run starts at step 1, or
/// nothing. So no note ever gets longer than what was asked for.
class PatternEdit {
public:
    explicit PatternEdit(Pattern& patternToEdit) : pattern(patternToEdit), before(patternToEdit) {}

    const Pattern& now() const { return pattern; }

    /// Writes one slot. A note is a new one, also where another one was.
    void write(SlotPosition position, const Slot& slot);

    /// Writes a note in the place of another and lets it keep the tail.
    void changeNote(SlotPosition position, const Note& note);

    /// Empties a slot whose content moves elsewhere. The marks after a moved note that did not move
    /// with it stay behind, as long as they follow nothing afterwards.
    void moveAway(SlotPosition position);

    void finish();

private:
    using SlotSet = std::array<std::bitset<stepCount>, trackCount>;

    Pattern& pattern;
    const Pattern before;
    SlotSet written{};
    SlotSet movedAway{};
};

} // namespace iconsequence
