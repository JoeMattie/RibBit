#pragma once

#include "EscapableSlider.h"
#include "TypedNumber.h"
#include "WheelNotches.h"

namespace iconsequence {

class ValueSlider;

/// A slider beside a number that can also be typed. Whole numbers only, always inside the range. One notch of the mouse
/// wheel over either of them changes it by 1.
class NumberControl final : public juce::Component, private juce::Timer {
public:
    struct Range {
        int lowest;
        int highest;
        int usual; ///< Double-click the slider to return to it.
    };

    NumberControl(const juce::String& name, const juce::String& explanation, Range,
                  juce::String (*format)(int) = nullptr);
    ~NumberControl() override;

    int value() const { return current; }
    /// Shows a value from elsewhere without calling onChange.
    void show(int value);

    std::function<void(int)> onChange;
    std::function<void()> onLetGo; ///< A drag of the slider or a run of the wheel has ended.
    /// Escape during a drag, with the value from before it. Without this, onChange gets that value.
    std::function<void(int valueBefore)> onTakeBack;
    /// This control while its slider is dragged or the wheel turns it, otherwise null.
    const juce::Component* heldSlider() const { return isHeld ? this : nullptr; }

    /// The wheel has no end that anyone hears of, so a pause is taken for one. This does not wait for it.
    void endRunOfWheel();
    /// For another song, which a drag or a half typed number was not meant for. The hand that still holds the slider
    /// changes nothing more until its next press.
    void forgetInput();

    /// What somebody has to do before this can be changed, for the tooltips. Empty for nothing.
    void setNeededFirst(const juce::String&);

    /// What typing this into the number does. Anything that is not a number changes nothing.
    void enterText(const juce::String&);

    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int numberWidth = 64, captionHeight = 16;

    /// The name above the number, also for a control that is not one of these but stands in a row with them.
    static void paintName(juce::Graphics&, const juce::String&, juce::Rectangle<int> placeOfNumber,
                          bool canBeUsed = true);

private:
    friend class ValueSlider;
    friend class ValueSliderRow;
    std::unique_ptr<ValueSlider> footer;
    void change(int newValue);
    void display(int value);
    void enablementChanged() override;
    void paint(juce::Graphics&) override;
    void timerCallback() override { endRunOfWheel(); }

    Range range;
    int current;
    juce::String tooltip;
    bool isHeld = false;
    WheelNotches notches;
    TypedNumber number;
    juce::String textBeforeTyping;
    struct NumberSlider final : EscapableSlider {
        using EscapableSlider::EscapableSlider;
        void paint(juce::Graphics&) override;
    } slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NumberControl)
};

} // namespace iconsequence
