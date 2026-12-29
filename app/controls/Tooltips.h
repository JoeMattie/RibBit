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
    void moved() override { goAside(); }
    void resized() override { goAside(); }

private:
    void goAside();

    SafePointer<juce::Component> control; // The one under the pointer.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Tooltips)
};

} // namespace iconsequence
