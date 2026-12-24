#pragma once

#include "ControlTurn.h"
#include "TextField.h"

namespace iconsequence {

// One control as a box with its name, its value and a bar that shows how far it is turned.
//
// Drag anywhere in it, turn the wheel or use the arrow keys. A tap types a value or opens the list of
// choices, and switches a control that has only two. A double tap goes back to the preset's value.
class ControlTile final : public juce::Component,
                          public juce::SettableTooltipClient,
                          private juce::TextEditor::Listener,
                          private juce::Timer {
public:
    ControlTile(OpenInstrument&, const ControlInfo&);
    ~ControlTile() override;

    const ControlInfo& control() const { return info; }

    // Call when the song or the presets changed.
    void refresh();
    // Ends a drag, a tap that waits and typing. A typed number still counts, unless another sound is open by now.
    void letGo();

    void startTyping(const juce::String& firstLetters = {});
    bool isTyping() const { return editor != nullptr; }
    void backToPreset();

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    void enablementChanged() override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    struct Drag {
        juce::MouseInputSource finger;
        juce::Point<float> last;
        OpenInstrument::SoundAt sound;
        bool isSecondPress; // Of a double tap.
        bool hasMoved = false;
    };

    struct Tap {
        juce::Time pressed;
        OpenInstrument::SoundAt sound;
    };

    class NumberField;

    // What the tile was drawn with. A drag elsewhere on the page must not draw every tile again.
    struct Shown {
        juce::String text;
        double value;
        double fromPreset;

        bool operator==(const Shown&) const = default;
    };

    void tap();
    bool isSecondPress(juce::Time) const;
    bool takeSecondPress(const juce::MouseEvent&);
    bool wasListClosedBySecondPress() const;
    void openChoices();
    void stopTyping(bool keepValue);
    juce::String shownValue() const; // Empty when this version of the app cannot read it.
    double unitsForWholeRange() const;
    juce::Rectangle<int> valueBounds() const;
    void drawBar(juce::Graphics&, juce::Rectangle<float>) const;

    void textEditorTextChanged(juce::TextEditor&) override { lastTap.reset(); } // The next press is for the field.
    void textEditorReturnKeyPressed(juce::TextEditor&) override { stopTyping(true); }
    void textEditorEscapeKeyPressed(juce::TextEditor&) override { stopTyping(false); }
    void textEditorFocusLost(juce::TextEditor&) override { stopTyping(true); }
    void timerCallback() override; // A tap that was not the first half of a double tap.

    OpenInstrument& instrument;
    const ControlInfo& info;
    ControlTurn turn;
    std::optional<Drag> drag;
    std::optional<Shown> shown;
    std::unique_ptr<TextField> editor;
    std::optional<OpenInstrument::SoundAt> typingSound;
    std::optional<Tap> lastTap;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlTile)
};

} // namespace iconsequence
