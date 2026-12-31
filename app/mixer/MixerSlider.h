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

    // Whether something around it has taken this movement of the wheel.
    std::function<bool(const juce::MouseEvent&, const juce::MouseWheelDetails&)> isWheelTaken =
        [](const auto&, const auto&) { return false; };

    RightClick rightClick;

    // For an amount that automation moves while the song plays. A drag keeps what the first one gives, so that the
    // amount stays under the hand. The second one gives what the drag changes, which is another value than showAmount()
    // gets then, and can stand between two amounts. Escape brings back that one with the third.
    std::function<HeardControls::Token()> keepStill = [] { return nullptr; };
    std::function<std::optional<ControlValue>()> ownValue = [] { return std::nullopt; };
    std::function<void(const ControlValue&)> onBringBack;
    // Escape has taken back a drag that has put this into an automation note.
    std::function<void()> onCancelRecording = [] {};

    // Marks it as one that the automation note on the controls changes. When what a hand does here goes into another
    // note than before, or into none, this ends a drag that was meant for that one, and returns true.
    bool showInNote(bool isInNote, const std::optional<AutomationInput>& goesInto);
    bool isInNote() const { return isChangedByNote; }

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

    // How much of the way of a hand since the press moves the slider. Nothing as long as it could be a tap. Then the
    // slider begins where it stands, without a jump, and is behind the hand by as much. One with a cap makes up for
    // that over the next piece of the way, or the hand would be at the end of the slot before the cap is.
    enum class AfterTap { staysBehind, catchesUp };
    std::optional<juce::Point<float>> wayOf(juce::Point<float> moved, AfterTap);

    void startedDragging() override;
    void stoppedDragging() override { hand.reset(); }
    void valueChanged() override;

private:
    void beforeTakeBack() override { beforeMove(); }
    void tellIfItStays(int before);
    void describe();

    const int perNotch;
    WheelNotches notches;
    std::optional<juce::Point<float>> slipped; // The part of a drag that could still have been a tap.
    float behind = 1;                          // How much of that is not made up for yet.
    juce::String explanation;

    bool isChangedByNote = false;
    juce::Point<float> lastDrag;
    std::optional<AutomationInput> noteToChange; // What a hand does here goes into it.
    HeardControls::Token hand;
    std::optional<ControlValue> ownBeforeDrag; // From the first movement on.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerSlider)
};

} // namespace iconsequence::mixer
