#include "GridLayout.h"

namespace iconsequence::grid {

namespace {
struct Span {
    int first, count;
};

// The rows or steps that have their middle between two places, or `otherwise` if there are none.
Span middlesBetween(float oneEnd, float otherEnd, float slotSize, int otherwise)
{
    const auto [low, high] = std::minmax({oneEnd, otherEnd});
    const auto first = static_cast<int>(std::ceil(low / slotSize - 0.5f));
    const auto last = static_cast<int>(std::floor(high / slotSize - 0.5f));
    return first <= last ? Span{first, last - first + 1} : Span{otherwise, 1};
}
} // namespace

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
    const auto offset = fromFirstSlot(point);
    return {.track = std::min(static_cast<int>(offset.y / slotHeight), trackCount - 1),
            .step = std::min(static_cast<int>(offset.x / slotWidth), stepCount - 1)};
}

juce::Rectangle<float> GridLayout::box(juce::Point<float> start, juce::Point<float> now) const
{
    return {body.getConstrainedPoint(start), body.getConstrainedPoint(now)};
}

SlotRect GridLayout::slotsInBox(juce::Point<float> start, juce::Point<float> now) const
{
    if (body.isEmpty())
        return {};
    const auto from = fromFirstSlot(start), to = fromFirstSlot(now);
    const auto nearest = nearestSlot(now);
    const auto rows = middlesBetween(from.y, to.y, slotHeight, nearest.track);
    const auto steps = middlesBetween(from.x, to.x, slotWidth, nearest.step);
    return {.track = rows.first, .step = steps.first, .tracks = rows.count, .steps = steps.count};
}

// How far a point is from the top left corner of all slots. Points outside move to the edge first.
juce::Point<float> GridLayout::fromFirstSlot(juce::Point<float> point) const
{
    return body.getConstrainedPoint(point) - body.getPosition();
}

} // namespace iconsequence::grid
