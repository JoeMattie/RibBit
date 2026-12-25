#include "GridLayout.h"

namespace iconsequence::grid {

namespace {
struct Span {
    int first, count;
};

// The rows or steps that have their middle between two places, or `otherwise` if there are none.
template <typename MiddleOf>
Span middlesBetween(float oneEnd, float otherEnd, int howMany, MiddleOf middleOf, int otherwise)
{
    const auto [low, high] = std::minmax({oneEnd, otherEnd});
    Span found{otherwise, 0};
    for (int index = 0; index < howMany; ++index)
        if (const auto middle = middleOf(index); middle >= low && middle <= high)
            found = {found.count == 0 ? index : found.first, found.count + 1};
    return {found.first, std::max(found.count, 1)};
}
} // namespace

SlotRect wholeStep(int step)
{
    return SlotRect::spanning({0, step}, {trackCount - 1, step});
}

GridLayout::GridLayout(juce::Rectangle<int> area)
    : body(area.toFloat().withTrimmedTop(headerHeight).withTrimmedLeft(trackLabelWidth)),
      slotWidth(body.getWidth() / stepCount),
      slotHeight((body.getHeight() - groupGap * (rowCount - 1)) / trackCount)
{
}

juce::Rectangle<float> GridLayout::slot(SlotPosition position) const
{
    return slots(SlotRect::single(position));
}

juce::Rectangle<float> GridLayout::slots(const SlotRect& rect) const
{
    const auto top = topOf(rect.track);
    return {body.getX() + static_cast<float>(rect.step) * slotWidth, body.getY() + top,
            static_cast<float>(rect.steps) * slotWidth, topOf(rect.track + rect.tracks - 1) + slotHeight - top};
}

float GridLayout::topOf(int track) const
{
    return static_cast<float>(track) * slotHeight + static_cast<float>(track / tracksInPattern) * groupGap;
}

// The line under a group counts as part of its last track.
int GridLayout::trackAt(float distanceFromTop) const
{
    int track = 0;
    while (track + 1 < trackCount && distanceFromTop >= topOf(track + 1))
        ++track;
    return track;
}

juce::Rectangle<float> GridLayout::lineUnderGroup(int group) const
{
    const auto bottom = body.getY() + topOf((group + 1) * tracksInPattern);
    return {body.getX() - trackLabelWidth, bottom - groupGap, body.getWidth() + trackLabelWidth, groupGap};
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
    return {.track = trackAt(offset.y), .step = std::min(static_cast<int>(offset.x / slotWidth), stepCount - 1)};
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
    const auto rows = middlesBetween(
        from.y, to.y, trackCount, [this](int track) { return topOf(track) + slotHeight / 2; }, nearest.track);
    const auto steps = middlesBetween(
        from.x, to.x, stepCount, [this](int step) { return (static_cast<float>(step) + 0.5f) * slotWidth; },
        nearest.step);
    return {.track = rows.first, .step = steps.first, .tracks = rows.count, .steps = steps.count};
}

// How far a point is from the top left corner of all slots. Points outside move to the edge first.
juce::Point<float> GridLayout::fromFirstSlot(juce::Point<float> point) const
{
    return body.getConstrainedPoint(point) - body.getPosition();
}

} // namespace iconsequence::grid
