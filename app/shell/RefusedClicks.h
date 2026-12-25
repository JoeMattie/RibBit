#pragma once

namespace iconsequence {

// Lies behind the page and gets the clicks that the page refuses. They must change nothing. Without this they would go
// on to the window, which takes the focus away from a field in which somebody types.
class RefusedClicks final : public juce::Component {
public:
    RefusedClicks()
    {
        setMouseClickGrabsKeyboardFocus(false);
        setAccessible(false);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RefusedClicks)
};

} // namespace iconsequence
