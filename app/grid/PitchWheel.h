#pragma once

namespace iconsequence::grid {

// Adds up what the mouse wheel reports, so that the small movements of a smooth wheel or a trackpad make whole notches.
class PitchWheel {
public:
    // How many notches this movement completes: up when positive, down when negative.
    int turn(const juce::MouseWheelDetails&, bool isShiftDown);

private:
    float left = 0; // Of a notch that is not whole yet, as JUCE measures it.
};

} // namespace iconsequence::grid
