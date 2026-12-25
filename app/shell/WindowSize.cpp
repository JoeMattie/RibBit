#include "WindowSize.h"

#include "PageLayout.h"

namespace iconsequence::windowSize {

namespace {
// Sizes go in steps of 8 x 5, so that rounding never changes the shape.
constexpr int stepWidth = 8;
constexpr int stepHeight = 5;
constexpr int lifeSize = layout::pageWidth / stepWidth;
static_assert(lifeSize * stepWidth == layout::pageWidth && lifeSize * stepHeight == layout::pageHeight);

constexpr int smallestUsual = lifeSize * 3 / 4;
constexpr int largestSteps = lifeSize * 4;

int stepsIn(juce::Rectangle<int> room)
{
    return juce::jmax(1, juce::jmin(room.getWidth() / stepWidth, room.getHeight() / stepHeight));
}

juce::Point<int> sizeOf(int steps)
{
    return {steps * stepWidth, steps * stepHeight};
}
} // namespace

juce::Point<int> smallest(juce::Rectangle<int> screen, juce::BorderSize<int> frame)
{
    return sizeOf(juce::jmin(smallestUsual, stepsIn(frame.subtractedFrom(screen))));
}

juce::Point<int> smallest(juce::Rectangle<int> screen, juce::BorderSize<int> frame, juce::Rectangle<int> page)
{
    const auto usual = smallest(screen, frame);
    return usual.x <= page.getWidth() && usual.y <= page.getHeight() ? usual : sizeOf(stepsIn(page));
}

juce::Point<int> largest()
{
    return sizeOf(largestSteps);
}

juce::Rectangle<int> atStart(juce::Rectangle<int> screen, juce::BorderSize<int> frame)
{
    constexpr int roomAroundWindow = 48;
    const auto room = frame.subtractedFrom(screen);
    const auto withRoomAround = juce::jmax(smallestUsual, stepsIn(screen.reduced(roomAroundWindow)));
    const auto size = sizeOf(juce::jmin(lifeSize, withRoomAround, stepsIn(room)));
    return juce::Rectangle<int>{size.x, size.y}.withCentre(room.getCentre());
}

} // namespace iconsequence::windowSize
