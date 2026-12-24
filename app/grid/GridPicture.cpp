#include "GridPicture.h"
#include "StopLines.h"

namespace iconsequence::grid {

namespace {
void addArea(juce::RectangleList<int>& areas, juce::Rectangle<float> area)
{
    areas.add(area.expanded(outlineReach).getSmallestIntegerContainer());
}

void addChangedSlots(juce::RectangleList<int>& areas, const GridLayout& layout, const Pattern& before,
                     const Pattern& after)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (before.at({track, step}) != after.at({track, step}))
                addArea(areas, layout.slot({track, step}));
}

// One note can change how all slots up to its stop look.
void addChangedLines(juce::RectangleList<int>& areas, const GridLayout& layout, const Pattern& before,
                     const Pattern& after)
{
    if (before.slots == after.slots)
        return;
    const auto linesBefore = stopLines(before), linesAfter = stopLines(after);
    const auto addThoseMissingIn = [&](const std::vector<StopLine>& others, const std::vector<StopLine>& lines) {
        for (const auto& line : lines)
            if (std::ranges::find(others, line) == others.end())
                addArea(areas, layout.slots(SlotRect::spanning(line.from, line.to)));
    };
    addThoseMissingIn(linesAfter, linesBefore);
    addThoseMissingIn(linesBefore, linesAfter);
}

// Moving the end of the pattern dims or brightens every step in between.
void addChangedEnd(juce::RectangleList<int>& areas, const GridLayout& layout, const Pattern& before,
                   const Pattern& after)
{
    const auto [first, last] = std::minmax({playedStepCount(before), playedStepCount(after)});
    if (first != last)
        addArea(areas, layout.slots(SlotRect::spanning({0, first}, {trackCount - 1, last})));
}

// The box has no filling.
void addEdges(juce::RectangleList<int>& areas, juce::Rectangle<float> box)
{
    for (const auto& edge :
         {box.withWidth(0), box.withLeft(box.getRight()), box.withHeight(0), box.withTop(box.getBottom())})
        addArea(areas, edge);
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

juce::Rectangle<float> copySign(const GridLayout& layout, const SlotRect& landingPlace)
{
    constexpr float size = 18.0f;
    const auto roomToStickOut = layout.allSlots().withTop(layout.header(0).getY());
    return juce::Rectangle<float>{size, size}
        .withCentre(layout.slots(landingPlace).getTopRight())
        .constrainedWithin(roomToStickOut);
}

juce::RectangleList<int> changedAreas(const GridLayout& layout, const GridPicture& before, const GridPicture& after)
{
    juce::RectangleList<int> areas;
    addChangedSlots(areas, layout, before.pattern, after.pattern);
    addChangedLines(areas, layout, before.pattern, after.pattern);
    addChangedEnd(areas, layout, before.pattern, after.pattern);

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

    if (before.selection != after.selection || before.liftedFrom != after.liftedFrom ||
        before.landsAsCopy != after.landsAsCopy || before.selectionBox.has_value() != after.selectionBox.has_value())
        for (const auto* picture : {&before, &after}) {
            addArea(areas, layout.slots(picture->selection));
            if (picture->liftedFrom)
                addArea(areas, layout.slots(*picture->liftedFrom));
            if (picture->landsAsCopy)
                addArea(areas, copySign(layout, picture->selection));
        }

    if (before.selectionBox != after.selectionBox)
        for (const auto* picture : {&before, &after})
            if (picture->selectionBox)
                addEdges(areas, *picture->selectionBox);

    if (before.playheadStep != after.playheadStep || before.playheadStyle != after.playheadStyle) {
        addPlayhead(areas, layout, before);
        addPlayhead(areas, layout, after);
    }
    return areas;
}

} // namespace iconsequence::grid
