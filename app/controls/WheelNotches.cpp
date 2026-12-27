#include "WheelNotches.h"

#include <cmath>

namespace iconsequence {

namespace {
constexpr float oneNotch =
    60.0f / 256.0f; // What JUCE reports for a notch on Windows, and for 120 points on a trackpad.

#if JUCE_MAC
constexpr bool eventIsNotch = true; // For an ordinary wheel, whose sizes depend on its speed.
#else
constexpr bool eventIsNotch = false;
#endif
} // namespace

int WheelNotches::add(float reported, bool isSmooth)
{
    left += eventIsNotch && !isSmooth && reported != 0 ? std::copysign(oneNotch, reported) : reported;
    const auto whole = std::trunc(left / oneNotch);
    left -= whole * oneNotch;
    return static_cast<int>(whole);
}

} // namespace iconsequence
