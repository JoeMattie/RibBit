// STUB: stands in for core/edit/NoteLengths.h until the real one is there. It has the same names, the same form
// and the same limits. Then delete this file and include that one.
#pragma once

#include "core/edit/Command.h"
#include "core/model/Pattern.h"

#include <algorithm>
#include <optional>

namespace iconsequence {

inline bool isMark(const Pattern& pattern, SlotPosition slot)
{
    return std::holds_alternative<Hold>(pattern.at(slot));
}

// The slot of the note whose tail this mark is in, if there is one.
inline std::optional<SlotPosition> noteOfMark(const Pattern& pattern, SlotPosition mark)
{
    if (!isMark(pattern, mark))
        return std::nullopt;
    auto before = mark;
    while (before.step > 0 && isMark(pattern, before))
        --before.step;
    return std::holds_alternative<Note>(pattern.at(before)) ? std::optional{before} : std::nullopt;
}

// How many steps the note can last, up to the next note, a break on any track or the edge.
inline int longestNoteLength(const Pattern& pattern, SlotPosition note)
{
    const auto endsNote = [&](int step) {
        if (std::holds_alternative<Note>(pattern.at({note.track, step})))
            return true;
        for (int track = 0; track < trackCount; ++track)
            if (std::holds_alternative<PatternBreak>(pattern.at({track, step})))
                return true;
        return false;
    };
    int length = 1;
    while (note.step + length < stepCount && !endsNote(note.step + length))
        ++length;
    return length;
}

// The note then lasts this many steps, or as many as there is room for.
inline Command setNoteLength(PatternId id, SlotPosition note, int steps)
{
    return {"Note length", id, [=](Song& song) -> Status {
                auto* pattern = song.findPattern(id);
                if (!pattern || !std::holds_alternative<Note>(pattern->at(note)))
                    return Error{ErrorKind::refused, "There is no note here."};
                const auto end = note.step + std::clamp(steps, 1, longestNoteLength(*pattern, note));
                for (int step = note.step + 1; step < end; ++step)
                    pattern->at({note.track, step}) = Hold{};
                for (int step = end; step < stepCount && isMark(*pattern, {note.track, step}); ++step)
                    pattern->at({note.track, step}) = Empty{};
                return Done{};
            }};
}

// The copy keeps its length, as far as there is room for it.
inline Command copyNoteWithTail(PatternId id, SlotPosition note, SlotPosition emptySlot)
{
    return {"Copy note", id, [=](Song& song) -> Status {
                auto* pattern = song.findPattern(id);
                if (!pattern || !std::holds_alternative<Note>(pattern->at(note)) ||
                    !std::holds_alternative<Empty>(pattern->at(emptySlot)))
                    return Error{ErrorKind::refused, "A note can only be copied to an empty slot."};
                int steps = 1;
                while (note.step + steps < stepCount && isMark(*pattern, {note.track, note.step + steps}))
                    ++steps;
                pattern->at(emptySlot) = pattern->at(note);
                return setNoteLength(id, emptySlot, steps).change(song);
            }};
}

} // namespace iconsequence
