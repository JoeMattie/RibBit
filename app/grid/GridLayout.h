#pragma once

#include "core/edit/Selection.h"

#include <optional>

namespace iconsequence::grid {

// One step on all tracks.
SlotRect wholeStep(int step);

// Where everything in the grid sits. The only place that turns a slot into a rectangle or a point into a slot.
//
//        | header(0) | header(1) | ...
//   -----+-----------+-----------+----
//    1   | slot 0,0  | slot 0,1  | ...
//    2   | slot 1,0  | slot 1,1  | ...
//
// Tracks that belong together, because one row of the arranger holds them, have a line between them and the next ones.
class GridLayout {
public:
    static constexpr float headerHeight = 15.0f;
    static constexpr float trackLabelWidth = 16.0f;
    static constexpr float groupGap = 2.0f;

    // In page units. In an area of this size, the slots have exactly the size of look::size.
    static constexpr int wholeWidth = static_cast<int>(trackLabelWidth) + stepCount * look::size::slotWidth;
    static constexpr int wholeHeight =
        static_cast<int>(headerHeight + (rowCount - 1) * groupGap) + trackCount * look::size::slotHeight;

    GridLayout() = default;
    explicit GridLayout(juce::Rectangle<int> area);

    juce::Rectangle<float> slot(SlotPosition) const;
    juce::Rectangle<float> slots(const SlotRect&) const;
    juce::Rectangle<float> allSlots() const { return body; }
    juce::Rectangle<float> header(int step) const;
    juce::Rectangle<float> trackLabel(int track) const;
    // The line under a group, from the track labels to the last step. Not for the last group.
    juce::Rectangle<float> lineUnderGroup(int group) const;

    // Empty for the header, the track labels and anywhere outside.
    std::optional<SlotPosition> slotAt(juce::Point<float>) const;
    std::optional<int> trackLabelAt(juce::Point<float>) const;

    // For drags that leave the grid.
    SlotPosition nearestSlot(juce::Point<float>) const;

    // The exact rectangle between the two ends of a drag. It stops at the edges of the grid.
    juce::Rectangle<float> box(juce::Point<float> start, juce::Point<float> now) const;

    // The rows and steps that the box covers the middle of. If it covers the middle of no row, this is the row
    // at `now`, and the same goes for steps. So a flat box has something in it too.
    SlotRect slotsInBox(juce::Point<float> start, juce::Point<float> now) const;

private:
    juce::Point<float> fromFirstSlot(juce::Point<float>) const;
    float topOf(int track) const; // From the top of the first one.
    int trackAt(float distanceFromTop) const;

    juce::Rectangle<float> body;
    float slotWidth = 0;
    float slotHeight = 0;
};

} // namespace iconsequence::grid
