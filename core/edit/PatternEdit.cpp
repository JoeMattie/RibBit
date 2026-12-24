#include "core/edit/PatternEdit.h"

#include <optional>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

bool isHold(const Slot& slot)
{
    return std::holds_alternative<Hold>(slot);
}

/// What a mark follows, going back along its track.
struct Followed {
    enum class Kind { nothing, patternBefore, note } kind;
    int step = 0; ///< Of the note.

    friend bool operator==(const Followed&, const Followed&) = default;
};

Followed followedBy(const Pattern& pattern, SlotPosition mark)
{
    for (int step = mark.step - 1; step >= 0; --step) {
        const Slot& slot = pattern.at({mark.track, step});
        if (std::holds_alternative<Note>(slot))
            return {Followed::Kind::note, step};
        if (!isHold(slot))
            return {Followed::Kind::nothing};
    }
    return {Followed::Kind::patternBefore};
}

} // namespace

void PatternEdit::write(SlotPosition position, const Slot& slot)
{
    pattern.at(position) = slot;
    written.at(position.track).set(position.step);
}

void PatternEdit::changeNote(SlotPosition position, const Note& note)
{
    pattern.at(position) = note;
}

void PatternEdit::moveAway(SlotPosition position)
{
    write(position, Empty{});
    movedAway.at(position.track).set(position.step);
}

void PatternEdit::finish()
{
    std::vector<SlotPosition> cutOff;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition mark{track, step};
            if (written.at(track).test(step) || !isHold(pattern.at(mark)))
                continue;
            const Followed old = followedBy(before, mark);
            const Followed now = followedBy(pattern, mark);
            const bool followedNote = old.kind == Followed::Kind::note;
            const bool isSame = old == now && !(followedNote && written.at(track).test(old.step));
            const bool isLeftBehind
                = now.kind == Followed::Kind::nothing && followedNote && movedAway.at(track).test(old.step);
            if (!isSame && !isLeftBehind)
                cutOff.push_back(mark);
        }
    // Only now, because the marks after one that goes would otherwise seem to follow nothing.
    for (const SlotPosition mark : cutOff)
        pattern.at(mark) = Empty{};
}

} // namespace iconsequence
