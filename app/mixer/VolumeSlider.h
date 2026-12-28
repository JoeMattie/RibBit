#pragma once

#include "../controls/EscapableSlider.h"

namespace iconsequence::mixer {

// A slider for a volume from 0 to 100%. The amount is the position squared, so 25% is in the middle. A double-click
// returns it to its usual amount.
class VolumeSlider : public EscapableSlider {
public:
    VolumeSlider(SliderStyle, Volume usual);

    Volume volume() const { return Volume::clamped(juce::roundToInt(getValue())); }

    // Shows an amount without calling onValueChange. Another amount than before ends a drag: undo, or a song that
    // opens, would otherwise be written over by the hand that still holds the slider.
    void show(Volume);

    // Called before a hand or a key changes anything, for a last call of show().
    std::function<void()> beforeMove = [] {};

    // A double-click has set the amount that it has already, so onValueChange did not come.
    std::function<void()> onSetAgain = [] {};

    // A hand or a key has moved it, and the amount is the same as before, such as at an end. So onValueChange did not come.
    std::function<void()> onStay = [] {};

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

protected:
    // From 0 at the lowest amount to 1 at the highest.
    static double positionOf(double amount);

private:
    static juce::NormalisableRange<double> squareLaw();
    void tellIfItStays(Volume before);

    double notYetScrolled = 0; // The part of the wheel's turn that did not add up to a whole percent.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeSlider)
};

} // namespace iconsequence::mixer
