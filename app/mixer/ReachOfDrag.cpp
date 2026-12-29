#include "ReachOfDrag.h"

namespace iconsequence::mixer {

ReachOfDrag::ReachOfDrag(EffectShelf& shelfToSlide, const RackChoice& racksToShow)
    : shelf(shelfToSlide), racks(racksToShow)
{
}

void ReachOfDrag::pointAt(juce::Point<float> onScreen)
{
    constexpr int stepsPerSecond = 60;
    const auto now = goalAt(onScreen);
    if (std::exchange(goal, now) == now)
        return;
    since = juce::Time::getMillisecondCounter();
    if (goal == Goal{})
        stopTimer();
    else
        startTimerHz(stepsPerSecond);
}

void ReachOfDrag::stop()
{
    goal = {};
    stopTimer();
}

ReachOfDrag::Goal ReachOfDrag::goalAt(juce::Point<float> onScreen) const
{
    constexpr int edgeThatSlides = 40;
    if (const auto rack = racks.rackAt(racks.getLocalPoint(nullptr, onScreen).roundToInt()))
        return {.rack = rack};
    const auto point = shelf.getLocalPoint(nullptr, onScreen).roundToInt();
    const bool isBeside = point.x < 0 || point.y < 0 || point.y >= shelf.getHeight();
    if (isBeside || !shelf.isVisible() || !shelf.canSlide())
        return {};
    if (point.x < edgeThatSlides)
        return {.direction = -1};
    return {.direction = point.x >= shelf.getWidth() - edgeThatSlides ? 1 : 0};
}

void ReachOfDrag::timerCallback()
{
    constexpr juce::uint32 untilRackComes = 500, untilShelfSlides = 250; // Not for a hand that only passes.
    constexpr int pixelsOfStep = 12;
    const auto passed = juce::Time::getMillisecondCounter() - since;
    if (goal.rack && passed >= untilRackComes) {
        stopTimer();
        onShowRack(*goal.rack);
    } else if (!goal.rack && passed >= untilShelfSlides) {
        shelf.slideTo(shelf.position() + goal.direction * pixelsOfStep);
        onSlide();
    }
}

} // namespace iconsequence::mixer
