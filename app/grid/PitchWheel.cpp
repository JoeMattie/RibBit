#include "PitchWheel.h"

namespace iconsequence::grid {

int PitchWheel::turn(const juce::MouseWheelDetails& wheel, bool isShiftDown)
{
    const auto isSideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    if (isSideways && !isShiftDown) // On a Mac, Shift turns an ordinary wheel sideways.
        return 0;
    const auto reported = isSideways ? wheel.deltaX : wheel.deltaY;
    const auto up = wheel.isReversed ? -reported : reported; // Reversed is for things that scroll.
    return notches.add(up, wheel.isSmooth);
}

} // namespace iconsequence::grid
