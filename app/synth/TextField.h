#pragma once

namespace iconsequence {

// A line to type in, in the colours of the app.
class TextField : public juce::TextEditor {
public:
    explicit TextField(const juce::String& title)
    {
        setTitle(title);
        setFont(look::font::body());
        look::setColour(*this, backgroundColourId, &look::Skin::page);
        look::setColour(*this, textColourId, &look::Skin::text);
        look::setColour(*this, outlineColourId, &look::Skin::outline);
        look::setColour(*this, focusedOutlineColourId, &look::Skin::focus);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TextField)
};

} // namespace iconsequence
