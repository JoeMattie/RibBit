#pragma once

namespace iconsequence {

/// For a control that changes what stands beside it, such as a number. Its tooltip does not lie over that.
class ShowsBeside {
public:
    virtual ~ShowsBeside() = default;
    virtual juce::Rectangle<int> placeBeside() const = 0; ///< As seen from the control.
};

/// The tooltips of the page.
class Tooltips final : public juce::TooltipWindow {
public:
    using juce::TooltipWindow::TooltipWindow;

    juce::String getTipFor(juce::Component&) override;
    /// JUCE opens a tooltip once its text has stood still for a while. Automation can move a control all the time, and
    /// the text with it. So until the tooltip is open, this gives the text from when the pointer came to the control.
    juce::String steadyTipFor(juce::Component&, const juce::String& textNow);
    void moved() override { goAside(); }
    void resized() override { goAside(); }

private:
    void goAside();

    SafePointer<juce::Component> control; // The one under the pointer.
    juce::String text;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Tooltips)
};

} // namespace iconsequence
