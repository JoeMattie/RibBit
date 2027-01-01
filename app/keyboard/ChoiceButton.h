#pragma once

#include <vector>

namespace iconsequence {

/// A button with a small label above the chosen value. A press opens the list of all values.
///
/// It never takes the keyboard focus from the grid when clicked, but Tab still reaches it.
class ChoiceButton final : public juce::Button {
public:
    struct Choice {
        juce::String name;
        juce::String group;
    };

    ChoiceButton(const juce::String& label, const juce::String& explanation, std::vector<Choice> choices);

    /// Somebody chose another value. They count from 0.
    std::function<void(int choice)> onChoose;

    void show(int choice);

private:
    void openList();
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    juce::String explanation;
    std::vector<Choice> choices;
    int shown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoiceButton)
};

} // namespace iconsequence
