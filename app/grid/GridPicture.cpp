#include "GridPicture.h"
#include "SlotMarks.h"

namespace iconsequence::grid {

int firstPitchKeptInCell(const SlotGrid& slots, int track)
{
    int first = stepCount;
    while (first > 0 && std::holds_alternative<Note>(slots.at({track, first - 1})))
        --first;
    return first;
}

namespace {
void addArea(juce::RectangleList<int>& areas, juce::Rectangle<float> area)
{
    areas.add(area.expanded(outlineReach).getSmallestIntegerContainer());
}

// Of a slot that is the same in both. The instrument can have another colour, or its arpeggiator has changed.
bool hasOtherLook(const Slot& slot, const GridPicture& before, const GridPicture& after)
{
    const auto* note = std::get_if<Note>(&slot);
    if (note == nullptr)
        return false;
    const auto index = static_cast<size_t>(note->instrument.value() - 1);
    return before.instrumentColours[index] != after.instrumentColours[index] || before.arps[index] != after.arps[index];
}

void addChangedSlots(juce::RectangleList<int>& areas, const GridLayout& layout, const GridPicture& before,
                     const GridPicture& after)
{
    for (int track = 0; track < trackCount; ++track) {
        const auto [first, end] = std::minmax({firstPitchKeptInCell(before.slots, track),
                                               firstPitchKeptInCell(after.slots, track)});
        for (int step = first; step < end; ++step)
            addArea(areas, layout.slot({track, step}));
        for (int step = 0; step < stepCount; ++step) {
            const auto& slot = after.slots.at({track, step});
            const auto& previous = before.slots.at({track, step});
            if (previous != slot || hasOtherLook(slot, before, after)) {
                const auto cell = layout.slot({track, step});
                addArea(areas, cell.getUnion(markBounds(cell, previous)).getUnion(markBounds(cell, slot)));
            }
        }
    }
}

// All of them as one area. See addChangedTails().
void addChangedGlideLines(juce::RectangleList<int>& areas, const GridLayout& layout, const GlideLines& before,
                          const GlideLines& after)
{
    juce::Rectangle<float> all;
    const auto addThoseMissingIn = [&](const GlideLines& others, const GlideLines& lines) {
        for (const auto& line : lines)
            if (std::ranges::find(others, line) == others.end())
                all = all.getUnion(partsOf(layout, line).getBounds());
    };
    addThoseMissingIn(after, before);
    addThoseMissingIn(before, after);
    if (!all.isEmpty())
        addArea(areas, all);
}

// Turning the pattern over changes all of it.
void addChangedBack(juce::RectangleList<int>& areas, const GridLayout& layout, const GridPicture& before,
                    const GridPicture& after)
{
    if (before.back.has_value() != after.back.has_value())
        return addArea(areas, layout.allSlots());
    if (!after.back)
        return;
    const auto addThoseMissingIn = [&](const Automation& others, const Automation& notes) {
        for (const auto& [position, note] : notes)
            if (const auto other = others.find(position); other == others.end() || other->second != note)
                addArea(areas, layout.slot(position));
    };
    addThoseMissingIn(*after.back, *before.back);
    addThoseMissingIn(*before.back, *after.back);
    addChangedGlideLines(areas, layout, before.glideLines, after.glideLines);
    if (before.armed != after.armed)
        for (const auto& armed : {before.armed, after.armed})
            if (armed)
                addArea(areas, layout.slot(*armed));
}

// One note can change how its whole tail looks, and that of the note before it. A turn of a control can change all of
// them, and so can another colour of an instrument when it shows in the notes. They are one area together, because
// macOS goes through all that it draws again for each area.
void addChangedTails(juce::RectangleList<int>& areas, const GridLayout& layout, const GridPicture& before,
                     const GridPicture& after)
{
    if (before.tails == after.tails && before.instrumentColours == after.instrumentColours)
        return;
    juce::Rectangle<float> all;
    const auto addThoseMissingIn = [&](const NoteTails& others, const NoteTails& tails) {
        for (int track = 0; track < trackCount; ++track) {
            const auto index = static_cast<size_t>(track);
            for (const auto& note : tails[index])
                if (std::ranges::find(others[index], note) == others[index].end() ||
                    colourOf(note, before.instrumentColours) != colourOf(note, after.instrumentColours))
                    all = all.getUnion(tailBounds(layout, track, note.tail));
        }
    };
    addThoseMissingIn(*after.tails, *before.tails);
    addThoseMissingIn(*before.tails, *after.tails);
    if (!all.isEmpty())
        addArea(areas, all);
}

// Moving the end of the pattern dims or brightens every step in between.
void addChangedEnd(juce::RectangleList<int>& areas, const GridLayout& layout, const SlotGrid& before,
                   const SlotGrid& after)
{
    const auto [first, last] = std::minmax({playedStepCount(before), playedStepCount(after)});
    if (first != last)
        addArea(areas, layout.slots(SlotRect::spanning({0, first}, {trackCount - 1, last})));
}

void addPlayhead(juce::RectangleList<int>& areas, const GridLayout& layout, const GridPicture& picture)
{
    if (!picture.playheadStep)
        return;
    addArea(areas, layout.header(*picture.playheadStep));
    if (picture.playheadStyle != PlayheadStyle::dash)
        addArea(areas, layout.slots(wholeStep(*picture.playheadStep)));
}
} // namespace

juce::RectangleList<int> changedAreas(const GridLayout& layout, const GridPicture& before, const GridPicture& after)
{
    juce::RectangleList<int> areas;
    addChangedSlots(areas, layout, before, after);
    addChangedBack(areas, layout, before, after);
    addChangedTails(areas, layout, before, after);
    addChangedEnd(areas, layout, before.slots, after.slots);

    for (int track = 0; track < trackCount; ++track)
        if (const auto index = static_cast<size_t>(track); before.isSilent[index] != after.isSilent[index]) {
            addArea(areas, layout.trackLabel(track));
            addArea(areas, layout.slots(SlotRect::wholeTrack(track)));
        }

    if (before.cursor != after.cursor)
        for (const auto& cursor : {before.cursor, after.cursor}) {
            addArea(areas, layout.slot(cursor));
            addArea(areas, layout.trackLabel(cursor.track));
        }

    if (before.strokeFrame != after.strokeFrame)
        for (const auto* picture : {&before, &after})
            if (picture->strokeFrame)
                addArea(areas, layout.slots(*picture->strokeFrame));

    if (before.selection != after.selection || before.cells != after.cells ||
        before.liftedFrom != after.liftedFrom ||
        before.landsAsCopy != after.landsAsCopy || before.isBoxBeingDrawn != after.isBoxBeingDrawn ||
        before.selectorColour != after.selectorColour || before.redness != after.redness)
        for (const auto* picture : {&before, &after}) {
            addArea(areas, layout.slots(picture->selection));
            if (picture->cells)
                for (const auto box : picture->cells->rectangles())
                    addArea(areas, layout.slots({box.getY(), box.getX(), box.getHeight(), box.getWidth()}));
            if (picture->liftedFrom)
                addArea(areas, layout.slots(*picture->liftedFrom));
        }

    if (before.playheadStep != after.playheadStep || before.playheadStyle != after.playheadStyle) {
        addPlayhead(areas, layout, before);
        addPlayhead(areas, layout, after);
    }
    return areas;
}

} // namespace iconsequence::grid
