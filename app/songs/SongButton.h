#pragma once

#include "../controls/EndedPress.h"

namespace iconsequence::songs {

enum class Arrow { left, right, up, down };

// A button that says why it is greyed out: in its tooltip, and on touch, where there are no tooltips, when tapped.
class SongButton final : public juce::TextButton {
public:
    // The name is for screen readers and starts the tooltip.
    SongButton(const juce::String& label, const juce::String& name, const juce::String& explanation);
    // With an arrow in place of the label.
    SongButton(Arrow, const juce::String& name, const juce::String& explanation);

    enum class FooterLabel { normal, repeat, remove };
    FooterLabel footerLabel = FooterLabel::normal;

    void explain(const juce::String& newExplanation);

    // Greys it out when there is a reason why it cannot be used now.
    void allowUnless(const std::optional<juce::String>& reason);

    std::function<void(const juce::String& reason)> onRefusedTap;

    // Around everything that one press does, also when the button is switched off and on in between. The mouse or a
    // finger presses until it is let go. Return and screen readers press and let go at once.
    std::function<void()> onPress = [] {};
    std::function<void()> onRelease = [] {};

    // Whether the latest press is the second one of a double click, or comes from Return that is held down.
    bool isPressedAgain() const { return isRepeat; }

    // The mouse or the finger that holds it now does nothing more until its next press.
    void endPress() { endedPresses.endAllOn(*this); }

    void triggerClick() override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;
    void focusLost(FocusChangeType) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    void handleCommandMessage(int command) override;
    void internalClickCallback(const juce::ModifierKeys&) override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void updateTooltip();

    std::optional<Arrow> arrow;
    juce::String explanation;
    std::optional<juce::String> reasonNot;
    bool isReturnHeld = false, isRepeat = false;
    EndedPresses endedPresses;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongButton)
};

} // namespace iconsequence::songs
