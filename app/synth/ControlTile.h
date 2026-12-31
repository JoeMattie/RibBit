#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/RightClick.h"
#include "ControlTurn.h"
#include "TextField.h"

namespace iconsequence {

// One control as a box with its name, its value and a bar that shows how far it is turned.
//
// Drag anywhere in it, turn the wheel or use the arrow keys. A tap types a value or opens the list of
// choices, and switches a control that has only two. A double tap goes back to the preset's value. Escape takes back a
// drag, and what the hand still does then counts no more until the next press. A right click takes the control out of
// the automation note that changes it.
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
    // Call when automation may have moved it, up to once per screen refresh. While it slides, a screen reader hears
    // nothing of it.
    void followHeard();
    // Ends a drag, a tap that waits and typing. A typed number still counts, unless another sound is open by now.
    void letGo();

    // While a hand is on it or somebody types in it, it stays as it is, although it would go grey or make room for
    // another box by now. Automation can do that at any time. Undo and Redo take it out of the hand all the same, or
    // the next movement would change what they brought back.
    bool isHeld() const { return (drag || isTyping()) && historySeen == instrument.historySteps(); }
    // The hand is off again.
    std::function<void()> onLetGo = [] {};

    void startTyping(const juce::String& firstLetters = {});
    bool isTyping() const { return editor != nullptr; }
    void backToPreset();

    juce::String getTooltip() override;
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
    void enablementChanged() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    struct Drag {
        juce::MouseInputSource finger;
        juce::Point<float> last;
        bool hasMoved = false;
        std::optional<OpenInstrument::ControlAt> sound;
        int press = 0; // Its number among all presses in the app.
        HeardControls::Token hand;
    };

    class NumberField;

    // What the tile was drawn with. A drag elsewhere on the page must not draw every tile again.
    struct Shown {
        juce::String text;
        double value;
        double fromPreset;
        bool isInNote;        // The automation note on the controls changes what it shows.
        juce::String arpNote; // The name of the note that this pitch belongs to. Empty for one of the sound.
        bool isOfHeldKeys;

        bool operator==(const Shown&) const = default;
    };

    void showNow(juce::AccessibilityHandler*);
    void handIsOff();
    // Undo or Redo has taken it away. The page may not have heard of that yet.
    bool isGone() const;
    void takeBackDrag();
    bool takeOutOfNote();
    void tap();
    bool followsTap(int press) const;
    void openChoices();
    void stopTyping(bool keepValue);
    void endDoubleTapInField();
    juce::String howToTakeOut() const;
    void describe(const Shown&);
    double unitsForWholeRange() const;
    juce::Rectangle<int> valueBounds() const;
    void drawBar(juce::Graphics&, juce::Rectangle<float>) const;

    void textEditorReturnKeyPressed(juce::TextEditor&) override { stopTyping(true); }
    void textEditorEscapeKeyPressed(juce::TextEditor&) override { stopTyping(false); }
    void textEditorFocusLost(juce::TextEditor&) override { stopTyping(true); }
    void timerCallback() override; // A tap that was not the first half of a double tap.

    OpenInstrument& instrument;
    const ControlInfo& info;
    ControlTurn turn;
    std::optional<Drag> drag;
    int historySeen = 0; // When somebody could last change this control.
    EscapeWhileHeld escape{*this, [this] { takeBackDrag(); }};
    RightClick rightClick{[this] { return takeOutOfNote(); }};
    std::optional<Shown> shown;
    std::unique_ptr<NumberField> editor;
    std::optional<OpenInstrument::ControlAt> typingSound;
    HeardControls::Token typingHand;
    bool hasTyped = false; // Or else the field still holds what was there when it opened.
    std::optional<OpenInstrument::ControlAt> tapSound;
    // For the second half of a double tap, which counts as if there had been no first one. A key ends it, because then
    // the next tap is a new one.
    struct Tap {
        int press; // Its number.
        std::optional<OpenInstrument::ControlAt> sound;
        OpenInstrument::Setting before;
    };
    std::optional<Tap> lastTap;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlTile)
};

} // namespace iconsequence
