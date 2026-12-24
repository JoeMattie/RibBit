#pragma once

namespace iconsequence {

// A line to type in, in the colours of the app.
class TextField final : public juce::TextEditor {
public:
    explicit TextField(const juce::String& title)
    {
        setTitle(title);
        setFont(look::font::body());
        setColour(backgroundColourId, look::colour::page);
        setColour(textColourId, look::colour::text);
        setColour(outlineColourId, look::colour::outline);
        setColour(focusedOutlineColourId, look::colour::focus);
        setColour(highlightColourId, look::colour::active);
        setColour(highlightedTextColourId, look::colour::textOnActive);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TextField)
};

} // namespace iconsequence
