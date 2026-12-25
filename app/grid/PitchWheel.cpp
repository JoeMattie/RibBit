#include "PitchWheel.h"

namespace iconsequence::grid {

namespace {
constexpr float oneNotch =
    60.0f / 256.0f; // What JUCE reports for a notch on Windows, and for 120 points on a trackpad.

#if JUCE_MAC
constexpr bool eventIsNotch = true; // For an ordinary wheel, whose sizes depend on its speed.
#else
constexpr bool eventIsNotch = false;
#endif
} // namespace

int PitchWheel::turn(const juce::MouseWheelDetails& wheel, bool isShiftDown)
{
    const auto isSideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    if (isSideways && !isShiftDown) // On a Mac, Shift turns an ordinary wheel sideways.
        return 0;
    const auto reported = isSideways ? wheel.deltaX : wheel.deltaY;
    const auto up = wheel.isReversed ? -reported : reported; // Reversed is for things that scroll.
    left += eventIsNotch && !wheel.isSmooth && up != 0 ? std::copysign(oneNotch, up) : up;
    const auto whole = std::trunc(left / oneNotch);
    left -= whole * oneNotch;
    return static_cast<int>(whole);
}

} // namespace iconsequence::grid
