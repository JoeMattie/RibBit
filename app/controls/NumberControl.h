#pragma once

#include "EscapableSlider.h"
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
    /// Shows a value from elsewhere without calling onChange.
    void show(int value);

    std::function<void(int)> onChange;
    std::function<void()> onLetGo; ///< A drag of the slider has ended.
    /// Escape during a drag, with the value from before it. Without this, onChange gets that value.
    std::function<void(int valueBefore)> onTakeBack;
    /// This control while its slider is dragged, otherwise null.
    const juce::Component* heldSlider() const { return isHeld ? this : nullptr; }

    /// What typing this into the number does. Anything that is not a number changes nothing.
    void enterText(const juce::String&);

    void resized() override;

    static constexpr int numberWidth = 64;

    /// The number, its name above it and the slider beside it, also for a control that is not one of these but stands
    /// in a row with them.
    static void place(juce::Rectangle<int>, juce::Component& numberToPlace, juce::Component& sliderToPlace);
    static void paintName(juce::Graphics&, const juce::String&, juce::Rectangle<int> placeOfNumber,
                          bool canBeUsed = true);

private:
    void change(int newValue);
    void display(int value);
    void enablementChanged() override;
    void lookAndFeelChanged() override;
    void colourSlider();
    void paint(juce::Graphics&) override;

    Range range;
    int current;
    bool isHeld = false;
    TypedNumber number;
    juce::String textBeforeTyping;
    EscapableSlider slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NumberControl)
};

} // namespace iconsequence
