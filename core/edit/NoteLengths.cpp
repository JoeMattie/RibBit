#include "core/edit/NoteLengths.h"

#include "core/edit/ChangePattern.h"

#include <algorithm>
#include <variant>

namespace iconsequence {

namespace {

template <typename Content>
bool holds(const Pattern& pattern, SlotPosition position)
{
    return std::holds_alternative<Content>(pattern.at(position));
}

bool hasBreak(const Pattern& pattern, int step)
{
    return std::ranges::any_of(pattern.slots,
        [=](const auto& track) { return std::holds_alternative<PatternBreak>(track.at(step)); });
}

/// The first slot after this one, on the same track, that holds no mark. It can be past the edge.
SlotPosition endOfRun(const Pattern& pattern, SlotPosition position)
{
    do
        ++position.step;
    while (isInGrid(position) && holds<Hold>(pattern, position));
    return position;
}

} // namespace

std::optional<SlotPosition> noteOfMark(const Pattern& pattern, SlotPosition mark)
{
    if (!isInGrid(mark) || !holds<Hold>(pattern, mark))
        return std::nullopt;
    while (mark.step > 0 && holds<Hold>(pattern, mark))
        --mark.step;
    return holds<Note>(pattern, mark) ? std::optional(mark) : std::nullopt;
}

int longestNoteLength(const Pattern& pattern, SlotPosition note)
{
    int end = note.step + 1;
    while (end < stepCount && !holds<Note>(pattern, {note.track, end}) && !hasBreak(pattern, end))
        ++end;
    return end - note.step;
}

Command copyNoteWithTail(PatternId id, SlotPosition from, SlotPosition to)
{
    return editPattern("Copy", id, [=](const Song&, PatternEdit& edit) -> Status {
        if (!isInGrid(from) || !isInGrid(to))
            return outsideGrid();
        if (!holds<Note>(edit.now(), from))
            return refused("There is no note here to copy.");
        if (!holds<Empty>(edit.now(), to))
            return refused("Only an empty slot can take the copy.");

        const int length = endOfRun(edit.now(), from).step - from.step;
        edit.write(to, edit.now().at(from));
        for (int step = 1; step < std::min(length, longestNoteLength(edit.now(), to)); ++step)
            edit.write({to.track, to.step + step}, Hold{});
        return Done{};
    });
}

Command setNoteLength(PatternId id, SlotPosition note, int steps)
{
    return editPattern("Note length", id, [=](const Song&, PatternEdit& edit) -> Status {
        if (!isInGrid(note))
            return outsideGrid();
        if (!holds<Note>(edit.now(), note))
            return refused("There is no note here to make longer or shorter.");

        const int length = std::clamp(steps, 1, longestNoteLength(edit.now(), note));
        const int oldEnd = endOfRun(edit.now(), note).step;
        for (int step = note.step + 1; step < std::max(oldEnd, note.step + length); ++step)
            edit.write({note.track, step}, step < note.step + length ? Slot{Hold{}} : Slot{Empty{}});
        return Done{};
    });
}

Result<SlotPosition> placeForHold(const Pattern& pattern, SlotPosition cursor)
{
    if (!isInGrid(cursor))
        return outsideGrid();
    if (holds<Empty>(pattern, cursor))
        return cursor;
    if (holds<PatternBreak>(pattern, cursor))
        return refused("A pattern break cannot be made longer.");

    const SlotPosition place = endOfRun(pattern, cursor);
    if (!isInGrid(place) || hasBreak(pattern, place.step))
        return refused("The pattern ends here. To hold the note longer, put a hold on step 1 of the next pattern.");
    if (holds<Note>(pattern, place))
        return refused("The next note is in the way.");
    return place;
}

Command addHold(PatternId id, SlotPosition cursor)
{
    return editPattern("Hold", id, [=](const Song&, PatternEdit& edit) -> Status {
        const Result<SlotPosition> place = placeForHold(edit.now(), cursor);
        if (!place)
            return place.error();
        edit.write(place.value(), Hold{});
        return Done{};
    });
}

} // namespace iconsequence
