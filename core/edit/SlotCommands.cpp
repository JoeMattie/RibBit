#include "core/edit/SlotCommands.h"

#include "core/edit/ChangePattern.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

/// Notes that are already in a song may name an instrument it does not have. New ones may not.
Status checkCanPlay(const Song& song, InstrumentNumber instrument)
{
    if (!song.findInstrument(instrument))
        return refused("Choose a sound first.");
    return Done{};
}

/// Refuses a rectangle that is not in the grid, before anything else.
Command editRect(std::string label, PatternId id, const SlotRect& rect,
    std::function<Status(const Song&, PatternEdit&)> change)
{
    return editPattern(std::move(label), id,
        [rect, change = std::move(change)](const Song& song, PatternEdit& edit) -> Status {
            if (!isInGrid(rect))
                return outsideGrid();
            return change(song, edit);
        });
}

template <typename Visit>
void forEachPosition(const SlotRect& rect, Visit visit)
{
    for (int track = rect.track; track < rect.track + rect.tracks; ++track)
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            visit(SlotPosition{track, step});
}

/// The notes stay the same ones, so they keep their length.
template <typename ChangeNote>
void changeNotes(PatternEdit& edit, const SlotRect& rect, ChangeNote changeNote)
{
    forEachPosition(rect, [&](SlotPosition position) {
        if (const auto* note = std::get_if<Note>(&edit.now().at(position))) {
            Note changed = *note;
            changeNote(changed);
            edit.changeNote(position, changed);
        }
    });
}

Command emptyRect(std::string label, PatternId id, const SlotRect& rect)
{
    return editRect(std::move(label), id, rect, [rect](const Song&, PatternEdit& edit) -> Status {
        forEachPosition(rect, [&](SlotPosition position) { edit.write(position, Empty{}); });
        return Done{};
    });
}

bool isWhole(const SlotBlock& block)
{
    return block.tracks >= 1 && block.steps >= 1
        && block.slots.size() == static_cast<std::size_t>(block.tracks) * static_cast<std::size_t>(block.steps);
}

/// Slots that would land outside the grid are left out.
void place(PatternEdit& edit, SlotPosition topLeft, const SlotBlock& block, Gaps gaps)
{
    auto next = block.slots.begin();
    for (int track = 0; track < block.tracks; ++track) {
        for (int step = 0; step < block.steps; ++step) {
            const Slot& slot = *next++;
            const SlotPosition target{topLeft.track + track, topLeft.step + step};
            const bool leaveAlone = gaps == Gaps::keep && std::holds_alternative<Empty>(slot);
            if (isInGrid(target) && !leaveAlone)
                edit.write(target, slot);
        }
    }
}

enum class Originals { remove, keep };

Command dragSlots(std::string label, PatternId id, const SlotRect& rect, SlotDistance distance, Originals originals)
{
    return editRect(std::move(label), id, rect, [=](const Song&, PatternEdit& edit) -> Status {
        const SlotDistance allowed = limitToGrid(rect, distance);
        if (allowed == SlotDistance{})
            return Done{}; // Written again in the same place, a note would lose the tail that is not selected.
        const SlotBlock block = copySlots(edit.now(), rect);
        if (originals == Originals::remove)
            forEachPosition(rect, [&](SlotPosition position) { edit.moveAway(position); });
        place(edit, {rect.track + allowed.tracks, rect.step + allowed.steps}, block, Gaps::keep);
        return Done{};
    });
}

bool isDrum(const Song& song, const Note& note)
{
    const Instrument* instrument = song.findInstrument(note.instrument);
    return instrument && instrument->isDrum;
}

const char* labelForWriting(const Slot& slot)
{
    if (std::holds_alternative<Note>(slot))
        return "Enter note";
    if (std::holds_alternative<Hold>(slot))
        return "Hold";
    if (std::holds_alternative<PatternBreak>(slot))
        return "Pattern break";
    return "Clear";
}

} // namespace

SlotBlock copySlots(const Pattern& pattern, const SlotRect& rect)
{
    SlotBlock block{.tracks = rect.tracks, .steps = rect.steps, .slots = {}};
    for (int track = rect.track; track < rect.track + rect.tracks; ++track)
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            block.slots.push_back(pattern.at({track, step}));
    return block;
}

