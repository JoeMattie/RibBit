#include "core/edit/SlotCommands.h"

#include "core/edit/NewPattern.h"
#include "core/edit/Refused.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

struct GridEdits {
    SlotGrid slots;
    std::vector<SlotPosition> placed;

    void put(SlotPosition position, const Slot& slot)
    {
        slots.at(position) = slot;
        if (std::holds_alternative<Note>(slot))
            placed.push_back(position);
    }
};

using GridChange = std::function<Status(const Song&, GridEdits&)>;
using RectChange = std::function<Status(const Song&, SlotGrid&)>;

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

/// Passes on what differs, slot by slot. So a pattern that stands in two rows gets each change once.
Status writeChanges(Song& song, int place, const SlotGrid& before, const SlotGrid& after)
{
    for (int track = 0; track < trackCount; ++track) {
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition position{track, step};
            if (after.at(position) == before.at(position))
                continue;
            auto& slot = song.order.at(place).at(rowOf(track));
            if (!slot)
                if (const Status status = putEmptyPattern(song, slot); !status)
                    return status;
            song.findPattern(*slot)->at(inPattern(position)) = after.at(position);
        }
    }
    return Done{};
}

Status changeGrid(Song& song, int place, const GridChange& change)
{
    if (place < 0 || place >= static_cast<int>(song.order.size()))
        return refused("That position is no longer in the song.");
    const SlotGrid before = slotsOf(song, song.order.at(place));
    GridEdits after{before, {}};
    if (const Status status = change(song, after); !status)
        return status;
    if (const Status status = writeChanges(song, place, before, after.slots); !status)
        return status;
    // Rows can share a pattern. Resolve neighbours after all rows have written their slots.
    for (const auto position : after.placed)
        resolveNoteOffsets(song, place, position, NoteEdit::placement);
    return Done{};
}

Command changeColumn(std::string label, int place, GridChange change)
{
    return {std::move(label), place,
        [place, change = std::move(change)](Song& song) { return changeGrid(song, place, change); }};
}

Command changeRect(std::string label, int place, const SlotRect& rect, RectChange change)
{
    return changeColumn(std::move(label), place,
        [rect, change = std::move(change)](const Song& song, GridEdits& edits) -> Status {
            if (!isInGrid(rect))
                return outsideGrid();
            return change(song, edits.slots);
        });
}

template <typename ChangeSlot>
void forEachSlot(SlotGrid& grid, const SlotRect& rect, ChangeSlot changeSlot)
{
    for (int track = rect.track; track < rect.track + rect.tracks; ++track)
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            if (rect.contains({track, step}))
                changeSlot(grid.at({track, step}));
}

template <typename ChangeNote>
void forEachNote(SlotGrid& grid, const SlotRect& rect, ChangeNote changeNote)
{
    forEachSlot(grid, rect, [&](Slot& slot) {
        if (auto* note = std::get_if<Note>(&slot))
            changeNote(*note);
    });
}

void empty(SlotGrid& grid, const SlotRect& rect)
{
    forEachSlot(grid, rect, [](Slot& slot) { slot = Empty{}; });
}

Command emptyRect(std::string label, int place, const SlotRect& rect)
{
    return changeRect(std::move(label), place, rect, [rect](const Song&, SlotGrid& grid) -> Status {
        empty(grid, rect);
        return Done{};
    });
}

bool isWhole(const SlotBlock& block)
{
    return block.tracks >= 1 && block.steps >= 1
        && block.slots.size() == static_cast<std::size_t>(block.tracks) * static_cast<std::size_t>(block.steps);
}

void clearBlockedOffset(TrackSlots& track, int step)
{
    if (step + 1 < stepCount && std::holds_alternative<Note>(track.at(step + 1)))
        if (auto* note = std::get_if<Note>(&track.at(step)))
            note->offset = {};
}

