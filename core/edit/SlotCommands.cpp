#include "core/edit/SlotCommands.h"

#include "core/edit/Refused.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

using PatternChange = std::function<Status(const Song&, Pattern&)>;

Error outsideGrid()
{
    return refused("That is outside the grid.");
}

/// Notes that are already in a song may name an instrument it does not have. New ones may not.
Status checkCanPlay(const Song& song, InstrumentNumber instrument)
{
    if (!song.findInstrument(instrument))
        return refused("Choose a sound first.");
    return Done{};
}

Command changePattern(std::string label, PatternId id, PatternChange change)
{
    return {std::move(label), id, [id, change = std::move(change)](Song& song) -> Status {
                Pattern* pattern = song.findPattern(id);
                if (!pattern)
                    return refused("That pattern is no longer in the song.");
                return change(song, *pattern);
            }};
}

Command changeRect(std::string label, PatternId id, const SlotRect& rect, PatternChange change)
{
    return changePattern(std::move(label), id,
        [rect, change = std::move(change)](const Song& song, Pattern& pattern) -> Status {
            if (!isInGrid(rect))
                return outsideGrid();
            return change(song, pattern);
        });
}

template <typename ChangeSlot>
void forEachSlot(Pattern& pattern, const SlotRect& rect, ChangeSlot changeSlot)
{
    for (int track = rect.track; track < rect.track + rect.tracks; ++track)
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            changeSlot(pattern.at({track, step}));
}

template <typename ChangeNote>
void forEachNote(Pattern& pattern, const SlotRect& rect, ChangeNote changeNote)
{
    forEachSlot(pattern, rect, [&](Slot& slot) {
        if (auto* note = std::get_if<Note>(&slot))
            changeNote(*note);
    });
}

void empty(Pattern& pattern, const SlotRect& rect)
{
    forEachSlot(pattern, rect, [](Slot& slot) { slot = Empty{}; });
}

Command emptyRect(std::string label, PatternId id, const SlotRect& rect)
{
    return changeRect(std::move(label), id, rect, [rect](const Song&, Pattern& pattern) -> Status {
        empty(pattern, rect);
        return Done{};
    });
}

bool isWhole(const SlotBlock& block)
{
    return block.tracks >= 1 && block.steps >= 1
        && block.slots.size() == static_cast<std::size_t>(block.tracks) * static_cast<std::size_t>(block.steps);
}

/// Slots that would land outside the grid are left out.
void place(Pattern& pattern, SlotPosition topLeft, const SlotBlock& block, Gaps gaps)
{
    auto next = block.slots.begin();
    for (int track = 0; track < block.tracks; ++track) {
        for (int step = 0; step < block.steps; ++step) {
            const Slot& slot = *next++;
            const SlotPosition target{topLeft.track + track, topLeft.step + step};
            const bool leaveAlone = gaps == Gaps::keep && std::holds_alternative<Empty>(slot);
            if (isInGrid(target) && !leaveAlone)
                pattern.at(target) = slot;
        }
    }
}

enum class Originals { remove, keep };

Command dragSlots(std::string label, PatternId id, const SlotRect& rect, SlotDistance distance, Originals originals)
{
    return changeRect(std::move(label), id, rect, [=](const Song&, Pattern& pattern) -> Status {
        const SlotDistance allowed = limitToGrid(rect, distance);
        const SlotBlock block = copySlots(pattern, rect);
        if (originals == Originals::remove)
            empty(pattern, rect);
        place(pattern, {rect.track + allowed.tracks, rect.step + allowed.steps}, block, Gaps::keep);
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
    if (std::holds_alternative<Stop>(slot))
        return "Stop note";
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
    return changePattern(labelForWriting(newSlot), id, [=](const Song& song, Pattern& pattern) -> Status {
        if (!isInGrid(position))
            return outsideGrid();
        pattern.at(position) = newSlot;
        const auto* note = std::get_if<Note>(&newSlot);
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
    return changePattern("Paste", id,
        [topLeft, block = std::move(block), options](const Song&, Pattern& pattern) -> Status {
            if (!isInGrid(topLeft))
                return outsideGrid();
            if (!isWhole(block))
                return refused("There is nothing to paste. Copy some slots first.");
            place(pattern, topLeft, block, options.gaps);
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

    return changeRect("Transpose", id, rect, [=](const Song& song, Pattern& pattern) -> Status {
        bool allFit = true;
        forEachNote(pattern, rect, [&](Note& note) {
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
    return changeRect("Rotate", id, rect, [=](const Song&, Pattern& pattern) -> Status {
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
    return changeRect("Velocity", id, rect, [=](const Song&, Pattern& pattern) -> Status {
        forEachNote(pattern, rect, [=](Note& note) { note.velocity = velocity; });
        return Done{};
    });
}

Command setGlide(PatternId id, const SlotRect& rect, bool glide)
{
    return changeRect("Glide", id, rect, [=](const Song&, Pattern& pattern) -> Status {
        forEachNote(pattern, rect, [=](Note& note) { note.glide = glide; });
        return Done{};
    });
}

Command setInstrumentOfNotes(PatternId id, const SlotRect& rect, InstrumentNumber instrument)
{
    return changeRect("Set instrument", id, rect, [=](const Song& song, Pattern& pattern) -> Status {
        forEachNote(pattern, rect, [=](Note& note) { note.instrument = instrument; });
        return checkCanPlay(song, instrument);
    });
}

} // namespace iconsequence
