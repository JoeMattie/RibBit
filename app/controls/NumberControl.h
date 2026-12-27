#pragma once

#include "TypedNumber.h"

namespace iconsequence {

/// A slider beside a number that can also be typed. Whole numbers only, always inside the range.
class NumberControl final : public juce::Component {
public:
    struct Range {
        int lowest;
        int highest;
        int usual; ///< Double-click the slider to return to it.
    };

    NumberControl(const juce::String& name, const juce::String& explanation, Range);

    int value() const { return current; }
    /// Shows a value without calling onChange.
    void show(int value);

    std::function<void(int)> onChange;
    std::function<void()> onLetGo; ///< A drag of the slider has ended.
    /// This control while its slider is dragged, otherwise null.
    const juce::Component* heldSlider() const { return isHeld ? this : nullptr; }

    /// What typing this into the number does. Anything that is not a number changes nothing.
    void enterText(const juce::String&);

    void resized() override;

    static constexpr int numberWidth = 64;

private:
    void change(int newValue);
    void paint(juce::Graphics&) override;

    Range range;
    int current;
    bool isHeld = false;
    TypedNumber number;
    juce::String textBeforeTyping;
    juce::Slider slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NumberControl)
};

} // namespace iconsequence