/// Slots that would land outside the grid are left out.
void lay(GridEdits& edits, SlotPosition topLeft, const SlotBlock& block, PasteOptions options)
{
    auto next = block.slots.begin();
    for (int track = 0; track < block.tracks; ++track) {
        for (int step = 0; step < block.steps; ++step) {
            const Slot& slot = *next++;
            const SlotPosition target{topLeft.track + track, options.targetStep(topLeft.step + step)};
            const bool leaveAlone = options.gaps == Gaps::keep && std::holds_alternative<Empty>(slot);
            if (isInGrid(target) && !leaveAlone && (step >= stepCount || !block.holes[indexInBlock(track, step)]))
                edits.put(target, slot);
        }
    }
}

enum class Originals { remove, keep };

Command dragSlots(std::string label, int place, const SlotRect& rect, SlotDistance distance, Originals originals)
{
    return {std::move(label), place, [=](Song& song) -> Status {
                SlotBlock block;
                const Status lifted = changeGrid(song, place, [&](const Song&, GridEdits& edits) -> Status {
                    if (!isInGrid(rect))
                        return outsideGrid();
                    block = copySlots(edits.slots, rect);
                    if (originals == Originals::remove)
                        empty(edits.slots, rect);
                    return Done{};
                });
                if (!lifted)
                    return lifted;
                // A step of its own: when a pattern stands in two rows, a note can land on the slot it came from.
                return changeGrid(song, place, [&](const Song&, GridEdits& edits) -> Status {
                    const SlotDistance allowed = limitToGrid(rect, distance);
                    lay(edits, {rect.track + allowed.tracks, rect.step + allowed.steps}, block, {.gaps = Gaps::keep});
                    return Done{};
                });
            }};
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

void resolveNoteOffsets(TrackSlots& track, int step, NoteEdit edit)
{
    clearBlockedOffset(track, step);
    if (edit == NoteEdit::placement && step > 0)
        clearBlockedOffset(track, step - 1);
}

void resolveNoteOffsets(Song& song, int place, SlotPosition position, NoteEdit edit)
{
    const auto id = song.order.at(place).at(rowOf(position.track));
    if (id) {
        auto& track = song.findPattern(*id)->slots.at(inPattern(position).track);
        resolveNoteOffsets(track, position.step, edit);
    }
}

SlotBlock copySlots(const SlotGrid& grid, const SlotRect& rect)
{
    SlotBlock block{.tracks = rect.tracks, .steps = rect.steps, .slots = {}, .holes = rect.holes};
    for (int track = rect.track; track < rect.track + rect.tracks; ++track)
        for (int step = rect.step; step < rect.step + rect.steps; ++step)
            block.slots.push_back(rect.contains({track, step}) ? grid.at({track, step}) : Slot{Empty{}});
    return block;
}

Command setSlot(int place, SlotPosition position, Slot newSlot)
{
    return setSlots(place, {{position, newSlot}});
}

Command setSlots(int place, std::vector<NewSlot> newSlots)
{
    const char* label = newSlots.empty() ? "Clear" : labelForWriting(newSlots.front().slot);
    return changeColumn(label, place, [newSlots = std::move(newSlots)](const Song& song, GridEdits& edits) -> Status {
        for (const auto& [position, slot] : newSlots) {
            if (!isInGrid(position))
                return outsideGrid();
            edits.put(position, slot);
            if (const auto* note = std::get_if<Note>(&slot))
                if (const Status status = checkCanPlay(song, note->instrument); !status)
                    return status;
        }
        return Done{};
    });
}

Command clearSlots(int place, const SlotRect& rect)
{
    return emptyRect("Clear", place, rect);
}

Command cutSlots(int place, const SlotRect& rect)
{
    return emptyRect("Cut", place, rect);
}

Command pasteSlots(int place, SlotPosition topLeft, SlotBlock block, PasteOptions options)
{
    return changeColumn("Paste", place,
        [topLeft, block = std::move(block), options](const Song&, GridEdits& edits) -> Status {
            if (!isInGrid(topLeft))
                return outsideGrid();
            if (!isWhole(block))
                return refused("There is nothing to paste. Copy some slots first.");
            lay(edits, topLeft, block, options);
            return Done{};
        });
}

Command moveSlots(int place, const SlotRect& rect, SlotDistance distance)
{
    return dragSlots("Move", place, rect, distance, Originals::remove);
}

Command copySlots(int place, const SlotRect& rect, SlotDistance distance)
{
    return dragSlots("Copy", place, rect, distance, Originals::keep);
}

Command transposeSlots(int place, const SlotRect& rect, int semitones, TransposeOptions options)
{
    // No note fits after a longer shift than this, so a larger number means the same and cannot overflow.
    constexpr int tooFar = Pitch::highest - Pitch::lowest + 1;
    const int shift = std::clamp(semitones, -tooFar, tooFar);

    return changeRect("Transpose", place, rect, [=](const Song& song, SlotGrid& grid) -> Status {
        bool allFit = true;
        forEachNote(grid, rect, [&](Note& note) {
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

Command setPitches(int place, std::vector<NotePitch> pitches)
{
    return changeColumn("Transpose", place, [pitches = std::move(pitches)](const Song&, GridEdits& edits) -> Status {
        for (const auto& [position, pitch] : pitches) {
            if (!isInGrid(position))
                return outsideGrid();
            if (auto* note = std::get_if<Note>(&edits.slots.at(position)))
                note->pitch = pitch;
        }
        return Done{};
    });
}

void rotateTrack(TrackSlots& track, int firstStep, int count, int steps)
{
    const int right = (steps % count + count) % count;
    if (right == 0)
        return;
    const auto first = track.begin() + firstStep;
    std::rotate(first, first + count - right, first + count);
    if (firstStep > 0)
        clearBlockedOffset(track, firstStep - 1);
    clearBlockedOffset(track, firstStep + right - 1);
    clearBlockedOffset(track, firstStep + count - 1);
}

Command rotateSlots(int place, const SlotRect& rect, int steps)
{
    return changeRect("Rotate", place, rect, [=](const Song&, SlotGrid& grid) -> Status {
        for (int track = rect.track; track < rect.track + rect.tracks; ++track)
            rotateTrack(grid.slots.at(track), rect.step, rect.steps, steps);
        return Done{};
    });
}

Command setVelocity(int place, const SlotRect& rect, Velocity velocity)
{
    Command command = changeRect("Velocity", place, rect, [=](const Song&, SlotGrid& grid) -> Status {
        forEachNote(grid, rect, [=](Note& note) { note.velocity = velocity; });
        return Done{};
    });
    command.changesOnlyVelocity = true;
    return command;
}

Command setOffset(int place, const SlotRect& rect, NoteOffset offset)
{
    return changeRect("Offset", place, rect, [=](const Song&, SlotGrid& grid) -> Status {
        for (int track = rect.track; track < rect.track + rect.tracks; ++track) {
            for (int step = rect.step; step < rect.step + rect.steps; ++step) {
                if (!rect.contains({track, step}))
                    continue;
                if (auto* note = std::get_if<Note>(&grid.at({track, step}))) {
                    note->offset = offset;
                    resolveNoteOffsets(grid.slots.at(track), step, NoteEdit::offset);
                }
            }
        }
        return Done{};
    });
}

Command setGlide(int place, const SlotRect& rect, bool glide)
{
    return changeRect("Glide", place, rect, [=](const Song&, SlotGrid& grid) -> Status {
        forEachNote(grid, rect, [=](Note& note) { note.glide = glide; });
        return Done{};
    });
}

Command setArpPitch(int place, const SlotRect& rect, std::size_t which, std::optional<int> semitones)
{
    return changeRect("Arp pitch", place, rect, [=](const Song&, SlotGrid& grid) -> Status {
        if (which == 0 || which >= ArpPitches::count)
            return refused("The first pitch of an arp note is the note itself, and it has four others.");
        forEachNote(grid, rect, [=](Note& note) {
            if (note.arp)
                note.arp->set(which, semitones);
        });
        return Done{};
    });
}

Command setInstrumentOfNotes(int place, const SlotRect& rect, InstrumentNumber instrument)
{
    return changeRect("Set instrument", place, rect, [=](const Song& song, SlotGrid& grid) -> Status {
        forEachNote(grid, rect, [=](Note& note) { note.instrument = instrument; });
        return checkCanPlay(song, instrument);
    });
}

} // namespace iconsequence
