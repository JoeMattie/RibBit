#pragma once

#include "ControlTurn.h"

namespace iconsequence {

// All the choices of one control as buttons, for the few choices that deserve to be seen at a glance.
//
// Tap one, or use the arrow keys. A dot marks the preset's own choice. The wheel scrolls the list that they are in.
class ChoiceButtons final : public juce::Component {
public:
    // Draws something above the name of a choice. Without it there are only names.
    using DrawPicture = std::function<void(juce::Graphics&, int choice, juce::Rectangle<float>)>;

    ChoiceButtons(OpenInstrument&, const ControlInfo&, DrawPicture = {});

    // Somebody clicked a choice, also the one that is chosen already, or got to another one by keys.
    std::function<void()> onChoose = [] {};
    // The keyboard has gone to the button for a new one, which can be out of view.
    std::function<void(juce::Rectangle<int>)> onGoToNew = [](juce::Rectangle<int>) {};

    // One more button after the last choice, with a plus sign. It chooses nothing.
    void addButtonForNew(const juce::String& name, const juce::String& tooltip, std::function<void()> onClick);

    const ControlInfo& control() const { return info; }
    void setButtonsInRow(int);
    int buttonCount() const { return shownChoices + (forNew != nullptr ? 1 : 0); }
    // Empty when no button is the chosen one.
    juce::Rectangle<int> boundsOfChosen() const;

    void refresh();
    void redrawPictures();
    void letGo() { turn.end(); }

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    class ChoiceButton;
    class NewButton;

    // -1 when the song holds a choice that only a newer version of the app has.
    int chosen() const { return instrument.isReadable(info) ? juce::roundToInt(instrument.value(info)) : -1; }

    OpenInstrument& instrument;
    const ControlInfo& info;
    ControlTurn turn;
    int inRow = 1;
    int shownChoices = 0; // Those that the open oscillator has.
    bool isInNote = false; // The armed automation note chooses it.
    DrawPicture drawPicture;
    juce::OwnedArray<ChoiceButton> buttons;
    std::unique_ptr<juce::Button> forNew;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoiceButtons)
};

} // namespace iconsequence
