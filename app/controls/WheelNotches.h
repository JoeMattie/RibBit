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

    /// What JUCE reports for one notch on Windows, and for 120 points on a trackpad.
    static constexpr float oneNotch = 60.0f / 256.0f;

    /// On a Mac, what an ordinary wheel reports depends on its speed, so there each of its movements is one notch. A
    /// smooth wheel and a trackpad report how far they went.
    static float evened(float reported, bool isSmooth);

private:
    float left = 0; // Of a notch that is not whole yet, as JUCE measures it.
};

/// How far this movement turns a value up, and below 0 how far down, as JUCE measures it. A movement to the right goes
/// up, as on the sliders of JUCE. With Shift, a Mac reports an ordinary wheel as a sideways one, and up is still up.
float movementUp(const juce::MouseWheelDetails&, const juce::ModifierKeys&);

/// The same over a value that goes by 1. With as many steps as a value has, a trackpad needs only 48 points for a notch
/// there. JUCE tells it apart from an ordinary wheel on a Mac, but not on Windows.
float movementOverValue(const juce::MouseWheelDetails&, const juce::ModifierKeys&);

} // namespace iconsequence
