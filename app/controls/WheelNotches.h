#pragma once

namespace iconsequence {

/// So long without a movement, and a turn over the numbers of the columns has ended.
inline constexpr int millisecondsUntilTurnEnds = 150;

/// Adds up what the mouse wheel reports, so that the small movements of a smooth wheel or a trackpad make whole
/// notches.
class WheelNotches {
public:
    /// How many notches this movement completes. It takes one direction of the wheel, and keeps its sign.
    int add(float reported, bool isSmooth);

private:
    float left = 0; // Of a notch that is not whole yet, as JUCE measures it.
};

} // namespace iconsequence
