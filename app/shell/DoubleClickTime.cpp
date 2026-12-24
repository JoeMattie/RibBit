#include "DoubleClickTime.h"

namespace iconsequence {

void useSystemDoubleClickTime(double (*ask)())
{
    constexpr double shortest = 100.0;
    constexpr double longest = 5000.0; // The most that Windows allows.
    constexpr int whenUnknown = 400;   // What JUCE starts with.

    const auto time = ask();
    const auto makesSense = time >= shortest && time <= longest;
    juce::MouseEvent::setDoubleClickTimeout(makesSense ? juce::roundToInt(time) : whenUnknown);
}

#if !JUCE_MAC && !JUCE_WINDOWS
double systemDoubleClickTime()
{
    return 0.0; // Unknown.
}
#endif

} // namespace iconsequence
