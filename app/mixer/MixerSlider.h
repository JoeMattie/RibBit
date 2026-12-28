#pragma once

#include "../controls/EscapableSlider.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"

namespace iconsequence::mixer {

// Any slider of the mixer. Its amounts are whole numbers. A subclass sets their range.
class MixerSlider : public EscapableSlider {
public:
    // One notch of the mouse wheel goes to the next multiple of this.
    MixerSlider(SliderStyle, int amountPerNotch);

    int amount() const { return juce::roundToInt(getValue()); }

    // Shows an amount without calling onValueChange. Another amount than before ends a drag: undo, or a song that
    // opens, would otherwise be written over by the hand that still holds the slider.
    void showAmount(int);

    // Called before a hand or a key changes anything, for a last call of showAmount().
    std::function<void()> beforeMove = [] {};

    // A hand took hold of it, and has not moved it yet.
    std::function<void()> onPress = [] {};

    // A double-click has set the amount that it has already, so onValueChange did not come.
    std::function<void()> onSetAgain = [] {};

    // A hand or a key has moved it, and the amount is the same as before, such as at an end. So onValueChange did not
    // come.
    std::function<void()> onStay = [] {};

    // Whether something around it takes this movement of the wheel.
    std::function<bool(const juce::MouseEvent&, const juce::MouseWheelDetails&)> leavesWheel =
        [](const auto&, const auto&) { return false; };

    RightClick rightClick;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

protected:
    static constexpr float tapSlip = 5.0f; // How far the mouse or a finger may slip during a tap.

private:
    void beforeTakeBack() override { beforeMove(); }
    void tellIfItStays(int before);

    const int perNotch;
    WheelNotches notches;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerSlider)
};

} // namespace iconsequence::mixer
