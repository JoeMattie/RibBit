#pragma once

#include "../controls/RightClick.h"
#include "ControlTurn.h"

namespace iconsequence {

// All the choices of one control as buttons, for the few choices that deserve to be seen at a glance.
//
// Tap one, or use the arrow keys. A dot marks the preset's own choice. The wheel scrolls the list that they are in. A
// right click on any of them takes the control out of the automation note that changes it.
class ChoiceButtons final : public juce::Component {
public:
    // Draws something above the name of a choice. Without it there are only names.
    using DrawPicture = std::function<void(juce::Graphics&, int choice, juce::Rectangle<float>)>;

    ChoiceButtons(OpenInstrument&, const ControlInfo&, DrawPicture = {});

    // Somebody clicked a choice, also the one that is chosen already, or got to another one by keys.
    std::function<void()> onChoose = [] {};

    // One more button after the last choice, for as long as it is visible. It chooses nothing.
    void addButton(juce::Button&);

    const ControlInfo& control() const { return info; }
    void setButtonsInRow(int);
    int buttonCount() const;
    // Empty when no button is the chosen one.
    juce::Rectangle<int> boundsOfChosen() const;

    void refresh();
    // Call when automation may have chosen another one, up to once per screen refresh.
    void followHeard();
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

    // -1 when the song holds a choice that only a newer version of the app has.
    int chosen() const { return instrument.isReadable(info) ? juce::roundToInt(instrument.placeNow(info)) : -1; }

    OpenInstrument& instrument;
    const ControlInfo& info;
    ControlTurn turn;
    int inRow = 1;
    int shownAsChosen = -1;
    bool isInNote = false; // The automation note on the controls chooses it.
    DrawPicture drawPicture;
    juce::OwnedArray<ChoiceButton> buttons;
    std::vector<juce::Button*> others;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoiceButtons)
};

} // namespace iconsequence
