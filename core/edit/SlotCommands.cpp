// STUB: setSlot, clearSlots, cutSlots, copySlots and setVelocity work. The rest answer "not built yet".

#include "core/edit/SlotCommands.h"

#include <utility>

namespace iconsequence {

namespace {

Status notBuiltYet(const Song&)
{
    return Error{ErrorKind::notBuiltYet, "This edit is not built yet."};
}

Error missingPattern()
{
    return {ErrorKind::refused, "That pattern is no longer in the song."};
}

Error outsideGrid()
{
    return {ErrorKind::refused, "That is outside the grid."};
}

/// Runs a change on every slot of a rectangle.
Command changeSlots(std::string label, PatternId id, const SlotRect& rect, std::function<void(Slot&)> changeSlot)
{
    return {std::move(label), id, [=](Song& song) -> Status {
                Pattern* pattern = song.findPattern(id);
                if (!pattern)
                    return missingPattern();
                if (!isInGrid(rect))
                    return outsideGrid();
                for (int track = rect.track; track < rect.track + rect.tracks; ++track)
                    for (int step = rect.step; step < rect.step + rect.steps; ++step)
                        changeSlot(pattern->at({track, step}));
                return Done{};
            }};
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
    return {"Enter note", id, [=](Song& song) -> Status {
                Pattern* pattern = song.findPattern(id);
                if (!pattern)
                    return missingPattern();
                if (!isInGrid(position))
                    return outsideGrid();
                pattern->at(position) = newSlot;
                return Done{};
            }};
}

Command clearSlots(PatternId pattern, const SlotRect& rect)
{
    return changeSlots("Clear", pattern, rect, [](Slot& slot) { slot = Empty{}; });
}

Command cutSlots(PatternId pattern, const SlotRect& rect)
{
    return changeSlots("Cut", pattern, rect, [](Slot& slot) { slot = Empty{}; });
}

Command pasteSlots(PatternId pattern, SlotPosition, SlotBlock, PasteOptions)
{
    return {"Paste", pattern, notBuiltYet};
}

Command moveSlots(PatternId pattern, const SlotRect&, SlotDistance, MoveOptions)
{
    return {"Move", pattern, notBuiltYet};
}

Command transposeSlots(PatternId pattern, const SlotRect&, int, TransposeOptions)
{
    return {"Transpose", pattern, notBuiltYet};
}

Command rotateSlots(PatternId pattern, const SlotRect&, int)
{
    return {"Rotate", pattern, notBuiltYet};
}

Command setVelocity(PatternId pattern, const SlotRect& rect, Velocity velocity)
{
    return changeSlots("Velocity", pattern, rect, [velocity](Slot& slot) {
        if (auto* note = std::get_if<Note>(&slot))
            note->velocity = velocity;
    });
}

Command setGlide(PatternId pattern, const SlotRect&, bool)
{
    return {"Glide", pattern, notBuiltYet};
}

Command setInstrumentOfNotes(PatternId pattern, const SlotRect&, InstrumentNumber)
{
    return {"Set instrument", pattern, notBuiltYet};
}

} // namespace iconsequence
