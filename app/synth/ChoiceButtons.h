#pragma once

#include "ControlTurn.h"

namespace iconsequence {

// All the choices of one control as buttons, for the few choices that deserve to be seen at a glance.
//
// Tap one, turn the wheel, or use the arrow keys. A dot marks the preset's own choice.
class ChoiceButtons final : public juce::Component {
public:
    // Draws something above the name of a choice. Without it there are only names.
    using DrawPicture = std::function<void(juce::Graphics&, int choice, juce::Rectangle<float>)>;

    ChoiceButtons(OpenInstrument&, const ControlInfo&, DrawPicture = {});

    // Somebody clicked a choice, also the one that is chosen already, or got to another one by wheel or keys.
    std::function<void()> onChoose = [] {};

    const ControlInfo& control() const { return info; }
    void setButtonsInRow(int);
    int buttonCount() const { return shownButtons; }
    // Empty when no button is the chosen one.
    juce::Rectangle<int> boundsOfChosen() const;

    void refresh();
    void redrawPictures();
    void letGo() { turn.end(); }

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    class ChoiceButton;

    // -1 when the song holds a choice that only a newer version of the app has.
    int chosen() const { return instrument.isReadable(info) ? juce::roundToInt(instrument.value(info)) : -1; }
    void afterTurn(int chosenBefore);

    OpenInstrument& instrument;
    const ControlInfo& info;
    ControlTurn turn;
    int inRow = 1;
    int shownButtons = 0; // Those of choices that the open oscillator has.
    bool isInNote = false; // The armed automation note chooses it.
    DrawPicture drawPicture;
    juce::OwnedArray<ChoiceButton> buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoiceButtons)
};

} // namespace iconsequence
