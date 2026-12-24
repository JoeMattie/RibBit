#pragma once

namespace iconsequence::songs {

enum class Arrow { left, right, up, down };

// A button that says why it is greyed out: in its tooltip, and on touch, where there are no tooltips, when tapped.
class SongButton final : public juce::TextButton {
public:
    // The name is for screen readers and starts the tooltip.
    SongButton(const juce::String& label, const juce::String& name, const juce::String& explanation);
    // With an arrow above the label.
    SongButton(Arrow, const juce::String& name, const juce::String& explanation);

    void explain(const juce::String& newExplanation);

    // Greys it out when there is a reason why it cannot be used now.
    void allowUnless(const std::optional<juce::String>& reason);

    std::function<void(const juce::String& reason)> onRefusedTap;
    std::function<void()> onRelease;

    void mouseUp(const juce::MouseEvent&) override;

private:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void updateTooltip();

    std::optional<Arrow> arrow;
    juce::String explanation;
    std::optional<juce::String> reasonNot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongButton)
};

} // namespace iconsequence::songs