Command setSlot(PatternId id, SlotPosition position, Slot newSlot)
{
    return editPattern(labelForWriting(newSlot), id, [=](const Song& song, PatternEdit& edit) -> Status {
        if (!isInGrid(position))
            return outsideGrid();
        const auto* note = std::get_if<Note>(&newSlot);
        if (note && std::holds_alternative<Note>(edit.now().at(position)))
            edit.changeNote(position, *note);
        else
            edit.write(position, newSlot);
        return note ? checkCanPlay(song, note->instrument) : Done{};
    });
}

Command clearSlots(PatternId pattern, const SlotRect& rect)
{
    return emptyRect("Clear", pattern, rect);
}

Command cutSlots(PatternId pattern, const SlotRect& rect)
{
    return emptyRect("Cut", pattern, rect);
}

Command pasteSlots(PatternId id, SlotPosition topLeft, SlotBlock block, PasteOptions options)
{
    return editPattern("Paste", id,
        [topLeft, block = std::move(block), options](const Song&, PatternEdit& edit) -> Status {
            if (!isInGrid(topLeft))
                return outsideGrid();
            if (!isWhole(block))
                return refused("There is nothing to paste. Copy some slots first.");
            place(edit, topLeft, block, options.gaps);
            return Done{};
        });
}

Command moveSlots(PatternId id, const SlotRect& rect, SlotDistance distance)
{
    return dragSlots("Move", id, rect, distance, Originals::remove);
}

Command copySlots(PatternId id, const SlotRect& rect, SlotDistance distance)
{
    return dragSlots("Copy", id, rect, distance, Originals::keep);
}

Command transposeSlots(PatternId id, const SlotRect& rect, int semitones, TransposeOptions options)
{
    // No note fits after a longer shift than this, so a larger number means the same and cannot overflow.
    constexpr int tooFar = Pitch::highest - Pitch::lowest + 1;
    const int shift = std::clamp(semitones, -tooFar, tooFar);

    return editRect("Transpose", id, rect, [=](const Song& song, PatternEdit& edit) -> Status {
        bool allFit = true;
        changeNotes(edit, rect, [&](Note& note) {
            if (isDrum(song, note) && !options.includeDrums)
                return;
            const auto pitch = Pitch::from(note.pitch.value() + shift);
            allFit = allFit && pitch;
            note.pitch = pitch.value_or(note.pitch);
        });
        if (!allFit)
            return refused(shift > 0 ? "A note would go above C-7, the highest note, so nothing was transposed."
                                     : "A note would go below C-0, the lowest note, so nothing was transposed.");
        return Done{};
    });
}

Command rotateSlots(PatternId id, const SlotRect& rect, int steps)
{
    // Not editPattern(): marks move like any slot and none is taken away, so enough presses bring everything back.
    return changePattern("Rotate", id, [=](const Song&, Pattern& pattern) -> Status {
        if (!isInGrid(rect))
            return outsideGrid();
        const int toTheRight = steps % rect.steps;
        const int newFirst = toTheRight > 0 ? rect.steps - toTheRight : -toTheRight;
        for (int track = rect.track; track < rect.track + rect.tracks; ++track) {
            const auto first = pattern.slots.at(track).begin() + rect.step;
            std::rotate(first, first + newFirst, first + rect.steps);
        }
        return Done{};
    });
}

Command setVelocity(PatternId id, const SlotRect& rect, Velocity velocity)
{
    return editRect("Velocity", id, rect, [=](const Song&, PatternEdit& edit) -> Status {
        changeNotes(edit, rect, [=](Note& note) { note.velocity = velocity; });
        return Done{};
    });
}

Command setGlide(PatternId id, const SlotRect& rect, bool glide)
{
    return editRect("Glide", id, rect, [=](const Song&, PatternEdit& edit) -> Status {
        changeNotes(edit, rect, [=](Note& note) { note.glide = glide; });
        return Done{};
    });
}

Command setInstrumentOfNotes(PatternId id, const SlotRect& rect, InstrumentNumber instrument)
{
    return editRect("Set instrument", id, rect, [=](const Song& song, PatternEdit& edit) -> Status {
        changeNotes(edit, rect, [=](Note& note) { note.instrument = instrument; });
        return checkCanPlay(song, instrument);
    });
}

} // namespace iconsequence
