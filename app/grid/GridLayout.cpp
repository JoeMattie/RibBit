#include "GridLayout.h"

namespace iconsequence::grid {

SlotRect wholeStep(int step)
{
    return SlotRect::spanning({0, step}, {trackCount - 1, step});
}

GridLayout::GridLayout(juce::Rectangle<int> area)
    : body(area.toFloat().withTrimmedTop(headerHeight).withTrimmedLeft(trackLabelWidth)),
      slotWidth(body.getWidth() / stepCount),
      slotHeight(body.getHeight() / trackCount)
{
}

juce::Rectangle<float> GridLayout::slot(SlotPosition position) const
{
    return slots(SlotRect::single(position));
}

juce::Rectangle<float> GridLayout::slots(const SlotRect& rect) const
{
    return {body.getX() + static_cast<float>(rect.step) * slotWidth,
            body.getY() + static_cast<float>(rect.track) * slotHeight, static_cast<float>(rect.steps) * slotWidth,
            static_cast<float>(rect.tracks) * slotHeight};
}

juce::Rectangle<float> GridLayout::header(int step) const
{
    return slot({0, step}).withHeight(headerHeight).translated(0, -headerHeight);
}

juce::Rectangle<float> GridLayout::trackLabel(int track) const
{
    return slot({track, 0}).withWidth(trackLabelWidth).translated(-trackLabelWidth, 0);
}

std::optional<SlotPosition> GridLayout::slotAt(juce::Point<float> point) const
{
    if (!body.contains(point))
        return std::nullopt;
    return nearestSlot(point);
}

std::optional<int> GridLayout::trackLabelAt(juce::Point<float> point) const
{
    if (!body.withX(body.getX() - trackLabelWidth).withWidth(trackLabelWidth).contains(point))
        return std::nullopt;
    return nearestSlot(point).track;
}

SlotPosition GridLayout::nearestSlot(juce::Point<float> point) const
{
    if (body.isEmpty())
        return {};
    const auto offset = body.getConstrainedPoint(point) - body.getPosition();
    return {.track = std::min(static_cast<int>(offset.y / slotHeight), trackCount - 1),
            .step = std::min(static_cast<int>(offset.x / slotWidth), stepCount - 1)};
}

} // namespace iconsequence::grid
