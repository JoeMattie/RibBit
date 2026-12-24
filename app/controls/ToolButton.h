#pragma once

#include "Icons.h"

namespace iconsequence {

/// The real minus sign, which is as wide as a plus.
inline juce::String minusSign()
{
    constexpr juce::juce_wchar code = 0x2212;
    return juce::String::charToString(code);
}

/// A touch-sized button with a picture, or a few large letters, above a short label.
///
/// It never takes the keyboard focus from the grid when clicked, but Tab still reaches it.
class ToolButton final : public juce::Button {
public:
    /// The name is what a screen reader says, and the first words of the tooltip.
    ToolButton(Icon, const juce::String& label, const juce::String& fullName, const juce::String& explanation = {});
    ToolButton(const juce::String& letters, const juce::String& label, const juce::String& fullName,
               const juce::String& explanation = {});

    /// For a button that changes with what it shows, such as Play and Stop.
    void change(Icon, const juce::String& label, const juce::String& fullName, const juce::String& explanation = {});

    /// Shows it lit, and tells screen readers that it can be on or off.
    void setOn(bool, juce::Colour colourWhenOn = look::colour::active);

private:
    void setWords(const juce::String& fullName, const juce::String& explanation);
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    std::optional<Icon> icon;
    juce::String letters;
    juce::Colour fillWhenOn = look::colour::active;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToolButton)
};

} // namespace iconsequence
