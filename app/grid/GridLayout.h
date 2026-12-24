#pragma once

#include "core/edit/Selection.h"

#include <optional>

namespace iconsequence::grid {

// One step on all eight tracks.
SlotRect wholeStep(int step);

// Where everything in the grid sits. The only place that turns a slot into a rectangle or a point into a slot.
//
//        | header(0) | header(1) | ...
//   -----+-----------+-----------+----
//    1   | slot 0,0  | slot 0,1  | ...
//    2   | slot 1,0  | slot 1,1  | ...
class GridLayout {
public:
    // In page units. With the 1264 x 328 area from the shell, these leave slots of exactly 39 x 39.
    static constexpr float headerHeight = 16.0f;
    static constexpr float trackLabelWidth = 16.0f;

    GridLayout() = default;
    explicit GridLayout(juce::Rectangle<int> area);

    juce::Rectangle<float> slot(SlotPosition) const;
    juce::Rectangle<float> slots(const SlotRect&) const;
    juce::Rectangle<float> allSlots() const { return body; }
    juce::Rectangle<float> header(int step) const;
    juce::Rectangle<float> trackLabel(int track) const;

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

    juce::Rectangle<float> body;
    float slotWidth = 0;
    float slotHeight = 0;
};

} // namespace iconsequence::grid
