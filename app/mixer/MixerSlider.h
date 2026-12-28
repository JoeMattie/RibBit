#pragma once

#include "../controls/EscapableSlider.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"
#include "../controls/Workspace.h"

namespace iconsequence::mixer {

// Any slider of the mixer. Its amounts are whole numbers. A subclass sets their range.
class MixerSlider : public EscapableSlider {
public:
    // One notch of the mouse wheel goes to the next multiple of this.
    MixerSlider(SliderStyle, int amountPerNotch);

    int amount() const { return juce::roundToInt(getValue()); }

    // Shows an amount without calling onValueChange. Another amount than before ends a drag: undo, or a song that
    // opens, would otherwise be written over by the hand that still holds the slider.
    void showAmount(int);

    // Called before a hand or a key changes anything, for a last call of showAmount().
    std::function<void()> beforeMove = [] {};

    // A double-click has set the amount that it has already, so onValueChange did not come.
    std::function<void()> onSetAgain = [] {};

    // A hand or a key has moved it, and the amount is the same as before, such as at an end. So onValueChange did not
    // come.
    std::function<void()> onStay = [] {};

    // Whether something around it takes this movement of the wheel.
    std::function<bool(const juce::MouseEvent&, const juce::MouseWheelDetails&)> leavesWheel =
        [](const auto&, const auto&) { return false; };

    RightClick rightClick;

    // For an amount that automation moves while the song plays. A drag keeps what the first one gives, so that the
    // amount stays under the hand. The second one is the amount that it changes, which is another one than showAmount()
    // gets then. Escape brings that one back.
    std::function<HeardControls::Token()> keepStill = [] { return nullptr; };
    std::function<int()> ownAmount = [this] { return amount(); };
    // Escape has taken back a drag that has put this into an automation note.
    std::function<void()> onTakeOutOfNote = [] {};

    // Marks it as one that the automation note on the controls changes. When what a hand does here goes into another
    // note than before, or into none, this ends a drag that was meant for that one, and returns true.
    bool showInNote(bool isInNote, const std::optional<AutomationNoteAt>& goesInto);
    bool isInNote() const { return isChangedByNote; }

    // Ends a drag that was meant for another amount, another note or another song.
    void forgetInput();
    // Asks for the news that may still be on its way. By then the drag is over, or the field for typing is closed, so
    // only this can tell that somebody meant another amount, note or song.
    bool isInputUpToDate();

    // The tooltip while no note changes this.
    void explain(const juce::String&);

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

protected:
    static constexpr float tapSlip = 5.0f; // How far the mouse or a finger may slip during a tap.

    void startedDragging() override;
    void stoppedDragging() override { hand.reset(); }
    void valueChanged() override;

private:
    void tellIfItStays(int before);
    void describe();

    const int perNotch;
    WheelNotches notches;
    juce::String explanation;

    bool isInputOutdated = false;
    bool isChangedByNote = false, wasInNoteBeforeDrag = false;
    std::optional<AutomationNoteAt> noteToChange; // What a hand does here goes into it.
    HeardControls::Token hand;
    std::optional<int> ownBeforeDrag; // From the first movement on.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerSlider)
};

} // namespace iconsequence::mixer
