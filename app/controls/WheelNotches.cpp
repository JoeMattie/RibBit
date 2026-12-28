#include "WheelNotches.h"

#include <cmath>

namespace iconsequence {

namespace {
#if JUCE_MAC
constexpr bool eventIsNotch = true;
#else
constexpr bool eventIsNotch = false;
#endif
} // namespace

float WheelNotches::evened(float reported, bool isSmooth)
{
    return eventIsNotch && !isSmooth && reported != 0 ? std::copysign(oneNotch, reported) : reported;
}

int WheelNotches::add(float reported, bool isSmooth)
{
    left += evened(reported, isSmooth);
    const auto whole = std::trunc(left / oneNotch);
    left -= whole * oneNotch;
    return static_cast<int>(whole);
}

float movementUp(const juce::MouseWheelDetails& wheel, const juce::ModifierKeys& held)
{
    const bool isSideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    const float sidewaysUp = held.isShiftDown() ? wheel.deltaX : -wheel.deltaX;
    const float up = isSideways ? sidewaysUp : wheel.deltaY;
    return wheel.isReversed ? -up : up; // Reversed is for things that scroll.
}

float movementOverValue(const juce::MouseWheelDetails& wheel, const juce::ModifierKeys& held)
{
    constexpr float quickerOnTrackpad = 120.0f / 48.0f;
    return movementUp(wheel, held) * (wheel.isSmooth ? quickerOnTrackpad : 1.0f);
}

} // namespace iconsequence
