#pragma once

#include "../controls/WheelNotches.h"

namespace iconsequence::grid {

// The mouse wheel over a note, notch by notch.
class PitchWheel {
public:
    // How many notches this movement completes: up when positive, down when negative.
    int turn(const juce::MouseWheelDetails&, bool isShiftDown);

private:
    WheelNotches notches;
};

} // namespace iconsequence::grid
