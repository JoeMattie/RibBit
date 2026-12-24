#pragma once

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
    std::function<void()> onDragStart;
    std::function<void()> onDragEnd;

    /// What typing this into the number does. Anything that is not a number changes nothing.
    void enterText(const juce::String&);

    void resized() override;

    static constexpr int numberWidth = 64;

private:
    void change(int newValue);
    void paint(juce::Graphics&) override;

    Range range;
    int current;
    juce::Label number;
    juce::Slider slider{juce::Slider::LinearHorizontal, juce::Slider::NoTextBox};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NumberControl)
};

} // namespace iconsequence
