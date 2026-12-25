#pragma once

namespace iconsequence {

// Lies behind the page and gets the clicks that the page refuses. They must change nothing. A number that somebody
// types is modal and closes on a click anywhere else, so TypedNumber has to know these clicks from others.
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
